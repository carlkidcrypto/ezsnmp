/* straight copy from https://github.com/net-snmp/net-snmp/tree/master/apps */
/*
 * snmpvacm.c - send snmp SET requests to a network entity to change the
 *             vacm database
 */
#include <net-snmp/net-snmp-config.h>

#ifdef HAVE_STDLIB_H
#include <stdlib.h>
#endif
#ifdef HAVE_UNISTD_H
#include <unistd.h>
#endif
#ifdef HAVE_STRING_H
#include <string.h>
#else
#include <strings.h>
#endif
#include <sys/types.h>
#ifdef HAVE_NETINET_IN_H
#include <netinet/in.h>
#endif
#include <ctype.h>
#include <stdio.h>
#ifdef TIME_WITH_SYS_TIME
#include <sys/time.h>
#include <time.h>
#else
#ifdef HAVE_SYS_TIME_H
#include <sys/time.h>
#else
#include <time.h>
#endif
#endif
#ifdef HAVE_SYS_SELECT_H
#include <sys/select.h>
#endif
#ifdef HAVE_NETDB_H
#include <netdb.h>
#endif
#ifdef HAVE_ARPA_INET_H
#include <arpa/inet.h>
#endif

#include <net-snmp/net-snmp-includes.h>

#include <cstring>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "exceptionsbase.h"
#include "helpers.h"
#include "snmpvacm.h"
#include "thread_safety.h"

#define CMD_CREATESEC2GROUP_NAME "createSec2Group"
#define CMD_CREATESEC2GROUP 1
#define CMD_DELETESEC2GROUP_NAME "deleteSec2Group"
#define CMD_DELETESEC2GROUP 2
#define CMD_CREATEACCESS_NAME "createAccess"
#define CMD_CREATEACCESS 3
#define CMD_DELETEACCESS_NAME "deleteAccess"
#define CMD_DELETEACCESS 4
#define CMD_CREATEVIEW_NAME "createView"
#define CMD_CREATEVIEW 5
#define CMD_DELETEVIEW_NAME "deleteView"
#define CMD_DELETEVIEW 6
#define CMD_CREATEAUTH_NAME "createAuth"
#define CMD_CREATEAUTH 7
#define CMD_DELETEAUTH_NAME "deleteAuth"
#define CMD_DELETEAUTH 8

#define CMD_NUM 8

namespace {

char const *const kSuccessNotes[CMD_NUM] = {
    "Sec2group successfully created.",  "Sec2group successfully deleted.",
    "Access successfully created.",     "Access successfully deleted.",
    "View successfully created.",       "View successfully deleted.",
    "AuthAccess successfully created.", "AuthAccess successfully deleted."};

constexpr size_t kSec2GroupOidLen = 11;
constexpr size_t kAccessOidLen = 11;
constexpr size_t kViewOidLen = 12;
constexpr size_t kAuthOidLen = 12;

constexpr oid kVacmGroupName[kSec2GroupOidLen] = {1, 3, 6, 1, 6, 3, 16, 1, 2, 1, 3};
constexpr oid kVacmSec2GroupStatus[kSec2GroupOidLen] = {1, 3, 6, 1, 6, 3, 16, 1, 2, 1, 5};
constexpr oid kVacmAccessContextMatch[kAccessOidLen] = {1, 3, 6, 1, 6, 3, 16, 1, 4, 1, 4};
constexpr oid kVacmAccessReadViewName[kAccessOidLen] = {1, 3, 6, 1, 6, 3, 16, 1, 4, 1, 5};
constexpr oid kVacmAccessWriteViewName[kAccessOidLen] = {1, 3, 6, 1, 6, 3, 16, 1, 4, 1, 6};
constexpr oid kVacmAccessNotifyViewName[kAccessOidLen] = {1, 3, 6, 1, 6, 3, 16, 1, 4, 1, 7};
constexpr oid kVacmAccessStatus[kAccessOidLen] = {1, 3, 6, 1, 6, 3, 16, 1, 4, 1, 9};
constexpr oid kVacmViewTreeFamilyMask[kViewOidLen] = {1, 3, 6, 1, 6, 3, 16, 1, 5, 2, 1, 3};
constexpr oid kVacmViewTreeFamilyType[kViewOidLen] = {1, 3, 6, 1, 6, 3, 16, 1, 5, 2, 1, 4};
constexpr oid kVacmViewTreeFamilyStatus[kViewOidLen] = {1, 3, 6, 1, 6, 3, 16, 1, 5, 2, 1, 6};

constexpr oid kNsVacmContextPfx[kAuthOidLen] = {1, 3, 6, 1, 4, 1, 8072, 1, 9, 1, 1, 2};
constexpr oid kNsVacmViewName[kAuthOidLen] = {1, 3, 6, 1, 4, 1, 8072, 1, 9, 1, 1, 3};
constexpr oid kNsVacmRowStatus[kAuthOidLen] = {1, 3, 6, 1, 4, 1, 8072, 1, 9, 1, 1, 5};

// Protected by g_netsnmp_setup_mutex during snmp_parse_args()
int g_vacm_view_tree_family_type = 1;
std::string g_vacm_opt_error;

void build_auth_oid(oid const *prefix_oid,
                    oid *out,
                    size_t *out_len,
                    char const *group_name,
                    char const *prefix,
                    int model,
                    int level,
                    char const *authtype) {
   size_t const g_len = strlen(group_name);
   size_t const p_len = prefix ? strlen(prefix) : 0;
   size_t const a_len = strlen(authtype);
   size_t const needed = kAuthOidLen + 1 + g_len + 1 + p_len + 2 + 1 + a_len;
   if (needed > MAX_OID_LEN) {
      throw ParseErrorBase("VACM auth OID exceeds MAX_OID_LEN.\n");
   }
   memcpy(out, prefix_oid, kAuthOidLen * sizeof(oid));
   size_t idx = kAuthOidLen;
   out[idx++] = static_cast<oid>(g_len);
   for (size_t i = 0; i < g_len; ++i) {
      out[idx++] = static_cast<unsigned char>(group_name[i]);
   }
   out[idx++] = static_cast<oid>(p_len);
   for (size_t i = 0; i < p_len; ++i) {
      out[idx++] = static_cast<unsigned char>(prefix[i]);
   }
   out[idx++] = static_cast<oid>(model);
   out[idx++] = static_cast<oid>(level);
   out[idx++] = static_cast<oid>(a_len);
   for (size_t i = 0; i < a_len; ++i) {
      out[idx++] = static_cast<unsigned char>(authtype[i]);
   }
   *out_len = idx;
}

void build_access_oid(oid const *prefix_oid,
                      oid *out,
                      size_t *out_len,
                      char const *group_name,
                      char const *prefix,
                      int model,
                      int level) {
   size_t const g_len = strlen(group_name);
   size_t const p_len = prefix ? strlen(prefix) : 0;
   size_t const needed = kAccessOidLen + 1 + g_len + 1 + p_len + 2;
   if (needed > MAX_OID_LEN) {
      throw ParseErrorBase("VACM access OID exceeds MAX_OID_LEN.\n");
   }
   memcpy(out, prefix_oid, kAccessOidLen * sizeof(oid));
   size_t idx = kAccessOidLen;
   out[idx++] = static_cast<oid>(g_len);
   for (size_t i = 0; i < g_len; ++i) {
      out[idx++] = static_cast<unsigned char>(group_name[i]);
   }
   out[idx++] = static_cast<oid>(p_len);
   for (size_t i = 0; i < p_len; ++i) {
      out[idx++] = static_cast<unsigned char>(prefix[i]);
   }
   out[idx++] = static_cast<oid>(model);
   out[idx++] = static_cast<oid>(level);
   *out_len = idx;
}

void build_sec2group_oid(
    oid const *prefix_oid, oid *out, size_t *out_len, int model, char const *name) {
   size_t const n_len = strlen(name);
   size_t const needed = kSec2GroupOidLen + 2 + n_len;
   if (needed > MAX_OID_LEN) {
      throw ParseErrorBase("VACM sec2group OID exceeds MAX_OID_LEN.\n");
   }
   memcpy(out, prefix_oid, kSec2GroupOidLen * sizeof(oid));
   size_t idx = kSec2GroupOidLen;
   out[idx++] = static_cast<oid>(model);
   out[idx++] = static_cast<oid>(n_len);
   for (size_t i = 0; i < n_len; ++i) {
      out[idx++] = static_cast<unsigned char>(name[i]);
   }
   *out_len = idx;
}

void build_view_oid(oid const *prefix_oid,
                    oid *out,
                    size_t *out_len,
                    char const *view_name,
                    char const *view_subtree,
                    SessionInputOptions const &input_opts) {
   oid c_oid[MAX_OID_LEN];
   size_t c_oid_length = MAX_OID_LEN;
   {
      std::lock_guard<std::mutex> mib_lock(g_netsnmp_mib_mutex);
      ScopedInputOptions scoped_input(input_opts);
      if (!snmp_parse_oid(view_subtree, c_oid, &c_oid_length)) {
         throw UnknownObjectIDErrorBase("Error parsing subtree (" + std::string(view_subtree) +
                                        ")\n");
      }
   }

   size_t const v_len = strlen(view_name);
   size_t const needed = kViewOidLen + 1 + v_len + 1 + c_oid_length;
   if (needed > MAX_OID_LEN) {
      throw ParseErrorBase("VACM view OID exceeds MAX_OID_LEN.\n");
   }
   memcpy(out, prefix_oid, kViewOidLen * sizeof(oid));
   size_t idx = kViewOidLen;
   out[idx++] = static_cast<oid>(v_len);
   for (size_t i = 0; i < v_len; ++i) {
      out[idx++] = static_cast<unsigned char>(view_name[i]);
   }
   out[idx++] = static_cast<oid>(c_oid_length);
   for (size_t i = 0; i < c_oid_length; ++i) {
      out[idx++] = c_oid[i];
   }
   *out_len = idx;
}

int parse_int_arg(char const *str, char const *label) {
   int val = 0;
   if (str == nullptr || sscanf(str, "%d", &val) != 1) {
      throw ParseErrorBase(std::string("invalid ") + label + "\n");
   }
   return val;
}

} // namespace

void snmpvacm_usage(void) {
   fprintf(stderr, "Usage: snmpvacm ");
   snmp_parse_args_usage(stderr);
   fprintf(stderr, " COMMAND\n\n");
   snmp_parse_args_descriptions(stderr);
   fprintf(stderr, "\nsnmpvacm commands:\n");
   fprintf(stderr,
           "        createAccess     GROUPNAME [CONTEXTPREFIX] SECURITYMODEL SECURITYLEVEL "
           "CONTEXTMATCH READVIEWNAME WRITEVIEWNAME NOTIFYVIEWNAME\n");
   fprintf(stderr,
           "        deleteAccess     GROUPNAME [CONTEXTPREFIX] SECURITYMODEL SECURITYLEVEL\n");
   fprintf(stderr, "        createSec2Group  MODEL SECURITYNAME  GROUPNAME\n");
   fprintf(stderr, "        deleteSec2Group  MODEL SECURITYNAME\n");
   fprintf(stderr, "  [-Ce] createView       NAME SUBTREE [MASK]\n");
   fprintf(stderr, "        deleteView       NAME SUBTREE\n");
   fprintf(stderr,
           "        createAuth       GROUPNAME [CONTEXTPREFIX] SECURITYMODEL SECURITYLEVEL "
           "AUTHTYPE CONTEXTMATCH VIEWNAME\n");
   fprintf(stderr,
           "        deleteAuth       GROUPNAME [CONTEXTPREFIX] SECURITYMODEL SECURITYLEVEL "
           "AUTHTYPE\n");
}

void snmpvacm_optProc(int argc, char *const *argv, int opt) {
   (void)argc;
   (void)argv;
   if (opt == 'C') {
      while (*optarg) {
         switch (*optarg++) {
            case 'e':
               g_vacm_view_tree_family_type = 2;
               break;
            default: {
               g_vacm_opt_error = "Unknown flag passed to -C: " + std::string(1, optarg[-1]) + "\n";
               return;
            }
         }
      }
   }
}

std::vector<std::string> snmpvacm(std::vector<std::string> const &args,
                                  std::string const &init_app_name) {
   int argc = 0;
   std::unique_ptr<char *[], Deleter> argv = create_argv(args, argc);

   netsnmp_session session{};
   SnmpSessionCleanupGuard session_cleanup_guard(&session);
   std::unique_ptr<void, SnmpSingleSessionCloser> ss;
   netsnmp_pdu *response = nullptr;
   std::vector<std::string> return_vector;

   netsnmp_thread_init(init_app_name);
   SOCK_STARTUP;
   SockCleanupGuard sock_cleanup_guard;

   int arg = 0;
   int view_tree_family_type = 1;
   std::string opt_error;
   SessionInputOptions input_opts{};
   std::string parse_stderr;
   {
      std::lock_guard<std::mutex> setup_lock(g_netsnmp_setup_mutex);
      InputOptionsResetGuard input_reset_guard;
      g_vacm_view_tree_family_type = 1;
      g_vacm_opt_error.clear();
      arg = ezsnmp_parse_args(argc, argv.get(), &session, "C:", snmpvacm_optProc, parse_stderr);
      view_tree_family_type = g_vacm_view_tree_family_type;
      opt_error = std::move(g_vacm_opt_error);
      g_vacm_opt_error.clear();
      input_opts = capture_net_snmp_input_options();
   }

   if (!opt_error.empty()) {
      throw ParseErrorBase(opt_error);
   }

   switch (arg) {
      case NETSNMP_PARSE_ARGS_ERROR:
         throw ParseErrorBase(parse_stderr.empty() ? "NETSNMP_PARSE_ARGS_ERROR\n" : parse_stderr);
      case NETSNMP_PARSE_ARGS_SUCCESS_EXIT:
         return return_vector;
      case NETSNMP_PARSE_ARGS_ERROR_USAGE:
         throw ParseErrorBase(parse_stderr.empty() ? "NETSNMP_PARSE_ARGS_ERROR_USAGE\n"
                                                   : parse_stderr);
      default:
         break;
   }

   if (arg >= argc) {
      throw ParseErrorBase("Please specify an operation to perform.\n");
   }

   std::unique_ptr<netsnmp_pdu, SnmpPduDeleter> pdu(snmp_pdu_create(SNMP_MSG_SET));
   if (!pdu) {
      throw GenericErrorBase("Failed to allocate SNMP SET PDU.\n");
   }

   int command = 0;
   oid name_buf[MAX_OID_LEN];
   size_t name_length = 0;
   long longvar = 0;

   if (strcmp(argv[arg], CMD_DELETEVIEW_NAME) == 0) {
      if (++arg + 2 != argc) {
         throw ParseErrorBase("You must specify the view to delete (deleteView NAME SUBTREE).\n");
      }
      command = CMD_DELETEVIEW;
      build_view_oid(kVacmViewTreeFamilyStatus, name_buf, &name_length, argv[arg], argv[arg + 1],
                     input_opts);
      longvar = RS_DESTROY;
      snmp_pdu_add_variable(pdu.get(), name_buf, name_length, ASN_INTEGER,
                            reinterpret_cast<u_char *>(&longvar), sizeof(longvar));
   } else if (strcmp(argv[arg], CMD_CREATEVIEW_NAME) == 0) {
      if (++arg + 2 > argc || arg + 3 < argc) {
         throw ParseErrorBase("You must specify name, subtree, and optional mask.\n");
      }
      command = CMD_CREATEVIEW;
      build_view_oid(kVacmViewTreeFamilyStatus, name_buf, &name_length, argv[arg], argv[arg + 1],
                     input_opts);
      longvar = RS_CREATEANDGO;
      snmp_pdu_add_variable(pdu.get(), name_buf, name_length, ASN_INTEGER,
                            reinterpret_cast<u_char *>(&longvar), sizeof(longvar));

      u_char view_mask[VACMSTRINGLEN];
      size_t mask_len = 0;
      if (arg + 3 == argc) {
         std::string const mask_str(argv[arg + 2]);
         size_t pos = 0;
         while (pos < mask_str.size()) {
            size_t next = mask_str.find_first_of(".:", pos);
            std::string token = (next == std::string::npos) ? mask_str.substr(pos)
                                                            : mask_str.substr(pos, next - pos);
            if (!token.empty()) {
               if (mask_len >= sizeof(view_mask)) {
                  throw ParseErrorBase("MASK too long\n");
               }
               unsigned int val = 0;
               if (sscanf(token.c_str(), "%x", &val) != 1 || val > 0xffU) {
                  throw ParseErrorBase("invalid MASK\n");
               }
               view_mask[mask_len++] = static_cast<u_char>(val);
            }
            if (next == std::string::npos) {
               break;
            }
            pos = next + 1;
         }
      } else {
         size_t const default_len = (name_length + 7) / 8;
         mask_len = default_len < sizeof(view_mask) ? default_len : sizeof(view_mask);
         memset(view_mask, 0xff, mask_len);
      }

      build_view_oid(kVacmViewTreeFamilyMask, name_buf, &name_length, argv[arg], argv[arg + 1],
                     input_opts);
      snmp_pdu_add_variable(pdu.get(), name_buf, name_length, ASN_OCTET_STR, view_mask, mask_len);

      build_view_oid(kVacmViewTreeFamilyType, name_buf, &name_length, argv[arg], argv[arg + 1],
                     input_opts);
      long type_val = static_cast<long>(view_tree_family_type);
      snmp_pdu_add_variable(pdu.get(), name_buf, name_length, ASN_INTEGER,
                            reinterpret_cast<u_char *>(&type_val), sizeof(type_val));
   } else if (strcmp(argv[arg], CMD_DELETESEC2GROUP_NAME) == 0) {
      if (++arg + 2 != argc) {
         throw ParseErrorBase("You must specify the sec2group to delete.\n");
      }
      command = CMD_DELETESEC2GROUP;
      int const sec_model = parse_int_arg(argv[arg], "security model");
      build_sec2group_oid(kVacmSec2GroupStatus, name_buf, &name_length, sec_model, argv[arg + 1]);
      longvar = RS_DESTROY;
      snmp_pdu_add_variable(pdu.get(), name_buf, name_length, ASN_INTEGER,
                            reinterpret_cast<u_char *>(&longvar), sizeof(longvar));
   } else if (strcmp(argv[arg], CMD_CREATESEC2GROUP_NAME) == 0) {
      if (++arg + 3 != argc) {
         throw ParseErrorBase("You must specify model, security name and group name.\n");
      }
      command = CMD_CREATESEC2GROUP;
      int const sec_model = parse_int_arg(argv[arg], "security model");
      build_sec2group_oid(kVacmSec2GroupStatus, name_buf, &name_length, sec_model, argv[arg + 1]);
      longvar = RS_CREATEANDGO;
      snmp_pdu_add_variable(pdu.get(), name_buf, name_length, ASN_INTEGER,
                            reinterpret_cast<u_char *>(&longvar), sizeof(longvar));
      build_sec2group_oid(kVacmGroupName, name_buf, &name_length, sec_model, argv[arg + 1]);
      snmp_pdu_add_variable(pdu.get(), name_buf, name_length, ASN_OCTET_STR,
                            reinterpret_cast<u_char const *>(argv[arg + 2]), strlen(argv[arg + 2]));
   } else if (strcmp(argv[arg], CMD_DELETEACCESS_NAME) == 0) {
      if (++arg + 3 > argc || arg + 4 < argc) {
         throw ParseErrorBase("You must specify the access entry to delete.\n");
      }
      command = CMD_DELETEACCESS;
      char const *group_name = argv[arg];
      char const *prefix = (arg + 4 == argc) ? argv[++arg] : nullptr;
      int const sec_model = parse_int_arg(argv[arg + 1], "security model");
      int const sec_level = parse_int_arg(argv[arg + 2], "security level");
      build_access_oid(kVacmAccessStatus, name_buf, &name_length, group_name, prefix, sec_model,
                       sec_level);
      longvar = RS_DESTROY;
      snmp_pdu_add_variable(pdu.get(), name_buf, name_length, ASN_INTEGER,
                            reinterpret_cast<u_char *>(&longvar), sizeof(longvar));
   } else if (strcmp(argv[arg], CMD_CREATEACCESS_NAME) == 0) {
      if (++arg + 7 > argc || arg + 8 < argc) {
         throw ParseErrorBase("You must specify the access entry to create.\n");
      }
      command = CMD_CREATEACCESS;
      char const *group_name = argv[arg];
      char const *prefix = (arg + 8 == argc) ? argv[++arg] : nullptr;
      int const sec_model = parse_int_arg(argv[arg + 1], "security model");
      int const sec_level = parse_int_arg(argv[arg + 2], "security level");
      long context_match = static_cast<long>(parse_int_arg(argv[arg + 3], "contextMatch"));

      build_access_oid(kVacmAccessStatus, name_buf, &name_length, group_name, prefix, sec_model,
                       sec_level);
      longvar = RS_CREATEANDGO;
      snmp_pdu_add_variable(pdu.get(), name_buf, name_length, ASN_INTEGER,
                            reinterpret_cast<u_char *>(&longvar), sizeof(longvar));

      build_access_oid(kVacmAccessContextMatch, name_buf, &name_length, group_name, prefix,
                       sec_model, sec_level);
      snmp_pdu_add_variable(pdu.get(), name_buf, name_length, ASN_INTEGER,
                            reinterpret_cast<u_char *>(&context_match), sizeof(context_match));

      build_access_oid(kVacmAccessReadViewName, name_buf, &name_length, group_name, prefix,
                       sec_model, sec_level);
      snmp_pdu_add_variable(pdu.get(), name_buf, name_length, ASN_OCTET_STR,
                            reinterpret_cast<u_char const *>(argv[arg + 4]), strlen(argv[arg + 4]));

      build_access_oid(kVacmAccessWriteViewName, name_buf, &name_length, group_name, prefix,
                       sec_model, sec_level);
      snmp_pdu_add_variable(pdu.get(), name_buf, name_length, ASN_OCTET_STR,
                            reinterpret_cast<u_char const *>(argv[arg + 5]), strlen(argv[arg + 5]));

      build_access_oid(kVacmAccessNotifyViewName, name_buf, &name_length, group_name, prefix,
                       sec_model, sec_level);
      snmp_pdu_add_variable(pdu.get(), name_buf, name_length, ASN_OCTET_STR,
                            reinterpret_cast<u_char const *>(argv[arg + 6]), strlen(argv[arg + 6]));
   } else if (strcmp(argv[arg], CMD_DELETEAUTH_NAME) == 0) {
      if (++arg + 4 > argc || arg + 5 < argc) {
         throw ParseErrorBase("You must specify the authAccess entry to delete.\n");
      }
      command = CMD_DELETEAUTH;
      char const *group_name = argv[arg];
      char const *prefix = (arg + 5 == argc) ? argv[++arg] : nullptr;
      int const sec_model = parse_int_arg(argv[arg + 1], "security model");
      int const sec_level = parse_int_arg(argv[arg + 2], "security level");
      char const *authtype = argv[arg + 3];
      build_auth_oid(kNsVacmRowStatus, name_buf, &name_length, group_name, prefix, sec_model,
                     sec_level, authtype);
      longvar = RS_DESTROY;
      snmp_pdu_add_variable(pdu.get(), name_buf, name_length, ASN_INTEGER,
                            reinterpret_cast<u_char *>(&longvar), sizeof(longvar));
   } else if (strcmp(argv[arg], CMD_CREATEAUTH_NAME) == 0) {
      if (++arg + 6 > argc || arg + 7 < argc) {
         throw ParseErrorBase("You must specify the authAccess entry to create.\n");
      }
      command = CMD_CREATEAUTH;
      char const *group_name = argv[arg];
      char const *prefix = (arg + 7 == argc) ? argv[++arg] : nullptr;
      int const sec_model = parse_int_arg(argv[arg + 1], "security model");
      int const sec_level = parse_int_arg(argv[arg + 2], "security level");
      char const *authtype = argv[arg + 3];
      long context_match = static_cast<long>(parse_int_arg(argv[arg + 4], "contextMatch"));

      build_auth_oid(kNsVacmRowStatus, name_buf, &name_length, group_name, prefix, sec_model,
                     sec_level, authtype);
      longvar = RS_CREATEANDGO;
      snmp_pdu_add_variable(pdu.get(), name_buf, name_length, ASN_INTEGER,
                            reinterpret_cast<u_char *>(&longvar), sizeof(longvar));

      build_auth_oid(kNsVacmContextPfx, name_buf, &name_length, group_name, prefix, sec_model,
                     sec_level, authtype);
      snmp_pdu_add_variable(pdu.get(), name_buf, name_length, ASN_INTEGER,
                            reinterpret_cast<u_char *>(&context_match), sizeof(context_match));

      build_auth_oid(kNsVacmViewName, name_buf, &name_length, group_name, prefix, sec_model,
                     sec_level, authtype);
      snmp_pdu_add_variable(pdu.get(), name_buf, name_length, ASN_OCTET_STR,
                            reinterpret_cast<u_char const *>(argv[arg + 5]), strlen(argv[arg + 5]));
   } else {
      throw ParseErrorBase("Unknown snmpvacm command: " + std::string(argv[arg]) + "\n");
   }

   ss.reset(snmp_sess_open(&session));
   if (!ss) {
      snmp_sess_perror_exception("snmpvacm", &session);
   }

   int const status = snmp_sess_synch_response(static_cast<struct session_list *>(ss.get()),
                                               pdu.release(), &response);
   std::unique_ptr<netsnmp_pdu, SnmpPduDeleter> response_guard(response);

   if (status == STAT_SUCCESS) {
      snmp_check_null_response(response);
      if (response->errstat == SNMP_ERR_NOERROR) {
         return_vector.push_back(kSuccessNotes[command - 1]);
      } else {
         std::string err_msg =
             "Error in packet.\nReason: " + std::string(snmp_errstring(response->errstat)) + "\n";
         if (response->errindex != 0) {
            err_msg += "Failed object: ";
            int count = 1;
            netsnmp_variable_list *vars = response->variables;
            for (; vars && count != response->errindex; vars = vars->next_variable, ++count) {
            }
            if (vars) {
               err_msg += print_objid_to_string(vars->name, vars->name_length);
            }
            err_msg += "\n";
         }
         throw PacketErrorBase(err_msg);
      }
   } else if (status == STAT_TIMEOUT) {
      throw TimeoutErrorBase("Timeout: No Response from " +
                             std::string(session.peername ? session.peername : "") + "\n");
   } else {
      snmp_single_sess_perror_exception("snmpvacm", ss.get());
   }

   return return_vector;
}
