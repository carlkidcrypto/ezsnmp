#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "exceptionsbase.h"
#include "snmpdelta.h"

TEST(SnmpDeltaTest, RejectsMissingOidsAndInvalidOptions) {
   snmpdelta_usage();

   EXPECT_THROW(snmpdelta({"-v", "2c", "-c", "public", "localhost:11161"}, "test_snmpdelta"),
                ParseErrorBase);
   EXPECT_THROW(snmpdelta({"-v", "2c", "-c", "public", "-Cx", "localhost:11161", "sysUpTime.0"},
                          "test_snmpdelta"),
                ParseErrorBase);
   EXPECT_THROW(
       snmpdelta({"-v", "2c", "-c", "public", "-Cp", "0", "localhost:11161", "sysUpTime.0"},
                 "test_snmpdelta"),
       ParseErrorBase);
   EXPECT_THROW(
       snmpdelta({"-v", "2c", "-c", "public", "-Cc", "0", "localhost:11161", "sysUpTime.0"},
                 "test_snmpdelta"),
       ParseErrorBase);
   EXPECT_THROW(
       snmpdelta({"-v", "2c", "-c", "public", "-Cv", "abc", "localhost:11161", "sysUpTime.0"},
                 "test_snmpdelta"),
       ParseErrorBase);
   EXPECT_THROW(snmpdelta({"-v", "2c", "-c", "public", "-CF", "nonexistent_oids_file.txt",
                           "localhost:11161"},
                          "test_snmpdelta"),
                ParseErrorBase);
   EXPECT_THROW(
       snmpdelta({"-v", "2c", "-c", "public", "localhost:11161", "NONEXISTENT-MIB::noSuchOid.0"},
                 "test_snmpdelta"),
       UnknownObjectIDErrorBase);
}

TEST(SnmpDeltaTest, CollectsBoundedDeltasAgainstLiveSnmpd) {
   // Default 1-sample delta with timestamps, max, sum, and custom sum label
   auto lines = snmpdelta({"-v",
                           "2c",
                           "-c",
                           "public",
                           "-r",
                           "0",
                           "-t",
                           "2",
                           "-Cp",
                           "1",
                           "-Cc",
                           "1",
                           "-Cs",
                           "-Ck",
                           "-Cm",
                           "-CS",
                           "-CL",
                           "Total",
                           "localhost:11161",
                           "sysUpTime.0"},
                          "test_snmpdelta_live");
   ASSERT_EQ(lines.size(), 2U);
   EXPECT_NE(lines[0].find("sysUpTime"), std::string::npos);
   EXPECT_NE(lines[0].find("/1 sec:"), std::string::npos);
   EXPECT_NE(lines[0].find("(Max:"), std::string::npos);
   EXPECT_NE(lines[1].find("Total"), std::string::npos);

   // Agent-time rate (-Ct) and tabular format (-CT) + OID config file (-CF)
   namespace fs = std::filesystem;
   fs::path const cfg_file = fs::current_path() / "ezsnmp_test_delta_oids.txt";
   {
      std::ofstream ofs(cfg_file);
      ofs << "# Comment line\n\nsysUpTime.0\n";
   }
   auto tab_lines = snmpdelta({"-v",
                               "2c",
                               "-c",
                               "public",
                               "-r",
                               "0",
                               "-t",
                               "2",
                               "-Cp",
                               "1",
                               "-Cc",
                               "1",
                               "-Ct",
                               "-CT",
                               "-Cs",
                               "-Cf",
                               "-Cv",
                               "10",
                               "-CF",
                               cfg_file.string(),
                               "localhost:11161"},
                              "test_snmpdelta_tab");
   fs::remove(cfg_file);
   ASSERT_EQ(tab_lines.size(), 2U);
   EXPECT_NE(tab_lines[0].find("localhost:11161"), std::string::npos);
   EXPECT_NE(tab_lines[0].find("sysUpTime"), std::string::npos);
   EXPECT_NE(tab_lines[1].find("\t"), std::string::npos);
}
