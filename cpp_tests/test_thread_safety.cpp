#include <gtest/gtest.h>
#include <net-snmp/net-snmp-config.h>
#include <net-snmp/net-snmp-includes.h>

#include <atomic>
#include <cstring>
#include <thread>
#include <vector>

#include "helpers.h"
#include "thread_safety.h"

class ThreadSafetyTest : public ::testing::Test {
  protected:
   void SetUp() override {
      // Reset globals for test
      g_netsnmp_init_count.store(0);
      g_netsnmp_initialized.store(false);
   }
};

TEST_F(ThreadSafetyTest, TestInitAndCleanup) {
   // First init should initialize
   netsnmp_thread_init("test_app");
   EXPECT_EQ(g_netsnmp_init_count.load(), 1);
   EXPECT_TRUE(g_netsnmp_initialized.load());

   // Second init should not initialize again
   netsnmp_thread_init("test_app");
   EXPECT_EQ(g_netsnmp_init_count.load(), 2);
   EXPECT_TRUE(g_netsnmp_initialized.load());

   // First cleanup should not cleanup
   netsnmp_thread_cleanup("test_app");
   EXPECT_EQ(g_netsnmp_init_count.load(), 1);
   EXPECT_TRUE(g_netsnmp_initialized.load());

   // Second cleanup should cleanup
   netsnmp_thread_cleanup("test_app");
   EXPECT_EQ(g_netsnmp_init_count.load(), 0);
   EXPECT_FALSE(g_netsnmp_initialized.load());
}

// Calling cleanup more times than init should not crash (count goes negative
// but snmp_shutdown is only triggered when count transitions 1 → 0).
TEST_F(ThreadSafetyTest, TestOverCleanupDoesNotCrash) {
   // Start from zero count: cleanup should safely decrement below zero
   netsnmp_thread_cleanup("test_app");
   EXPECT_EQ(g_netsnmp_init_count.load(), -1);
   EXPECT_FALSE(g_netsnmp_initialized.load());

   // Restore to zero so subsequent tests start from a consistent state
   g_netsnmp_init_count.store(0);
}

// Multiple threads concurrently calling init followed by cleanup should leave
// the reference count and initialized flag in a consistent final state.
TEST_F(ThreadSafetyTest, TestConcurrentInitCleanup) {
   constexpr int kThreads = 8;

   std::vector<std::thread> threads;
   threads.reserve(kThreads);
   for (int i = 0; i < kThreads; ++i) {
      threads.emplace_back([i]() {
         netsnmp_thread_init("test_app_" + std::to_string(i));
         netsnmp_thread_cleanup("test_app_" + std::to_string(i));
      });
   }
   for (auto& t : threads) {
      t.join();
   }

   // After every init is matched by a cleanup the count must be back to zero
   EXPECT_EQ(g_netsnmp_init_count.load(), 0);
   EXPECT_FALSE(g_netsnmp_initialized.load());
}

TEST_F(ThreadSafetyTest, TestFormattingOptionsThreadIsolation) {
   SessionFormattingOptions opts_a;
   opts_a.print_oids_numerically = true;
   opts_a.print_enums_numerically = false;

   set_thread_formatting_options(opts_a);
   EXPECT_TRUE(get_thread_formatting_options().is_set);
   EXPECT_TRUE(get_thread_formatting_options().print_oids_numerically);
   EXPECT_FALSE(get_thread_formatting_options().print_enums_numerically);

   std::thread t([&]() {
      // In a new thread, formatting options must not be set initially
      auto opts_b = get_thread_formatting_options();
      EXPECT_FALSE(opts_b.is_set);
      EXPECT_FALSE(opts_b.print_oids_numerically);

      // Set thread B options
      SessionFormattingOptions new_b;
      new_b.print_enums_numerically = true;
      set_thread_formatting_options(new_b);

      EXPECT_TRUE(get_thread_formatting_options().is_set);
      EXPECT_TRUE(get_thread_formatting_options().print_enums_numerically);
      EXPECT_FALSE(get_thread_formatting_options().print_oids_numerically);
   });
   t.join();

   // Thread A's options must remain unaffected by Thread B
   EXPECT_TRUE(get_thread_formatting_options().is_set);
   EXPECT_TRUE(get_thread_formatting_options().print_oids_numerically);
   EXPECT_FALSE(get_thread_formatting_options().print_enums_numerically);

   clear_thread_formatting_options();
   EXPECT_FALSE(get_thread_formatting_options().is_set);
}

TEST_F(ThreadSafetyTest, TestFormattingScopeRAII) {
   EXPECT_FALSE(get_thread_formatting_options().is_set);
   {
      SessionFormattingOptions opts;
      opts.print_full_oids = true;
      FormattingScope scope(opts);

      EXPECT_TRUE(get_thread_formatting_options().is_set);
      EXPECT_TRUE(get_thread_formatting_options().print_full_oids);
   }
   EXPECT_FALSE(get_thread_formatting_options().is_set);
}
TEST_F(ThreadSafetyTest, TestApplyFormattingFullOidsAndHexStrings) {
   SessionFormattingOptions opts;
   opts.is_set = true;
   opts.print_full_oids = true;
   opts.print_hex_strings = true;
   set_thread_formatting_options(opts);

   apply_current_formatting_options();

   EXPECT_EQ(netsnmp_ds_get_int(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_OID_OUTPUT_FORMAT),
             NETSNMP_OID_OUTPUT_FULL);
   EXPECT_EQ(netsnmp_ds_get_int(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_STRING_OUTPUT_FORMAT),
             NETSNMP_STRING_OUTPUT_HEX);

   clear_thread_formatting_options();
}

TEST_F(ThreadSafetyTest, TestRepeatedSingleRequestCyclesAndSessionCleanupGuard) {
   // Simulate opening and closing 10 sessions where each makes 1 request
   // (0 -> 1 -> 0 cycle for g_netsnmp_init_count, issue #1519).
   for (int i = 0; i < 10; ++i) {
      netsnmp_thread_init("test_app_cycle");
      EXPECT_EQ(g_netsnmp_init_count.load(), 1);
      EXPECT_TRUE(g_netsnmp_initialized.load());

      netsnmp_session session = {};
      {
         SnmpSessionCleanupGuard guard(&session);
         session.peername = strdup("127.0.0.1:11161");
         session.community = reinterpret_cast<u_char*>(strdup("public"));
         session.community_len = 6;
      }
      // SnmpSessionCleanupGuard zeroes the session struct after freeing heap fields
      EXPECT_EQ(session.peername, nullptr);
      EXPECT_EQ(session.community, nullptr);

      netsnmp_thread_cleanup("test_app_cycle");
      EXPECT_EQ(g_netsnmp_init_count.load(), 0);
      EXPECT_FALSE(g_netsnmp_initialized.load());
   }
}

TEST_F(ThreadSafetyTest, NormalizeOutputPrecision) {
   EXPECT_EQ(normalize_output_precision(""), "");
   EXPECT_EQ(normalize_output_precision(".2"), ".2");
   EXPECT_EQ(normalize_output_precision("8.2"), "8.2");
   EXPECT_EQ(normalize_output_precision("%.2f"), ".2");
   EXPECT_EQ(normalize_output_precision("%.3lf"), ".3");
   EXPECT_EQ(normalize_output_precision("%8.2F"), "8.2");
}

TEST_F(ThreadSafetyTest, ScopedInputOptionsRestoresDefaultsOnExitAndException) {
   SessionInputOptions opts{};
   opts.do_regex_matching_for_mib_node = true;
   opts.dont_apply_display_hints = true;
   opts.dont_check_values_for_range = true;
   opts.do_random_access_to_oid_labels = true;
   opts.top_level_oids_must_have_dot_prefix = true;
   opts.append_oid_suffix = ".0";
   opts.prepend_oid_prefix = ".iso";

   try {
      ScopedInputOptions scope(opts);
      auto captured = capture_net_snmp_input_options();
      EXPECT_TRUE(captured.do_regex_matching_for_mib_node);
      EXPECT_TRUE(captured.dont_apply_display_hints);
      EXPECT_TRUE(captured.dont_check_values_for_range);
      EXPECT_TRUE(captured.do_random_access_to_oid_labels);
      EXPECT_TRUE(captured.top_level_oids_must_have_dot_prefix);
      EXPECT_EQ(captured.append_oid_suffix, ".0");
      EXPECT_EQ(captured.prepend_oid_prefix, ".iso");
      throw std::runtime_error("simulated OID parse failure");
   } catch (std::runtime_error const&) {
   }

   auto restored = capture_net_snmp_input_options();
   EXPECT_FALSE(restored.do_regex_matching_for_mib_node);
   EXPECT_FALSE(restored.dont_apply_display_hints);
   EXPECT_FALSE(restored.dont_check_values_for_range);
   EXPECT_FALSE(restored.do_random_access_to_oid_labels);
   EXPECT_FALSE(restored.top_level_oids_must_have_dot_prefix);
   EXPECT_EQ(restored.append_oid_suffix, "");
   EXPECT_EQ(restored.prepend_oid_prefix, "");
}

TEST_F(ThreadSafetyTest, ApplyFormattingOptionsCoversAllOidAndStringModes) {
   {
      SessionFormattingOptions opts{};
      opts.print_only_last_symbolic_element_of_oid = true;
      opts.print_ascii_strings = true;
      FormattingScope scope(opts);
      apply_current_formatting_options();
      EXPECT_EQ(netsnmp_ds_get_int(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_OID_OUTPUT_FORMAT),
                NETSNMP_OID_OUTPUT_SUFFIX);
      EXPECT_EQ(netsnmp_ds_get_int(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_STRING_OUTPUT_FORMAT),
                NETSNMP_STRING_OUTPUT_ASCII);
   }
   {
      SessionFormattingOptions opts{};
      opts.print_mib_module_id_plus_last_element = true;
      FormattingScope scope(opts);
      apply_current_formatting_options();
      EXPECT_EQ(netsnmp_ds_get_int(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_OID_OUTPUT_FORMAT),
                NETSNMP_OID_OUTPUT_MODULE);
      EXPECT_EQ(netsnmp_ds_get_int(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_STRING_OUTPUT_FORMAT), 0);
   }
   {
      SessionFormattingOptions opts{};
      opts.print_oids_ucd_style = true;
      FormattingScope scope(opts);
      apply_current_formatting_options();
      EXPECT_EQ(netsnmp_ds_get_int(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_OID_OUTPUT_FORMAT),
                NETSNMP_OID_OUTPUT_UCD);
   }
   {
      SessionFormattingOptions opts{};
      FormattingScope scope(opts);
      apply_current_formatting_options();
      EXPECT_EQ(netsnmp_ds_get_int(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_OID_OUTPUT_FORMAT), 0);
   }
}

TEST_F(ThreadSafetyTest, MibParserOptionsReloadAndReset) {
   netsnmp_thread_init("ezsnmp_mib_parser_test");

   SessionMibParserOptions custom{};
   custom.allow_underlines_in_mib_symbols = true;
   custom.disallow_double_dash_to_terminate_comments = true;
   custom.replace_mib_symbols_from_latest_module = true;

   ensure_net_snmp_mib_parser_options(custom);
   // Calling again with identical options should be a no-op.
   ensure_net_snmp_mib_parser_options(custom);

   EXPECT_NE(netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_MIB_PARSE_LABEL), 0);
   EXPECT_NE(netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_MIB_COMMENT_TERM), 0);
   EXPECT_NE(netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_MIB_REPLACE), 0);

   // Restore defaults cleanly so subsequent tests see default MIB parsing.
   SessionMibParserOptions defaults{};
   ensure_net_snmp_mib_parser_options(defaults);
   EXPECT_EQ(netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_MIB_PARSE_LABEL), 0);
   EXPECT_EQ(netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_MIB_COMMENT_TERM), 0);
   EXPECT_EQ(netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_MIB_REPLACE), 0);

   // Verify concurrent threads toggling MIB parser options serialize safely.
   std::vector<std::thread> threads;
   for (int i = 0; i < 4; ++i) {
      threads.emplace_back([i]() {
         SessionMibParserOptions opts{};
         opts.allow_underlines_in_mib_symbols = (i % 2 == 0);
         ensure_net_snmp_mib_parser_options(opts);
      });
   }
   for (auto& t : threads) {
      t.join();
   }
   ensure_net_snmp_mib_parser_options(defaults);

   {
      std::lock_guard<std::mutex> lock(g_netsnmp_mib_mutex);
      reset_net_snmp_mib_parser_options();
   }
   EXPECT_EQ(netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_MIB_PARSE_LABEL), 0);
   EXPECT_EQ(netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_MIB_COMMENT_TERM), 0);
   EXPECT_EQ(netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_MIB_REPLACE), 0);

   netsnmp_thread_cleanup("ezsnmp_mib_parser_test");
}
