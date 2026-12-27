#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "exceptionsbase.h"
#include "snmpvacm.h"

TEST(SnmpVacmTest, RejectsInvalidArgumentsAndUnknownCommands) {
   EXPECT_THROW(snmpvacm({"-v", "2c", "-c", "public", "localhost:11161"}, "test_vacm"),
                ParseErrorBase);
   EXPECT_THROW(
       snmpvacm({"-v", "2c", "-c", "public", "localhost:11161", "unknownCmd"}, "test_vacm"),
       ParseErrorBase);
   EXPECT_THROW(
       snmpvacm({"-v", "2c", "-c", "public", "-Cx", "localhost:11161", "createView", "v", ".1.3"},
                "test_vacm"),
       ParseErrorBase);
   EXPECT_THROW(snmpvacm({"-v", "2c", "-c", "public", "localhost:11161", "createView", "onlyone"},
                         "test_vacm"),
                ParseErrorBase);
   EXPECT_THROW(snmpvacm({"-v", "2c", "-c", "public", "localhost:11161", "deleteView", "onlyone"},
                         "test_vacm"),
                ParseErrorBase);
   EXPECT_THROW(snmpvacm({"-v", "2c", "-c", "public", "localhost:11161", "createView", "v",
                          ".1.3.6.1", "nothex"},
                         "test_vacm"),
                ParseErrorBase);
   EXPECT_THROW(snmpvacm({"-v", "2c", "-c", "public", "localhost:11161", "createSec2Group", "abc",
                          "sec", "grp"},
                         "test_vacm"),
                ParseErrorBase);
   EXPECT_THROW(
       snmpvacm({"-v", "2c", "-c", "public", "localhost:11161", "deleteSec2Group", "abc", "sec"},
                "test_vacm"),
       ParseErrorBase);
   EXPECT_THROW(snmpvacm({"-v", "2c", "-c", "public", "localhost:11161", "createAccess", "grp",
                          "abc", "1", "1", "r", "w", "n"},
                         "test_vacm"),
                ParseErrorBase);
   EXPECT_THROW(
       snmpvacm({"-v", "2c", "-c", "public", "localhost:11161", "deleteAccess", "grp", "3", "abc"},
                "test_vacm"),
       ParseErrorBase);
   EXPECT_THROW(snmpvacm({"-v", "2c", "-c", "public", "localhost:11161", "createAuth", "grp", "3",
                          "1", "read", "abc", "v"},
                         "test_vacm"),
                ParseErrorBase);
   EXPECT_THROW(snmpvacm({"-v", "2c", "-c", "public", "localhost:11161", "deleteAuth", "grp", "abc",
                          "1", "read"},
                         "test_vacm"),
                ParseErrorBase);
}

TEST(SnmpVacmTest, RejectsInvalidSubtreeOid) {
   EXPECT_THROW(snmpvacm({"-v", "2c", "-c", "public", "localhost:11161", "createView", "testview",
                          "NONEXISTENT-MIB::definitelyNotAnOid"},
                         "test_vacm"),
                UnknownObjectIDErrorBase);
}

TEST(SnmpVacmTest, CreateAndDeleteViewAgainstLiveSnmpdOrPacketError) {
   // Exercise full createView + -Ce + deleteView PDU construction against localhost:11161.
   // Depending on snmpd VACM write permissions, either succeeds or returns a clean PacketErrorBase.
   try {
      auto created =
          snmpvacm({"-v", "2c", "-c", "public", "-r", "0", "-t", "1", "-Ce", "localhost:11161",
                    "createView", "ezsnmp_test_view", ".1.3.6.1.2.1", "ff:a0"},
                   "test_vacm_live");
      ASSERT_EQ(created.size(), 1U);
      EXPECT_EQ(created[0], "View successfully created.");

      auto deleted = snmpvacm({"-v", "2c", "-c", "public", "-r", "0", "-t", "1", "localhost:11161",
                               "deleteView", "ezsnmp_test_view", ".1.3.6.1.2.1"},
                              "test_vacm_live");
      ASSERT_EQ(deleted.size(), 1U);
      EXPECT_EQ(deleted[0], "View successfully deleted.");
   } catch (PacketErrorBase const &e) {
      EXPECT_NE(std::string(e.what()).find("Error in packet"), std::string::npos);
   } catch (TimeoutErrorBase const &) {
      GTEST_SKIP() << "Local snmpd not reachable on localhost:11161";
   }
}

TEST(SnmpVacmTest, ExercisesAllVacmCommandsAndOidBuilders) {
   std::vector<std::vector<std::string>> const commands = {
       {"-v", "2c", "-c", "public", "-r", "0", "-t", "1", "localhost:11161", "createView",
        "ez_view_nomask", ".1.3.6.1.2.1"},
       {"-v", "2c", "-c", "public", "-r", "0", "-t", "1", "localhost:11161", "createSec2Group", "3",
        "ez_sec_user", "ez_sec_grp"},
       {"-v", "2c", "-c", "public", "-r", "0", "-t", "1", "localhost:11161", "deleteSec2Group", "3",
        "ez_sec_user"},
       {"-v", "2c", "-c", "public", "-r", "0", "-t", "1", "localhost:11161", "createAccess",
        "ez_sec_grp", "3", "1", "1", "all", "none", "none"},
       {"-v", "2c", "-c", "public", "-r", "0", "-t", "1", "localhost:11161", "createAccess",
        "ez_sec_grp", "ctx", "3", "1", "2", "all", "none", "none"},
       {"-v", "2c", "-c", "public", "-r", "0", "-t", "1", "localhost:11161", "deleteAccess",
        "ez_sec_grp", "3", "1"},
       {"-v", "2c", "-c", "public", "-r", "0", "-t", "1", "localhost:11161", "deleteAccess",
        "ez_sec_grp", "ctx", "3", "1"},
       {"-v", "2c", "-c", "public", "-r", "0", "-t", "1", "localhost:11161", "createAuth",
        "ez_sec_grp", "3", "1", "read", "1", "all"},
       {"-v", "2c", "-c", "public", "-r", "0", "-t", "1", "localhost:11161", "createAuth",
        "ez_sec_grp", "ctx", "3", "1", "read", "2", "all"},
       {"-v", "2c", "-c", "public", "-r", "0", "-t", "1", "localhost:11161", "deleteAuth",
        "ez_sec_grp", "3", "1", "read"},
       {"-v", "2c", "-c", "public", "-r", "0", "-t", "1", "localhost:11161", "deleteAuth",
        "ez_sec_grp", "ctx", "3", "1", "read"},
   };

   for (auto const &cmd : commands) {
      try {
         auto res = snmpvacm(cmd, "test_vacm_all");
         EXPECT_EQ(res.size(), 1U);
      } catch (PacketErrorBase const &e) {
         EXPECT_NE(std::string(e.what()).find("Error in packet"), std::string::npos);
      } catch (TimeoutErrorBase const &) {
         GTEST_SKIP() << "Local snmpd not reachable on localhost:11161";
      }
   }
}

TEST(SnmpVacmTest, RejectsMissingArgsForEveryCommand) {
   std::vector<std::vector<std::string>> const bad_cmds = {
       {"-v", "2c", "-c", "public", "localhost:11161", "createSec2Group", "3"},
       {"-v", "2c", "-c", "public", "localhost:11161", "deleteSec2Group", "3"},
       {"-v", "2c", "-c", "public", "localhost:11161", "createAccess", "grp"},
       {"-v", "2c", "-c", "public", "localhost:11161", "deleteAccess", "grp"},
       {"-v", "2c", "-c", "public", "localhost:11161", "createAuth", "grp"},
       {"-v", "2c", "-c", "public", "localhost:11161", "deleteAuth", "grp"},
   };
   for (auto const &cmd : bad_cmds) {
      EXPECT_THROW(snmpvacm(cmd, "test_vacm_bad"), ParseErrorBase);
   }
}

TEST(SnmpVacmTest, CoversUsageParseExitsOidOverflowAndMaskLength) {
   snmpvacm_usage();

   // NETSNMP_PARSE_ARGS_ERROR (-v 999) and NETSNMP_PARSE_ARGS_ERROR_USAGE (-h)
   EXPECT_THROW(snmpvacm({"-v", "999", "localhost:11161", "deleteView", "v", ".1.3"}, "test_vacm"),
                ParseErrorBase);
   EXPECT_THROW(snmpvacm({"-h"}, "test_vacm"), ParseErrorBase);
   // NETSNMP_PARSE_ARGS_SUCCESS_EXIT (-V)
   EXPECT_THROW(snmpvacm({"-V"}, "test_vacm"), ParseErrorBase);

   // MAX_OID_LEN overflow checks across all 4 OID builders
   std::string const huge(200, 'a');
   EXPECT_THROW(
       snmpvacm({"-v", "2c", "-c", "public", "localhost:11161", "createView", huge, ".1.3.6.1"},
                "test_vacm"),
       ParseErrorBase);
   EXPECT_THROW(snmpvacm({"-v", "2c", "-c", "public", "localhost:11161", "createSec2Group", "3",
                          huge, "grp"},
                         "test_vacm"),
                ParseErrorBase);
   EXPECT_THROW(snmpvacm({"-v", "2c", "-c", "public", "localhost:11161", "createAccess", huge, "3",
                          "1", "1", "r", "w", "n"},
                         "test_vacm"),
                ParseErrorBase);
   EXPECT_THROW(snmpvacm({"-v", "2c", "-c", "public", "localhost:11161", "createAuth", huge, "3",
                          "1", "read", "1", "v"},
                         "test_vacm"),
                ParseErrorBase);

   // Overlong view mask (>128 bytes)
   std::string long_mask;
   for (int i = 0; i < 140; ++i) {
      if (i > 0) {
         long_mask += ":";
      }
      long_mask += "ff";
   }
   EXPECT_THROW(snmpvacm({"-v", "2c", "-c", "public", "localhost:11161", "createView", "v",
                          ".1.3.6.1", long_mask},
                         "test_vacm"),
                ParseErrorBase);

   // Timeout path against closed local port
   EXPECT_THROW(snmpvacm({"-v", "2c", "-c", "public", "-r", "0", "-t", "1", "127.0.0.1:11199",
                          "deleteView", "v", ".1.3.6.1"},
                         "test_vacm"),
                TimeoutErrorBase);
}
