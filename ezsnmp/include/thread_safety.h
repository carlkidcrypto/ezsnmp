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

// Increment reference count and initialize snmp if needed
void netsnmp_thread_init(std::string const& app_name);

// Decrement reference count and cleanup snmp if last thread
void netsnmp_thread_cleanup(std::string const& app_name);

// Normalize output precision strings for Net-SNMP's -O p option.
// Net-SNMP inserts NETSNMP_DS_LIB_OUTPUT_PRECISION between '%' and 'f'/'lf',
// so complete printf formats like "%.2f" or "%.3lf" are normalized to ".2" / ".3".
std::string normalize_output_precision(std::string const& precision);

// Per-operation input parsing options (-I flags) captured under g_netsnmp_setup_mutex
// and applied under g_netsnmp_mib_mutex during OID/value parsing with exception-safe restoration.
struct SessionInputOptions {
   bool do_regex_matching_for_mib_node = false;
   bool dont_apply_display_hints = false;
   bool dont_check_values_for_range = false;
   bool do_random_access_to_oid_labels = false;
   bool top_level_oids_must_have_dot_prefix = false;
   std::string append_oid_suffix = "";
   std::string prepend_oid_prefix = "";
};

// Reset all Net-SNMP -I input parsing default-store options back to defaults.
void reset_net_snmp_input_options() noexcept;

// Capture the current Net-SNMP -I input parsing default-store options.
SessionInputOptions capture_net_snmp_input_options();

// Apply a captured SessionInputOptions snapshot to Net-SNMP default store.
void apply_net_snmp_input_options(SessionInputOptions const& opts) noexcept;

// Per-session MIB parser options (-P flags) that require reloading Net-SNMP's
// MIB tree via shutdown_mib() + netsnmp_init_mib() when changed after init_snmp().
struct SessionMibParserOptions {
   bool allow_underlines_in_mib_symbols = false;
   bool disallow_double_dash_to_terminate_comments = false;
   bool replace_mib_symbols_from_latest_module = false;

   bool operator==(SessionMibParserOptions const& other) const noexcept {
      return allow_underlines_in_mib_symbols == other.allow_underlines_in_mib_symbols &&
             disallow_double_dash_to_terminate_comments ==
                 other.disallow_double_dash_to_terminate_comments &&
             replace_mib_symbols_from_latest_module == other.replace_mib_symbols_from_latest_module;
   }

   bool operator!=(SessionMibParserOptions const& other) const noexcept {
      return !(*this == other);
   }
};

// Reset all Net-SNMP -P MIB parser default-store options back to defaults.
// Caller must hold g_netsnmp_mib_mutex.
void reset_net_snmp_mib_parser_options() noexcept;

// Ensure Net-SNMP's loaded MIB tree reflects *opts*. Reloads MIBs via
// shutdown_mib() + netsnmp_init_mib() under g_netsnmp_lifecycle_mutex and
// g_netsnmp_mib_mutex only when *opts* differs from the currently active config.
void ensure_net_snmp_mib_parser_options(SessionMibParserOptions const& opts);

// RAII guard that locks g_netsnmp_mib_mutex (respecting the canonical
// g_netsnmp_setup_mutex -> g_netsnmp_mib_mutex lock order) and resets Net-SNMP
// -I input options on entry and exit. Holding g_netsnmp_mib_mutex across
// snmp_parse_args prevents concurrent ScopedInputOptions / parse_result calls
// from racing on netsnmp_ds_set_string() (which frees/reallocates shared DS strings).
class InputOptionsResetGuard {
  public:
   InputOptionsResetGuard() { reset_net_snmp_input_options(); }
   ~InputOptionsResetGuard() noexcept { reset_net_snmp_input_options(); }

   InputOptionsResetGuard(InputOptionsResetGuard const&) = delete;
   InputOptionsResetGuard& operator=(InputOptionsResetGuard const&) = delete;

  private:
   std::lock_guard<std::mutex> m_mib_lock{g_netsnmp_mib_mutex};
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
   bool print_only_last_symbolic_element_of_oid = false;
   bool print_mib_module_id_plus_last_element = false;
   bool print_oids_ucd_style = false;
   bool print_ascii_strings = false;
   bool print_leading_zero_for_hex = false;
   bool print_text_along_with_hex_strings = false;
   bool dont_break_oid_indexes_down = false;
   bool escape_quotes_in_string_indices = false;
   bool extended_index_format = false;
   bool dont_print_units = false;
   std::string display_float_precision = "";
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
