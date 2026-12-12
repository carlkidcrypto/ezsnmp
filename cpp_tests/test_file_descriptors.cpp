#include <gtest/gtest.h>

#include <map>
#include <string>
#include <vector>

#if defined(_WIN32)
#include <windows.h>
#else
#include <dirent.h>
#endif

#include "exceptionsbase.h"
#include "sessionbase.h"
#include "snmpbulkget.h"
#include "snmpbulkwalk.h"
#include "snmpdf.h"
#include "snmpget.h"
#include "snmpgetnext.h"
#include "snmpstatus.h"
#include "snmptable.h"
#include "snmptranslate.h"
#include "snmpwalk.h"

namespace {

int count_open_fds() {
#if defined(_WIN32)
   DWORD count = 0;
   if (!GetProcessHandleCount(GetCurrentProcess(), &count)) {
      return -1;
   }
   return static_cast<int>(count);
#else
#if defined(__APPLE__)
   char const *fd_dir = "/dev/fd";
#else
   char const *fd_dir = "/proc/self/fd";
#endif
   DIR *dir = opendir(fd_dir);
   if (dir == nullptr) {
      return -1;
   }
   int count = 0;
   while (struct dirent *entry = readdir(dir)) {
      if (entry->d_name[0] == '.') {
         continue;
      }
      ++count;
   }
   closedir(dir);
   // Subtract 1 for the directory stream FD opened by opendir() above.
   return count > 0 ? count - 1 : 0;
#endif
}

template <typename Fn>
void assert_no_fd_leak(char const *label, Fn &&fn, int iterations = 15) {
   // 1-call warmup to settle one-time Net-SNMP / MIB / Winsock initialization.
   fn();
   int const before = count_open_fds();
   ASSERT_GE(before, 0) << "Unable to measure open FDs/handles for " << label;

   for (int i = 0; i < iterations; ++i) {
      fn();
   }

   int const after = count_open_fds();
   ASSERT_GE(after, 0) << "Unable to measure open FDs/handles after " << label;
   EXPECT_LE(after, before) << "FD/handle leak in " << label << ": before=" << before
                            << " after=" << after;
}

bool is_live_snmpd_available() {
   try {
      auto res = snmpget({"-v", "2c", "-c", "public", "-r", "0", "-t", "1", "localhost:11161",
                          "1.3.6.1.2.1.1.1.0"},
                         "ezsnmp_fd_probe");
      return !res.empty();
   } catch (...) {
      return false;
   }
}

} // namespace

TEST(FileDescriptorLeakTest, SessionBaseParseErrorNoFdLeak) {
   assert_no_fd_leak("SessionBase ParseError", []() {
      SessionBase sb(std::map<std::string, std::string>{{"hostname", "127.0.0.1"},
                                                        {"port_number", "11161"},
                                                        {"version", "999"},
                                                        {"community", "public"}});
      try {
         sb.get(std::string("1.3.6.1.2.1.1.1.0"));
      } catch (ParseErrorBase const &) {
         // Expected on invalid SNMP version
      }
      sb._close();
   });
}

TEST(FileDescriptorLeakTest, SnmpgetParseErrorNoFdLeak) {
   assert_no_fd_leak("snmpget ParseError", []() {
      try {
         snmpget({"-v", "999", "127.0.0.1", "1.3.6.1.2.1.1.1.0"}, "ezsnmp_fd_parse_err");
      } catch (ParseErrorBase const &) {
         // Expected on invalid SNMP version
      }
   });
}

TEST(FileDescriptorLeakTest, SnmptranslateNoFdLeak) {
   assert_no_fd_leak("snmptranslate", []() {
      auto out = snmptranslate({"-On", "1.3.6.1.2.1.1.1.0"}, "ezsnmp_fd_translate");
      EXPECT_FALSE(out.empty());
   });
}

TEST(FileDescriptorLeakTest, LiveSessionBaseAndSnmpAppsNoFdLeak) {
   if (!is_live_snmpd_available()) {
      return;
   }

   std::vector<std::string> const base_args = {"-v", "2c", "-c", "public", "localhost:11161"};

   assert_no_fd_leak(
       "SessionBase::get (with _close)",
       []() {
          SessionBase sb(std::map<std::string, std::string>{{"hostname", "localhost"},
                                                            {"port_number", "11161"},
                                                            {"version", "2c"},
                                                            {"community", "public"}});
          auto res = sb.get(std::string("sysDescr.0"));
          EXPECT_FALSE(res.empty());
          sb._close();
       },
       10);

   assert_no_fd_leak(
       "SessionBase::get (no _close)",
       []() {
          SessionBase sb(std::map<std::string, std::string>{{"hostname", "localhost"},
                                                            {"port_number", "11161"},
                                                            {"version", "2c"},
                                                            {"community", "public"}});
          auto res = sb.get(std::string("sysDescr.0"));
          EXPECT_FALSE(res.empty());
       },
       10);

   assert_no_fd_leak(
       "SessionBase::walk",
       []() {
          SessionBase sb(std::map<std::string, std::string>{{"hostname", "localhost"},
                                                            {"port_number", "11161"},
                                                            {"version", "2c"},
                                                            {"community", "public"}});
          auto res = sb.walk("system");
          EXPECT_FALSE(res.empty());
          sb._close();
       },
       10);

   assert_no_fd_leak(
       "SessionBase::bulk_walk",
       []() {
          SessionBase sb(std::map<std::string, std::string>{{"hostname", "localhost"},
                                                            {"port_number", "11161"},
                                                            {"version", "2c"},
                                                            {"community", "public"}});
          auto res = sb.bulk_walk(std::string("system"));
          EXPECT_FALSE(res.empty());
          sb._close();
       },
       10);

   assert_no_fd_leak(
       "snmpget",
       [&]() {
          auto args = base_args;
          args.push_back("sysDescr.0");
          EXPECT_FALSE(snmpget(args, "ezsnmp_fd_get").empty());
       },
       10);

   assert_no_fd_leak(
       "snmpgetnext",
       [&]() {
          auto args = base_args;
          args.push_back("sysDescr.0");
          EXPECT_FALSE(snmpgetnext(args, "ezsnmp_fd_getnext").empty());
       },
       10);

   assert_no_fd_leak(
       "snmpwalk",
       [&]() {
          auto args = base_args;
          args.push_back("system");
          EXPECT_FALSE(snmpwalk(args, "ezsnmp_fd_walk").empty());
       },
       10);

   assert_no_fd_leak(
       "snmpbulkget",
       [&]() {
          auto args = base_args;
          args.push_back("sysDescr.0");
          EXPECT_FALSE(snmpbulkget(args, "ezsnmp_fd_bulkget").empty());
       },
       10);

   assert_no_fd_leak(
       "snmpbulkwalk",
       [&]() {
          auto args = base_args;
          args.push_back("system");
          EXPECT_FALSE(snmpbulkwalk(args, "ezsnmp_fd_bulkwalk").empty());
       },
       10);

   assert_no_fd_leak(
       "snmpstatus", [&]() { EXPECT_FALSE(snmpstatus(base_args, "ezsnmp_fd_status").empty()); },
       10);

   assert_no_fd_leak(
       "snmptable",
       [&]() {
          auto args = base_args;
          args.push_back("sysORTable");
          EXPECT_FALSE(snmptable(args, "ezsnmp_fd_table").empty());
       },
       10);

   assert_no_fd_leak(
       "snmpdf", [&]() { EXPECT_FALSE(snmpdf(base_args, "ezsnmp_fd_df").empty()); }, 10);
}
