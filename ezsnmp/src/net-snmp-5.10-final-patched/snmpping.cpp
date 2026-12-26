/*
 * Portions of this file are subject to the following copyright(s).  See
 * the Net-SNMP's COPYING file for more details and other copyrights
 * that may apply.
 */
/*
 * Copyright (c) 2013, Arista Networks, Inc.
 * All rights reserved.
 */

#include <net-snmp/net-snmp-config.h>

#ifdef _WIN32
#include <process.h>
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#ifdef HAVE_ARPA_INET_H
#include <arpa/inet.h>
#endif
#include <sys/types.h>
#ifdef HAVE_SYS_SOCKET_H
#include <sys/socket.h>
#endif
#ifdef HAVE_NETDB_H
#include <netdb.h>
#endif
#ifdef HAVE_UNISTD_H
#include <unistd.h>
#endif
#endif

#include <ctype.h>
#include <math.h>
#include <net-snmp/net-snmp-includes.h>
#include <stdio.h>
#include <stdlib.h>

#include <chrono>
#include <cmath>
#include <cstring>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include "exceptionsbase.h"
#include "helpers.h"
#include "snmpping.h"
#include "thread_safety.h"

namespace {

constexpr int kInetAddressTypeIpv4 = 1;
constexpr int kInetAddressTypeIpv6 = 2;
constexpr int kPingCtlAdminStatusEnabled = 1;
constexpr int kPingResultsOperStatusEnabled = 1;
constexpr int kPingResultsOperStatusDisabled = 2;
constexpr int kPingResultsOperStatusCompleted = 3;

struct SnmpPingOptState {
int pings = 15;
int datasize = 0;
   std::string opt_error;
};

// Protected by g_netsnmp_setup_mutex during ezsnmp_parse_args()
SnmpPingOptState g_snmpping_opt;

struct SnmpPingContext {
   int pings = 15;
   int datasize = 0;
   int target_addr_type = 0;
   u_char target_addr[16] = {};
   int target_addr_len = 0;
   std::string target_name;
   std::string peername;
   std::vector<std::string> output_lines;
};

struct AddrInfoDeleter {
   void operator()(struct addrinfo *ptr) const noexcept {
      if (ptr) {
         freeaddrinfo(ptr);
                }
                }
};

std::string format_inet_address(u_char const *addr, int addrtype) {
   int family = 0;
   if (addrtype == kInetAddressTypeIpv4) {
      family = AF_INET;
   } else if (addrtype == kInetAddressTypeIpv6) {
      family = AF_INET6;
   } else {
      return "?";
                }
   char buf[INET6_ADDRSTRLEN] = {};
   char const *res = inet_ntop(family, addr, buf, sizeof(buf));
   return res ? std::string(res) : std::string("?");
                }

std::string get_default_username() {
   char const *env_user = std::getenv("USER");
   if (!env_user || env_user[0] == '\0') {
      env_user = std::getenv("USERNAME");
    }
   if (env_user && env_user[0] != '\0') {
      return std::string(env_user);
}
   return "ezsnmp";
}

long get_current_pid() {
#ifdef _WIN32
   return static_cast<long>(_getpid());
#else
   return static_cast<long>(getpid());
#endif
}

size_t add_var(netsnmp_pdu *pdu,
               char const *mibnodename,
               oid const *index,
               size_t indexlen,
               u_char type,
               void const *value,
               size_t len) {
   oid base[MAX_OID_LEN] = {};
    size_t          base_length = MAX_OID_LEN;

    if (!snmp_parse_oid(mibnodename, base, &base_length)) {
      throw UnknownObjectIDErrorBase("couldn't find mib node " + std::string(mibnodename) + "\n");
    }

   if (base_length + indexlen > MAX_OID_LEN) {
      throw GenericErrorBase("internal error: OID too long for " + std::string(mibnodename) + "\n");
    }

   if (index && indexlen > 0) {
        memcpy(&(base[base_length]), index, indexlen * sizeof(oid));
        base_length += indexlen;
    }
   snmp_varlist_add_variable(&pdu->variables, base, base_length, type, value, len);
    return base_length;
}

size_t add_null_var(netsnmp_pdu *pdu, char const *mibnodename, oid const *index, size_t indexlen) {
   return add_var(pdu, mibnodename, index, indexlen, ASN_NULL, nullptr, 0);
}

int send_synch_pdu(void *ss,
                   std::unique_ptr<netsnmp_pdu, SnmpPduDeleter> pdu,
                   std::unique_ptr<netsnmp_pdu, SnmpPduDeleter> &response_out,
                   std::string const &peername,
                   bool throw_on_error) {
   netsnmp_pdu *raw_response = nullptr;
   int const status = snmp_sess_synch_response(static_cast<struct session_list *>(ss),
                                               pdu.release(), &raw_response);
   response_out.reset(raw_response);

    if (status == STAT_SUCCESS) {
      if (!response_out) {
         if (throw_on_error) {
            throw GenericErrorBase("snmpping: empty response from agent\n");
         }
         return 1;
      }
      if (response_out->errstat == SNMP_ERR_NOERROR) {
                return 0;
                }
      if (!throw_on_error) {
                return 2;
            }
      std::string err_msg =
          "Error in packet.\nReason: " + std::string(snmp_errstring(response_out->errstat)) + "\n";
      if (response_out->errindex != 0) {
         err_msg += "Failed object: ";
         int count = 1;
         netsnmp_variable_list *vars = response_out->variables;
         for (; vars && count != response_out->errindex; vars = vars->next_variable, ++count) {
        }
         if (vars) {
            err_msg += print_objid_to_string(vars->name, vars->name_length);
         } else {
            err_msg += "??? (errindex=" + std::to_string(response_out->errindex) + ")";
    }
         err_msg += "\n";
      }
      throw PacketErrorBase(err_msg);
}

   if (status == STAT_TIMEOUT) {
      if (throw_on_error) {
         throw TimeoutErrorBase("Timeout: No Response from " + peername + "\n");
      }
      return 1;
}

   if (throw_on_error) {
      snmp_single_sess_perror_exception("snmpping", ss);
   }
   return 1;
}

void cleanup_ctl_table(void *ss, oid const *index, size_t indexlen, std::string const &peername) {
   std::unique_ptr<netsnmp_pdu, SnmpPduDeleter> pdu(snmp_pdu_create(SNMP_MSG_SET));
   if (!pdu) {
      return;
   }
   long row_status = RS_DESTROY;
   add_var(pdu.get(), "DISMAN-PING-MIB::pingCtlRowStatus", index, indexlen, ASN_INTEGER,
           &row_status, sizeof(row_status));
   std::unique_ptr<netsnmp_pdu, SnmpPduDeleter> response;
   send_synch_pdu(ss, std::move(pdu), response, peername, false);
}

void start_ping(
    void *ss, oid const *index, size_t indexlen, char const *ping_dest, SnmpPingContext &ctx) {
   struct addrinfo hints = {};
    hints.ai_flags = AI_CANONNAME;
   struct addrinfo *raw_dest = nullptr;
   int const gai_status = getaddrinfo(ping_dest, nullptr, &hints, &raw_dest);
   if (gai_status != 0 || !raw_dest) {
      throw GenericErrorBase("snmpping: " + std::string(ping_dest) + ": " +
                             std::string(gai_strerror(gai_status)) + "\n");
    }
   std::unique_ptr<struct addrinfo, AddrInfoDeleter> dest(raw_dest);

   cleanup_ctl_table(ss, index, indexlen, ctx.peername);

    switch (dest->ai_family) {
       case AF_INET:
         ctx.target_addr_type = kInetAddressTypeIpv4;
         ctx.target_addr_len = static_cast<int>(sizeof(struct in_addr));
         memcpy(ctx.target_addr, &reinterpret_cast<struct sockaddr_in *>(dest->ai_addr)->sin_addr,
                static_cast<size_t>(ctx.target_addr_len));
          break;
#ifdef NETSNMP_ENABLE_IPV6
       case AF_INET6:
         ctx.target_addr_type = kInetAddressTypeIpv6;
         ctx.target_addr_len = static_cast<int>(sizeof(struct in6_addr));
         memcpy(ctx.target_addr, &reinterpret_cast<struct sockaddr_in6 *>(dest->ai_addr)->sin6_addr,
                sizeof(struct in6_addr));
          break;
#endif
       default:
         throw GenericErrorBase("snmpping: Unsupported address family\n");
    }

   ctx.target_name = dest->ai_canonname ? std::string(dest->ai_canonname) : std::string(ping_dest);

   std::unique_ptr<netsnmp_pdu, SnmpPduDeleter> pdu(snmp_pdu_create(SNMP_MSG_SET));
   if (!pdu) {
      throw GenericErrorBase("snmpping: Failed to create SET PDU\n");
   }

   long addr_type_val = ctx.target_addr_type;
   add_var(pdu.get(), "DISMAN-PING-MIB::pingCtlTargetAddressType", index, indexlen, ASN_INTEGER,
           &addr_type_val, sizeof(addr_type_val));
   add_var(pdu.get(), "DISMAN-PING-MIB::pingCtlTargetAddress", index, indexlen, ASN_OCTET_STR,
           ctx.target_addr, static_cast<size_t>(ctx.target_addr_len));
   if (ctx.pings != 1) {
      unsigned long probe_count = static_cast<unsigned long>(ctx.pings);
      add_var(pdu.get(), "DISMAN-PING-MIB::pingCtlProbeCount", index, indexlen, ASN_UNSIGNED,
              &probe_count, sizeof(probe_count));
   }
   if (ctx.datasize != 0) {
      unsigned long data_size_val = static_cast<unsigned long>(ctx.datasize);
      add_var(pdu.get(), "DISMAN-PING-MIB::pingCtlDataSize", index, indexlen, ASN_UNSIGNED,
              &data_size_val, sizeof(data_size_val));
   }
   long admin_status = kPingCtlAdminStatusEnabled;
   add_var(pdu.get(), "DISMAN-PING-MIB::pingCtlAdminStatus", index, indexlen, ASN_INTEGER,
           &admin_status, sizeof(admin_status));
   long storage_type = ST_VOLATILE;
   add_var(pdu.get(), "DISMAN-PING-MIB::pingCtlStorageType", index, indexlen, ASN_INTEGER,
           &storage_type, sizeof(storage_type));
   long row_status = RS_CREATEANDGO;
   add_var(pdu.get(), "DISMAN-PING-MIB::pingCtlRowStatus", index, indexlen, ASN_INTEGER,
           &row_status, sizeof(row_status));

   std::unique_ptr<netsnmp_pdu, SnmpPduDeleter> response;
   send_synch_pdu(ss, std::move(pdu), response, ctx.peername, true);

   std::ostringstream oss;
   oss << "PING " << ctx.target_name << " ("
       << format_inet_address(ctx.target_addr, ctx.target_addr_type) << ") from " << ctx.peername
       << " with " << ctx.datasize << " bytes of extra data";
   ctx.output_lines.push_back(oss.str());
}

void wait_for_completion(void *ss, oid const *index, size_t indexlen, SnmpPingContext const &ctx) {
    int             tries = 0;
   while (true) {
      std::unique_ptr<netsnmp_pdu, SnmpPduDeleter> pdu(snmp_pdu_create(SNMP_MSG_GET));
      if (!pdu) {
         throw GenericErrorBase("snmpping: Failed to create GET PDU\n");
      }
      add_null_var(pdu.get(), "DISMAN-PING-MIB::pingResultsOperStatus", index, indexlen);
      add_null_var(pdu.get(), "DISMAN-PING-MIB::pingResultsSentProbes", index, indexlen);
      add_null_var(pdu.get(), "DISMAN-PING-MIB::pingResultsProbeResponses", index, indexlen);

      netsnmp_pdu *raw_response = nullptr;
      int const status = snmp_sess_synch_response(static_cast<struct session_list *>(ss),
                                                  pdu.release(), &raw_response);
      std::unique_ptr<netsnmp_pdu, SnmpPduDeleter> response(raw_response);

      bool need_retry = false;
        if (status != STAT_SUCCESS || !response) {
         if (status == STAT_TIMEOUT) {
            need_retry = true;
         } else {
            snmp_single_sess_perror_exception("snmpping", ss);
        }
      } else if (response->errstat != SNMP_ERR_NOERROR) {
         throw PacketErrorBase(
             "snmpping: Error in packet: " + std::string(snmp_errstring(response->errstat)) + "\n");
      } else {
         netsnmp_variable_list *vlp = response->variables;
         if (!vlp || vlp->type == SNMP_NOSUCHINSTANCE || !vlp->val.integer) {
            need_retry = true;
         } else {
            long const ping_status = *vlp->val.integer;
        vlp = vlp->next_variable;
            if (!vlp || vlp->type == SNMP_NOSUCHINSTANCE || !vlp->val.integer) {
               need_retry = true;
            } else {
               long const sent = *vlp->val.integer;
        vlp = vlp->next_variable;
               if (!vlp || vlp->type == SNMP_NOSUCHINSTANCE || !vlp->val.integer) {
                  need_retry = true;
               } else if (ping_status == kPingResultsOperStatusCompleted ||
                          (ping_status == kPingResultsOperStatusDisabled && sent > 0)) {
                  return;
               }
            }
         }
      }

      if (need_retry) {
         if (tries++ >= 5) {
            if (status == STAT_TIMEOUT) {
               throw TimeoutErrorBase("snmpping: too many timeouts.\n");
            }
            throw GenericErrorBase("snmpping: pingResultsTable entry never created.\n");
         }
      }
      std::this_thread::sleep_for(std::chrono::seconds(1));
   }
        }

void overall_stats(void *ss, oid const *index, size_t indexlen, SnmpPingContext &ctx) {
   std::unique_ptr<netsnmp_pdu, SnmpPduDeleter> pdu(snmp_pdu_create(SNMP_MSG_GET));
   if (!pdu) {
      throw GenericErrorBase("snmpping: Failed to create stats GET PDU\n");
        }
   add_null_var(pdu.get(), "DISMAN-PING-MIB::pingResultsOperStatus", index, indexlen);
   add_null_var(pdu.get(), "DISMAN-PING-MIB::pingResultsMinRtt", index, indexlen);
   add_null_var(pdu.get(), "DISMAN-PING-MIB::pingResultsMaxRtt", index, indexlen);
   add_null_var(pdu.get(), "DISMAN-PING-MIB::pingResultsAverageRtt", index, indexlen);
   add_null_var(pdu.get(), "DISMAN-PING-MIB::pingResultsProbeResponses", index, indexlen);
   add_null_var(pdu.get(), "DISMAN-PING-MIB::pingResultsSentProbes", index, indexlen);
   add_null_var(pdu.get(), "DISMAN-PING-MIB::pingResultsRttSumOfSquares", index, indexlen);

   std::unique_ptr<netsnmp_pdu, SnmpPduDeleter> response;
   send_synch_pdu(ss, std::move(pdu), response, ctx.peername, true);

   long vals[7] = {};
   netsnmp_variable_list *vlp = response->variables;
   for (int i = 0; i < 7; ++i) {
      if (!vlp || vlp->type == SNMP_NOSUCHOBJECT || vlp->type == SNMP_NOSUCHINSTANCE ||
          !vlp->val.integer) {
         throw PacketErrorBase("snmpping: Error parsing response packet\n");
            }
      vals[i] = *vlp->val.integer;
      vlp = vlp->next_variable;
        }

   long const min_rtt = vals[1];
   long const max_rtt = vals[2];
   long const avg_rtt = vals[3];
   long const probe_responses = vals[4];
   long const sent_probes = vals[5];
   long const rtt_sum_of_squares = vals[6];

   ctx.output_lines.push_back("--- " + ctx.target_name + " ping statistics ---");
   long const loss_pct = sent_probes ? ((sent_probes - probe_responses) * 100 / sent_probes) : 0;
   ctx.output_lines.push_back(std::to_string(sent_probes) + " packets transmitted, " +
                              std::to_string(probe_responses) + " received, " +
                              std::to_string(loss_pct) + "% packet loss");
   if (probe_responses > 0) {
      double stddev =
          static_cast<double>(rtt_sum_of_squares) / static_cast<double>(probe_responses);
      stddev -= static_cast<double>(avg_rtt) * static_cast<double>(avg_rtt);
      if (stddev < 0.0) {
         stddev = 0.0;
      }
      ctx.output_lines.push_back("rtt min/avg/max/stddev = " + std::to_string(min_rtt) + "/" +
                                 std::to_string(avg_rtt) + "/" + std::to_string(max_rtt) + "/" +
                                 std::to_string(static_cast<int>(std::sqrt(stddev))) + " ms");
    }
}

} // namespace

void snmpping_usage(void) {
   fprintf(stderr, "Usage: snmpping ");
   snmp_parse_args_usage(stderr);
   fprintf(stderr, " DESTINATION\n\n");
   snmp_parse_args_descriptions(stderr);
   fprintf(stderr, "\nsnmpping options:\n");
   fprintf(stderr, "\t-Cc<pings>\tSpecify the number of pings (1-15)\n");
   fprintf(stderr, "\t-Cs<size>\tSpecify the amount of extra data (0-65507)\n");
}

void snmpping_optProc(int argc, char *const *argv, int opt) {
   (void)argc;
   (void)argv;
   if (opt != 'C' || !optarg) {
      return;
   }
   char const *cursor = optarg;
   while (*cursor) {
      char const flag = *cursor++;
      char *endptr = nullptr;
      switch (flag) {
         case 'c': {
            long const val = strtol(cursor, &endptr, 0);
            if (endptr == cursor || val < 1 || val > 15) {
               g_snmpping_opt.opt_error = "Invalid -Cc ping count (expected 1-15)\n";
               return;
            }
            g_snmpping_opt.pings = static_cast<int>(val);
            cursor = endptr;
            if (isspace(static_cast<unsigned char>(*cursor))) {
               return;
            }
            break;
         }
         case 's': {
            long const val = strtol(cursor, &endptr, 0);
            if (endptr == cursor || val < 0 || val > 65507) {
               g_snmpping_opt.opt_error = "Invalid -Cs extra data size (expected 0-65507)\n";
               return;
            }
            g_snmpping_opt.datasize = static_cast<int>(val);
            cursor = endptr;
            if (isspace(static_cast<unsigned char>(*cursor))) {
               return;
            }
            break;
         }
         default:
            g_snmpping_opt.opt_error = "Unknown flag passed to -C: " + std::string(1, flag) + "\n";
            return;
      }
    }
    }

std::vector<std::string> snmpping(std::vector<std::string> const &args,
                                  std::string const &init_app_name) {
   int argc = 0;
   std::unique_ptr<char *[], Deleter> argv = create_argv(args, argc);

   netsnmp_session session{};
   SnmpSessionCleanupGuard session_cleanup_guard(&session);

   netsnmp_thread_init(init_app_name);
   SOCK_STARTUP;
   SockCleanupGuard sock_cleanup_guard;

   SnmpPingContext ctx;
   int arg = 0;
   std::string opt_error;
   std::string parse_stderr;
{
      std::lock_guard<std::mutex> lock(g_netsnmp_setup_mutex);
      g_snmpping_opt = SnmpPingOptState{};
      arg = ezsnmp_parse_args(argc, argv.get(), &session, "C:", snmpping_optProc, parse_stderr);
      opt_error = std::move(g_snmpping_opt.opt_error);
      g_snmpping_opt.opt_error.clear();
      ctx.pings = g_snmpping_opt.pings;
      ctx.datasize = g_snmpping_opt.datasize;
}

   if (!opt_error.empty()) {
      throw ParseErrorBase(opt_error);
   }

   switch (arg) {
    case NETSNMP_PARSE_ARGS_ERROR:
         throw ParseErrorBase(parse_stderr.empty() ? "NETSNMP_PARSE_ARGS_ERROR\n" : parse_stderr);
    case NETSNMP_PARSE_ARGS_SUCCESS_EXIT:
         return {};
    case NETSNMP_PARSE_ARGS_ERROR_USAGE:
         throw ParseErrorBase(parse_stderr.empty() ? "NETSNMP_PARSE_ARGS_ERROR_USAGE\n"
                                                   : parse_stderr);
    default:
        break;
    }

    if (arg >= argc) {
      throw ParseErrorBase("Please specify a destination host.\n");
    }

   ctx.peername = session.peername ? std::string(session.peername) : std::string("");

   std::unique_ptr<void, SnmpSingleSessionCloser> ss(snmp_sess_open(&session));
   if (!ss) {
      snmp_sess_perror_exception("snmpping", &session);
    }

   std::string username;
   if (session.securityModel == SNMP_SEC_MODEL_USM && session.securityName) {
      username.assign(session.securityName, session.securityNameLen > 0
                                                ? session.securityNameLen
                                                : strlen(session.securityName));
    } else {
      username = get_default_username();
   }
   if (username.size() > 32) {
      username.resize(32);
   }

   std::string testname = "snmpping-" + std::to_string(get_current_pid());
   if (testname.size() > 32) {
      testname.resize(32);
   }

   oid index[66] = {};
   size_t idx = 0;
   index[idx++] = static_cast<oid>(username.size());
   for (unsigned char ch : username) {
      index[idx++] = static_cast<oid>(ch);
   }
   index[idx++] = static_cast<oid>(testname.size());
   for (unsigned char ch : testname) {
      index[idx++] = static_cast<oid>(ch);
   }

   start_ping(ss.get(), index, idx, argv.get()[arg], ctx);

   try {
      wait_for_completion(ss.get(), index, idx, ctx);
      overall_stats(ss.get(), index, idx, ctx);
   } catch (...) {
      cleanup_ctl_table(ss.get(), index, idx, ctx.peername);
      throw;
   }
   cleanup_ctl_table(ss.get(), index, idx, ctx.peername);

   return ctx.output_lines;
}
