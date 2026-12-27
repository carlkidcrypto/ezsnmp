#include <gtest/gtest.h>
#include <sys/stat.h>

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

#include "encode_keychange.h"
#include "exceptionsbase.h"

namespace {

bool is_hex_string(std::string const &s) {
   return !s.empty() && (s.size() % 2 == 0) &&
          std::all_of(s.begin(), s.end(), [](unsigned char c) { return std::isxdigit(c) != 0; });
}

} // namespace

TEST(EncodeKeychangeTest, GeneratesValidSha1KeyChangeWithHexEngineId) {
   auto out = encode_keychange({"-t", "sha1", "-E", "0x80001f888001020304", "-O",
                                "old_passphrase_1", "-N", "new_passphrase_2"},
                               "test_encode_keychange");
   ASSERT_EQ(out.size(), 1U);
   // SHA-1 produces 20-byte random + 20-byte delta = 40 bytes = 80 hex chars
   EXPECT_EQ(out[0].size(), 80U);
   EXPECT_TRUE(is_hex_string(out[0]));
}

TEST(EncodeKeychangeTest, GeneratesValidMd5AndVerboseOutput) {
   auto out = encode_keychange({"-t", "md5", "-v", "-E", "text_engine_id", "-O", "old_passphrase_1",
                                "-N", "new_passphrase_2"},
                               "test_encode_keychange_verbose");
   ASSERT_EQ(out.size(), 2U);
   EXPECT_NE(out[0].find("Hash:"), std::string::npos);
   EXPECT_NE(out[1].find("KeyChange string:"), std::string::npos);
}

TEST(EncodeKeychangeTest, RejectsMissingOrInvalidArguments) {
   EXPECT_THROW(encode_keychange({}, "test_ek"), ParseErrorBase);
   EXPECT_THROW(encode_keychange({"-t"}, "test_ek"), ParseErrorBase);
   EXPECT_THROW(
       encode_keychange({"-t", "invalid_algo", "-O", "old_passphrase_1", "-N", "new_passphrase_2"},
                        "test_ek"),
       ParseErrorBase);
   EXPECT_THROW(
       encode_keychange({"-t", "sha1", "-O", "short", "-N", "new_passphrase_2"}, "test_ek"),
       ParseErrorBase);
   EXPECT_THROW(
       encode_keychange({"-t", "sha1", "-O", "old_passphrase_1", "-N", "short"}, "test_ek"),
       ParseErrorBase);
   EXPECT_THROW(encode_keychange({"-t", "sha1", "-f"}, "test_ek"), ParseErrorBase);
   EXPECT_THROW(encode_keychange({"-h"}, "test_ek"), ParseErrorBase);
   EXPECT_THROW(encode_keychange({"-Z"}, "test_ek"), ParseErrorBase);
   EXPECT_THROW(encode_keychange({"unexpected"}, "test_ek"), ParseErrorBase);
   EXPECT_THROW(encode_keychange(
                    {"-t", "sha1", "-E", "0x", "-O", "old_passphrase_1", "-N", "new_passphrase_2"},
                    "test_ek"),
                ParseErrorBase);
   EXPECT_THROW(encode_keychange({"-t", "sha1", "-E", "0xZZZZ", "-O", "old_passphrase_1", "-N",
                                  "new_passphrase_2"},
                                 "test_ek"),
                ParseErrorBase);
   EXPECT_THROW(encode_keychange({"-t", "sha1", "-O", "old_passphrase_1"}, "test_ek"),
                ParseErrorBase);
   EXPECT_THROW(encode_keychange({"-t", "sha1", "-N", "new_passphrase_2"}, "test_ek"),
                ParseErrorBase);
}

TEST(EncodeKeychangeTest, SupportsSha2TransformVariantsAndFlags) {
   struct AlgoExpectation {
      char const *name;
      size_t expected_hex_len;
   };
   AlgoExpectation const cases[] = {
       {"sha", 80U}, {"sha224", 112U}, {"sha256", 128U}, {"sha384", 192U}, {"sha512", 256U},
   };
   for (auto const &c : cases) {
      auto out = encode_keychange({"-t", c.name, "-P", "-E", "0x80001f888001020304", "-O",
                                   "old_passphrase_1", "-N", "new_passphrase_2"},
                                  "test_encode_keychange_variants");
      ASSERT_EQ(out.size(), 1U) << "algo=" << c.name;
      EXPECT_EQ(out[0].size(), c.expected_hex_len) << "algo=" << c.name;
      EXPECT_TRUE(is_hex_string(out[0])) << "algo=" << c.name;
   }
}

TEST(EncodeKeychangeTest, ConcurrentInvocationsAreThreadSafe) {
   std::vector<std::thread> threads;
   std::vector<std::string> outputs(4);
   for (size_t i = 0; i < 4; ++i) {
      threads.emplace_back([i, &outputs]() {
         auto res = encode_keychange({"-t", "sha1", "-E", "0x80001f888001020304", "-O",
                                      "old_passphrase_1", "-N", "new_passphrase_2"},
                                     "test_ek_thread_" + std::to_string(i));
         if (!res.empty()) {
            outputs[i] = res[0];
         }
      });
   }
   for (auto &t : threads) {
      t.join();
   }
   for (auto const &hex : outputs) {
      EXPECT_EQ(hex.size(), 80U);
      EXPECT_TRUE(is_hex_string(hex));
   }
}

TEST(EncodeKeychangeTest, SupportsAttachedFlagsDebugVersionUsageAndPassphraseFile) {
   encode_keychange_usage();

   // Attached flag value (-tsha1), -D, -V
   auto out = encode_keychange({"-tsha1", "-Dnone", "-V", "-E", "0x80001f888001020304",
                                "-Oold_passphrase_1", "-Nnew_passphrase_2"},
                               "test_ek_attached");
   ASSERT_EQ(out.size(), 1U);
   EXPECT_EQ(out[0].size(), 80U);

   // Passphrase file (-f) handling via private working directory under current_path()
   namespace fs = std::filesystem;
   char const *orig_home = std::getenv("HOME");
   std::string const saved_home = orig_home ? orig_home : "";
   fs::path const tmp_home = fs::current_path() / "ezsnmp_test_ek_home";
   fs::remove_all(tmp_home);
   fs::create_directories(tmp_home);
   chmod(tmp_home.c_str(), 0700);
   setenv("HOME", tmp_home.c_str(), 1);

   // Missing .snmp directory (default reads $HOME/.snmp/passphrase.ek when -O/-N omitted)
   EXPECT_THROW(encode_keychange({"-t", "sha1", "-E", "0x80001f8880"}, "test_ek_f1"),
                ParseErrorBase);

   // .snmp exists with 0700, but passphrase.ek missing
   fs::path const snmp_dir = tmp_home / ".snmp";
   fs::create_directories(snmp_dir);
   chmod(snmp_dir.c_str(), 0700);
   EXPECT_THROW(encode_keychange({"-t", "sha1", "-E", "0x80001f8880"}, "test_ek_f2"),
                ParseErrorBase);

   // passphrase.ek world-readable -> rejected
   fs::path const ek_file = snmp_dir / "passphrase.ek";
   {
      std::ofstream ofs(ek_file);
      ofs << "old_passphrase_1\nnew_passphrase_2\n";
   }
   chmod(ek_file.c_str(), 0644);
   EXPECT_THROW(encode_keychange({"-t", "sha1", "-E", "0x80001f8880"}, "test_ek_f3"),
                ParseErrorBase);

   // passphrase.ek 0600 -> succeeds
   chmod(ek_file.c_str(), 0600);
   auto file_out = encode_keychange({"-t", "sha1", "-E", "0x80001f8880"}, "test_ek_f4");
   ASSERT_EQ(file_out.size(), 1U);
   EXPECT_EQ(file_out[0].size(), 80U);

   // Restore HOME and clean up
   if (!saved_home.empty()) {
      setenv("HOME", saved_home.c_str(), 1);
   }
   fs::remove_all(tmp_home);
}
