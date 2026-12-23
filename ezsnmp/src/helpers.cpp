
#include "helpers.h"

#include <net-snmp/library/lcd_time.h>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#else
#include <fcntl.h>
#include <poll.h>
#include <unistd.h>

#include <cerrno>
#endif

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <mutex>
#include <regex>
#include <sstream>
#include <string>
#include <thread>
#include <utility>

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

// Splits Net-SNMP extended index format (-O X) bracketed table OIDs such as:
//   - IF-MIB::ifDescr[1] -> base="IF-MIB::ifDescr", index="1"
//   - SNMP-VIEW-BASED-ACM-MIB::vacmGroupName[1]["public"]
//       -> base="SNMP-VIEW-BASED-ACM-MIB::vacmGroupName", index="1.\"public\""
//   - IP-MIB::ipNetToPhysicalPhysAddress[16][ipv4]["192.168.1.181"]
//       -> base="IP-MIB::ipNetToPhysicalPhysAddress", index="16.ipv4.\"192.168.1.181\""
static bool try_split_bracketed_oid(std::string const &oid_str,
                                    std::string &out_base,
                                    std::string &out_index) {
   if (oid_str.empty() || oid_str.back() != ']') {
      return false;
   }

   size_t const first_bracket = oid_str.find('[');
   if (first_bracket == std::string::npos || first_bracket == 0) {
      return false;
   }

   std::string combined_index;
   size_t pos = first_bracket;
   while (pos < oid_str.size()) {
      if (oid_str[pos] != '[') {
         return false;
      }
      size_t const start = pos + 1;
      size_t cursor = start;
      bool in_quotes = false;
      bool escaped = false;
      bool found_close = false;
      while (cursor < oid_str.size()) {
         char const ch = oid_str[cursor];
         if (escaped) {
            escaped = false;
         } else if (ch == '\\' && in_quotes) {
            escaped = true;
         } else if (ch == '"') {
            in_quotes = !in_quotes;
         } else if (ch == ']' && !in_quotes) {
            found_close = true;
            break;
         }
         ++cursor;
      }
      if (!found_close) {
         return false;
      }
      if (!combined_index.empty()) {
         combined_index.push_back('.');
      }
      combined_index.append(oid_str, start, cursor - start);
      pos = cursor + 1;
   }

   out_base = oid_str.substr(0, first_bracket);
   out_index = std::move(combined_index);
   return true;
}

// This is a helper to turn OID results into a Result type
Result parse_result(std::string const &input) {
   Result result;
   std::stringstream ss(input);
   std::string temp;

   // Extract OID
   std::getline(ss, result.oid, '=');
   result.oid = result.oid.substr(0, result.oid.find_last_not_of(' ') + 1);

   // Extract OID index using bracket-aware parsing (-O X) first, then dotted regexes
   std::smatch first_match;
   std::smatch second_match;
   std::smatch third_match;
   std::smatch fourth_match;
   std::string bracket_base;
   std::string bracket_index;

   if (try_split_bracketed_oid(result.oid, bracket_base, bracket_index)) {
      result.oid = std::move(bracket_base);
      result.index = std::move(bracket_index);
   }
   // Try OID_INDEX_RE4 next (MIB-style OIDs with potential quoted strings)
   // This handles cases like IP-MIB::ipNetToPhysicalPhysAddress.16.ipv4."192.168.1.181"
   // IMPORTANT: Must be checked before OID_INDEX_RE2, which would incorrectly split
   // inside quoted strings (e.g., splitting "192.168.1.181" at the last dot)
   else if (std::regex_match(result.oid, fourth_match, OID_INDEX_RE4)) {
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
   reset_net_snmp_input_options();

   // -P MIB Parser Options
   reset_net_snmp_mib_parser_options();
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

constexpr size_t kMaxCapturedStderrBytes = 8192;
std::mutex g_parse_args_mutex;

class StderrCaptureGuard {
  public:
   StderrCaptureGuard() {
      std::clearerr(stderr);
      std::fflush(stderr);
#ifdef _WIN32
      m_saved_fd = _dup(_fileno(stderr));
      if (m_saved_fd >= 0 && _pipe(m_pipe, 16384, _O_BINARY | _O_NOINHERIT) == 0 &&
          _dup2(m_pipe[1], _fileno(stderr)) == 0) {
         close_fd(m_pipe[1]);
         m_active = true;
         m_reader = std::thread(&StderrCaptureGuard::drain_pipe, this);
      }
#else
      m_saved_fd = dup(STDERR_FILENO);
      if (m_saved_fd >= 0) {
         fcntl(m_saved_fd, F_SETFD, FD_CLOEXEC);
      }
      if (m_saved_fd >= 0 && pipe(m_pipe) == 0) {
         fcntl(m_pipe[0], F_SETFD, FD_CLOEXEC);
         fcntl(m_pipe[1], F_SETFD, FD_CLOEXEC);
         int const flags = fcntl(m_pipe[0], F_GETFL, 0);
         if (flags >= 0) {
            fcntl(m_pipe[0], F_SETFL, flags | O_NONBLOCK);
         }
         if (dup2(m_pipe[1], STDERR_FILENO) >= 0) {
            close_fd(m_pipe[1]);
            m_active = true;
            m_reader = std::thread(&StderrCaptureGuard::drain_pipe, this);
         }
      }
#endif
   }

   ~StderrCaptureGuard() noexcept {
      stop_capture();
      close_fd(m_pipe[0]);
      close_fd(m_pipe[1]);
      close_fd(m_saved_fd);
   }

   std::string finish() {
      if (!m_active) {
         return "";
      }
      stop_capture();
      close_fd(m_pipe[0]);
      while (!m_captured.empty() &&
             (m_captured.back() == '\n' || m_captured.back() == '\r' || m_captured.back() == ' ')) {
         m_captured.pop_back();
      }
      if (m_truncated) {
         m_captured += "...";
      }
      return m_captured;
   }

   StderrCaptureGuard(StderrCaptureGuard const &) = delete;
   StderrCaptureGuard &operator=(StderrCaptureGuard const &) = delete;

  private:
   int m_pipe[2] = {-1, -1};
   int m_saved_fd = -1;
   bool m_active = false;
   bool m_truncated = false;
   std::atomic<bool> m_stop_requested{false};
   std::string m_captured;
   std::thread m_reader;

   static void close_fd(int &fd) noexcept {
      if (fd >= 0) {
#ifdef _WIN32
         _close(fd);
#else
         close(fd);
#endif
         fd = -1;
      }
   }

   void restore_stderr_fd() noexcept {
      std::fflush(stderr);
#ifdef _WIN32
      _dup2(m_saved_fd, _fileno(stderr));
#else
      dup2(m_saved_fd, STDERR_FILENO);
#endif
      close_fd(m_saved_fd);
   }

   void stop_capture() noexcept {
      if (m_active) {
         m_active = false;
         restore_stderr_fd();
         m_stop_requested.store(true);
      }
      if (m_reader.joinable()) {
         m_reader.join();
      }
   }

   void append_chunk(char const *buf, size_t count) {
      size_t const remaining = kMaxCapturedStderrBytes - m_captured.size();
      size_t const to_copy = (std::min)(count, remaining);
      if (to_copy > 0) {
         m_captured.append(buf, to_copy);
      }
      if (to_copy < count) {
         m_truncated = true;
      }
   }

   void drain_pipe() {
      char buf[512];
#ifdef _WIN32
      int n = 0;
      while ((n = _read(m_pipe[0], buf, sizeof(buf))) > 0) {
         append_chunk(buf, static_cast<size_t>(n));
      }
#else
      for (;;) {
         ssize_t n = read(m_pipe[0], buf, sizeof(buf));
         if (n > 0) {
            append_chunk(buf, static_cast<size_t>(n));
            continue;
         }
         // If restore_stderr_fd() already ran and no bytes remain buffered,
         // exit promptly even if another thread or spawned child inherited a
         // duplicate of the pipe write end (preventing an infinite join deadlock).
         if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR) &&
             !m_stop_requested.load()) {
            struct pollfd pfd{};
            pfd.fd = m_pipe[0];
            pfd.events = POLLIN;
            (void)poll(&pfd, 1, 20);
            continue;
         }
         break;
      }
#endif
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
   std::lock_guard<std::mutex> parse_lock(g_parse_args_mutex);

   // Reset getopt() state so a prior early-exit/error parse cannot leave
   // BSD/glibc internal pointers dangling into a freed argv buffer.
#if defined(__APPLE__) || defined(__FreeBSD__) || defined(__NetBSD__) || defined(__OpenBSD__)
   optreset = 1;
   optind = 1;
#elif defined(__GLIBC__)
   optind = 0;
#elif !defined(_WIN32)
   optind = 1;
#endif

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
