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
   opts.regex_oid_matching = true;
   opts.ignore_display_hints = true;
   opts.dont_check_range = true;
   opts.random_access_oid = true;
   opts.read_ucd_style_oid = true;
   opts.oid_suffix = ".0";
   opts.oid_prefix = ".iso";

   try {
      ScopedInputOptions scope(opts);
      auto captured = capture_net_snmp_input_options();
      EXPECT_TRUE(captured.regex_oid_matching);
      EXPECT_TRUE(captured.ignore_display_hints);
      EXPECT_TRUE(captured.dont_check_range);
      EXPECT_TRUE(captured.random_access_oid);
      EXPECT_TRUE(captured.read_ucd_style_oid);
      EXPECT_EQ(captured.oid_suffix, ".0");
      EXPECT_EQ(captured.oid_prefix, ".iso");
      throw std::runtime_error("simulated OID parse failure");
   } catch (std::runtime_error const&) {
   }

   auto restored = capture_net_snmp_input_options();
   EXPECT_FALSE(restored.regex_oid_matching);
   EXPECT_FALSE(restored.ignore_display_hints);
   EXPECT_FALSE(restored.dont_check_range);
   EXPECT_FALSE(restored.random_access_oid);
   EXPECT_FALSE(restored.read_ucd_style_oid);
   EXPECT_EQ(restored.oid_suffix, "");
   EXPECT_EQ(restored.oid_prefix, "");
}

TEST_F(ThreadSafetyTest, ApplyFormattingOptionsCoversAllOidAndStringModes) {
   {
      SessionFormattingOptions opts{};
      opts.print_oid_suffix_only = true;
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
      opts.print_oid_module_name = true;
      FormattingScope scope(opts);
      apply_current_formatting_options();
      EXPECT_EQ(netsnmp_ds_get_int(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_OID_OUTPUT_FORMAT),
                NETSNMP_OID_OUTPUT_MODULE);
      EXPECT_EQ(netsnmp_ds_get_int(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_STRING_OUTPUT_FORMAT), 0);
   }
   {
      SessionFormattingOptions opts{};
      opts.print_oid_ucd_style = true;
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
