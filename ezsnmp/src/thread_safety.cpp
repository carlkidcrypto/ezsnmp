#include "thread_safety.h"

#include <net-snmp/net-snmp-config.h>
#include <net-snmp/net-snmp-includes.h>

#include <cstdlib>

// Global mutex definition for Net-SNMP thread safety
std::mutex g_netsnmp_mib_mutex;

// Mutex to serialize per-invocation Net-SNMP global setup (DS flags, snmp_parse_args)
std::mutex g_netsnmp_setup_mutex;

// Mutex to serialize init_snmp / snmp_shutdown lifecycle transitions.
// Threads block on this mutex instead of spin-waiting, eliminating the busy-spin
// race where snmp_shutdown could set g_netsnmp_initialized=false while a new
// thread was already past the spin check but before it called init_snmp.
std::mutex g_netsnmp_lifecycle_mutex;

// Reference counter for init/cleanup
std::atomic<int> g_netsnmp_init_count(0);
std::atomic<bool> g_netsnmp_initialized(false);

namespace {
bool g_netsnmp_library_active = false;
bool g_netsnmp_atexit_registered = false;
std::string g_netsnmp_app_name = "ezsnmp";
SessionMibParserOptions g_active_mib_parser_options{};

void apply_mib_parser_ds_flags(SessionMibParserOptions const& opts) noexcept {
   netsnmp_ds_set_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_MIB_PARSE_LABEL,
                          opts.allow_underlines_in_mib_symbols ? 1 : 0);
   netsnmp_ds_set_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_MIB_COMMENT_TERM,
                          opts.disallow_double_dash_to_terminate_comments ? 1 : 0);
   netsnmp_ds_set_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_MIB_REPLACE,
                          opts.replace_mib_symbols_from_latest_module ? 1 : 0);
}

void netsnmp_atexit_shutdown() {
   std::lock_guard<std::mutex> lock(g_netsnmp_lifecycle_mutex);
   if (g_netsnmp_library_active) {
      std::lock_guard<std::mutex> mib_lock(g_netsnmp_mib_mutex);
      netsnmp_register_loghandler(NETSNMP_LOGHANDLER_NONE, 0);
      snmp_shutdown(g_netsnmp_app_name.c_str());
      g_netsnmp_library_active = false;
      g_active_mib_parser_options = SessionMibParserOptions{};
      g_netsnmp_initialized.store(false);
   }
}
} // namespace

void netsnmp_thread_init(std::string const& app_name) {
   std::lock_guard<std::mutex> lock(g_netsnmp_lifecycle_mutex);

   // Increment counter while holding the lifecycle mutex so that the
   // increment, the init_snmp call, and the flag store are all atomic
   // with respect to concurrent cleanup/init calls.
   int count = g_netsnmp_init_count.fetch_add(1);

   // Initialize Net-SNMP once per process on first use rather than re-running
   // init_snmp()/snmp_shutdown() on every single-request Session open/close
   // cycle (fixes GitHub issue #1519).
   if (!g_netsnmp_library_active) {
      std::lock_guard<std::mutex> mib_lock(g_netsnmp_mib_mutex);
      /* completely disable logging otherwise it will default to stderr */
      netsnmp_register_loghandler(NETSNMP_LOGHANDLER_NONE, 0);
      /* retain MIB descriptions during initial MIB parsing so snmptranslate -Td works */
      netsnmp_ds_set_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_SAVE_MIB_DESCRS, 1);
      g_netsnmp_app_name = app_name.empty() ? "ezsnmp" : app_name;
      init_snmp(g_netsnmp_app_name.c_str());
      g_netsnmp_library_active = true;
      if (!g_netsnmp_atexit_registered) {
         std::atexit(netsnmp_atexit_shutdown);
         g_netsnmp_atexit_registered = true;
      }
   }
   if (count == 0) {
      g_netsnmp_initialized.store(true);
   }
}

std::string normalize_output_precision(std::string const& precision) {
   if (precision.empty()) {
      return "";
   }
   std::string normalized = precision;
   if (!normalized.empty() && normalized.front() == '%') {
      normalized.erase(0, 1);
   }
   if (!normalized.empty() && (normalized.back() == 'f' || normalized.back() == 'F')) {
      normalized.pop_back();
      if (!normalized.empty() && (normalized.back() == 'l' || normalized.back() == 'L')) {
         normalized.pop_back();
      }
   }
   return normalized;
}

void reset_net_snmp_input_options() noexcept {
   netsnmp_ds_set_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_REGEX_ACCESS, 0);
   netsnmp_ds_set_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_NO_DISPLAY_HINT, 0);
   netsnmp_ds_set_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_DONT_CHECK_RANGE, 0);
   netsnmp_ds_set_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_RANDOM_ACCESS, 0);
   netsnmp_ds_set_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_READ_UCD_STYLE_OID, 0);
   netsnmp_ds_set_string(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_OIDSUFFIX, nullptr);
   netsnmp_ds_set_string(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_OIDPREFIX, nullptr);
}

SessionInputOptions capture_net_snmp_input_options() {
   SessionInputOptions opts{};
   opts.do_regex_matching_for_mib_node =
       netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_REGEX_ACCESS) != 0;
   opts.dont_apply_display_hints =
       netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_NO_DISPLAY_HINT) != 0;
   opts.dont_check_values_for_range =
       netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_DONT_CHECK_RANGE) != 0;
   opts.do_random_access_to_oid_labels =
       netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_RANDOM_ACCESS) != 0;
   opts.top_level_oids_must_have_dot_prefix =
       netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_READ_UCD_STYLE_OID) != 0;
   char const* suffix = netsnmp_ds_get_string(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_OIDSUFFIX);
   if (suffix != nullptr) {
      opts.append_oid_suffix = suffix;
   }
   char const* prefix = netsnmp_ds_get_string(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_OIDPREFIX);
   if (prefix != nullptr) {
      opts.prepend_oid_prefix = prefix;
   }
   return opts;
}

void apply_net_snmp_input_options(SessionInputOptions const& opts) noexcept {
   netsnmp_ds_set_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_REGEX_ACCESS,
                          opts.do_regex_matching_for_mib_node ? 1 : 0);
   netsnmp_ds_set_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_NO_DISPLAY_HINT,
                          opts.dont_apply_display_hints ? 1 : 0);
   netsnmp_ds_set_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_DONT_CHECK_RANGE,
                          opts.dont_check_values_for_range ? 1 : 0);
   netsnmp_ds_set_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_RANDOM_ACCESS,
                          opts.do_random_access_to_oid_labels ? 1 : 0);
   netsnmp_ds_set_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_READ_UCD_STYLE_OID,
                          opts.top_level_oids_must_have_dot_prefix ? 1 : 0);
   netsnmp_ds_set_string(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_OIDSUFFIX,
                         opts.append_oid_suffix.empty() ? nullptr : opts.append_oid_suffix.c_str());
   netsnmp_ds_set_string(
       NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_OIDPREFIX,
       opts.prepend_oid_prefix.empty() ? nullptr : opts.prepend_oid_prefix.c_str());
}

void reset_net_snmp_mib_parser_options() noexcept {
   netsnmp_ds_set_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_MIB_PARSE_LABEL, 0);
   netsnmp_ds_set_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_MIB_COMMENT_TERM, 0);
   netsnmp_ds_set_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_MIB_REPLACE, 0);
}

void ensure_net_snmp_mib_parser_options(SessionMibParserOptions const& opts) {
   std::lock_guard<std::mutex> lock(g_netsnmp_lifecycle_mutex);
   std::lock_guard<std::mutex> mib_lock(g_netsnmp_mib_mutex);
   if (!g_netsnmp_library_active) {
      apply_mib_parser_ds_flags(opts);
      g_active_mib_parser_options = opts;
      return;
   }
   if (opts != g_active_mib_parser_options) {
      apply_mib_parser_ds_flags(opts);
      netsnmp_ds_set_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_SAVE_MIB_DESCRS, 1);
      shutdown_mib();
      netsnmp_init_mib();
      g_active_mib_parser_options = opts;
   }
}

void netsnmp_thread_cleanup(std::string const& app_name) {
   (void)app_name;
   std::lock_guard<std::mutex> lock(g_netsnmp_lifecycle_mutex);

   // Decrement counter while holding the lifecycle mutex so the decrement
   // and flag clear are atomic with respect to any concurrent init call.
   int count = g_netsnmp_init_count.fetch_sub(1);

   // Do not call snmp_shutdown() when count reaches 0 during normal execution:
   // shutting down and re-initializing Net-SNMP on each closed session leaks
   // tclist (4,800 bytes/session) on Net-SNMP 5.9.x and forces repeated MIB
   // re-parsing. NetSnmpProcessShutdownGuard calls snmp_shutdown() once at exit.
   if (count == 1) {
      g_netsnmp_initialized.store(false);
   }
}

namespace {
thread_local SessionFormattingOptions t_session_formatting_options;
} // namespace

void set_thread_formatting_options(SessionFormattingOptions const& opts) {
   t_session_formatting_options = opts;
   t_session_formatting_options.is_set = true;
}

void clear_thread_formatting_options() {
   t_session_formatting_options = SessionFormattingOptions{};
}

SessionFormattingOptions get_thread_formatting_options() { return t_session_formatting_options; }

void apply_current_formatting_options() {
   if (t_session_formatting_options.is_set) {
      netsnmp_ds_set_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_PRINT_NUMERIC_ENUM,
                             t_session_formatting_options.print_enums_numerically ? 1 : 0);
      netsnmp_ds_set_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_NUMERIC_TIMETICKS,
                             t_session_formatting_options.print_timeticks_numerically ? 1 : 0);
      netsnmp_ds_set_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_2DIGIT_HEX_OUTPUT,
                             t_session_formatting_options.print_leading_zero_for_hex ? 1 : 0);
      netsnmp_ds_set_boolean(
          NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_PRINT_HEX_TEXT,
          t_session_formatting_options.print_text_along_with_hex_strings ? 1 : 0);
      netsnmp_ds_set_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_DONT_BREAKDOWN_OIDS,
                             t_session_formatting_options.dont_break_oid_indexes_down ? 1 : 0);
      netsnmp_ds_set_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_ESCAPE_QUOTES,
                             t_session_formatting_options.escape_quotes_in_string_indices ? 1 : 0);
      netsnmp_ds_set_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_EXTENDED_INDEX,
                             t_session_formatting_options.extended_index_format ? 1 : 0);
      netsnmp_ds_set_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_DONT_PRINT_UNITS,
                             t_session_formatting_options.dont_print_units ? 1 : 0);
      std::string const normalized_precision =
          normalize_output_precision(t_session_formatting_options.display_float_precision);
      netsnmp_ds_set_string(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_OUTPUT_PRECISION,
                            normalized_precision.empty() ? nullptr : normalized_precision.c_str());

      if (t_session_formatting_options.print_oids_numerically) {
         netsnmp_ds_set_int(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_OID_OUTPUT_FORMAT,
                            NETSNMP_OID_OUTPUT_NUMERIC);
      } else if (t_session_formatting_options.print_full_oids) {
         netsnmp_ds_set_int(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_OID_OUTPUT_FORMAT,
                            NETSNMP_OID_OUTPUT_FULL);
      } else if (t_session_formatting_options.print_only_last_symbolic_element_of_oid) {
         netsnmp_ds_set_int(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_OID_OUTPUT_FORMAT,
                            NETSNMP_OID_OUTPUT_SUFFIX);
      } else if (t_session_formatting_options.print_mib_module_id_plus_last_element) {
         netsnmp_ds_set_int(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_OID_OUTPUT_FORMAT,
                            NETSNMP_OID_OUTPUT_MODULE);
      } else if (t_session_formatting_options.print_oids_ucd_style) {
         netsnmp_ds_set_int(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_OID_OUTPUT_FORMAT,
                            NETSNMP_OID_OUTPUT_UCD);
      } else {
         netsnmp_ds_set_int(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_OID_OUTPUT_FORMAT, 0);
      }

      if (t_session_formatting_options.print_hex_strings) {
         netsnmp_ds_set_int(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_STRING_OUTPUT_FORMAT,
                            NETSNMP_STRING_OUTPUT_HEX);
      } else if (t_session_formatting_options.print_ascii_strings) {
         netsnmp_ds_set_int(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_STRING_OUTPUT_FORMAT,
                            NETSNMP_STRING_OUTPUT_ASCII);
      } else {
         netsnmp_ds_set_int(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_STRING_OUTPUT_FORMAT, 0);
      }
   }
}
