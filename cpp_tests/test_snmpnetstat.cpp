#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "exceptionsbase.h"
#include "snmpnetstat.h"

TEST(SnmpNetstatTest, UsageHelperIsNoOp) { EXPECT_NO_THROW(snmpnetstat_usage()); }

TEST(SnmpNetstatTest, ParseErrorsOnInvalidFlags) {
   EXPECT_NO_THROW(snmpnetstat_optProc(0, nullptr, 'v'));
   EXPECT_THROW((void)snmpnetstat({"-V"}, "test_ns_ver"), ParseErrorBase);
   EXPECT_THROW((void)snmpnetstat({"-h"}, "test_ns_help"), ParseErrorBase);
   EXPECT_THROW((void)snmpnetstat({"-v2c", "-c", "public", "-Cz", "localhost:11161"}, "test_ns"),
                ParseErrorBase);
   EXPECT_THROW((void)snmpnetstat({"-v2c", "-c", "public", "-CI"}, "test_ns"), ParseErrorBase);
   EXPECT_THROW((void)snmpnetstat({"-v2c", "-c", "public", "-Cp"}, "test_ns"), ParseErrorBase);
   EXPECT_THROW((void)snmpnetstat({"-v2c", "-c", "public", "-Cp", "bogusproto", "localhost:11161"},
                                  "test_ns"),
                ParseErrorBase);
   EXPECT_THROW((void)snmpnetstat({"-v2c", "-c", "public", "-CR"}, "test_ns"), ParseErrorBase);
   EXPECT_THROW(
       (void)snmpnetstat({"-v2c", "-c", "public", "-CR", "0", "localhost:11161"}, "test_ns"),
       ParseErrorBase);
   EXPECT_THROW(
       (void)snmpnetstat({"-v2c", "-c", "public", "-CR", "70000", "localhost:11161"}, "test_ns"),
       ParseErrorBase);
   EXPECT_THROW(
       (void)snmpnetstat({"-v2c", "-c", "public", "-CR", "abc", "localhost:11161"}, "test_ns"),
       ParseErrorBase);
   EXPECT_THROW(
       (void)snmpnetstat({"-v2c", "-c", "public", "localhost:11161", "extra_arg"}, "test_ns"),
       ParseErrorBase);
   EXPECT_THROW((void)snmpnetstat({"-v", "999", "localhost:11161"}, "test_ns"), ParseErrorBase);
}

TEST(SnmpNetstatTest, LiveInterfacesAndFilters) {
   auto const rows =
       snmpnetstat({"-v2c", "-c", "public", "-Ci", "-Cn", "localhost:11161"}, "test_ns_if");
   ASSERT_GE(rows.size(), 1u);
   EXPECT_NE(rows[0].find("Ipkts"), std::string::npos);

   auto const byte_rows = snmpnetstat(
       {"-v2c", "-c", "public", "-Ci", "-Cb", "-Cd", "-CR16", "localhost:11161"}, "test_ns_b");
   ASSERT_GE(byte_rows.size(), 1u);
   EXPECT_NE(byte_rows[0].find("Ibytes"), std::string::npos);
   EXPECT_NE(byte_rows[0].find("Drop"), std::string::npos);

   auto const filtered =
       snmpnetstat({"-v2c", "-c", "public", "-CIlo", "-Co", "localhost:11161"}, "test_ns_lo");
   ASSERT_GE(filtered.size(), 1u);
   EXPECT_NE(filtered[0].find("Ibytes"), std::string::npos);
}

TEST(SnmpNetstatTest, LiveRoutingTable) {
   auto const rows = snmpnetstat({"-v2c", "-c", "public", "-Cr", "localhost:11161"}, "test_ns_rt");
   ASSERT_GE(rows.size(), 1u);
   EXPECT_NE(rows[0].find("Destination"), std::string::npos);
   EXPECT_NE(rows[0].find("Gateway"), std::string::npos);
}

TEST(SnmpNetstatTest, LiveProtocolStats) {
   auto const all_stats =
       snmpnetstat({"-v2c", "-c", "public", "-Cs", "localhost:11161"}, "test_ns_stats");
   ASSERT_GE(all_stats.size(), 4u);

   auto const tcp_stats = snmpnetstat({"-v2c", "-c", "public", "-Cs", "-Cptcp", "localhost:11161"},
                                      "test_ns_tcp_stats");
   ASSERT_GE(tcp_stats.size(), 1u);
   EXPECT_EQ(tcp_stats[0], "tcp:");
}

TEST(SnmpNetstatTest, LiveActiveConnections) {
   auto const all_conns =
       snmpnetstat({"-v2c", "-c", "public", "-Ca", "localhost:11161"}, "test_ns_all");
   ASSERT_GE(all_conns.size(), 1u);
   EXPECT_NE(all_conns[0].find("Proto"), std::string::npos);

   auto const active_only =
       snmpnetstat({"-v2c", "-c", "public", "localhost:11161"}, "test_ns_active");
   ASSERT_GE(active_only.size(), 1u);

   auto const tcp_only =
       snmpnetstat({"-v2c", "-c", "public", "-Ca", "-Cp", "tcp", "localhost:11161"}, "test_ns_tcp");
   ASSERT_GE(tcp_only.size(), 1u);

   auto const udp_only =
       snmpnetstat({"-v2c", "-c", "public", "-Cp", "udp", "localhost:11161"}, "test_ns_udp");
   ASSERT_GE(udp_only.size(), 1u);
}

TEST(SnmpNetstatTest, TimeoutRaisesTimeoutError) {
   EXPECT_THROW(
       (void)snmpnetstat({"-v2c", "-c", "public", "-r", "0", "-t", "1", "-Ci", "127.0.0.1:19999"},
                         "test_ns_timeout"),
       TimeoutErrorBase);
}
