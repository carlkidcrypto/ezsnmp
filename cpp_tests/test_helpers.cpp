#include <gtest/gtest.h>

#include <atomic>
#include <stdexcept>
#include <thread>
#ifndef _WIN32
#include <unistd.h>
#endif

#include "exceptionsbase.h"
#include "helpers.h"
#include "thread_safety.h"

class ParseResultsTest : public ::testing::Test {
  protected:
   void SetUp() override {}
   void TearDown() override {}
};

TEST_F(ParseResultsTest, TestBasicResults) {
   std::vector<std::string> inputs = {"SNMPv2-MIB::sysDescr.0 = STRING: Test Description",
                                      "SNMPv2-MIB::sysUpTime.0 = Timeticks: (123) 0:00:01.23",
                                      "SNMPv2-MIB::sysContact.0 = STRING: admin@example.com"};

   auto results = parse_results(inputs);
   ASSERT_EQ(results.size(), 3u);

   // Test first result
   EXPECT_EQ(results[0].oid, "SNMPv2-MIB::sysDescr");
   EXPECT_EQ(results[0].index, "0");
   EXPECT_EQ(results[0].type, "STRING");
   EXPECT_EQ(results[0].value, "Test Description");

   // Test second result
   EXPECT_EQ(results[1].oid, "SNMPv2-MIB::sysUpTime");
   EXPECT_EQ(results[1].index, "0");
   EXPECT_EQ(results[1].type, "Timeticks");
   EXPECT_EQ(results[1].value, "(123) 0:00:01.23");

   // Test third result
   EXPECT_EQ(results[2].oid, "SNMPv2-MIB::sysContact");
   EXPECT_EQ(results[2].index, "0");
   EXPECT_EQ(results[2].type, "STRING");
   EXPECT_EQ(results[2].value, "admin@example.com");
}

TEST_F(ParseResultsTest, TestEmptyInput) {
   std::vector<std::string> inputs;
   auto results = parse_results(inputs);
   EXPECT_TRUE(results.empty());
}

TEST_F(ParseResultsTest, TestNoSuchObjectResults) {
   std::vector<std::string> inputs = {
       "SNMPv2-MIB::sysDescr.1 = No Such Object available on this agent at this OID"};

   auto results = parse_results(inputs);
   ASSERT_EQ(results.size(), 1u);
   EXPECT_EQ(results[0].oid, "SNMPv2-MIB::sysDescr");
   EXPECT_EQ(results[0].index, "1");
   EXPECT_EQ(results[0].type, "NOSUCHOBJECT");
   EXPECT_EQ(results[0].value, "No Such Object available on this agent at this OID");
}

TEST_F(ParseResultsTest, TestNoSuchInstanceResults) {
   std::vector<std::string> inputs = {
       "SNMPv2-MIB::sysDescr.1 = No Such Instance currently exists at this OID"};

   auto results = parse_results(inputs);
   ASSERT_EQ(results.size(), 1u);
   EXPECT_EQ(results[0].oid, "SNMPv2-MIB::sysDescr");
   EXPECT_EQ(results[0].index, "1");
   EXPECT_EQ(results[0].type, "NOSUCHINSTANCE");
   EXPECT_EQ(results[0].value, "No Such Instance currently exists at this OID");
}

TEST_F(ParseResultsTest, TestComplexOIDResults) {
   std::vector<std::string> inputs = {
       "NET-SNMP-AGENT-MIB::nsCacheStatus.1.3.6.1.2.1.4.24.4 = INTEGER: valid(1)",
       ".iso.org.dod.internet.mgmt.mib-2.system.sysContact.0 = STRING: contact@test.com",
       ".1.3.6.1.2.1.1.1.0 = STRING: Test System Description"};

   auto results = parse_results(inputs);
   ASSERT_EQ(results.size(), 3u);

   // Test first result with complex OID
   EXPECT_EQ(results[0].oid, "NET-SNMP-AGENT-MIB::nsCacheStatus.1.3.6.1.2.1.4.24");
   EXPECT_EQ(results[0].index, "4");
   EXPECT_EQ(results[0].type, "INTEGER");
   EXPECT_EQ(results[0].value, "valid(1)");

   // Test second result with full OID path
   EXPECT_EQ(results[1].oid, ".iso.org.dod.internet.mgmt.mib-2.system.sysContact");
   EXPECT_EQ(results[1].index, "0");
   EXPECT_EQ(results[1].type, "STRING");
   EXPECT_EQ(results[1].value, "contact@test.com");

   // Test third result with numeric OID
   EXPECT_EQ(results[2].oid, ".1.3.6.1.2.1.1.1");
   EXPECT_EQ(results[2].index, "0");
   EXPECT_EQ(results[2].type, "STRING");
   EXPECT_EQ(results[2].value, "Test System Description");
}

TEST_F(ParseResultsTest, TestMixedResults) {
   std::vector<std::string> inputs = {
       "SNMPv2-MIB::sysDescr.0 = STRING: Test Description",
       "IF-MIB::ifOperStatus.1 = No Such Instance currently exists at this OID",
       "SNMPv2-MIB::sysServices.0 = INTEGER: 72",
       "IF-MIB::ifType.1 = No Such Object available on this agent at this OID"};

   auto results = parse_results(inputs);
   ASSERT_EQ(results.size(), 4u);

   // Test normal result
   EXPECT_EQ(results[0].oid, "SNMPv2-MIB::sysDescr");
   EXPECT_EQ(results[0].index, "0");
   EXPECT_EQ(results[0].type, "STRING");
   EXPECT_EQ(results[0].value, "Test Description");

   // Test No Such Instance result
   EXPECT_EQ(results[1].oid, "IF-MIB::ifOperStatus");
   EXPECT_EQ(results[1].index, "1");
   EXPECT_EQ(results[1].type, "NOSUCHINSTANCE");
   EXPECT_EQ(results[1].value, "No Such Instance currently exists at this OID");

   // Test INTEGER result
   EXPECT_EQ(results[2].oid, "SNMPv2-MIB::sysServices");
   EXPECT_EQ(results[2].index, "0");
   EXPECT_EQ(results[2].type, "INTEGER");
   EXPECT_EQ(results[2].value, "72");

   // Test No Such Object result
   EXPECT_EQ(results[3].oid, "IF-MIB::ifType");
   EXPECT_EQ(results[3].index, "1");
   EXPECT_EQ(results[3].type, "NOSUCHOBJECT");
   EXPECT_EQ(results[3].value, "No Such Object available on this agent at this OID");
}

TEST_F(ParseResultsTest, TestLongValues) {
   std::vector<std::string> inputs = {
       "SNMPv2-MIB::sysDescr.0 = STRING: " + std::string(1024, 'A'),    // Long string value
       "SNMPv2-MIB::sysLocation.0 = STRING: " + std::string(2048, 'B'), // Very long string
       "SNMPv2-MIB::sysName.0 = STRING: " + std::string(4096, 'C')      // Even longer string
   };

   auto results = parse_results(inputs);
   ASSERT_EQ(results.size(), 3u);

   // Test first result
   EXPECT_EQ(results[0].oid, "SNMPv2-MIB::sysDescr");
   EXPECT_EQ(results[0].index, "0");
   EXPECT_EQ(results[0].type, "STRING");
   EXPECT_EQ(results[0].value, std::string(1024, 'A'));

   // Test second result
   EXPECT_EQ(results[1].oid, "SNMPv2-MIB::sysLocation");
   EXPECT_EQ(results[1].index, "0");
   EXPECT_EQ(results[1].type, "STRING");
   EXPECT_EQ(results[1].value, std::string(2048, 'B'));

   // Test third result
   EXPECT_EQ(results[2].oid, "SNMPv2-MIB::sysName");
   EXPECT_EQ(results[2].index, "0");
   EXPECT_EQ(results[2].type, "STRING");
   EXPECT_EQ(results[2].value, std::string(4096, 'C'));
}

TEST_F(ParseResultsTest, TestWhitespaceTrailing) {
   std::vector<std::string> inputs = {"SNMPv2-MIB::sysDescr.0 = STRING: Test Description     ",
                                      "SNMPv2-MIB::sysContact.0 = STRING: contact@test.com       ",
                                      "SNMPv2-MIB::sysLocation.0 = STRING: Some Location    ",
                                      "SNMPv2-MIB::sysServices.0 = INTEGER: 72      "};

   auto results = parse_results(inputs);
   ASSERT_EQ(results.size(), 4u);

   // Test whitespace trimming in first result
   EXPECT_EQ(results[0].oid, "SNMPv2-MIB::sysDescr");
   EXPECT_EQ(results[0].index, "0");
   EXPECT_EQ(results[0].type, "STRING");
   EXPECT_EQ(results[0].value, "Test Description");

   // Test tab trimming in second result
   EXPECT_EQ(results[1].oid, "SNMPv2-MIB::sysContact");
   EXPECT_EQ(results[1].index, "0");
   EXPECT_EQ(results[1].type, "STRING");
   EXPECT_EQ(results[1].value, "contact@test.com");

   // Test newline trimming in third result
   EXPECT_EQ(results[2].oid, "SNMPv2-MIB::sysLocation");
   EXPECT_EQ(results[2].index, "0");
   EXPECT_EQ(results[2].type, "STRING");
   EXPECT_EQ(results[2].value, "Some Location");

   // Test whitespace trimming with integer value
   EXPECT_EQ(results[3].oid, "SNMPv2-MIB::sysServices");
   EXPECT_EQ(results[3].index, "0");
   EXPECT_EQ(results[3].type, "INTEGER");
   EXPECT_EQ(results[3].value, "72");
}

TEST_F(ParseResultsTest, TestJustTimeticks) {
   std::vector<std::string> inputs = {
       "DISMAN-EXPRESSION-MIB::sysUpTimeInstance = Timeticks: (8910208) 1 day, 0:45:02.08",
       "DISMAN-EXPRESSION-MIB::sysUpTimeInstance = 8912330"};

   auto results = parse_results(inputs);
   ASSERT_EQ(results.size(), 2u);

   // Test first result
   EXPECT_EQ(results[0].oid, "DISMAN-EXPRESSION-MIB::sysUpTimeInstance");
   EXPECT_EQ(results[0].index, "");
   EXPECT_EQ(results[0].type, "Timeticks");
   EXPECT_EQ(results[0].value, "(8910208) 1 day, 0:45:02.08");

   // Test second result
   EXPECT_EQ(results[1].oid, "DISMAN-EXPRESSION-MIB::sysUpTimeInstance");
   EXPECT_EQ(results[1].index, "");
   EXPECT_EQ(results[1].type, "Timeticks");
   EXPECT_EQ(results[1].value, "8912330");
}

TEST_F(ParseResultsTest, TestSnmpwalkStringType) {
   std::vector<std::string> inputs = {
       "SNMPv2-MIB::sysDescr.0 = STRING: Linux carlkidcrypto-w 5.15.167.4-microsoft-standard-WSL2 "
       "#1 SMP Tue Nov 5 00:21:55 UTC 2024 x86_64"};
   auto results = parse_results(inputs);
   ASSERT_EQ(results.size(), 1u);
   EXPECT_EQ(results[0].oid, "SNMPv2-MIB::sysDescr");
   EXPECT_EQ(results[0].index, "0");
   EXPECT_EQ(results[0].type, "STRING");
   EXPECT_EQ(results[0].value,
             "Linux carlkidcrypto-w 5.15.167.4-microsoft-standard-WSL2 #1 SMP Tue Nov 5 00:21:55 "
             "UTC 2024 x86_64");
}

TEST_F(ParseResultsTest, TestSnmpwalkOidType) {
   std::vector<std::string> inputs = {"SNMPv2-MIB::sysObjectID.0 = OID: NET-SNMP-TC::linux"};
   auto results = parse_results(inputs);
   ASSERT_EQ(results.size(), 1u);
   EXPECT_EQ(results[0].oid, "SNMPv2-MIB::sysObjectID");
   EXPECT_EQ(results[0].index, "0");
   EXPECT_EQ(results[0].type, "OID");
   EXPECT_EQ(results[0].value, "NET-SNMP-TC::linux");
}

TEST_F(ParseResultsTest, TestSnmpwalkIntegerTypes) {
   std::vector<std::string> inputs = {"IF-MIB::ifNumber.0 = INTEGER: 4",
                                      "IF-MIB::ifType.1 = INTEGER: softwareLoopback(24)",
                                      "RFC1213-MIB::tcpMaxConn.0 = INTEGER: -1"};
   auto results = parse_results(inputs);
   ASSERT_EQ(results.size(), 3u);

   EXPECT_EQ(results[0].oid, "IF-MIB::ifNumber");
   EXPECT_EQ(results[0].index, "0");
   EXPECT_EQ(results[0].type, "INTEGER");
   EXPECT_EQ(results[0].value, "4");

   EXPECT_EQ(results[1].oid, "IF-MIB::ifType");
   EXPECT_EQ(results[1].index, "1");
   EXPECT_EQ(results[1].type, "INTEGER");
   EXPECT_EQ(results[1].value, "softwareLoopback(24)");

   EXPECT_EQ(results[2].oid, "RFC1213-MIB::tcpMaxConn");
   EXPECT_EQ(results[2].index, "0");
   EXPECT_EQ(results[2].type, "INTEGER");
   EXPECT_EQ(results[2].value, "-1");
}

TEST_F(ParseResultsTest, TestSnmpwalkGaugeCounterTypes) {
   std::vector<std::string> inputs = {"IF-MIB::ifSpeed.1 = Gauge32: 10000000",
                                      "IF-MIB::ifOutOctets.1 = Counter32: 1738754",
                                      "IP-MIB::ipSystemStatsHCInReceives.ipv4 = Counter64: 22711"};
   auto results = parse_results(inputs);
   ASSERT_EQ(results.size(), 3u);

   EXPECT_EQ(results[0].oid, "IF-MIB::ifSpeed");
   EXPECT_EQ(results[0].index, "1");
   EXPECT_EQ(results[0].type, "Gauge32");
   EXPECT_EQ(results[0].value, "10000000");

   EXPECT_EQ(results[1].oid, "IF-MIB::ifOutOctets");
   EXPECT_EQ(results[1].index, "1");
   EXPECT_EQ(results[1].type, "Counter32");
   EXPECT_EQ(results[1].value, "1738754");

   EXPECT_EQ(results[2].oid, "IP-MIB::ipSystemStatsHCInReceives");
   EXPECT_EQ(results[2].index, "ipv4");
   EXPECT_EQ(results[2].type, "Counter64");
   EXPECT_EQ(results[2].value, "22711");
}

TEST_F(ParseResultsTest, TestSnmpwalkComplexStringTypes) {
   std::vector<std::string> inputs = {
       "HOST-RESOURCES-MIB::hrSystemDate.0 = STRING: 2025-7-9,7:36:11.0,-7:0",
       "IF-MIB::ifPhysAddress.1 = STRING:"};
   auto results = parse_results(inputs);
   ASSERT_EQ(results.size(), 2u);

   EXPECT_EQ(results[0].oid, "HOST-RESOURCES-MIB::hrSystemDate");
   EXPECT_EQ(results[0].index, "0");
   EXPECT_EQ(results[0].type, "STRING");
   EXPECT_EQ(results[0].value, "2025-7-9,7:36:11.0,-7:0");

   EXPECT_EQ(results[1].oid, "IF-MIB::ifPhysAddress");
   EXPECT_EQ(results[1].index, "1");
   EXPECT_EQ(results[1].type, "STRING");
   EXPECT_EQ(results[1].value, "");
}

TEST_F(ParseResultsTest, TestOidWithoutIndexUsesFallbackRegex) {
   std::vector<std::string> inputs = {"SNMPv2-MIB::sysDescr = STRING: edge"};

   auto results = parse_results(inputs);
   ASSERT_EQ(results.size(), 1u);
   EXPECT_EQ(results[0].oid, "SNMPv2-MIB::sysDescr");
   EXPECT_EQ(results[0].index, "");
   EXPECT_EQ(results[0].type, "STRING");
   EXPECT_EQ(results[0].value, "edge");
}

TEST_F(ParseResultsTest, TestNumericOidTrailingDotUsesFallbackRegex) {
   std::vector<std::string> inputs = {".1.3.6.1.2.1. = INTEGER: 7"};

   auto results = parse_results(inputs);
   ASSERT_EQ(results.size(), 1u);
   EXPECT_EQ(results[0].oid, ".1.3.6.1.2.1.");
   EXPECT_EQ(results[0].index, "");
   EXPECT_EQ(results[0].type, "INTEGER");
   EXPECT_EQ(results[0].value, "7");
}

TEST_F(ParseResultsTest, TestSnmpwalkHexStringType) {
   std::vector<std::string> inputs = {
       "RFC1213-MIB::atPhysAddress.2.1.172.25.0.1 = Hex-STRING: 00 15 5D 6E 34 05"};
   auto results = parse_results(inputs);
   ASSERT_EQ(results.size(), 1u);

   EXPECT_EQ(results[0].oid, "RFC1213-MIB::atPhysAddress");
   EXPECT_EQ(results[0].index, "2.1.172.25.0.1");
   EXPECT_EQ(results[0].type, "Hex-STRING");
   EXPECT_EQ(results[0].value, "00 15 5D 6E 34 05");
}

TEST_F(ParseResultsTest, TestSnmpwalkIpAddressType) {
   std::vector<std::string> inputs = {
       "RFC1213-MIB::ipAdEntAddr.172.25.10.171 = IpAddress: 172.25.10.171"};
   auto results = parse_results(inputs);
   ASSERT_EQ(results.size(), 1u);

   EXPECT_EQ(results[0].oid, "RFC1213-MIB::ipAdEntAddr");
   EXPECT_EQ(results[0].index, "172.25.10.171");
   EXPECT_EQ(results[0].type, "IpAddress");
   EXPECT_EQ(results[0].value, "172.25.10.171");
}

TEST_F(ParseResultsTest, TestSnmpwalkNetworkAddressType) {
   std::vector<std::string> inputs = {
       "RFC1213-MIB::atNetAddress.2.1.172.25.0.1 = Network Address: AC:19:00:01"};
   auto results = parse_results(inputs);
   ASSERT_EQ(results.size(), 1u);

   EXPECT_EQ(results[0].oid, "RFC1213-MIB::atNetAddress");
   EXPECT_EQ(results[0].index, "2.1.172.25.0.1");
   EXPECT_EQ(results[0].type, "Network Address");
   EXPECT_EQ(results[0].value, "AC:19:00:01");
}

TEST_F(ParseResultsTest, TestDotOIDEdgeCase) {
   std::vector<std::string> inputs = {". = STRING: Test"};
   auto results = parse_results(inputs);
   ASSERT_EQ(results.size(), 1u);
   EXPECT_EQ(results[0].oid, ".");
   EXPECT_EQ(results[0].index, "");
   EXPECT_EQ(results[0].type, "STRING");
   EXPECT_EQ(results[0].value, "Test");
}

TEST_F(ParseResultsTest, TestOIDWithEmptyType) {
   // Note: The input "SNMPv2-MIB::sysDescr.0 =  Test" has two spaces after "="
   // This means the type extraction finds "Test" because the first space is
   // consumed leaving " Test" which then has leading space trimmed for type
   std::vector<std::string> inputs = {"SNMPv2-MIB::sysDescr.0 =  Test"};
   auto results = parse_results(inputs);
   ASSERT_EQ(results.size(), 1u);
   EXPECT_EQ(results[0].oid, "SNMPv2-MIB::sysDescr");
   EXPECT_EQ(results[0].index, "0");
   // With the parsing logic, " Test" is extracted as type becomes "Test"
   EXPECT_EQ(results[0].type, "Test");
   // And value becomes " Test" (from the rest after :)
   EXPECT_EQ(results[0].value, " Test");
}

// Test for create_argv function
TEST(CreateArgvTest, TestBasicArgv) {
   std::vector<std::string> args = {"-v", "2c", "-c", "public"};
   int argc = 0;
   auto argv = create_argv(args, argc);

   EXPECT_EQ(argc, 5); // netsnmp + 4 args
   EXPECT_STREQ(argv[0], "netsnmp");
   EXPECT_STREQ(argv[1], "-v");
   EXPECT_STREQ(argv[2], "2c");
   EXPECT_STREQ(argv[3], "-c");
   EXPECT_STREQ(argv[4], "public");
   EXPECT_EQ(argv[5], nullptr);
}

TEST(CreateArgvTest, TestEmptyArgv) {
   std::vector<std::string> args;
   int argc = 0;
   auto argv = create_argv(args, argc);

   EXPECT_EQ(argc, 1); // Just netsnmp
   EXPECT_STREQ(argv[0], "netsnmp");
   EXPECT_EQ(argv[1], nullptr);
}

TEST(CreateArgvTest, TestLargeArgv) {
   std::vector<std::string> args;
   for (int i = 0; i < 100; i++) {
      args.push_back("arg" + std::to_string(i));
   }
   int argc = 0;
   auto argv = create_argv(args, argc);

   EXPECT_EQ(argc, 101); // netsnmp + 100 args
   EXPECT_STREQ(argv[0], "netsnmp");
   EXPECT_STREQ(argv[1], "arg0");
   EXPECT_STREQ(argv[100], "arg99");
   EXPECT_EQ(argv[101], nullptr);
}

// Test for clear_net_snmp_library_data function
TEST(ClearNetSnmpLibraryDataTest, TestClearFunction) {
   // Set some values first
   netsnmp_ds_set_int(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_OID_OUTPUT_FORMAT, 5);
   netsnmp_ds_set_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_PRINT_NUMERIC_ENUM, 1);
   netsnmp_ds_set_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_NUMERIC_TIMETICKS, 1);

   // Clear them
   clear_net_snmp_library_data();

   // Verify they're cleared
   EXPECT_EQ(netsnmp_ds_get_int(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_OID_OUTPUT_FORMAT), 0);
   EXPECT_EQ(netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_PRINT_NUMERIC_ENUM), 0);
   EXPECT_EQ(netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_NUMERIC_TIMETICKS), 0);
}

TEST_F(ParseResultsTest, TestStringValuesWithQuotes) {
   // Test for issue #355: String values returned with extra quotes
   std::vector<std::string> inputs = {"SNMPv2-MIB::sysDescr.0 = STRING: \"LEDI Network TS\"",
                                      "SNMPv2-MIB::sysName.0 = STRING: \"TOP\"",
                                      "SNMPv2-MIB::sysContact.0 = STRING: \"admin@example.com\"",
                                      "IF-MIB::ifDescr.1 = STRING: \"GigabitEthernet0/0/1\""};

   auto results = parse_results(inputs);
   ASSERT_EQ(results.size(), 4u);

   // Test that quotes are stripped from STRING values
   EXPECT_EQ(results[0].oid, "SNMPv2-MIB::sysDescr");
   EXPECT_EQ(results[0].index, "0");
   EXPECT_EQ(results[0].type, "STRING");
   EXPECT_EQ(results[0].value, "LEDI Network TS");

   EXPECT_EQ(results[1].oid, "SNMPv2-MIB::sysName");
   EXPECT_EQ(results[1].index, "0");
   EXPECT_EQ(results[1].type, "STRING");
   EXPECT_EQ(results[1].value, "TOP");

   EXPECT_EQ(results[2].oid, "SNMPv2-MIB::sysContact");
   EXPECT_EQ(results[2].index, "0");
   EXPECT_EQ(results[2].type, "STRING");
   EXPECT_EQ(results[2].value, "admin@example.com");

   EXPECT_EQ(results[3].oid, "IF-MIB::ifDescr");
   EXPECT_EQ(results[3].index, "1");
   EXPECT_EQ(results[3].type, "STRING");
   EXPECT_EQ(results[3].value, "GigabitEthernet0/0/1");
}

TEST_F(ParseResultsTest, TestStringValuesWithoutQuotes) {
   // Test that strings without quotes still work correctly
   std::vector<std::string> inputs = {"SNMPv2-MIB::sysDescr.0 = STRING: LEDI Network TS",
                                      "SNMPv2-MIB::sysName.0 = STRING: TOP",
                                      "SNMPv2-MIB::sysContact.0 = STRING: admin@example.com"};

   auto results = parse_results(inputs);
   ASSERT_EQ(results.size(), 3u);

   // Test that values remain unchanged
   EXPECT_EQ(results[0].oid, "SNMPv2-MIB::sysDescr");
   EXPECT_EQ(results[0].index, "0");
   EXPECT_EQ(results[0].type, "STRING");
   EXPECT_EQ(results[0].value, "LEDI Network TS");

   EXPECT_EQ(results[1].oid, "SNMPv2-MIB::sysName");
   EXPECT_EQ(results[1].index, "0");
   EXPECT_EQ(results[1].type, "STRING");
   EXPECT_EQ(results[1].value, "TOP");

   EXPECT_EQ(results[2].oid, "SNMPv2-MIB::sysContact");
   EXPECT_EQ(results[2].index, "0");
   EXPECT_EQ(results[2].type, "STRING");
   EXPECT_EQ(results[2].value, "admin@example.com");
}

// Test for multi-line string values (issue: value parsing truncates at first newline)
TEST_F(ParseResultsTest, TestMultiLineStringValue) {
   // Simulate the HPE switch sysDescr response: a quoted multi-line STRING
   std::string multi_line_quoted =
       "SNMPv2-MIB::sysDescr.0 = STRING: \"HPE Comware Platform Software, Software Version "
       "7.1.070, Release 6616\nHPE FF 5945 48SFP28 8QSFP28 Switch\nCopyright (c) 2010-2021 "
       "Hewlett Packard Enterprise Development LP\"";

   auto results = parse_results({multi_line_quoted});
   ASSERT_EQ(results.size(), 1u);

   EXPECT_EQ(results[0].oid, "SNMPv2-MIB::sysDescr");
   EXPECT_EQ(results[0].index, "0");
   EXPECT_EQ(results[0].type, "STRING");
   // Outer quotes should be stripped and all three lines preserved
   EXPECT_EQ(results[0].value,
             "HPE Comware Platform Software, Software Version 7.1.070, Release 6616\nHPE FF 5945 "
             "48SFP28 8QSFP28 Switch\nCopyright (c) 2010-2021 Hewlett Packard Enterprise "
             "Development LP");
}

TEST_F(ParseResultsTest, TestMultiLineStringValueWithoutQuotes) {
   // Simulate a multi-line STRING response without surrounding quotes
   std::string multi_line_unquoted =
       "SNMPv2-MIB::sysDescr.0 = STRING: Line one\nLine two\nLine three";

   auto results = parse_results({multi_line_unquoted});
   ASSERT_EQ(results.size(), 1u);

   EXPECT_EQ(results[0].oid, "SNMPv2-MIB::sysDescr");
   EXPECT_EQ(results[0].index, "0");
   EXPECT_EQ(results[0].type, "STRING");
   // All lines must be preserved
   EXPECT_EQ(results[0].value, "Line one\nLine two\nLine three");
}

TEST_F(ParseResultsTest, TestQuotesStrippedFromAllTypes) {
   // Test that quotes are stripped from all types (STRING, INTEGER, OID)
   std::vector<std::string> inputs = {
       "SNMP-TARGET-MIB::snmpTargetAddrTAddress.test = STRING: \"1234\"",
       "IF-MIB::ifOperStatus.1 = INTEGER: \"up(1)\"", // hypothetical case
       "SNMPv2-MIB::sysObjectID.0 = OID: \"NET-SNMP-TC::linux\""};

   auto results = parse_results(inputs);
   ASSERT_EQ(results.size(), 3u);

   // STRING type should have quotes stripped
   EXPECT_EQ(results[0].type, "STRING");
   EXPECT_EQ(results[0].value, "1234");

   // INTEGER type should have quotes stripped as well for consistency
   EXPECT_EQ(results[1].type, "INTEGER");
   EXPECT_EQ(results[1].value, "up(1)");

   // OID type should have quotes stripped
   EXPECT_EQ(results[2].type, "OID");
   EXPECT_EQ(results[2].value, "NET-SNMP-TC::linux");
}

// Test for Issue #428: bulk_walk returns malformed OID/Index for ipNetToPhysicalPhysAddress
// RFC 4293 ipNetToPhysicalTable entries are indexed by [ifIndex, addressType, networkAddress]
// where networkAddress can be an IPv4 or IPv6 address in quoted string format
TEST_F(ParseResultsTest, TestIpNetToPhysicalPhysAddressIPv4) {
   std::vector<std::string> inputs = {
       "IP-MIB::ipNetToPhysicalPhysAddress.16.ipv4.\"192.168.1.181\" = STRING: de:ad:be:ef:4f:c8"};

   auto results = parse_results(inputs);
   ASSERT_EQ(results.size(), 1u);

   // Test that OID and index are correctly split
   EXPECT_EQ(results[0].oid, "IP-MIB::ipNetToPhysicalPhysAddress");
   EXPECT_EQ(results[0].index, "16.ipv4.\"192.168.1.181\"");
   EXPECT_EQ(results[0].type, "STRING");
   EXPECT_EQ(results[0].value, "de:ad:be:ef:4f:c8");
}

TEST_F(ParseResultsTest, TestIpNetToPhysicalPhysAddressIPv6) {
   std::vector<std::string> inputs = {
       "IP-MIB::ipNetToPhysicalPhysAddress.16.ipv6.\"fe:80:00:00:00:00:00:00:18:a0:b8:b3:90:15:bf:"
       "3e\" = STRING: ca:fe:fe:b0:c4:80"};

   auto results = parse_results(inputs);
   ASSERT_EQ(results.size(), 1u);

   // Test that OID and index are correctly split
   EXPECT_EQ(results[0].oid, "IP-MIB::ipNetToPhysicalPhysAddress");
   EXPECT_EQ(results[0].index, "16.ipv6.\"fe:80:00:00:00:00:00:00:18:a0:b8:b3:90:15:bf:3e\"");
   EXPECT_EQ(results[0].type, "STRING");
   EXPECT_EQ(results[0].value, "ca:fe:fe:b0:c4:80");
}

TEST_F(ParseResultsTest, TestNumericConversionErrors) {
   Result result;

   auto converted = result._make_converted_value("INTEGER", "not-a-number");
   ASSERT_TRUE(std::holds_alternative<std::string>(converted));
   EXPECT_TRUE(std::get<std::string>(converted).find("Conversion Error") != std::string::npos);

   converted = result._make_converted_value("Counter32", "");
   ASSERT_TRUE(std::holds_alternative<std::string>(converted));
   EXPECT_TRUE(std::get<std::string>(converted).find("Conversion Error") != std::string::npos);
}

TEST_F(ParseResultsTest, TestHexStringConversionErrors) {
   Result result;

   auto converted = result._make_converted_value("Hex-STRING", "GG");
   ASSERT_TRUE(std::holds_alternative<std::string>(converted));
   EXPECT_TRUE(std::get<std::string>(converted).find("Malformed hex") != std::string::npos);
}

TEST_F(ParseResultsTest, TestUnknownTypeConversion) {
   Result result;

   auto converted = result._make_converted_value("MysteryType", "value");
   ASSERT_TRUE(std::holds_alternative<std::string>(converted));
   EXPECT_EQ(std::get<std::string>(converted), "Unknown Type Conversion");
}

// Test similar cases with other OIDs that have quoted strings in their index
TEST_F(ParseResultsTest, TestQuotedStringInIndex) {
   std::vector<std::string> inputs = {
       "SOME-MIB::someTable.1.2.\"test.value.with.dots\" = STRING: test data",
       "OTHER-MIB::otherTable.5.\"simple\" = INTEGER: 42"};

   auto results = parse_results(inputs);
   ASSERT_EQ(results.size(), 2u);

   // First result with quoted string containing dots
   EXPECT_EQ(results[0].oid, "SOME-MIB::someTable");
   EXPECT_EQ(results[0].index, "1.2.\"test.value.with.dots\"");
   EXPECT_EQ(results[0].type, "STRING");
   EXPECT_EQ(results[0].value, "test data");

   // Second result with simple quoted string
   EXPECT_EQ(results[1].oid, "OTHER-MIB::otherTable");
   EXPECT_EQ(results[1].index, "5.\"simple\"");
   EXPECT_EQ(results[1].type, "INTEGER");
   EXPECT_EQ(results[1].value, "42");
}

TEST_F(ParseResultsTest, TestOIDWithEmptyTypeField) {
   // Test case where getline for type results in empty string after trimming
   // This happens when input has "= :" pattern (space then immediate colon)
   std::vector<std::string> inputs = {"SNMPv2-MIB::sysDescr.0 = : Test Value"};
   auto results = parse_results(inputs);
   ASSERT_EQ(results.size(), 1u);
   EXPECT_EQ(results[0].oid, "SNMPv2-MIB::sysDescr");
   EXPECT_EQ(results[0].index, "0");
   EXPECT_EQ(results[0].type, "");
   EXPECT_EQ(results[0].value, "Test Value");
}

TEST_F(ParseResultsTest, TestFullyQualifiedNumericOID) {
   // Test fully qualified numeric OID format .1.3.6.1.2.1.1.1.0
   std::vector<std::string> inputs = {".1.3.6.1.2.1.1.1.0 = STRING: Test System"};
   auto results = parse_results(inputs);
   ASSERT_EQ(results.size(), 1);
   EXPECT_EQ(results[0].oid, ".1.3.6.1.2.1.1.1");
   EXPECT_EQ(results[0].index, "0");
   EXPECT_EQ(results[0].type, "STRING");
   EXPECT_EQ(results[0].value, "Test System");
}

TEST_F(ParseResultsTest, TestISOFormattedOID) {
   // Test fully qualified ISO format OID
   std::vector<std::string> inputs = {
       ".iso.org.dod.internet.mgmt.mib-2.system.sysDescr.0 = STRING: Test"};
   auto results = parse_results(inputs);
   ASSERT_EQ(results.size(), 1);
   EXPECT_EQ(results[0].oid, ".iso.org.dod.internet.mgmt.mib-2.system.sysDescr");
   EXPECT_EQ(results[0].index, "0");
   EXPECT_EQ(results[0].type, "STRING");
   EXPECT_EQ(results[0].value, "Test");
}

TEST_F(ParseResultsTest, TestOIDWithNoDot) {
   // Test OID with no dots (would trigger OID_INDEX_RE path potentially)
   // This is an unusual case but tests the regex fallback logic
   std::vector<std::string> inputs = {"sysDescr = STRING: Test"};
   auto results = parse_results(inputs);
   ASSERT_EQ(results.size(), 1);
   EXPECT_EQ(results[0].oid, "sysDescr");
   EXPECT_EQ(results[0].index, "");
   EXPECT_EQ(results[0].type, "STRING");
   EXPECT_EQ(results[0].value, "Test");
}

// Tests for snmp_check_null_response
class SnmpCheckNullResponseTest : public ::testing::Test {};

TEST_F(SnmpCheckNullResponseTest, ThrowsPacketErrorBaseOnNullResponse) {
   EXPECT_THROW(
       {
          try {
             snmp_check_null_response(nullptr);
          } catch (PacketErrorBase const& e) {
             EXPECT_STREQ(e.what(), "received NULL response from snmp_sess_synch_response");
             throw;
          }
       },
       PacketErrorBase);
}

TEST_F(SnmpCheckNullResponseTest, NullResponseIsSubclassOfGenericErrorBase) {
   EXPECT_THROW({ snmp_check_null_response(nullptr); }, GenericErrorBase);
}

TEST_F(SnmpCheckNullResponseTest, NoThrowOnValidResponse) {
   netsnmp_pdu pdu{};
   EXPECT_NO_THROW(snmp_check_null_response(&pdu));
}

// Tests for SnmpPduDeleter
class SnmpPduDeleterTest : public ::testing::Test {};

TEST_F(SnmpPduDeleterTest, NullPduSafe) {
   SnmpPduDeleter deleter;
   EXPECT_NO_THROW(deleter(nullptr));
}

TEST_F(SnmpPduDeleterTest, UniquePtrDeleter) {
   netsnmp_pdu* pdu = snmp_pdu_create(SNMP_MSG_GET);
   ASSERT_NE(pdu, nullptr);
   {
      std::unique_ptr<netsnmp_pdu, SnmpPduDeleter> pdu_guard(pdu);
      EXPECT_EQ(pdu_guard.get(), pdu);
   } // pdu is freed on scope exit
}

// Tests for SockCleanupGuard
class SockCleanupGuardTest : public ::testing::Test {};

TEST_F(SockCleanupGuardTest, CleansUpOnScopeExit) {
   // Set some default store values to non-zero
   netsnmp_ds_set_int(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_OID_OUTPUT_FORMAT, 1);
   netsnmp_ds_set_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_PRINT_NUMERIC_ENUM, 1);
   netsnmp_ds_set_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_NUMERIC_TIMETICKS, 1);

   {
      SockCleanupGuard guard;
   } // guard destructor executes clear_net_snmp_library_data() and SOCK_CLEANUP

   EXPECT_EQ(netsnmp_ds_get_int(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_OID_OUTPUT_FORMAT), 0);
   EXPECT_EQ(netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_PRINT_NUMERIC_ENUM), 0);
   EXPECT_EQ(netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_NUMERIC_TIMETICKS), 0);
}

TEST_F(ParseResultsTest, TestExtendedIndexFormatBracketedNumericAndStringIndexes) {
   std::vector<std::string> inputs = {
       "IF-MIB::ifDescr[1] = STRING: lo",
       "SNMP-VIEW-BASED-ACM-MIB::vacmGroupName[1][\"public\"] = STRING: mygroup",
       "IP-MIB::ipNetToPhysicalPhysAddress[16][ipv4][\"192.168.1.181\"] = STRING: "
       "de:ad:be:ef:4f:c8",
       "NS-MIB::entry[\"a]b\"] = INTEGER: 7"};

   auto results = parse_results(inputs);
   ASSERT_EQ(results.size(), 4u);

   EXPECT_EQ(results[0].oid, "IF-MIB::ifDescr");
   EXPECT_EQ(results[0].index, "1");
   EXPECT_EQ(results[0].type, "STRING");
   EXPECT_EQ(results[0].value, "lo");

   EXPECT_EQ(results[1].oid, "SNMP-VIEW-BASED-ACM-MIB::vacmGroupName");
   EXPECT_EQ(results[1].index, "1.\"public\"");
   EXPECT_EQ(results[1].value, "mygroup");

   EXPECT_EQ(results[2].oid, "IP-MIB::ipNetToPhysicalPhysAddress");
   EXPECT_EQ(results[2].index, "16.ipv4.\"192.168.1.181\"");
   EXPECT_EQ(results[2].value, "de:ad:be:ef:4f:c8");

   EXPECT_EQ(results[3].oid, "NS-MIB::entry");
   EXPECT_EQ(results[3].index, "\"a]b\"");
   EXPECT_EQ(std::get<int>(results[3].converted_value), 7);

   // Escaped quote inside bracketed string index + malformed bracket fallbacks
   auto edge_results = parse_results({
       "NS-MIB::escaped[\"a\\\"b\"] = INTEGER: 1",
       "[1] = STRING: leading_bracket",
       "NS-MIB::bad[1]junk[2] = STRING: non_contiguous",
       "NS-MIB::unclosed[\"abc] = STRING: unterminated",
   });
   ASSERT_EQ(edge_results.size(), 4u);
   EXPECT_EQ(edge_results[0].oid, "NS-MIB::escaped");
   EXPECT_EQ(edge_results[0].index, "\"a\\\"b\"");
   EXPECT_EQ(edge_results[1].oid, "[1]");
   EXPECT_EQ(edge_results[2].oid, "NS-MIB::bad[1]junk[2]");
   EXPECT_EQ(edge_results[3].oid, "NS-MIB::unclosed[\"abc]");
}

TEST(FormattingIntegrationTest, OutputPrecisionFormatsOpaqueFloatWithoutLiteralSpecifiers) {
   netsnmp_thread_init("test_output_precision");

   oid test_oid[] = {1, 3, 6, 1, 4, 1, 8072, 1, 1, 0};
   float val = 3.14159f;
   netsnmp_variable_list var{};
   var.type = ASN_OPAQUE_FLOAT;
   var.val.floatVal = &val;
   var.val_len = sizeof(val);

   for (std::string const& prec : {std::string(".2"), std::string("%.2f")}) {
      SessionFormattingOptions opts{};
      opts.print_oids_numerically = true;
      opts.output_precision = prec;
      FormattingScope scope(opts);

      std::string formatted = print_variable_to_string(test_oid, OID_LENGTH(test_oid), &var);
      EXPECT_NE(formatted.find("3.14"), std::string::npos) << "formatted=" << formatted;
      EXPECT_EQ(formatted.find("%"), std::string::npos) << "formatted=" << formatted;
   }

   netsnmp_thread_cleanup("test_output_precision");
}

TEST(FormattingIntegrationTest, HexWithAsciiTextAnnotationConvertsToExpectedBytes) {
   netsnmp_thread_init("test_hex_text");

   // Use an enterprise OID with no MIB DISPLAY-HINT so Net-SNMP honors -O x -O T
   oid test_oid[] = {1, 3, 6, 1, 4, 1, 8072, 1, 1, 0};
   unsigned char payload[] = {'H', 'e', 'l', 'l', 'o'};
   netsnmp_variable_list var{};
   var.type = ASN_OCTET_STR;
   var.val.string = payload;
   var.val_len = sizeof(payload);

   SessionFormattingOptions opts{};
   opts.print_oids_numerically = true;
   opts.print_hex_strings = true;
   opts.print_hex_text = true;
   FormattingScope scope(opts);

   std::string formatted = print_variable_to_string(test_oid, OID_LENGTH(test_oid), &var);
   Result parsed = parse_result(formatted);

   EXPECT_EQ(parsed.type, "Hex-STRING");
   EXPECT_NE(parsed.value.find("[Hello]"), std::string::npos) << "value=" << parsed.value;
   ASSERT_TRUE(std::holds_alternative<std::vector<unsigned char>>(parsed.converted_value))
       << "converted=" << parsed._converted_value_to_string();
   std::vector<unsigned char> expected = {'H', 'e', 'l', 'l', 'o'};
   EXPECT_EQ(std::get<std::vector<unsigned char>>(parsed.converted_value), expected);

   netsnmp_thread_cleanup("test_hex_text");
}

// Tests for ezsnmp_parse_args() stderr capture edge cases
class EzsnmpParseArgsTest : public ::testing::Test {};

#ifndef _WIN32
TEST_F(EzsnmpParseArgsTest, ClosedStderrFdFallsBackCleanly) {
   int saved_stderr = dup(STDERR_FILENO);
   ASSERT_GE(saved_stderr, 0);

   struct RestoreStderr {
      int fd;
      ~RestoreStderr() {
         if (fd >= 0) {
            dup2(fd, STDERR_FILENO);
            close(fd);
            std::clearerr(stderr);
         }
      }
   } restore_guard{saved_stderr};

   close(STDERR_FILENO);

   netsnmp_session session{};
   int argc = 0;
   auto argv = create_argv({"-v", "999", "localhost", "sysDescr.0"}, argc);
   EXPECT_THROW(
       {
          try {
             ezsnmp_parse_args(argc, argv.get(), &session, "", nullptr, "");
          } catch (ParseErrorBase const& e) {
             EXPECT_NE(std::string(e.what()).find("NETSNMP_PARSE_ARGS_ERROR"), std::string::npos);
             throw;
          }
       },
       ParseErrorBase);
}
#endif

TEST_F(EzsnmpParseArgsTest, OptProcThrowsRestoresStderr) {
   auto throwing_optproc = [](int, char* const*, int) { throw std::runtime_error("optproc boom"); };

   netsnmp_session session{};
   int argc = 0;
   auto argv = create_argv({"-C", "x", "localhost", "sysDescr.0"}, argc);
   EXPECT_THROW(
       { ezsnmp_parse_args(argc, argv.get(), &session, "C:", throwing_optproc, ""); },
       std::runtime_error);
}

TEST_F(EzsnmpParseArgsTest, OversizedInvalidVersionThrowsWithoutBlocking) {
   std::string huge_version(100000, '9');
   int argc = 0;
   auto argv = create_argv({"-v", huge_version, "-c", "public", "localhost"}, argc);
   netsnmp_session session{};

   EXPECT_THROW(
       {
          try {
             ezsnmp_parse_args(argc, argv.get(), &session, "C:", nullptr, "");
          } catch (ParseErrorBase const& e) {
             std::string msg(e.what());
             EXPECT_NE(msg.find("NETSNMP_PARSE_ARGS_ERROR_USAGE"), std::string::npos);
             EXPECT_NE(msg.find("Invalid version specified after -v flag:"), std::string::npos);
             EXPECT_NE(msg.find("..."), std::string::npos);
             throw;
          }
       },
       ParseErrorBase);
}

TEST_F(EzsnmpParseArgsTest, ValidArgsReturnPositionalIndex) {
   netsnmp_session session{};
   int argc = 0;
   auto argv = create_argv({"-v", "2c", "-c", "public", "localhost", "sysDescr.0"}, argc);

   int arg = ezsnmp_parse_args(argc, argv.get(), &session, "", nullptr, "");
   EXPECT_GE(arg, 0);
   EXPECT_LT(arg, argc);
}

TEST_F(EzsnmpParseArgsTest, AttachedVersionFlagValidAndInvalid) {
   {
      netsnmp_session session{};
      int argc = 0;
      auto argv = create_argv({"-v2c", "-c", "public", "localhost", "sysDescr.0"}, argc);
      int arg = ezsnmp_parse_args(argc, argv.get(), &session, "", nullptr, "");
      EXPECT_GE(arg, 0);
   }
   {
      netsnmp_session session{};
      int argc = 0;
      auto argv = create_argv({"-v999", "-c", "public", "localhost"}, argc);
      EXPECT_THROW(
          {
             try {
                ezsnmp_parse_args(argc, argv.get(), &session, "", nullptr, "");
             } catch (ParseErrorBase const& e) {
                std::string msg(e.what());
                EXPECT_NE(msg.find("Invalid version specified after -v flag: 999"),
                          std::string::npos)
                    << "actual msg=" << msg;
                throw;
             }
          },
          ParseErrorBase);
   }
}

TEST_F(EzsnmpParseArgsTest, MissingVersionAfterVFlagThrows) {
   netsnmp_session session{};
   int argc = 0;
   auto argv = create_argv({"-v"}, argc);

   EXPECT_THROW(
       {
          try {
             ezsnmp_parse_args(argc, argv.get(), &session, "", nullptr, "");
          } catch (ParseErrorBase const& e) {
             std::string msg(e.what());
             EXPECT_NE(msg.find("NETSNMP_PARSE_ARGS_ERROR_USAGE"), std::string::npos);
             throw;
          }
       },
       ParseErrorBase);
}

TEST_F(EzsnmpParseArgsTest, BooleanFlagAndDoubleDashHandledCleanly) {
   netsnmp_session session{};
   int argc = 0;
   // -d is a boolean flag (parse_args_option_takes_value('d') == false)
   // "--" stops pre-parse option scanning before positional arguments
   auto argv =
       create_argv({"-d", "-v", "2c", "-c", "public", "--", "localhost", "sysDescr.0"}, argc);

   int arg = ezsnmp_parse_args(argc, argv.get(), &session, "", nullptr, "");
   EXPECT_GE(arg, 0);
}

TEST_F(EzsnmpParseArgsTest, SingleDashPositionalArgSkippedInPreValidation) {
   netsnmp_session session{};
   int argc = 0;
   auto argv = create_argv({"-v", "2c", "-c", "public", "localhost", "-"}, argc);

   int arg = ezsnmp_parse_args(argc, argv.get(), &session, "", nullptr, "");
   EXPECT_GE(arg, 0);
}

TEST_F(EzsnmpParseArgsTest, OptProcErrorStringThrowsParseErrorBase) {
   netsnmp_session session{};
   int argc = 0;
   auto argv = create_argv({"-v", "2c", "-c", "public", "localhost", "sysDescr.0"}, argc);

   EXPECT_THROW(
       {
          try {
             ezsnmp_parse_args(argc, argv.get(), &session, "", nullptr, "custom optproc error");
          } catch (ParseErrorBase const& e) {
             EXPECT_STREQ(e.what(), "custom optproc error");
             throw;
          }
       },
       ParseErrorBase);
}

TEST_F(EzsnmpParseArgsTest, VersionFlagThrowsSuccessExit) {
   auto noop_optproc = [](int, char* const*, int) {};
   netsnmp_session session{};
   int argc = 0;
   auto argv = create_argv({"-V"}, argc);

   EXPECT_THROW(
       {
          try {
             ezsnmp_parse_args(argc, argv.get(), &session, "", noop_optproc, "");
          } catch (ParseErrorBase const& e) {
             std::string msg(e.what());
             EXPECT_NE(msg.find("NETSNMP_PARSE_ARGS_SUCCESS_EXIT"), std::string::npos);
             throw;
          }
       },
       ParseErrorBase);
}

TEST_F(EzsnmpParseArgsTest, InvalidRetriesThrowsParseArgsError) {
   netsnmp_session session{};
   int argc = 0;
   auto argv = create_argv({"-v", "2c", "-c", "public", "-r", "notanumber", "localhost"}, argc);

   EXPECT_THROW(
       {
          try {
             ezsnmp_parse_args(argc, argv.get(), &session, "", nullptr, "");
          } catch (ParseErrorBase const& e) {
             std::string msg(e.what());
             EXPECT_NE(msg.find("NETSNMP_PARSE_ARGS_ERROR"), std::string::npos);
             throw;
          }
       },
       ParseErrorBase);
}

TEST_F(EzsnmpParseArgsTest, InvalidSecurityLevelThrowsParseArgsErrorWithLogs) {
   netsnmp_session session{};
   int argc = 0;
   auto argv = create_argv({"-v", "3", "-l", "invalidLevel", "localhost"}, argc);

   EXPECT_THROW(
       {
          try {
             ezsnmp_parse_args(argc, argv.get(), &session, "", nullptr, "");
          } catch (ParseErrorBase const& e) {
             std::string msg(e.what());
             EXPECT_NE(msg.find("NETSNMP_PARSE_ARGS_ERROR"), std::string::npos);
             throw;
          }
       },
       ParseErrorBase);
}

TEST_F(EzsnmpParseArgsTest, MissingHostnameThrowsParseArgsErrorUsage) {
   netsnmp_session session{};
   int argc = 0;
   auto argv = create_argv({"-v", "2c", "-c", "public"}, argc);

   EXPECT_THROW(
       {
          try {
             ezsnmp_parse_args(argc, argv.get(), &session, "", nullptr, "");
          } catch (ParseErrorBase const& e) {
             std::string msg(e.what());
             EXPECT_NE(msg.find("NETSNMP_PARSE_ARGS_ERROR_USAGE"), std::string::npos);
             throw;
          }
       },
       ParseErrorBase);
}

TEST_F(EzsnmpParseArgsTest, ShortV3PassphraseThrowsParseArgsError) {
   netsnmp_session session{};
   int argc = 0;
   auto argv = create_argv(
       {"-v", "3", "-l", "authNoPriv", "-u", "user", "-a", "SHA", "-A", "short", "localhost"},
       argc);

   EXPECT_THROW(
       {
          try {
             ezsnmp_parse_args(argc, argv.get(), &session, "", nullptr, "");
          } catch (ParseErrorBase const& e) {
             std::string msg(e.what());
             EXPECT_NE(msg.find("NETSNMP_PARSE_ARGS_ERROR"), std::string::npos);
             throw;
          }
       },
       ParseErrorBase);
}

TEST_F(EzsnmpParseArgsTest, UnknownOptionFlagThrowsErrorUsageWithEmptyLogs) {
   netsnmp_session session{};
   int argc = 0;
   auto argv = create_argv({"-v", "2c", "-Z", "not_boots_time", "localhost"}, argc);

   EXPECT_THROW(
       {
          try {
             ezsnmp_parse_args(argc, argv.get(), &session, "", nullptr, "");
          } catch (ParseErrorBase const& e) {
             std::string msg(e.what());
             EXPECT_NE(msg.find("NETSNMP_PARSE_ARGS_ERROR"), std::string::npos);
             throw;
          }
       },
       ParseErrorBase);
}

TEST_F(EzsnmpParseArgsTest, ConcurrentFailingStderrCallsDoNotDeadlock) {
   constexpr int kNumThreads = 8;
   constexpr int kIterationsPerThread = 8;
   std::string const huge_version(100000, '9');
   std::atomic<int> ready_count{0};
   std::atomic<int> success_count{0};
   std::atomic<int> unexpected_failures{0};

   std::vector<std::thread> workers;
   workers.reserve(kNumThreads);
   for (int t = 0; t < kNumThreads; ++t) {
      workers.emplace_back([&, t]() {
         ready_count.fetch_add(1, std::memory_order_acq_rel);
         while (ready_count.load(std::memory_order_acquire) < kNumThreads) {
            std::this_thread::yield();
         }

         for (int iter = 0; iter < kIterationsPerThread; ++iter) {
            netsnmp_session session{};
            int argc = 0;
            int const variant = (t + iter) % 4;
            std::vector<std::string> args;
            if (variant == 0) {
               args = {"-v", "999", "-c", "public", "localhost"};
            } else if (variant == 1) {
               args = {"-v", huge_version, "-c", "public", "localhost"};
            } else if (variant == 2) {
               args = {"-v", "3", "-l", "invalidLevel", "localhost"};
            } else {
               args = {"-v", "2c", "-c", "public"};
            }

            auto argv = create_argv(args, argc);
            try {
               ezsnmp_parse_args(argc, argv.get(), &session, "", nullptr, "");
               unexpected_failures.fetch_add(1, std::memory_order_relaxed);
            } catch (ParseErrorBase const& e) {
               std::string msg(e.what());
               bool ok = (msg.find("NETSNMP_PARSE_ARGS_ERROR") != std::string::npos);
               if (variant == 1) {
                  ok = ok && (msg.find("...") != std::string::npos) && (msg.size() <= 9000);
               }
               if (ok) {
                  success_count.fetch_add(1, std::memory_order_relaxed);
               } else {
                  unexpected_failures.fetch_add(1, std::memory_order_relaxed);
               }
            } catch (...) {
               unexpected_failures.fetch_add(1, std::memory_order_relaxed);
            }
         }
      });
   }

   for (auto& worker : workers) {
      worker.join();
   }

   EXPECT_EQ(unexpected_failures.load(), 0);
   EXPECT_EQ(success_count.load(), kNumThreads * kIterationsPerThread);
}

#ifndef _WIN32
namespace {
int g_leaked_stderr_dup_fd = -1;

void optproc_dup_stderr(int, char* const*, int) {
   // Simulate a concurrent thread or child process inheriting/duplicating
   // STDERR_FILENO while StderrCaptureGuard has redirected fd 2 to a pipe.
   if (g_leaked_stderr_dup_fd < 0) {
      g_leaked_stderr_dup_fd = dup(STDERR_FILENO);
   }
}
} // namespace

TEST_F(EzsnmpParseArgsTest, LeakedStderrDupDoesNotDeadlockParseArgs) {
   g_leaked_stderr_dup_fd = -1;
   netsnmp_session session{};
   int argc = 0;
   auto argv = create_argv({"-C", "x", "-v", "2c", "-c", "public", "localhost"}, argc);

   // Without non-blocking poll() + stop flag in StderrCaptureGuard, this call
   // would deadlock forever in m_reader.join() waiting for EOF on the pipe.
   try {
      (void)ezsnmp_parse_args(argc, argv.get(), &session, "C:", optproc_dup_stderr, "");
   } catch (ParseErrorBase const&) {
      // Either success or ParseErrorBase is acceptable; the invariant is returning promptly.
   }

   int const leaked_fd = g_leaked_stderr_dup_fd;
   g_leaked_stderr_dup_fd = -1;
   EXPECT_GE(leaked_fd, 0);
   if (leaked_fd >= 0) {
      close(leaked_fd);
   }
}
#endif
