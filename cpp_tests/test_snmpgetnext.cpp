#include <gtest/gtest.h>

#include "datatypes.h"
#include "exceptionsbase.h"
#include "snmpgetnext.h"

#if defined(GTEST_SKIP)
#define EZSNMP_SKIP_TEST_AND_RETURN(msg) GTEST_SKIP() << msg
#else
#define EZSNMP_SKIP_TEST_AND_RETURN(msg) return
#endif

class SnmpGetNextTest : public ::testing::Test {
  protected:
   void SetUp() override {}
   void TearDown() override {}
};

TEST_F(SnmpGetNextTest, TestMissingOid) {
   std::vector<std::string> args = {"-v", "2c", "-c", "public", "localhost:11161"};

   EXPECT_THROW(
       {
          try {
             auto results = snmpgetnext(args, "testing");
          } catch (GenericErrorBase const& e) {
             EXPECT_STREQ("Missing object name\n", e.what());
             throw;
          }
       },
       GenericErrorBase);
}

TEST_F(SnmpGetNextTest, TestTooManyOids) {
   std::vector<std::string> args = {"-v", "2c", "-c", "public", "localhost:11161"};

   // Add more OIDs than SNMP_MAX_CMDLINE_OIDS (128)
   for (int i = 0; i < 129; i++) {
      args.push_back("SNMPv2-MIB::sysLocation.0");
   }

   EXPECT_THROW(
       {
          try {
             auto results = snmpgetnext(args, "testing");
          } catch (GenericErrorBase const& e) {
             EXPECT_STREQ(
                 "Too many object identifiers specified. Only 128 allowed in one request.\n",
                 e.what());
             throw;
          }
       },
       GenericErrorBase);
}

TEST_F(SnmpGetNextTest, TestInvalidOid) {
   std::vector<std::string> args = {
       "-v", "2c", "-c", "public", "localhost:11161", "INVALID-MIB::nonexistent.0"};

   EXPECT_THROW(
       {
          try {
             auto results = snmpgetnext(args, "testing");
          } catch (GenericErrorBase const& e) {
             EXPECT_STREQ(e.what(), "INVALID-MIB::nonexistent.0: Unknown Object Identifier");
             throw;
          }
       },
       GenericErrorBase);
}

TEST_F(SnmpGetNextTest, TestUnknownHost) {
   std::vector<std::string> args = {
       "-v", "2c", "-c", "public", "nonexistenthost:11161", "SNMPv2-MIB::sysLocation.0"};

   EXPECT_THROW(
       {
          try {
             auto results = snmpgetnext(args, "testing");
          } catch (ConnectionErrorBase const& e) {
             // Check for host-related errors - message varies by platform
             std::string error_msg(e.what());
             EXPECT_TRUE(error_msg.find("snmpgetnext") != std::string::npos);
             bool is_host_error = error_msg.find("Unknown host") != std::string::npos ||
                                  error_msg.find("Invalid address") != std::string::npos ||
                                  error_msg.find("Name or service") != std::string::npos ||
                                  error_msg.find("No address associated") != std::string::npos ||
                                  error_msg.find("Name resolution") != std::string::npos;
             EXPECT_TRUE(is_host_error);
             EXPECT_TRUE(error_msg.find("nonexistenthost") != std::string::npos);
             throw;
          }
       },
       ConnectionErrorBase);
}

TEST_F(SnmpGetNextTest, TestInvalidVersion) {
   std::vector<std::string> args = {
       "-v", "999", "-c", "public", "localhost:11161", "SNMPv2-MIB::sysLocation.0"};

   EXPECT_THROW(
       {
          try {
             auto results = snmpgetnext(args, "testing");
          } catch (ParseErrorBase const& e) {
             std::string msg(e.what());
             EXPECT_NE(msg.find("NETSNMP_PARSE_ARGS_ERROR_USAGE"), std::string::npos);
             EXPECT_NE(msg.find("Invalid version specified after -v flag: 999"), std::string::npos);
             throw;
          }
       },
       ParseErrorBase);
}

// Test -Cf option (don't fix PDUs)
TEST_F(SnmpGetNextTest, TestDontFixPDUsOption) {
   std::vector<std::string> args = {"-v",
                                    "2c",
                                    "-c",
                                    "public",
                                    "-t",
                                    "5",
                                    "-r",
                                    "3",
                                    "-Cf",
                                    "localhost:11161",
                                    "SNMPv2-MIB::sysLocation.0"};

   std::vector<Result> results;
   try {
      results = snmpgetnext(args, "testing");
   } catch (TimeoutErrorBase const&) {
      EZSNMP_SKIP_TEST_AND_RETURN("SNMP agent is not reachable in this environment");
   }
   EXPECT_FALSE(results.empty());
}

// Test unknown -C option
TEST_F(SnmpGetNextTest, TestUnknownCOption) {
   std::vector<std::string> args = {
       "-v", "2c", "-c", "public", "-Cz", "localhost:11161", "SNMPv2-MIB::sysLocation.0"};

   EXPECT_THROW(
       {
          try {
             auto results = snmpgetnext(args, "testing");
          } catch (ParseErrorBase const& e) {
             EXPECT_TRUE(std::string(e.what()).find("Unknown flag passed to -C: z") !=
                         std::string::npos);
             throw;
          }
       },
       ParseErrorBase);
}

// Test basic getnext
TEST_F(SnmpGetNextTest, TestBasicGetNext) {
   std::vector<std::string> args = {"-v", "2c", "-c", "public",          "-t",
                                    "5",  "-r", "3",  "localhost:11161", "SNMPv2-MIB::sysLocation"};

   std::vector<Result> results;
   try {
      results = snmpgetnext(args, "testing");
   } catch (TimeoutErrorBase const&) {
      EZSNMP_SKIP_TEST_AND_RETURN("SNMP agent is not reachable in this environment");
   }
   EXPECT_FALSE(results.empty());
   // getnext of sysLocation should return sysLocation.0
   EXPECT_TRUE(results[0].oid.find("sysLocation") != std::string::npos);
}

TEST_F(SnmpGetNextTest, TestTimeout) {
   std::vector<std::string> args = {
       "-v", "2c", "-c", "public",          "-t",
       "1",  "-r", "0",  "127.0.0.1:11162", "SNMPv2-MIB::sysLocation.0"};

   EXPECT_THROW(
       {
          try {
             auto results = snmpgetnext(args, "testing_timeout");
          } catch (TimeoutErrorBase const& e) {
             std::string error_msg(e.what());
             EXPECT_TRUE(error_msg.find("Timeout") != std::string::npos);
             EXPECT_TRUE(error_msg.find("127.0.0.1") != std::string::npos);
             throw;
          }
       },
       TimeoutErrorBase);
}

TEST_F(SnmpGetNextTest, TestDontFixPdusRepeatedAndAlternatingCallsDoNotToggleOrLeak) {
   std::vector<std::string> with_cf = {"-v", "2c", "-c", "public", "-Cf", "localhost:11161"};
   std::vector<std::string> without_cf = {"-v", "2c", "-c", "public", "localhost:11161"};

   // First call with -Cf sets NETSNMP_DS_APP_DONT_FIX_PDUS (index 0) to 1
   EXPECT_THROW(snmpgetnext(with_cf, "testing_cf_1"), GenericErrorBase);
   EXPECT_EQ(netsnmp_ds_get_boolean(NETSNMP_DS_APPLICATION_ID, 0), 1);

   // Second call with -Cf must reset before parsing and stay 1 (not toggle back to 0)
   EXPECT_THROW(snmpgetnext(with_cf, "testing_cf_2"), GenericErrorBase);
   EXPECT_EQ(netsnmp_ds_get_boolean(NETSNMP_DS_APPLICATION_ID, 0), 1);

   // Subsequent call without -Cf must reset to 0 (not inherit previous session flag)
   EXPECT_THROW(snmpgetnext(without_cf, "testing_cf_default"), GenericErrorBase);
   EXPECT_EQ(netsnmp_ds_get_boolean(NETSNMP_DS_APPLICATION_ID, 0), 0);
}
