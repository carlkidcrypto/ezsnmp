/*
 * snmpdelta.cpp - Monitor bounded deltas of integer/counter SNMP variables.
 *
 * Portions of this file are subject to the following copyright(s). See
 * Net-SNMP's COPYING file for more details and other copyrights that may apply.
 * Copyright 1996 by Carnegie Mellon University.
 */

#include "snmpdelta.h"

#include <ctype.h>
#include <net-snmp/net-snmp-config.h>
#include <net-snmp/net-snmp-includes.h>
#ifdef HAVE_UNISTD_H
#include <unistd.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include <algorithm>
#include <chrono>
#include <cstring>
#include <fstream>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "exceptionsbase.h"
#include "helpers.h"
#include "thread_safety.h"

namespace {

constexpr size_t kMaxArgs = 256;
constexpr oid kSysUpTimeOid[9] = {1, 3, 6, 1, 2, 1, 1, 3, 0};
constexpr size_t kSysUpTimeLen = 9;

struct SnmpDeltaOptState {
   int period = 1;
   int sample_count = 1;
   int varbinds_per_packet = 60;
   bool dont_fix_pdus = false;
   bool deltat = false;
   bool timestamp = false;
   bool dosum = false;
   bool printmax = false;
   bool keep_seconds = false;
   bool table_form = false;
   std::string sum_label = "Sum";
   std::vector<std::string> file_oids;
   std::string opt_error;
};

// Protected by g_netsnmp_setup_mutex during ezsnmp_parse_args()
SnmpDeltaOptState g_snmpdelta_opt;

struct VarInfo {
   std::string name;
   std::vector<oid> info_oid;
   int type = 0;
   std::string descriptor;
   unsigned int value = 0;
   struct counter64 c64value = {0, 0};
   double max_val = 0.0;
   long last_time = 0;
   bool has_baseline = false;
   bool is_sum = false;
};

bool parse_positive_int(char const *str, int &out) {
   if (!str || str[0] == '\0') {
      return false;
   }
   char *endptr = nullptr;
   long const val = strtol(str, &endptr, 10);
   if (endptr == str || *endptr != '\0' || val < 1 || val > 86400) {
      return false;
   }
   out = static_cast<int>(val);
   return true;
}

void load_file_oids(char const *filename, SnmpDeltaOptState &opts) {
   std::ifstream ifs(filename);
   if (!ifs.is_open()) {
      opts.opt_error = "snmpdelta: cannot open config file: " + std::string(filename) + "\n";
      return;
   }
   std::string line;
   int line_num = 0;
   while (std::getline(ifs, line)) {
      ++line_num;
      while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) {
         line.pop_back();
      }
      if (line.empty() || line[0] == '#') {
         continue;
      }
      bool const all_space = std::all_of(line.begin(), line.end(),
                                         [](unsigned char c) { return std::isspace(c) != 0; });
      if (all_space) {
         continue;
      }
      if (opts.file_oids.size() >= kMaxArgs) {
         opts.opt_error = "Too many variables read at line " + std::to_string(line_num) + " of " +
                          std::string(filename) + "\n";
         return;
      }
      opts.file_oids.push_back(std::move(line));
   }
}

std::string build_descriptor(std::vector<oid> const &oid_vec) {
   std::string const full = print_objid_to_string(oid_vec.data(), oid_vec.size());
   if (full.empty()) {
      return "";
   }
   size_t pos = full.size();
   while (pos > 0 && !std::isalpha(static_cast<unsigned char>(full[pos - 1]))) {
      --pos;
   }
   while (pos > 0 && full[pos - 1] != '.') {
      --pos;
   }
   return full.substr(pos);
}

std::string format_timestamp(int period, bool keep_seconds) {
   std::time_t const now = std::time(nullptr);
   struct tm local_tm{};
#ifdef _WIN32
   localtime_s(&local_tm, &now);
#else
   localtime_r(&now, &local_tm);
#endif
   char buf[64] = {};
   if ((period % 60) != 0 || keep_seconds) {
      snprintf(buf, sizeof(buf), "[%02d:%02d:%02d %d/%d]", local_tm.tm_hour, local_tm.tm_min,
               local_tm.tm_sec, local_tm.tm_mon + 1, local_tm.tm_mday);
   } else {
      snprintf(buf, sizeof(buf), "[%02d:%02d %d/%d]", local_tm.tm_hour, local_tm.tm_min,
               local_tm.tm_mon + 1, local_tm.tm_mday);
   }
   return std::string(buf);
}

std::string format_counter64(struct counter64 const &c64) {
   char buf[64] = {};
   printU64(buf, &c64);
   return std::string(buf);
}

} // namespace

void snmpdelta_usage(void) {
   fprintf(stderr,
           "Usage: snmpdelta [-Cf] [-CF commandFile] [-CL SumName]\n"
           "\t[-Cs] [-Ck] [-Ct] [-CS] [-CT] [-Cm] [-Cv vars/pkt] [-Cp period] [-Cc count] ");
   snmp_parse_args_usage(stderr);
   fprintf(stderr, " oid [oid ...]\n");
   snmp_parse_args_descriptions(stderr);
   fprintf(stderr, "snmpdelta specific options\n");
   fprintf(stderr, "  -Cf\t\tDon't fix errors and retry the request.\n");
   fprintf(stderr, "  -CF config\tload OIDs from file\n");
   fprintf(stderr, "  -Cp period\tspecifies the poll period in seconds (default 1)\n");
   fprintf(stderr, "  -Cc count\tnumber of delta samples to collect (default 1)\n");
   fprintf(stderr, "  -Cv vars/pkt\tnumber of variables per packet (default 60)\n");
   fprintf(stderr, "  -Ck\t\tkeep seconds in output time\n");
   fprintf(stderr, "  -Cm\t\tshow max values\n");
   fprintf(stderr, "  -CS\t\tinclude sum of variables\n");
   fprintf(stderr, "  -Cs\t\tshow timestamps\n");
   fprintf(stderr, "  -Ct\t\tget timing from agent sysUpTime\n");
   fprintf(stderr, "  -CT\t\tprint output in tabular form\n");
   fprintf(stderr, "  -CL sumname\tspecifies the sum label (default Sum)\n");
}

void snmpdelta_optProc(int argc, char *const *argv, int opt) {
   if (opt != 'C' || !optarg) {
      return;
   }
   char const *cursor = optarg;
   while (*cursor) {
      char const flag = *cursor++;
      switch (flag) {
         case 'f':
            g_snmpdelta_opt.dont_fix_pdus = !g_snmpdelta_opt.dont_fix_pdus;
            break;
         case 'p':
            if (optind >= argc || !parse_positive_int(argv[optind++], g_snmpdelta_opt.period)) {
               g_snmpdelta_opt.opt_error = "Invalid -Cp poll period (expected positive integer)\n";
               return;
            }
            break;
         case 'c':
            if (optind >= argc ||
                !parse_positive_int(argv[optind++], g_snmpdelta_opt.sample_count)) {
               g_snmpdelta_opt.opt_error = "Invalid -Cc sample count (expected positive integer)\n";
               return;
            }
            break;
         case 'v':
            if (optind >= argc ||
                !parse_positive_int(argv[optind++], g_snmpdelta_opt.varbinds_per_packet)) {
               g_snmpdelta_opt.opt_error =
                   "Invalid -Cv varbinds per packet (expected positive integer)\n";
               return;
            }
            break;
         case 't':
            g_snmpdelta_opt.deltat = true;
            break;
         case 's':
            g_snmpdelta_opt.timestamp = true;
            break;
         case 'S':
            g_snmpdelta_opt.dosum = true;
            break;
         case 'm':
            g_snmpdelta_opt.printmax = true;
            break;
         case 'F':
            if (optind >= argc) {
               g_snmpdelta_opt.opt_error = "Missing filename argument for -CF\n";
               return;
            }
            load_file_oids(argv[optind++], g_snmpdelta_opt);
            if (!g_snmpdelta_opt.opt_error.empty()) {
               return;
            }
            break;
         case 'L':
            if (optind >= argc) {
               g_snmpdelta_opt.opt_error = "Missing label argument for -CL\n";
               return;
            }
            g_snmpdelta_opt.sum_label = argv[optind++];
            break;
         case 'k':
            g_snmpdelta_opt.keep_seconds = true;
            break;
         case 'T':
            g_snmpdelta_opt.table_form = true;
            break;
         default:
            g_snmpdelta_opt.opt_error = "Bad -C option: " + std::string(1, flag) + "\n";
            return;
      }
   }
}

std::vector<std::string> snmpdelta(std::vector<std::string> const &args,
                                   std::string const &init_app_name) {
   int argc = 0;
   std::unique_ptr<char *[], Deleter> argv = create_argv(args, argc);

   netsnmp_session session{};
   SnmpSessionCleanupGuard session_cleanup_guard(&session);

   netsnmp_thread_init(init_app_name);
   SOCK_STARTUP;
   SockCleanupGuard sock_cleanup_guard;

   int arg = 0;
   SnmpDeltaOptState opts;
   std::string parse_stderr;
   {
      std::lock_guard<std::mutex> lock(g_netsnmp_setup_mutex);
      g_snmpdelta_opt = SnmpDeltaOptState{};
      arg = ezsnmp_parse_args(argc, argv.get(), &session, "C:", snmpdelta_optProc, parse_stderr);
      opts = std::move(g_snmpdelta_opt);
      g_snmpdelta_opt = SnmpDeltaOptState{};
   }

   if (!opts.opt_error.empty()) {
      throw ParseErrorBase(opts.opt_error);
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

   std::vector<VarInfo> vars_info;
   for (auto const &file_oid : opts.file_oids) {
      VarInfo vi;
      vi.name = file_oid;
      vars_info.push_back(std::move(vi));
   }
   for (int i = arg; i < argc; ++i) {
      if (vars_info.size() >= kMaxArgs) {
         throw ParseErrorBase(std::string(argv[i]) + ": Too many variables specified (max " +
                              std::to_string(kMaxArgs) + ")\n");
      }
      VarInfo vi;
      vi.name = argv[i];
      vars_info.push_back(std::move(vi));
   }

   if (vars_info.empty()) {
      throw ParseErrorBase("snmpdelta: at least one OID must be specified.\n");
   }

   if (opts.dosum) {
      if (vars_info.size() >= kMaxArgs) {
         throw ParseErrorBase("Too many variables specified (max " + std::to_string(kMaxArgs) +
                              ")\n");
      }
      VarInfo sum_vi;
      sum_vi.is_sum = true;
      sum_vi.descriptor = opts.sum_label;
      vars_info.push_back(std::move(sum_vi));
   }

   std::string const gateway = session.peername ? std::string(session.peername) : std::string("");

   std::unique_ptr<void, SnmpSingleSessionCloser> ss(snmp_sess_open(&session));
   if (!ss) {
      snmp_sess_perror_exception("snmpdelta", &session);
   }

   std::vector<std::string> output;
   std::string table_header;
   if (opts.table_form && opts.timestamp) {
      table_header = gateway;
   }

   for (auto &vi : vars_info) {
      if (!vi.is_sum) {
         oid parsed[MAX_OID_LEN] = {};
         size_t parsed_len = MAX_OID_LEN;
         if (!snmp_parse_oid(vi.name.c_str(), parsed, &parsed_len)) {
            throw UnknownObjectIDErrorBase("snmpdelta: Unknown Object Identifier (" + vi.name +
                                           ")\n");
         }
         vi.info_oid.assign(parsed, parsed + parsed_len);
         vi.descriptor = build_descriptor(vi.info_oid);
         if (opts.table_form) {
            table_header += "\t" + vi.descriptor;
         }
      } else if (opts.table_form) {
         table_header += "\t" + vi.descriptor;
      }
   }

   if (opts.table_form && !table_header.empty()) {
      output.push_back(table_header);
   }

   int const total_polls = opts.sample_count + 1; // 1 baseline + sample_count deltas
   int const deltat_slot = opts.deltat ? 1 : 0;
   int vpp = (std::max)(1, opts.varbinds_per_packet - deltat_slot);

   for (int poll = 0; poll < total_polls; ++poll) {
      if (poll > 0) {
         std::this_thread::sleep_for(std::chrono::seconds(opts.period));
      }

      unsigned int running_sum = 0;
      std::string table_row;
      bool const is_delta_poll = (poll > 0);
      std::string const ts_str =
          opts.timestamp ? format_timestamp(opts.period, opts.keep_seconds) : "";

      if (is_delta_poll && opts.table_form) {
         table_row = ts_str;
      }

      size_t idx = 0;
      while (idx < vars_info.size()) {
         size_t const chunk_end = (std::min)(vars_info.size(), idx + static_cast<size_t>(vpp));

         std::unique_ptr<netsnmp_pdu, SnmpPduDeleter> pdu(snmp_pdu_create(SNMP_MSG_GET));
         if (!pdu) {
            throw GenericErrorBase("snmpdelta: Failed to create GET PDU\n");
         }

         if (opts.deltat) {
            snmp_add_null_var(pdu.get(), kSysUpTimeOid, kSysUpTimeLen);
         }

         bool has_oid_in_chunk = false;
         for (size_t i = idx; i < chunk_end; ++i) {
            if (!vars_info[i].is_sum) {
               snmp_add_null_var(pdu.get(), vars_info[i].info_oid.data(),
                                 vars_info[i].info_oid.size());
               has_oid_in_chunk = true;
            }
         }

         std::unique_ptr<netsnmp_pdu, SnmpPduDeleter> response;
         if (has_oid_in_chunk || opts.deltat) {
            netsnmp_pdu *raw_resp = nullptr;
            int const status = snmp_sess_synch_response(
                static_cast<struct session_list *>(ss.get()), pdu.release(), &raw_resp);
            response.reset(raw_resp);

            if (status == STAT_TIMEOUT) {
               throw TimeoutErrorBase("Timeout: No Response from " + gateway + "\n");
            }
            if (status != STAT_SUCCESS || !response) {
               snmp_single_sess_perror_exception("snmpdelta", ss.get());
            }
            if (response->errstat != SNMP_ERR_NOERROR) {
               throw PacketErrorBase(
                   "Error in packet: " + std::string(snmp_errstring(response->errstat)) + "\n");
            }
         }

         netsnmp_variable_list const *rvars = response ? response->variables : nullptr;
         long this_time = 1;
         if (opts.deltat) {
            if (!rvars || !rvars->val.integer) {
               throw PacketErrorBase("snmpdelta: Missing sysUpTime variable in reply\n");
            }
            this_time = static_cast<long>(*rvars->val.integer);
            rvars = rvars->next_variable;
         }

         for (size_t i = idx; i < chunk_end; ++i) {
            VarInfo &vi = vars_info[i];
            unsigned int delta_val = 0;
            struct counter64 c64_delta = {0, 0};

            if (!vi.is_sum) {
               if (!rvars || rvars->type == SNMP_NOSUCHOBJECT ||
                   rvars->type == SNMP_NOSUCHINSTANCE || !rvars->val.integer) {
                  throw PacketErrorBase("snmpdelta: Missing or non-numeric variable in reply for " +
                                        vi.name + "\n");
               }
               vi.type = rvars->type;
               if (rvars->type == ASN_COUNTER64 && rvars->val.counter64) {
                  if (vi.has_baseline) {
                     u64Subtract(rvars->val.counter64, &vi.c64value, &c64_delta);
                  }
                  vi.c64value = *rvars->val.counter64;
               } else {
                  unsigned int const curr = static_cast<unsigned int>(*rvars->val.integer);
                  if (vi.has_baseline) {
                     delta_val = curr - vi.value;
                  }
                  vi.value = curr;
               }
               rvars = rvars->next_variable;
            } else {
               delta_val = running_sum;
               running_sum = 0;
            }

            long delta_time = this_time - vi.last_time;
            if (delta_time <= 0) {
               delta_time = 100;
            }
            bool const had_baseline = vi.has_baseline;
            vi.last_time = this_time;
            vi.has_baseline = true;

            if (!had_baseline) {
               continue;
            }

            if (!vi.is_sum && vi.type != ASN_COUNTER64) {
               running_sum += delta_val;
            }

            double print_val = 0.0;
            char val_buf[128] = {};
            if (opts.deltat || opts.table_form) {
               if (vi.type == ASN_COUNTER64) {
                  throw ParseErrorBase("time delta and table form not supported for counter64s\n");
               }
               print_val =
                   (static_cast<double>(delta_val) * 100.0) / static_cast<double>(delta_time);
               if (opts.table_form) {
                  snprintf(val_buf, sizeof(val_buf), "\t%.2f", print_val);
                  table_row += val_buf;
               } else {
                  snprintf(val_buf, sizeof(val_buf), " /sec: %.2f", print_val);
               }
            } else {
               print_val = static_cast<double>(delta_val);
               if (vi.type == ASN_COUNTER64) {
                  snprintf(val_buf, sizeof(val_buf), " /%d sec: %s", opts.period,
                           format_counter64(c64_delta).c_str());
               } else {
                  snprintf(val_buf, sizeof(val_buf), " /%d sec: %u", opts.period, delta_val);
               }
            }

            if (!opts.table_form) {
               std::string line;
               if (!ts_str.empty()) {
                  line = ts_str + " " + vi.descriptor + val_buf;
               } else {
                  line = vi.descriptor + val_buf;
               }
               if (opts.printmax) {
                  if (print_val > vi.max_val) {
                     vi.max_val = print_val;
                  }
                  char max_buf[64] = {};
                  if (opts.deltat) {
                     snprintf(max_buf, sizeof(max_buf), "\t(Max: %.2f)", vi.max_val);
                  } else {
                     snprintf(max_buf, sizeof(max_buf), "\t(Max: %.0f)", vi.max_val);
                  }
                  line += max_buf;
               }
               output.push_back(std::move(line));
            }
         }

         idx = chunk_end;
      }

      if (is_delta_poll && opts.table_form) {
         output.push_back(std::move(table_row));
      }
   }

   return output;
}
