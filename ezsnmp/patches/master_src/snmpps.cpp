/*
 * snmpps.cpp - display process table on a network entity via SNMP.
 *
 * Portions of this file are subject to the following copyright(s). See
 * Net-SNMP's COPYING file for more details and other copyrights that may apply.
 * Copyright 1988, 1989, 1991, 1992 by Carnegie Mellon University.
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
#include <ctype.h>
#include <net-snmp/net-snmp-includes.h>
#include <stdio.h>
#include <sys/types.h>

#include <algorithm>
#include <cstring>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "exceptionsbase.h"
#include "helpers.h"
#include "snmpps.h"
#include "thread_safety.h"

namespace {

struct SnmpPsOptState {
   bool command_args = false;
   bool command_path = false;
   char topsort = 'n';
   std::string opt_error;
};

// Protected by g_netsnmp_setup_mutex during ezsnmp_parse_args()
SnmpPsOptState g_snmpps_opt;

struct HrSWRunEntry {
   unsigned long index = 0;
   std::string name;
   std::string path;
   std::string parameters;
   unsigned long type = 0;
   unsigned long status = 0;
   unsigned long perf_mem = 0;
   unsigned long perf_cpu = 0;
};

size_t add_null_oid(netsnmp_pdu *pdu, char const *mibnodename, oid const *index, size_t indexlen) {
   oid base[MAX_OID_LEN] = {};
   size_t base_length = MAX_OID_LEN;

   if (!snmp_parse_oid(mibnodename, base, &base_length)) {
      throw UnknownObjectIDErrorBase("couldn't find mib node " + std::string(mibnodename) + "\n");
   }

   if (base_length + indexlen > MAX_OID_LEN) {
      throw GenericErrorBase("internal error for " + std::string(mibnodename) + "\n");
   }

   if (index && indexlen > 0) {
      memcpy(&(base[base_length]), index, indexlen * sizeof(oid));
      base_length += indexlen;
   }
   snmp_add_null_var(pdu, base, base_length);
   return base_length;
}

std::vector<std::vector<oid>> collect_proc_suffixes(void *ss,
                                                    oid const *base,
                                                    size_t base_length,
                                                    std::string const &peername) {
   std::vector<std::vector<oid>> suffixes;

   std::unique_ptr<netsnmp_pdu, SnmpPduDeleter> pdu(snmp_pdu_create(SNMP_MSG_GETNEXT));
   if (!pdu) {
      throw GenericErrorBase("snmpps: Failed to create GETNEXT PDU\n");
   }
   snmp_add_null_var(pdu.get(), base, base_length);

   bool running = true;
   while (running) {
      netsnmp_pdu *raw_response = nullptr;
      int const status = snmp_sess_synch_response(static_cast<struct session_list *>(ss),
                                                  pdu.release(), &raw_response);
      std::unique_ptr<netsnmp_pdu, SnmpPduDeleter> response(raw_response);

      if (status == STAT_TIMEOUT) {
         throw TimeoutErrorBase("Timeout: No Response from " + peername + "\n");
      }
      if (status != STAT_SUCCESS || !response) {
         snmp_single_sess_perror_exception("snmpps", ss);
      }
      if (response->errstat != SNMP_ERR_NOERROR) {
         throw PacketErrorBase(
             "snmpps: Error in packet: " + std::string(snmp_errstring(response->errstat)) + "\n");
      }

      netsnmp_variable_list const *var = response->variables;
      if (!var ||
          snmp_oid_compare(var->name, (std::min)(base_length, var->name_length), base,
                           base_length) != 0 ||
          var->type == SNMP_NOSUCHINSTANCE || var->type == SNMP_NOSUCHOBJECT ||
          var->type == SNMP_ENDOFMIBVIEW) {
         running = false;
      } else {
         if (var->name_length > base_length) {
            suffixes.emplace_back(var->name + base_length, var->name + var->name_length);
         }
         pdu.reset(snmp_pdu_create(SNMP_MSG_GETNEXT));
         if (!pdu) {
            throw GenericErrorBase("snmpps: Failed to create next GETNEXT PDU\n");
         }
         snmp_add_null_var(pdu.get(), var->name, var->name_length);
      }
   }

   return suffixes;
}

bool read_string_var(netsnmp_variable_list const *var, std::string &out) {
   if (!var || var->type == SNMP_NOSUCHINSTANCE || var->type == SNMP_NOSUCHOBJECT ||
       !var->val.string) {
      return false;
   }
   out.assign(reinterpret_cast<char const *>(var->val.string), var->val_len);
   return true;
}

bool read_ulong_var(netsnmp_variable_list const *var, unsigned long &out) {
   if (!var || var->type == SNMP_NOSUCHINSTANCE || var->type == SNMP_NOSUCHOBJECT ||
       !var->val.integer) {
      return false;
   }
   out = static_cast<unsigned long>(*var->val.integer);
   return true;
}

std::vector<HrSWRunEntry> collect_processes(void *ss, std::string const &peername) {
   oid base[MAX_OID_LEN] = {};
   size_t base_length = MAX_OID_LEN;
   if (!snmp_parse_oid("HOST-RESOURCES-MIB::hrSWRunIndex", base, &base_length)) {
      throw UnknownObjectIDErrorBase("couldn't find mib node HOST-RESOURCES-MIB::hrSWRunIndex\n");
   }

   std::vector<std::vector<oid>> const suffixes =
       collect_proc_suffixes(ss, base, base_length, peername);

   std::vector<HrSWRunEntry> procs;
   procs.reserve(suffixes.size());

   for (auto const &suffix : suffixes) {
      if (suffix.empty()) {
         continue;
      }
      std::unique_ptr<netsnmp_pdu, SnmpPduDeleter> pdu(snmp_pdu_create(SNMP_MSG_GET));
      if (!pdu) {
         throw GenericErrorBase("snmpps: Failed to create GET PDU\n");
      }
      add_null_oid(pdu.get(), "HOST-RESOURCES-MIB::hrSWRunName", suffix.data(), suffix.size());
      add_null_oid(pdu.get(), "HOST-RESOURCES-MIB::hrSWRunID", suffix.data(), suffix.size());
      add_null_oid(pdu.get(), "HOST-RESOURCES-MIB::hrSWRunPath", suffix.data(), suffix.size());
      add_null_oid(pdu.get(), "HOST-RESOURCES-MIB::hrSWRunParameters", suffix.data(),
                   suffix.size());
      add_null_oid(pdu.get(), "HOST-RESOURCES-MIB::hrSWRunType", suffix.data(), suffix.size());
      add_null_oid(pdu.get(), "HOST-RESOURCES-MIB::hrSWRunStatus", suffix.data(), suffix.size());
      add_null_oid(pdu.get(), "HOST-RESOURCES-MIB::hrSWRunPerfCPU", suffix.data(), suffix.size());
      add_null_oid(pdu.get(), "HOST-RESOURCES-MIB::hrSWRunPerfMem", suffix.data(), suffix.size());

      netsnmp_pdu *raw_response = nullptr;
      int const status = snmp_sess_synch_response(static_cast<struct session_list *>(ss),
                                                  pdu.release(), &raw_response);
      std::unique_ptr<netsnmp_pdu, SnmpPduDeleter> response(raw_response);

      if (status == STAT_TIMEOUT) {
         throw TimeoutErrorBase("Timeout: No Response from " + peername + "\n");
      }
      if (status != STAT_SUCCESS || !response) {
         snmp_single_sess_perror_exception("snmpps", ss);
      }
      if (response->errstat != SNMP_ERR_NOERROR) {
         // Process may have exited between walk and GET; skip cleanly
         continue;
      }

      HrSWRunEntry entry;
      entry.index = static_cast<unsigned long>(suffix[0]);

      netsnmp_variable_list const *vlp = response->variables;
      if (!read_string_var(vlp, entry.name)) {
         continue;
      }
      vlp = vlp->next_variable;
      // hrSWRunID is an OID; verify presence without requiring integer type
      if (!vlp || vlp->type == SNMP_NOSUCHINSTANCE || vlp->type == SNMP_NOSUCHOBJECT) {
         continue;
      }
      vlp = vlp->next_variable;
      if (!read_string_var(vlp, entry.path)) {
         continue;
      }
      vlp = vlp->next_variable;
      if (!read_string_var(vlp, entry.parameters)) {
         continue;
      }
      vlp = vlp->next_variable;
      if (!read_ulong_var(vlp, entry.type)) {
         continue;
      }
      vlp = vlp->next_variable;
      if (!read_ulong_var(vlp, entry.status)) {
         continue;
      }
      vlp = vlp->next_variable;
      if (!read_ulong_var(vlp, entry.perf_cpu)) {
         continue;
      }
      vlp = vlp->next_variable;
      if (!read_ulong_var(vlp, entry.perf_mem)) {
         continue;
      }

      procs.push_back(std::move(entry));
   }

   return procs;
}

std::string format_centisec(unsigned long csec) {
   unsigned long const day = csec / 100UL / 3600UL / 24UL;
   csec -= day * 100UL * 3600UL * 24UL;
   unsigned long const hour = csec / 100UL / 3600UL;
   csec -= hour * 100UL * 3600UL;
   unsigned long const min = csec / 100UL / 60UL;
   csec -= min * 100UL * 60UL;
   unsigned long const sec = csec / 100UL;
   csec -= sec * 100UL;

   char buf[128] = {};
   if (day > 0) {
      snprintf(buf, sizeof(buf), "%lud%02lu:%02lu:%02lu.%02lu", day, hour, min, sec, csec);
   } else if (hour > 0) {
      snprintf(buf, sizeof(buf), "%lu:%02lu:%02lu.%02lu", hour, min, sec, csec);
   } else if (min > 0) {
      snprintf(buf, sizeof(buf), "%lu:%02lu.%02lu", min, sec, csec);
   } else {
      snprintf(buf, sizeof(buf), "%lu.%02lu", sec, csec);
   }
   return std::string(buf);
}

std::string format_humanmem(unsigned long mem) {
   char buf[32] = {};
   if (mem >= 1024UL * 1024UL) {
      snprintf(buf, sizeof(buf), "%4.2fGB", static_cast<double>(mem) / (1024.0 * 1024.0));
   } else if (mem >= 1024UL) {
      snprintf(buf, sizeof(buf), "%4.2fMB", static_cast<double>(mem) / 1024.0);
   } else {
      snprintf(buf, sizeof(buf), "%4.2fkB", static_cast<double>(mem));
   }
   return std::string(buf);
}

char const *run_type_label(unsigned long run_type) {
   switch (run_type) {
      case 1:
         return "Unkn";
      case 2:
         return "Os";
      case 3:
         return "Drvr";
      case 4:
         return "Appl";
      default:
         return "?";
   }
}

char const *run_status_label(unsigned long run_status) {
   switch (run_status) {
      case 1:
         return "Run";
      case 2:
         return "Wait";
      case 3:
         return "Event";
      case 4:
         return "Inval";
      default:
         return "?";
   }
}

} // namespace

void snmpps_usage(void) {
   fprintf(stderr, "Usage: snmpps [-Cp] [-Ca] [-C m | n | t] AGENT");
   snmp_parse_args_usage(stderr);
   fprintf(stderr, "\n\n");
   snmp_parse_args_descriptions(stderr);
   fprintf(stderr, "\nsnmpps options:\n");
   fprintf(stderr, "\t-Cp\tShow hrSWRunPath instead of hrSWRunName\n");
   fprintf(stderr, "\t-Ca\tShow hrSWRunParameters in addition to hrSWRunName/Path\n");
   fprintf(stderr, "\t-Ct\tSort processes according to CPU time used\n");
   fprintf(stderr, "\t-Cm\tSort processes according to memory usage\n");
   fprintf(stderr, "\t-Cn\tSort processes by PID number (default)\n");
}

void snmpps_optProc(int argc, char *const *argv, int opt) {
   (void)argc;
   (void)argv;
   if (opt != 'C' || !optarg) {
      return;
   }
   char const *cursor = optarg;
   while (*cursor) {
      char const flag = *cursor++;
      switch (flag) {
         case 'a':
            g_snmpps_opt.command_args = true;
            break;
         case 'p':
            g_snmpps_opt.command_path = true;
            break;
         case 'm':
         case 'n':
         case 't':
            g_snmpps_opt.topsort = flag;
            break;
         default:
            g_snmpps_opt.opt_error = "Unknown flag passed to -C: " + std::string(1, flag) + "\n";
            return;
      }
   }
}

std::vector<std::string> snmpps(std::vector<std::string> const &args,
                                std::string const &init_app_name) {
   int argc = 0;
   std::unique_ptr<char *[], Deleter> argv = create_argv(args, argc);

   netsnmp_session session{};
   SnmpSessionCleanupGuard session_cleanup_guard(&session);

   netsnmp_thread_init(init_app_name);
   SOCK_STARTUP;
   SockCleanupGuard sock_cleanup_guard;

   int arg = 0;
   bool command_args = false;
   bool command_path = false;
   char topsort = 'n';
   std::string opt_error;
   std::string parse_stderr;
   {
      std::lock_guard<std::mutex> lock(g_netsnmp_setup_mutex);
      g_snmpps_opt = SnmpPsOptState{};
      arg = ezsnmp_parse_args(argc, argv.get(), &session, "C:", snmpps_optProc, parse_stderr);
      command_args = g_snmpps_opt.command_args;
      command_path = g_snmpps_opt.command_path;
      topsort = g_snmpps_opt.topsort;
      opt_error = std::move(g_snmpps_opt.opt_error);
      g_snmpps_opt.opt_error.clear();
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

   if (arg != argc) {
      throw ParseErrorBase("snmpps: extra argument: " + std::string(argv[arg]) + "\n");
   }

   std::string const peername = session.peername ? std::string(session.peername) : std::string("");

   std::unique_ptr<void, SnmpSingleSessionCloser> ss(snmp_sess_open(&session));
   if (!ss) {
      snmp_sess_perror_exception("snmpps", &session);
   }

   std::vector<HrSWRunEntry> procs = collect_processes(ss.get(), peername);
   if (procs.empty()) {
      throw GenericErrorBase("snmpps: no processes found\n");
   }

   if (topsort == 'm') {
      std::sort(procs.begin(), procs.end(), [](HrSWRunEntry const &a, HrSWRunEntry const &b) {
         return a.perf_mem > b.perf_mem;
      });
   } else if (topsort == 't') {
      std::sort(procs.begin(), procs.end(), [](HrSWRunEntry const &a, HrSWRunEntry const &b) {
         return a.perf_cpu > b.perf_cpu;
      });
   } else {
      std::sort(procs.begin(), procs.end(),
                [](HrSWRunEntry const &a, HrSWRunEntry const &b) { return a.index < b.index; });
   }

   std::vector<std::string> output;
   output.reserve(procs.size() + 1);

   char header_buf[128] = {};
   snprintf(header_buf, sizeof(header_buf), "%7s %4s %6s %10s %11s %-10s", "Index", "Type",
            "Status", "Memory", "CPU", "Command");
   output.emplace_back(header_buf);

   for (auto const &proc : procs) {
      std::string const mem_str = format_humanmem(proc.perf_mem);
      std::string const cpu_str = format_centisec(proc.perf_cpu);
      std::string const &cmd_str = (command_path && !proc.path.empty()) ? proc.path : proc.name;
      std::string const &params_str = command_args ? proc.parameters : std::string("");

      char prefix_buf[128] = {};
      snprintf(prefix_buf, sizeof(prefix_buf), "%7lu %4s %6s %10s %11.11s ", proc.index,
               run_type_label(proc.type), run_status_label(proc.status), mem_str.c_str(),
               cpu_str.c_str());

      std::string line = std::string(prefix_buf) + cmd_str;
      if (!params_str.empty()) {
         line += " " + params_str;
      }
      output.push_back(std::move(line));
   }

   return output;
}
