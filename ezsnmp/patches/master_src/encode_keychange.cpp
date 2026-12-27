/* straight copy from https://github.com/net-snmp/net-snmp/tree/master/apps */
/*
 * encode_keychange.c
 *
 * Collect information to build a KeyChange encoding, per the textual
 * convention given in RFC 2274 / RFC 3414, Section 5.
 */

#include <ctype.h>
#include <net-snmp/net-snmp-config.h>
#include <net-snmp/net-snmp-includes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#ifdef HAVE_UNISTD_H
#include <unistd.h>
#endif
#ifdef HAVE_NETINET_IN_H
#include <netinet/in.h>
#endif

#include <algorithm>
#include <cctype>
#include <cstring>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "encode_keychange.h"
#include "exceptionsbase.h"
#include "helpers.h"
#include "thread_safety.h"

namespace {

constexpr char const *kPassphraseDir = ".snmp";
constexpr char const *kPassphraseFile = "passphrase.ek";

void secure_zero(void *ptr, size_t len) noexcept {
   if (ptr != nullptr && len > 0) {
      unsigned char volatile *p = static_cast<unsigned char volatile *>(ptr);
      while (len-- > 0) {
         *p++ = 0;
      }
   }
}

void secure_zero_string(std::string &s) noexcept {
   if (!s.empty()) {
      secure_zero(&s[0], s.size());
      s.clear();
   }
}

struct SnmpMallocDeleter {
   void operator()(void *p) const noexcept {
      if (p != nullptr) {
         free(p);
      }
   }
};

struct FileCloser {
   void operator()(FILE *fp) const noexcept {
      if (fp != nullptr) {
         fclose(fp);
      }
   }
};

void read_passphrases_from_file(std::string &oldpass, std::string &newpass) {
   char const *homedir = netsnmp_gethomedir();
   if (homedir == nullptr || homedir[0] == '\0') {
      throw ParseErrorBase(
          "Both -O <old_passphrase> and -N <new_passphrase> are required when $HOME is unset.\n");
   }

   std::string dir_path = std::string(homedir) + "/" + kPassphraseDir;
   struct stat statbuf{};
   if (stat(dir_path.c_str(), &statbuf) < 0) {
      throw ParseErrorBase("Cannot access directory \"" + dir_path +
                           "\". Provide passphrases with -O and -N.\n");
   }
#ifndef _WIN32
   if (statbuf.st_mode & (S_IRWXG | S_IRWXO)) {
      throw ParseErrorBase("Directory \"" + dir_path + "\" is accessible by group or world.\n");
   }
#endif

   std::string file_path = dir_path + "/" + kPassphraseFile;
   if (stat(file_path.c_str(), &statbuf) < 0) {
      throw ParseErrorBase("Cannot access file \"" + file_path +
                           "\". Provide passphrases with -O and -N.\n");
   }
#ifndef _WIN32
   if (statbuf.st_mode & (S_IRWXG | S_IRWXO)) {
      throw ParseErrorBase("File \"" + file_path + "\" is accessible by group or world.\n");
   }
#endif

   std::unique_ptr<FILE, FileCloser> fp(fopen(file_path.c_str(), "r"));
   if (!fp) {
      throw ParseErrorBase("Cannot open \"" + file_path + "\".\n");
   }

   char buf[SNMP_MAXBUF];
   auto strip_newline = [](char *line) -> std::string {
      size_t len = strlen(line);
      while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) {
         line[--len] = '\0';
      }
      return std::string(line, len);
   };

   if (fgets(buf, sizeof(buf), fp.get()) != nullptr && oldpass.empty()) {
      oldpass = strip_newline(buf);
   }
   if (fgets(buf, sizeof(buf), fp.get()) != nullptr && newpass.empty()) {
      newpass = strip_newline(buf);
   }
   secure_zero(buf, sizeof(buf));
}

} // namespace

void encode_keychange_usage(void) {
   fprintf(stderr,
           "Usage: encode_keychange [-fhPvV] -t (md5|sha1|sha224|sha256|sha384|sha512) "
           "[-O \"<old_passphrase>\"] [-N \"<new_passphrase>\"] [-E [0x]<engineID>]\n");
}

std::vector<std::string> encode_keychange(std::vector<std::string> const &args,
                                          std::string const &init_app_name) {
   netsnmp_thread_init(init_app_name);

   int forcepassphrase = 0;
   int verbose = 0;
   std::string engineid_input;
   bool has_engineid = false;
   std::string oldpass;
   std::string newpass;
   std::string transform_type_input;

   // Ensure sensitive strings are always zeroed on any exit path.
   struct PassphraseGuard {
      std::string &old_ref;
      std::string &new_ref;
      ~PassphraseGuard() noexcept {
         secure_zero_string(old_ref);
         secure_zero_string(new_ref);
      }
   } pass_guard{oldpass, newpass};

   for (size_t i = 0; i < args.size(); ++i) {
      std::string const &flag = args[i];
      if (flag.size() < 2 || flag[0] != '-') {
         throw ParseErrorBase("Unexpected argument: " + flag + "\n");
      }
      auto require_value = [&](char opt_char) -> std::string {
         if (flag.size() > 2) {
            return flag.substr(2);
         }
         if (i + 1 >= args.size()) {
            throw ParseErrorBase(std::string("Missing argument for option -") + opt_char + "\n");
         }
         return args[++i];
      };

      switch (flag[1]) {
         case 'D':
            break;
         case 'E':
            engineid_input = require_value('E');
            has_engineid = true;
            break;
         case 'f':
            forcepassphrase = 1;
            break;
         case 'N':
            newpass = require_value('N');
            break;
         case 'O':
            oldpass = require_value('O');
            break;
         case 'P':
            break;
         case 't':
            transform_type_input = require_value('t');
            break;
         case 'v':
            verbose = 1;
            break;
         case 'V':
            break;
         case 'h':
            throw ParseErrorBase(
                "Usage: encode_keychange [-fhPvV] -t (md5|sha1|sha224|sha256|sha384|sha512) "
                "[-O \"<old_passphrase>\"] [-N \"<new_passphrase>\"] [-E [0x]<engineID>]\n");
         default:
            throw ParseErrorBase("Unrecognized option: " + flag + "\n");
      }
   }

   if (forcepassphrase) {
      throw ParseErrorBase(
          "Interactive passphrase prompting (-f) is not supported in ezsnmp; "
          "provide passphrases via -O and -N.\n");
   }

   if (transform_type_input.empty()) {
      throw ParseErrorBase("The -t option is mandatory.\n");
   }

   if (oldpass.empty() || newpass.empty()) {
      read_passphrases_from_file(oldpass, newpass);
   }

   if (oldpass.empty() || newpass.empty()) {
      throw ParseErrorBase("Both old (-O) and new (-N) passphrases are required.\n");
   }

   if (oldpass.size() < USM_LENGTH_P_MIN) {
      throw ParseErrorBase("Old passphrase must be at least " + std::to_string(USM_LENGTH_P_MIN) +
                           " characters in length.\n");
   }
   if (newpass.size() < USM_LENGTH_P_MIN) {
      throw ParseErrorBase("New passphrase must be at least " + std::to_string(USM_LENGTH_P_MIN) +
                           " characters in length.\n");
   }

   std::vector<std::string> return_vector;

   u_char oldKu[SNMP_MAXBUF_SMALL];
   u_char newKu[SNMP_MAXBUF_SMALL];
   u_char oldkul[SNMP_MAXBUF_SMALL];
   u_char newkul[SNMP_MAXBUF_SMALL];
   u_char keychange[SNMP_MAXBUF_SMALL];
   size_t oldKu_len = sizeof(oldKu);
   size_t newKu_len = sizeof(newKu);
   size_t oldkul_len = sizeof(oldkul);
   size_t newkul_len = sizeof(newkul);
   size_t keychange_len = sizeof(keychange);

   struct KeyBufferGuard {
      u_char *a;
      size_t a_len;
      u_char *b;
      size_t b_len;
      u_char *c;
      size_t c_len;
      u_char *d;
      size_t d_len;
      u_char *e;
      size_t e_len;
      ~KeyBufferGuard() noexcept {
         secure_zero(a, a_len);
         secure_zero(b, b_len);
         secure_zero(c, c_len);
         secure_zero(d, d_len);
         secure_zero(e, e_len);
      }
   } key_guard{oldKu,          sizeof(oldKu), newKu,          sizeof(newKu), oldkul,
               sizeof(oldkul), newkul,        sizeof(newkul), keychange,     sizeof(keychange)};

   std::lock_guard<std::mutex> setup_lock(g_netsnmp_setup_mutex);
   std::lock_guard<std::mutex> mib_lock(g_netsnmp_mib_mutex);

   int auth_type = usm_lookup_auth_type(transform_type_input.c_str());
   size_t transform_type_len = 0;
   oid const *transform_type = sc_get_auth_oid(auth_type, &transform_type_len);
   if (transform_type == nullptr) {
      throw ParseErrorBase("Unrecognized hash transform: \"" + transform_type_input + "\".\n");
   }

   if (verbose) {
      char const *auth_name = sc_get_auth_name(auth_type);
      return_vector.push_back(std::string("Hash:\t\t") + (auth_name ? auth_name : ""));
   }

   std::unique_ptr<u_char, SnmpMallocDeleter> engineid_buf;
   size_t engineid_len = 0;

   if (has_engineid && engineid_input.size() >= 2 && engineid_input[0] == '0' &&
       (engineid_input[1] == 'x' || engineid_input[1] == 'X')) {
      std::string const hex_part = engineid_input.substr(2);
      if (hex_part.empty()) {
         throw ParseErrorBase("Invalid empty hex engineID: \"" + engineid_input + "\".\n");
      }
      u_char *raw_eid = nullptr;
      int parsed_len = hex_to_binary2(reinterpret_cast<u_char const *>(hex_part.c_str()),
                                      hex_part.size(), reinterpret_cast<char **>(&raw_eid));
      engineid_buf.reset(raw_eid);
      if (parsed_len <= 0 || !engineid_buf) {
         throw ParseErrorBase("Invalid hex engineID: \"" + engineid_input + "\".\n");
      }
      engineid_len = static_cast<size_t>(parsed_len);
   } else {
      u_char *raw_eid = nullptr;
      char const *text_eid = has_engineid ? engineid_input.c_str() : nullptr;
      ssize_t built_len = static_cast<ssize_t>(setup_engineID(&raw_eid, text_eid));
      engineid_buf.reset(raw_eid);
      if (built_len < 0 || !engineid_buf) {
         throw GenericErrorBase("Failed to construct SNMP engineID.\n");
      }
      engineid_len = static_cast<size_t>(built_len);
   }

   int rval = sc_init();
   if (rval != SNMPERR_SUCCESS) {
      throw GenericErrorBase("sc_init() failed with error code " + std::to_string(rval) + ".\n");
   }

   rval = generate_Ku(transform_type, static_cast<u_int>(transform_type_len),
                      reinterpret_cast<u_char const *>(oldpass.c_str()), oldpass.size(), oldKu,
                      &oldKu_len);
   if (rval != SNMPERR_SUCCESS) {
      throw GenericErrorBase("generate_Ku() failed for old passphrase.\n");
   }

   rval = generate_Ku(transform_type, static_cast<u_int>(transform_type_len),
                      reinterpret_cast<u_char const *>(newpass.c_str()), newpass.size(), newKu,
                      &newKu_len);
   if (rval != SNMPERR_SUCCESS) {
      throw GenericErrorBase("generate_Ku() failed for new passphrase.\n");
   }

   rval = generate_kul(transform_type, static_cast<u_int>(transform_type_len), engineid_buf.get(),
                       engineid_len, oldKu, oldKu_len, oldkul, &oldkul_len);
   if (rval != SNMPERR_SUCCESS) {
      throw GenericErrorBase("generate_kul() failed for old key.\n");
   }

   rval = generate_kul(transform_type, static_cast<u_int>(transform_type_len), engineid_buf.get(),
                       engineid_len, newKu, newKu_len, newkul, &newkul_len);
   if (rval != SNMPERR_SUCCESS) {
      throw GenericErrorBase("generate_kul() failed for new key.\n");
   }

   rval = ::encode_keychange(transform_type, static_cast<u_int>(transform_type_len), oldkul,
                             oldkul_len, newkul, newkul_len, keychange, &keychange_len);
   if (rval != SNMPERR_SUCCESS) {
      throw GenericErrorBase("encode_keychange() failed with error code " + std::to_string(rval) +
                             ".\n");
   }

   char *raw_hex = nullptr;
   size_t hex_len = binary_to_hex(keychange, keychange_len, &raw_hex);
   std::unique_ptr<char, SnmpMallocDeleter> hex_guard(raw_hex);
   if (hex_len == 0 || !hex_guard) {
      throw GenericErrorBase("Failed to convert KeyChange bytes to hex string.\n");
   }

   std::string hex_str(hex_guard.get());
   secure_zero(hex_guard.get(), hex_str.size());

   if (verbose) {
      return_vector.push_back("KeyChange string:\t" + hex_str);
   } else {
      return_vector.push_back(hex_str);
   }

   return return_vector;
}
