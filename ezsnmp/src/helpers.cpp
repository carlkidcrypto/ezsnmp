
#include "helpers.h"

#include <net-snmp/library/lcd_time.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <regex>
#include <sstream>
#include <string>
#include <utility>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#else
#include <unistd.h>
#endif

#include "exceptionsbase.h"
#include "thread_safety.h"

/* straight copy from
 * https://github.com/net-snmp/net-snmp/blob/d5afe2e9e02def1c2d663828cd1e18108183d95e/snmplib/mib.c#L3456
 */
/* Slight modifications to return std::string instead of print to stdout */
std::string print_variable_to_string(oid const *objid,
                                     size_t objidlen,
                                     netsnmp_variable_list const *variable) {
   u_char *buf = nullptr;
   size_t buf_len = 256, out_len = 0;

   if ((buf = static_cast<u_char *>(calloc(buf_len, 1))) == nullptr) {
      return "[TRUNCATED]";
   } else {
      std::lock_guard<std::mutex> lock(g_netsnmp_mib_mutex);
      apply_current_formatting_options();
      if (sprint_realloc_variable(&buf, &buf_len, &out_len, 1, objid, objidlen, variable)) {
         // Construct the formatted string
         std::string result(reinterpret_cast<char *>(buf), out_len);
         SNMP_FREE(buf); // Free the allocated buffer
         return result;
      } else {
         // Construct the truncated string
         std::string truncated(reinterpret_cast<char *>(buf));
         SNMP_FREE(buf); // Free the allocated buffer
         return truncated + " [TRUNCATED]";
      }
   }
}

// Shared helper: classifies an SNMP error message and throws the appropriate exception.
// Takes both the original-case message (for the exception text) and the lower-case version
// (for case-insensitive matching). [[noreturn]] tells the compiler this always throws.
[[noreturn]] static void throw_snmp_exception_from_message(std::string message,
                                                           std::string const &message_lower) {
   auto const is_connection_error = [](std::string const &haystack) {
      return haystack.find("unknown host") != std::string::npos ||
             haystack.find("name or service not known") != std::string::npos ||
             haystack.find("temporary failure in name resolution") != std::string::npos ||
             haystack.find("could not translate host name") != std::string::npos ||
             haystack.find("no address associated with hostname") != std::string::npos ||
             haystack.find("invalid address") != std::string::npos;
   };

   auto const is_timeout_error = [](std::string const &haystack) {
      return haystack.find("timeout") != std::string::npos ||
             haystack.find("timed out") != std::string::npos;
   };

   if (is_connection_error(message_lower)) {
      message = message.substr(0, message.find_last_not_of(' ') + 1);
      throw ConnectionErrorBase(message);
   }

   if (is_timeout_error(message_lower)) {
      message = message.substr(0, message.find_last_not_of(' ') + 1);
      throw TimeoutErrorBase(message);
   }

   if (message_lower.find("cannot send v2 pdu on v1 session") != std::string::npos) {
      message = message.substr(0, message.find_last_not_of(' ') + 1);
      throw PacketErrorBase(message);
   }

   throw GenericErrorBase(message);
}

/* straight copy from
 * https://github.com/net-snmp/net-snmp/blob/b3163b31ee86930111cf097395cdb33074619cab/snmplib/snmp_api.c#L620-L636
 */
/* Slight modifications to raise GenericError instead of print to stderr */
void snmp_sess_perror_exception(char const *prog_string, netsnmp_session *ss) {
   std::string err;
   char *err_cstr = nullptr;

   snmp_error(ss, NULL, NULL, &err_cstr);
   err = err_cstr;
   SNMP_FREE(err_cstr);
   snmp_close(ss);

   std::string message = std::string(prog_string) + ": " + err;
   std::string message_lower = message;
   std::transform(message_lower.begin(), message_lower.end(), message_lower.begin(), ::tolower);

   throw_snmp_exception_from_message(std::move(message), message_lower);
}

/* Variant of snmp_sess_perror_exception for the single-session API (void* opaque session).
 * Uses snmp_sess_error() to retrieve the error message. Does NOT close the session;
 * the caller's RAII smart pointer (SnmpSingleSessionCloser) handles cleanup during
 * stack unwinding after this function throws. */
void snmp_single_sess_perror_exception(char const *prog_string, void *sessp) {
   std::string err;
   char *err_cstr = nullptr;

   snmp_sess_error(static_cast<struct session_list *>(sessp), NULL, NULL, &err_cstr);
   err = err_cstr;
   SNMP_FREE(err_cstr);

   std::string message = std::string(prog_string) + ": " + err;
   std::string message_lower = message;
   std::transform(message_lower.begin(), message_lower.end(), message_lower.begin(), ::tolower);

   throw_snmp_exception_from_message(std::move(message), message_lower);
}

/* straight copy from
 */
/* Slight modifications to raise GenericError instead of print to stderr */
void snmp_perror_exception(char const *prog_string) {
   int xerr = snmp_errno; // MTCRITICAL_RESOURCE
   char const *str = snmp_api_errstring(xerr);

   // Construct the error message
   std::string message = std::string(prog_string) + ": " + str;

   // Throw a runtime_error with the message
   throw GenericErrorBase(message);
}

// This is a helper to create the argv that the netsnmp functions like snmpwalk(), snmpget(), etc
// expect
std::unique_ptr<char *[], Deleter> create_argv(std::vector<std::string> const &args, int &argc) {
   argc = args.size() + 1;
   std::unique_ptr<char *[], Deleter> argv(new char *[argc + 1]);

   argv[0] = const_cast<char *>("netsnmp");

   for (int i = 0; i < static_cast<int>(args.size()); ++i) {
      argv[i + 1] = strdup(args[i].c_str());

      if (argv[i + 1] == nullptr) {
         throw std::runtime_error("Memory allocation failed for argv element");
      }
   }
   argv[argc] = nullptr;

   return argv;
}

// This regular expression is used to extract the index from an OID
// We attempt to extract the index from an OID (e.g. sysDescr.0
// or .iso.org.dod.internet.mgmt.mib-2.system.sysContact.0)
std::regex const OID_INDEX_RE(R"((
        \.?\d+(?:\.\d+)* # numeric OID
        |                        # or
        (?:\w+(?:[-:]*\w+)+)     # regular OID
        |                        # or
        \.?iso(?:\.\w+[-:]*\w+)+ # fully qualified OID
    )
    \.?(.*)                      # OID index
)");

// This regular expression takes an OID string and splits it into
// the base OID and the index. It works for OIDs with formats like:
//  - 'SNMPv2::mib-2.17.7.1.4.3.1.2.300'
//  - 'NET-SNMP-AGENT-MIB::nsCacheStatus.1.3.6.1.2.1.4.24.4'
std::regex const OID_INDEX_RE2(R"(^(.+)\.([^.]+)$)");

// Matches OIDs that are known to have a multi-component numeric index (e.g., those from
// the RFC1213-MIB), preventing it from incorrectly matching the complex OID.
std::regex const OID_INDEX_RE3(R"(^(RFC1213-MIB::[\w-]+)\.([\d\.]+)$)");

// Matches MIB-style OIDs (e.g., IP-MIB::ipNetToPhysicalPhysAddress) and captures
// the base OID and index separately. This handles cases with quoted strings in the index.
// Format: MIB-NAME::object-name.index-components
// This regex only matches when the index contains properly quoted string literals
// to avoid interfering with OIDs that have numeric sub-OIDs (like nsCacheStatus.1.3.6.1...)
// The pattern specifically looks for quoted strings as index components: \"[^\"]*\"
std::regex const OID_INDEX_RE4(R"(^([\w-]+::[\w-]+)\.(.+\"[^\"]*\".*)$)");

// This is a helper to turn OID results into a Result type
Result parse_result(std::string const &input) {
   Result result;
   std::stringstream ss(input);
   std::string temp;

   // Extract OID
   std::getline(ss, result.oid, '=');
   result.oid = result.oid.substr(0, result.oid.find_last_not_of(' ') + 1);

   // Extract OID index using regexes (matching Python logic)
   std::smatch first_match;
   std::smatch second_match;
   std::smatch third_match;
   std::smatch fourth_match;

   // Try OID_INDEX_RE4 first (MIB-style OIDs with potential quoted strings)
   // This handles cases like IP-MIB::ipNetToPhysicalPhysAddress.16.ipv4."192.168.1.181"
   // IMPORTANT: Must be checked before OID_INDEX_RE2, which would incorrectly split
   // inside quoted strings (e.g., splitting "192.168.1.181" at the last dot)
   if (std::regex_match(result.oid, fourth_match, OID_INDEX_RE4)) {
      std::string temp_oid = fourth_match[1].str();
      std::string temp_index = fourth_match[2].str();
      result.oid = std::move(temp_oid);
      result.index = std::move(temp_index);
   } else if (std::regex_match(result.oid, third_match, OID_INDEX_RE3)) {
      std::string temp_oid = third_match[1].str();
      std::string temp_index = third_match[2].str();
      result.oid = std::move(temp_oid);
      result.index = std::move(temp_index);
   } else if (std::regex_match(result.oid, second_match, OID_INDEX_RE2)) {
      std::string temp_oid = second_match[1].str();
      std::string temp_index = second_match[2].str();
      result.oid = std::move(temp_oid);
      result.index = std::move(temp_index);
   } else if (std::regex_match(result.oid, first_match, OID_INDEX_RE)) {
      std::string temp_oid = first_match[1].str();
      std::string temp_index = first_match[2].str();
      result.oid = std::move(temp_oid);
      result.index = std::move(temp_index);
   } else if (result.oid == ".") {
      result.index = "";
   } else {
      // Default case if no matches are found
      result.index = "";
   }

   // Extract type
   std::getline(ss, temp, ':');
   size_t first_char_pos = temp.find_first_not_of(" \t");
   if (first_char_pos != std::string::npos) {
      result.type = temp.substr(first_char_pos);
   } else {
      result.type = "";
   }

   // Extract value: preserve multi-line content by reading the entire remaining stream.
   // If the stream is already at EOF (no ':' separator was found), the type getline
   // consumed the full remaining content into 'temp', so reuse it as the value.
   // This handles bare values like "No Such Object...", "No Such Instance...", and
   // numeric-only responses (e.g., sysUpTime without the "Timeticks:" prefix).
   // When a ':' was found, read the full remaining stream to capture any newlines
   // present in multi-line string responses.
   std::string value_str;
   if (ss.eof()) {
      value_str = temp;
   } else {
      value_str = std::string(std::istreambuf_iterator<char>(ss), {});
   }
   if (!value_str.empty() && value_str[0] == ' ') {
      value_str.erase(0, 1);
   }
   result.value = value_str.substr(0, value_str.find_last_not_of(" \t\n\r") + 1);

   // Strip surrounding quotes from values (fix for issue #355)
   // Some net-snmp versions/configurations return string values enclosed in quotes
   if (result.value.length() >= 2 && result.value.front() == '"' && result.value.back() == '"') {
      result.value = result.value.substr(1, result.value.length() - 2);
   }

   // Check for "No Such Object" in the value
   if (result.value.find("No Such Object") != std::string::npos) {
      result.type = "NOSUCHOBJECT";
   }
   // Check for "No Such Instance" in the value
   else if (result.value.find("No Such Instance") != std::string::npos) {
      result.type = "NOSUCHINSTANCE";
   }
   // This might get messy, but we will try to handle it on a case by base basis
   // When -O t is using for print timeticks unparsed as numeric integers let's
   // force the type to INTEGER
   else if (result.oid.find("sysUpTime") != std::string::npos && result.type != "Timeticks") {
      result.type = "Timeticks";
   }

   result.update_converted_value();

   return result;
}

// This is a helper to create a vector of Result types
std::vector<Result> parse_results(std::vector<std::string> const &inputs) {
   std::vector<Result> results;
   for (auto const &input : inputs) {
      results.push_back(parse_result(input));
   }
   return results;
}

// This is a helper to remove V3 users from the cache when V3 information changes
void remove_v3_user_from_cache(std::string const &security_name_str,
                               std::string const &context_engine_id_str) {
   static_cast<void>(context_engine_id_str);

   // The USM user list is a global Net-SNMP data structure that is not thread-safe.
   // We must hold the MIB mutex to protect concurrent access from multiple threads
   // that may be calling SNMP operations or modifying the cache simultaneously.
   std::lock_guard<std::mutex> lock(g_netsnmp_mib_mutex);
   struct usmUser *actUser = usm_get_userList();

   while (actUser != NULL) {
      struct usmUser *next_user = actUser->next;
      std::string const act_user_sec_name =
          actUser->secName != NULL ? std::string(actUser->secName) : std::string();

      if (!act_user_sec_name.empty() && security_name_str == act_user_sec_name) {
         if (actUser->engineID != NULL && actUser->engineIDLen > 0) {
            free_enginetime(actUser->engineID, actUser->engineIDLen);
         }
         usm_remove_user(actUser);
         actUser->next = NULL;
         actUser->prev = NULL;
         usm_free_user(actUser);
      }

      actUser = next_user;
   }
}

std::string print_objid_to_string(oid const *objid, size_t objidlen) {
   /* number of subidentifiers */
   u_char *buf = NULL;
   size_t buf_len = 256, out_len = 0;
   int buf_overflow = 0;
   std::stringstream ss;

   if ((buf = static_cast<u_char *>(calloc(buf_len, 1))) == nullptr) {
      ss << "[TRUNCATED]\n";
      return ss.str();
   } else {
      std::lock_guard<std::mutex> lock(g_netsnmp_mib_mutex);
      apply_current_formatting_options();
      netsnmp_sprint_realloc_objid_tree(&buf, &buf_len, &out_len, 1, &buf_overflow, objid,
                                        objidlen);
      if (buf_overflow) {
         ss << buf << " [TRUNCATED]\n";
      } else {
         ss << buf << "\n";
      }
   }

   SNMP_FREE(buf);
   return ss.str();
}

void clear_net_snmp_library_data() {
   std::lock_guard<std::mutex> lock(g_netsnmp_mib_mutex);
   // From:
   // https://github.com/net-snmp/net-snmp/blob/be3f27119346acbcc2e200bb6e33e98677a47b2d/include/net-snmp/library/default_store.h#
   // -O Output Display Options
   netsnmp_ds_set_int(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_OID_OUTPUT_FORMAT,
                      0); // Clear -O n, -O f, -O s, -O S, -O u
   netsnmp_ds_set_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_PRINT_NUMERIC_ENUM,
                          0);                                                          // Clear -O e
   netsnmp_ds_set_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_NUMERIC_TIMETICKS, 0); // Clear -O t
   netsnmp_ds_set_int(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_STRING_OUTPUT_FORMAT,
                      0); // Clear -O x, -O a
   netsnmp_ds_set_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_2DIGIT_HEX_OUTPUT,
                          0);                                                       // Clear -O 0
   netsnmp_ds_set_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_PRINT_HEX_TEXT, 0); // Clear -O T
   netsnmp_ds_set_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_DONT_BREAKDOWN_OIDS,
                          0);                                                         // Clear -O b
   netsnmp_ds_set_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_ESCAPE_QUOTES, 0);    // Clear -O E
   netsnmp_ds_set_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_EXTENDED_INDEX, 0);   // Clear -O X
   netsnmp_ds_set_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_DONT_PRINT_UNITS, 0); // Clear -O U
   netsnmp_ds_set_string(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_OUTPUT_PRECISION,
                         nullptr); // Clear -O p

   // -I Input Parsing Options
   netsnmp_ds_set_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_REGEX_ACCESS, 0);     // Clear -I b
   netsnmp_ds_set_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_NO_DISPLAY_HINT, 0);  // Clear -I h
   netsnmp_ds_set_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_DONT_CHECK_RANGE, 0); // Clear -I r
   netsnmp_ds_set_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_RANDOM_ACCESS, 0);    // Clear -I R
   netsnmp_ds_set_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_READ_UCD_STYLE_OID,
                          0);                                                       // Clear -I u
   netsnmp_ds_set_string(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_OIDSUFFIX, nullptr); // Clear -I s
   netsnmp_ds_set_string(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_OIDPREFIX, nullptr); // Clear -I S

   // -P MIB Parsing Options
   netsnmp_ds_set_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_MIB_PARSE_LABEL, 0);  // Clear -P u
   netsnmp_ds_set_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_MIB_COMMENT_TERM, 0); // Clear -P c
   netsnmp_ds_set_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_MIB_REPLACE, 0);      // Clear -P R
}

SockCleanupGuard::~SockCleanupGuard() {
   clear_net_snmp_library_data();
   SOCK_CLEANUP;
}

void snmp_check_null_response(netsnmp_pdu const *response) {
   if (response == NULL) {
      throw PacketErrorBase("received NULL response from snmp_sess_synch_response");
   }
}

namespace {

class StderrCaptureGuard {
  public:
   StderrCaptureGuard() {
      std::fflush(stderr);
#ifdef _WIN32
      if (_pipe(m_pipe, 16384, _O_BINARY) == 0) {
         m_saved_fd = _dup(_fileno(stderr));
         if (m_saved_fd >= 0 && _dup2(m_pipe[1], _fileno(stderr)) == 0) {
            _close(m_pipe[1]);
            m_pipe[1] = -1;
            m_active = true;
         } else {
            cleanup_fds();
         }
      }
#else
      if (pipe(m_pipe) == 0) {
         m_saved_fd = dup(STDERR_FILENO);
         if (m_saved_fd >= 0 && dup2(m_pipe[1], STDERR_FILENO) >= 0) {
            close(m_pipe[1]);
            m_pipe[1] = -1;
            m_active = true;
         } else {
            cleanup_fds();
         }
      }
#endif
   }

   ~StderrCaptureGuard() noexcept {
      if (m_active) {
         m_active = false;
         restore_stderr_fd();
      }
      cleanup_fds();
   }

   std::string finish() { return restore_and_read(); }

   StderrCaptureGuard(StderrCaptureGuard const &) = delete;
   StderrCaptureGuard &operator=(StderrCaptureGuard const &) = delete;

  private:
   int m_pipe[2] = {-1, -1};
   int m_saved_fd = -1;
   bool m_active = false;

   void cleanup_fds() noexcept {
#ifdef _WIN32
      if (m_pipe[0] >= 0) {
         _close(m_pipe[0]);
         m_pipe[0] = -1;
      }
      if (m_pipe[1] >= 0) {
         _close(m_pipe[1]);
         m_pipe[1] = -1;
      }
      if (m_saved_fd >= 0) {
         _close(m_saved_fd);
         m_saved_fd = -1;
      }
#else
      if (m_pipe[0] >= 0) {
         close(m_pipe[0]);
         m_pipe[0] = -1;
      }
      if (m_pipe[1] >= 0) {
         close(m_pipe[1]);
         m_pipe[1] = -1;
      }
      if (m_saved_fd >= 0) {
         close(m_saved_fd);
         m_saved_fd = -1;
      }
#endif
   }

   void restore_stderr_fd() noexcept {
      std::fflush(stderr);
#ifdef _WIN32
      _dup2(m_saved_fd, _fileno(stderr));
      _close(m_saved_fd);
      m_saved_fd = -1;
#else
      dup2(m_saved_fd, STDERR_FILENO);
      close(m_saved_fd);
      m_saved_fd = -1;
#endif
   }

   std::string restore_and_read() {
      if (!m_active) {
         return "";
      }
      m_active = false;
      restore_stderr_fd();
      std::string captured;
      char buf[512];
#ifdef _WIN32
      int n = 0;
      while ((n = _read(m_pipe[0], buf, sizeof(buf))) > 0) {
         captured.append(buf, static_cast<size_t>(n));
      }
      _close(m_pipe[0]);
#else
      ssize_t n = 0;
      while ((n = read(m_pipe[0], buf, sizeof(buf))) > 0) {
         captured.append(buf, static_cast<size_t>(n));
      }
      close(m_pipe[0]);
#endif
      m_pipe[0] = -1;
      while (!captured.empty() &&
             (captured.back() == '\n' || captured.back() == '\r' || captured.back() == ' ')) {
         captured.pop_back();
      }
      return captured;
   }
};

std::string format_parse_args_error(char const *code, std::string const &captured_stderr) {
   if (captured_stderr.empty()) {
      return code;
   }
   return std::string(code) + ": " + captured_stderr;
}

} // namespace

int ezsnmp_parse_args(int argc,
                      char *const *argv,
                      netsnmp_session *session,
                      char const *localOpts,
                      void (*proc)(int, char *const *, int),
                      std::string const &optproc_error) {
   int arg = 0;
   std::string captured_stderr;
   {
      StderrCaptureGuard capture;
      arg = snmp_parse_args(argc, const_cast<char **>(argv), session, localOpts, proc);
      captured_stderr = capture.finish();
   }

   if (!optproc_error.empty()) {
      throw ParseErrorBase(optproc_error);
   }

   switch (arg) {
      case NETSNMP_PARSE_ARGS_ERROR:
         throw ParseErrorBase(format_parse_args_error("NETSNMP_PARSE_ARGS_ERROR", captured_stderr));

      case NETSNMP_PARSE_ARGS_SUCCESS_EXIT:
         throw ParseErrorBase(
             format_parse_args_error("NETSNMP_PARSE_ARGS_SUCCESS_EXIT", captured_stderr));

      case NETSNMP_PARSE_ARGS_ERROR_USAGE:
         throw ParseErrorBase(
             format_parse_args_error("NETSNMP_PARSE_ARGS_ERROR_USAGE", captured_stderr));

      default:
         return arg;
   }
}
