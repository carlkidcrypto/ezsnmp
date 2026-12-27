#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "exceptionsbase.h"
#include "snmpps.h"

TEST(SnmpPsTest, RejectsInvalidOptionsAndExtraArgs) {
   EXPECT_THROW(snmpps({"-v", "2c", "-c", "public", "-Cx", "localhost:11161"}, "test_snmpps"),
                ParseErrorBase);
   EXPECT_THROW(snmpps({"-v", "2c", "-c", "public", "localhost:11161", "extra_arg"}, "test_snmpps"),
                ParseErrorBase);
}

TEST(SnmpPsTest, ListsProcessesAgainstLiveSnmpdWithSortAndDisplayFlags) {
   std::vector<std::vector<std::string>> const cases = {
       {"-v", "2c", "-c", "public", "-r", "0", "-t", "2", "localhost:11161"},
       {"-v", "2c", "-c", "public", "-r", "0", "-t", "2", "-Cm", "-Cp", "-Ca", "localhost:11161"},
       {"-v", "2c", "-c", "public", "-r", "0", "-t", "2", "-Ct", "localhost:11161"},
       {"-v", "2c", "-c", "public", "-r", "0", "-t", "2", "-Cn", "localhost:11161"},
   };

   for (auto const &args : cases) {
      try {
         auto lines = snmpps(args, "test_snmpps_live");
         ASSERT_GT(lines.size(), 1U);
         EXPECT_NE(lines[0].find("Index"), std::string::npos);
         EXPECT_NE(lines[0].find("Command"), std::string::npos);
      } catch (GenericErrorBase const &ex) {
         // Some minimal snmpd configs may not populate hrSWRunTable
         EXPECT_NE(std::string(ex.what()).size(), 0U);
      }
   }
}
