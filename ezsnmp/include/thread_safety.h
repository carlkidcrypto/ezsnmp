#ifndef THREAD_SAFETY_H
#define THREAD_SAFETY_H

#include <atomic>
#include <mutex>

// Global mutex to protect Net-SNMP MIB parsing operations
// Net-SNMP's MIB tree traversal and shutdown operations are not thread-safe
// This mutex must be used by ALL snmp operations (get, walk, bulkwalk, etc.)
// and by snmp_shutdown to prevent concurrent access to global MIB structures
extern std::mutex g_netsnmp_mib_mutex;

// Mutex to serialize Net-SNMP global setup operations per invocation.
// Protects resetting and reading NETSNMP_DS_APPLICATION_ID flags as well as
// calling snmp_parse_args, which modifies global Net-SNMP option state.
extern std::mutex g_netsnmp_setup_mutex;

// Mutex to serialize init_snmp / snmp_shutdown lifecycle transitions.
// Held for the full duration of init_snmp (first call) and snmp_shutdown
// (last call) so that concurrent threads block instead of spin-waiting.
extern std::mutex g_netsnmp_lifecycle_mutex;

// Reference counter to track how many sessions are active
// Only the first thread to use snmp will call init_snmp
// Only the last thread to finish will call snmp_shutdown
extern std::atomic<int> g_netsnmp_init_count;

// Flag to track if init_snmp has been called
extern std::atomic<bool> g_netsnmp_initialized;

#include <string>
#include <vector>

// MIB parser flags (-P u, -P c, -P R) that must be applied before init_snmp()
// loads the MIB tree (and trigger a MIB reload if a later session changes them).
struct SessionMibParserOptions {
   bool mib_allow_underline = false;
   bool mib_comment_to_eol = false;
   bool mib_replace_with_latest = false;

   bool operator==(SessionMibParserOptions const& other) const noexcept {
      return mib_allow_underline == other.mib_allow_underline &&
             mib_comment_to_eol == other.mib_comment_to_eol &&
             mib_replace_with_latest == other.mib_replace_with_latest;
   }
   bool operator!=(SessionMibParserOptions const& other) const noexcept {
      return !(*this == other);
   }
};

// Extract -P MIB parser options from a CLI argument vector.
SessionMibParserOptions extract_mib_parser_options_from_args(std::vector<std::string> const& args);

// Increment reference count and initialize snmp if needed (default MIB parser options)
void netsnmp_thread_init(std::string const& app_name);

// Increment reference count, apply -P MIB parser options from args before initial
// MIB loading (or reload the cached MIB tree if differing -P options are requested),
// and initialize snmp if needed.
void netsnmp_thread_init(std::string const& app_name, std::vector<std::string> const& args);

// Decrement reference count and cleanup snmp if last thread
void netsnmp_thread_cleanup(std::string const& app_name);

// Normalize output precision strings for Net-SNMP's -O p option.
// Net-SNMP inserts NETSNMP_DS_LIB_OUTPUT_PRECISION between '%' and 'f'/'lf',
// so complete printf formats like "%.2f" or "%.3lf" are normalized to ".2" / ".3".
std::string normalize_output_precision(std::string const& precision);

// Per-operation input parsing options (-I flags) captured under g_netsnmp_setup_mutex
// and applied under g_netsnmp_mib_mutex during OID/value parsing with exception-safe restoration.
struct SessionInputOptions {
   bool regex_oid_matching = false;
   bool ignore_display_hints = false;
   bool dont_check_range = false;
   bool random_access_oid = false;
   bool read_ucd_style_oid = false;
   std::string oid_suffix = "";
   std::string oid_prefix = "";
};

// Reset all Net-SNMP -I input parsing default-store options back to defaults.
void reset_net_snmp_input_options() noexcept;

// Capture the current Net-SNMP -I input parsing default-store options.
SessionInputOptions capture_net_snmp_input_options();

// Apply a captured SessionInputOptions snapshot to Net-SNMP default store.
void apply_net_snmp_input_options(SessionInputOptions const& opts) noexcept;

// RAII guard that resets Net-SNMP -I input options on entry and exit (used around
// snmp_parse_args under g_netsnmp_setup_mutex so failed parses cannot leak -I state).
class InputOptionsResetGuard {
  public:
   InputOptionsResetGuard() noexcept { reset_net_snmp_input_options(); }
   ~InputOptionsResetGuard() noexcept { reset_net_snmp_input_options(); }

   InputOptionsResetGuard(InputOptionsResetGuard const&) = delete;
   InputOptionsResetGuard& operator=(InputOptionsResetGuard const&) = delete;
};

// RAII guard that applies per-operation SessionInputOptions while holding
// g_netsnmp_mib_mutex during snmp_parse_oid()/snmp_add_var() and restores defaults on exit.
class ScopedInputOptions {
  public:
   explicit ScopedInputOptions(SessionInputOptions const& opts) noexcept {
      apply_net_snmp_input_options(opts);
   }
   ~ScopedInputOptions() noexcept { reset_net_snmp_input_options(); }

   ScopedInputOptions(ScopedInputOptions const&) = delete;
   ScopedInputOptions& operator=(ScopedInputOptions const&) = delete;
};

// Per-session formatting configuration applied at output rendering time
struct SessionFormattingOptions {
   bool is_set = false;
   bool print_enums_numerically = false;
   bool print_full_oids = false;
   bool print_oids_numerically = false;
   bool print_timeticks_numerically = false;
   bool print_hex_strings = false;
   bool print_oid_suffix_only = false;
   bool print_oid_module_name = false;
   bool print_oid_ucd_style = false;
   bool print_ascii_strings = false;
   bool print_leading_zero_hex = false;
   bool print_hex_text = false;
   bool dont_breakdown_oids = false;
   bool escape_quotes_in_indexes = false;
   bool extended_index_format = false;
   bool dont_print_units = false;
   std::string output_precision = "";
};

// Set thread-local formatting options for the calling thread
void set_thread_formatting_options(SessionFormattingOptions const& opts);

// Clear thread-local formatting options for the calling thread
void clear_thread_formatting_options();

// Retrieve current thread-local formatting options
SessionFormattingOptions get_thread_formatting_options();

// Apply current thread-local formatting options to Net-SNMP default store.
// Must be called while holding g_netsnmp_mib_mutex.
void apply_current_formatting_options();

// RAII helper to manage thread-local formatting options lifetime during an operation
class FormattingScope {
  public:
   explicit FormattingScope(SessionFormattingOptions const& opts) {
      set_thread_formatting_options(opts);
   }

   ~FormattingScope() { clear_thread_formatting_options(); }

   FormattingScope(FormattingScope const&) = delete;
   FormattingScope& operator=(FormattingScope const&) = delete;
};

#endif // THREAD_SAFETY_H
