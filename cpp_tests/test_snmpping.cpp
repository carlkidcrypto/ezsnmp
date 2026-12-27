#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "exceptionsbase.h"
#include "snmpping.h"

TEST(SnmpPingTest, MissingDestinationThrowsParseError) {
   std::vector<std::string> args = {"-v", "2c", "-c", "public", "localhost:11161"};
   EXPECT_THROW(snmpping(args, "test_snmpping"), ParseErrorBase);
}

TEST(SnmpPingTest, InvalidOptionFlagsThrowParseError) {
   // Unknown -C flag
   EXPECT_THROW(snmpping({"-v", "2c", "-c", "public", "-Cx", "localhost:11161", "127.0.0.1"},
                         "test_snmpping"),
                ParseErrorBase);

   // Out-of-range -Cc count (0 and 16)
   EXPECT_THROW(snmpping({"-v", "2c", "-c", "public", "-Cc0", "localhost:11161", "127.0.0.1"},
                         "test_snmpping"),
                ParseErrorBase);
   EXPECT_THROW(snmpping({"-v", "2c", "-c", "public", "-Cc16", "localhost:11161", "127.0.0.1"},
                         "test_snmpping"),
                ParseErrorBase);

   // Out-of-range -Cs size (70000)
   EXPECT_THROW(snmpping({"-v", "2c", "-c", "public", "-Cs70000", "localhost:11161", "127.0.0.1"},
                         "test_snmpping"),
                ParseErrorBase);
}

TEST(SnmpPingTest, UnresolvableDestinationThrowsGenericError) {
   std::vector<std::string> args = {
       "-v", "2c", "-c", "public", "-Cc1", "localhost:11161", "nonexistent.invalid.test.tld"};
   EXPECT_THROW(snmpping(args, "test_snmpping"), GenericErrorBase);
}

TEST(SnmpPingTest, LiveDaemonRejectsOrCompletesCleanly) {
   std::vector<std::string> args = {"-v", "2c",   "-c",    "public",          "-r",       "0", "-t",
                                    "1",  "-Cc1", "-Cs32", "localhost:11161", "127.0.0.1"};
   try {
      auto lines = snmpping(args, "test_snmpping");
      EXPECT_FALSE(lines.empty());
   } catch (GenericErrorBase const &ex) {
      // Expected when local snmpd does not implement writable DISMAN-PING-MIB
      EXPECT_NE(std::string(ex.what()).size(), 0U);
   }
}
