/*
 * snmpnetstat.cpp - display network status from a remote entity via SNMP.
 *
 * Portions of this file are subject to the following copyright(s). See
 * Net-SNMP's COPYING file for more details and other copyrights that may apply.
 * Copyright (c) 1983, 1988, 1993 Regents of the University of California.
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
#include <net-snmp/net-snmp-includes.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "exceptionsbase.h"
#include "helpers.h"
#include "snmpnetstat.h"
#include "thread_safety.h"

namespace {

struct SnmpNetstatOptState {
   bool show_all = false;        // -Ca: show all sockets (including servers)
   bool show_bytes = false;      // -Cb / -Co: show bytes instead of packets
   bool show_dropped = false;    // -Cd: show dropped packets
   bool show_interfaces = false; // -Ci: show interface table
   bool numeric_only = false;    // -Cn: show numeric addresses
   bool show_routes = false;     // -Cr: show routing table
   bool show_stats = false;      // -Cs: show protocol statistics
   int max_repeaters = 32;       // -CR <num>: GETBULK max-repeaters
   std::string iface_filter;     // -CI <iface>: filter interface name
   std::string proto_filter;     // -Cp <proto>: protocol filter
   std::string opt_error;
};

// Protected by g_netsnmp_setup_mutex during ezsnmp_parse_args()
SnmpNetstatOptState g_snmpnetstat_opt;

std::string to_lower_ascii(std::string s) {
   for (char &ch : s) {
      ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
   }
   return s;
}

bool parse_positive_int(char const *text, int &out) {
   if (!text || text[0] == '\0') {
      return false;
   }
   char *end = nullptr;
   long const val = std::strtol(text, &end, 10);
   if (!end || *end != '\0' || val <= 0 || val > 65535) {
      return false;
   }
   out = static_cast<int>(val);
   return true;
}

bool is_known_protocol(std::string const &proto) {
   return proto == "tcp" || proto == "udp" || proto == "ip" || proto == "icmp" || proto == "tcp6" ||
          proto == "udp6" || proto == "ip6" || proto == "icmp6";
}

char const *tcp_state_name(long state) {
   switch (state) {
      case 1:
         return "CLOSED";
      case 2:
         return "LISTEN";
      case 3:
         return "SYN_SENT";
      case 4:
         return "SYN_RCVD";
      case 5:
         return "ESTABLISHED";
      case 6:
         return "FIN_WAIT1";
      case 7:
         return "FIN_WAIT2";
      case 8:
         return "CLOSE_WAIT";
      case 9:
         return "LAST_ACK";
      case 10:
         return "CLOSING";
      case 11:
         return "TIME_WAIT";
      case 12:
         return "DELETE_TCB";
      default:
         return "UNKNOWN";
   }
}

char const *route_type_flags(long rtype) {
   switch (rtype) {
      case 3:
         return "U";
      case 4:
         return "UG";
      default:
         return "U";
   }
}

std::string format_ipv4_octets(unsigned char const *bytes, size_t len) {
   if (!bytes || len < 4) {
      return "0.0.0.0";
   }
   char buf[32] = {};
   std::snprintf(buf, sizeof(buf), "%u.%u.%u.%u", static_cast<unsigned>(bytes[0]),
                 static_cast<unsigned>(bytes[1]), static_cast<unsigned>(bytes[2]),
                 static_cast<unsigned>(bytes[3]));
   return std::string(buf);
}

std::string format_ipv4_from_oids(oid const *parts) {
   char buf[32] = {};
   std::snprintf(buf, sizeof(buf), "%lu.%lu.%lu.%lu", static_cast<unsigned long>(parts[0] & 0xff),
                 static_cast<unsigned long>(parts[1] & 0xff),
                 static_cast<unsigned long>(parts[2] & 0xff),
                 static_cast<unsigned long>(parts[3] & 0xff));
   return std::string(buf);
}

std::string format_endpoint(std::string const &ip, unsigned long port) {
   if (port == 0) {
      return ip + ".*";
   }
   return ip + "." + std::to_string(port);
}

unsigned long var_to_ulong(netsnmp_variable_list const *var) {
   if (!var || !var->val.integer) {
      return 0;
   }
   if (var->type == ASN_INTEGER || var->type == ASN_COUNTER || var->type == ASN_GAUGE ||
       var->type == ASN_TIMETICKS || var->type == ASN_UNSIGNED) {
      return static_cast<unsigned long>(*var->val.integer);
   }
   return 0;
}

std::string var_to_string(netsnmp_variable_list const *var) {
   if (!var || !var->val.string || var->val_len == 0) {
      return "";
   }
   if (var->type == ASN_OCTET_STR) {
      return std::string(reinterpret_cast<char const *>(var->val.string), var->val_len);
   }
   if (var->type == ASN_IPADDRESS && var->val_len >= 4) {
      return format_ipv4_octets(var->val.string, var->val_len);
   }
   return "";
}

struct WalkRow {
   std::vector<oid> suffix;
   unsigned long ulong_val = 0;
   std::string str_val;
};

std::vector<WalkRow> walk_subtree(void *ss,
                                  oid const *base,
                                  size_t base_len,
                                  std::string const &peername) {
   std::vector<WalkRow> rows;
   std::vector<oid> cur(base, base + base_len);

   while (true) {
      std::unique_ptr<netsnmp_pdu, SnmpPduDeleter> pdu(snmp_pdu_create(SNMP_MSG_GETNEXT));
      if (!pdu) {
         throw GenericErrorBase("snmpnetstat: Failed to create GETNEXT PDU\n");
      }
      snmp_add_null_var(pdu.get(), cur.data(), cur.size());

      netsnmp_pdu *raw_resp = nullptr;
      int const status = snmp_sess_synch_response(static_cast<struct session_list *>(ss),
                                                  pdu.release(), &raw_resp);
      std::unique_ptr<netsnmp_pdu, SnmpPduDeleter> resp(raw_resp);

      if (status == STAT_TIMEOUT) {
         throw TimeoutErrorBase("Timeout: No Response from " + peername + "\n");
      }
      if (status != STAT_SUCCESS || !resp) {
         snmp_single_sess_perror_exception("snmpnetstat", ss);
      }
      if (resp->errstat != SNMP_ERR_NOERROR) {
         if (resp->errstat == SNMP_ERR_NOSUCHNAME) {
            break;
         }
         throw PacketErrorBase(
             "snmpnetstat: Error in packet: " + std::string(snmp_errstring(resp->errstat)) + "\n");
      }

      netsnmp_variable_list const *var = resp->variables;
      if (!var || var->type == SNMP_ENDOFMIBVIEW || var->type == SNMP_NOSUCHOBJECT ||
          var->type == SNMP_NOSUCHINSTANCE ||
          snmp_oid_compare(var->name, (std::min)(base_len, var->name_length), base, base_len) !=
              0) {
         break;
      }

      WalkRow row;
      if (var->name_length > base_len) {
         row.suffix.assign(var->name + base_len, var->name + var->name_length);
      }
      row.ulong_val = var_to_ulong(var);
      row.str_val = var_to_string(var);
      rows.push_back(std::move(row));

      cur.assign(var->name, var->name + var->name_length);
   }

   return rows;
}

std::unique_ptr<netsnmp_pdu, SnmpPduDeleter> fetch_row_columns(
    void *ss, std::vector<std::vector<oid>> const &col_oids, std::string const &peername) {
   std::unique_ptr<netsnmp_pdu, SnmpPduDeleter> pdu(snmp_pdu_create(SNMP_MSG_GET));
   if (!pdu) {
      throw GenericErrorBase("snmpnetstat: Failed to create GET PDU\n");
   }
   for (auto const &full_oid : col_oids) {
      snmp_add_null_var(pdu.get(), full_oid.data(), full_oid.size());
   }

   netsnmp_pdu *raw_resp = nullptr;
   int const status =
       snmp_sess_synch_response(static_cast<struct session_list *>(ss), pdu.release(), &raw_resp);
   std::unique_ptr<netsnmp_pdu, SnmpPduDeleter> resp(raw_resp);

   if (status == STAT_TIMEOUT) {
      throw TimeoutErrorBase("Timeout: No Response from " + peername + "\n");
   }
   if (status != STAT_SUCCESS || !resp) {
      snmp_single_sess_perror_exception("snmpnetstat", ss);
   }
   return resp;
}

std::vector<oid> append_suffix(oid const *base, size_t base_len, std::vector<oid> const &suffix) {
   std::vector<oid> out(base, base + base_len);
   out.insert(out.end(), suffix.begin(), suffix.end());
   return out;
}

std::vector<std::string> run_interface_mode(void *ss,
                                            SnmpNetstatOptState const &opts,
                                            std::string const &peername) {
   // IF-MIB::ifTable columns
   static oid const kIfIndex[] = {1, 3, 6, 1, 2, 1, 2, 2, 1, 1};
   static oid const kIfDescr[] = {1, 3, 6, 1, 2, 1, 2, 2, 1, 2};
   static oid const kIfMtu[] = {1, 3, 6, 1, 2, 1, 2, 2, 1, 4};
   static oid const kIfInOctets[] = {1, 3, 6, 1, 2, 1, 2, 2, 1, 10};
   static oid const kIfInUcastPkts[] = {1, 3, 6, 1, 2, 1, 2, 2, 1, 11};
   static oid const kIfInErrors[] = {1, 3, 6, 1, 2, 1, 2, 2, 1, 14};
   static oid const kIfOutOctets[] = {1, 3, 6, 1, 2, 1, 2, 2, 1, 16};
   static oid const kIfOutUcastPkts[] = {1, 3, 6, 1, 2, 1, 2, 2, 1, 17};
   static oid const kIfOutDiscards[] = {1, 3, 6, 1, 2, 1, 2, 2, 1, 19};
   static oid const kIfOutErrors[] = {1, 3, 6, 1, 2, 1, 2, 2, 1, 20};

   std::vector<std::string> lines;
   char hdr[256] = {};
   if (opts.show_bytes) {
      std::snprintf(hdr, sizeof(hdr), "%-16s %6s %12s %8s %12s %8s%s", "Name", "Mtu", "Ibytes",
                    "Ierrs", "Obytes", "Oerrs", opts.show_dropped ? "     Drop" : "");
   } else {
      std::snprintf(hdr, sizeof(hdr), "%-16s %6s %12s %8s %12s %8s%s", "Name", "Mtu", "Ipkts",
                    "Ierrs", "Opkts", "Oerrs", opts.show_dropped ? "     Drop" : "");
   }
   lines.emplace_back(hdr);

   auto const indices = walk_subtree(ss, kIfIndex, OID_LENGTH(kIfIndex), peername);
   for (auto const &row : indices) {
      if (row.suffix.empty()) {
         continue;
      }
      std::vector<std::vector<oid>> cols = {
          append_suffix(kIfDescr, OID_LENGTH(kIfDescr), row.suffix),
          append_suffix(kIfMtu, OID_LENGTH(kIfMtu), row.suffix),
          append_suffix(opts.show_bytes ? kIfInOctets : kIfInUcastPkts, OID_LENGTH(kIfInOctets),
                        row.suffix),
          append_suffix(kIfInErrors, OID_LENGTH(kIfInErrors), row.suffix),
          append_suffix(opts.show_bytes ? kIfOutOctets : kIfOutUcastPkts, OID_LENGTH(kIfOutOctets),
                        row.suffix),
          append_suffix(kIfOutErrors, OID_LENGTH(kIfOutErrors), row.suffix),
          append_suffix(kIfOutDiscards, OID_LENGTH(kIfOutDiscards), row.suffix),
      };
      auto resp = fetch_row_columns(ss, cols, peername);
      netsnmp_variable_list const *v = resp->variables;
      std::string name = v ? var_to_string(v) : "";
      if (!opts.iface_filter.empty() && name != opts.iface_filter) {
         continue;
      }
      unsigned long mtu = 0;
      unsigned long in_cnt = 0;
      unsigned long in_err = 0;
      unsigned long out_cnt = 0;
      unsigned long out_err = 0;
      unsigned long drop = 0;
      if (v && (v = v->next_variable)) {
         mtu = var_to_ulong(v);
      }
      if (v && (v = v->next_variable)) {
         in_cnt = var_to_ulong(v);
      }
      if (v && (v = v->next_variable)) {
         in_err = var_to_ulong(v);
      }
      if (v && (v = v->next_variable)) {
         out_cnt = var_to_ulong(v);
      }
      if (v && (v = v->next_variable)) {
         out_err = var_to_ulong(v);
      }
      if (v && (v = v->next_variable)) {
         drop = var_to_ulong(v);
      }

      char line[256] = {};
      if (opts.show_dropped) {
         std::snprintf(line, sizeof(line), "%-16s %6lu %12lu %8lu %12lu %8lu %8lu", name.c_str(),
                       mtu, in_cnt, in_err, out_cnt, out_err, drop);
      } else {
         std::snprintf(line, sizeof(line), "%-16s %6lu %12lu %8lu %12lu %8lu", name.c_str(), mtu,
                       in_cnt, in_err, out_cnt, out_err);
      }
      lines.emplace_back(line);
   }
   return lines;
}

std::vector<std::string> run_route_mode(void *ss, std::string const &peername) {
   // RFC1213-MIB::ipRouteTable columns
   static oid const kRouteDest[] = {1, 3, 6, 1, 2, 1, 4, 21, 1, 1};
   static oid const kRouteIfIndex[] = {1, 3, 6, 1, 2, 1, 4, 21, 1, 2};
   static oid const kRouteNextHop[] = {1, 3, 6, 1, 2, 1, 4, 21, 1, 7};
   static oid const kRouteType[] = {1, 3, 6, 1, 2, 1, 4, 21, 1, 8};
   static oid const kRouteMask[] = {1, 3, 6, 1, 2, 1, 4, 21, 1, 11};

   std::vector<std::string> lines;
   char hdr[160] = {};
   std::snprintf(hdr, sizeof(hdr), "%-18s %-18s %-18s %-6s %s", "Destination", "Gateway", "Mask",
                 "Flags", "Interface");
   lines.emplace_back(hdr);

   auto const routes = walk_subtree(ss, kRouteDest, OID_LENGTH(kRouteDest), peername);
   for (auto const &row : routes) {
      if (row.suffix.empty()) {
         continue;
      }
      std::vector<std::vector<oid>> cols = {
          append_suffix(kRouteNextHop, OID_LENGTH(kRouteNextHop), row.suffix),
          append_suffix(kRouteMask, OID_LENGTH(kRouteMask), row.suffix),
          append_suffix(kRouteType, OID_LENGTH(kRouteType), row.suffix),
          append_suffix(kRouteIfIndex, OID_LENGTH(kRouteIfIndex), row.suffix),
      };
      auto resp = fetch_row_columns(ss, cols, peername);
      netsnmp_variable_list const *v = resp->variables;
      std::string const gw = v ? var_to_string(v) : "0.0.0.0";
      std::string mask = "0.0.0.0";
      long rtype = 3;
      unsigned long if_idx = 0;
      if (v && (v = v->next_variable)) {
         mask = var_to_string(v);
      }
      if (v && (v = v->next_variable)) {
         rtype = static_cast<long>(var_to_ulong(v));
      }
      if (v && (v = v->next_variable)) {
         if_idx = var_to_ulong(v);
      }

      char line[160] = {};
      std::snprintf(line, sizeof(line), "%-18s %-18s %-18s %-6s if%lu", row.str_val.c_str(),
                    gw.c_str(), mask.c_str(), route_type_flags(rtype), if_idx);
      lines.emplace_back(line);
   }
   return lines;
}

void append_stat_group(void *ss,
                       char const *group_name,
                       std::vector<std::pair<char const *, std::vector<oid>>> const &counters,
                       std::string const &peername,
                       std::vector<std::string> &lines) {
   std::vector<std::vector<oid>> oids;
   oids.reserve(counters.size());
   for (auto const &c : counters) {
      oids.push_back(c.second);
   }
   auto resp = fetch_row_columns(ss, oids, peername);
   lines.emplace_back(std::string(group_name) + ":");
   netsnmp_variable_list const *v = resp->variables;
   for (size_t i = 0; i < counters.size() && v; ++i, v = v->next_variable) {
      if (v->type == SNMP_NOSUCHOBJECT || v->type == SNMP_NOSUCHINSTANCE) {
         continue;
      }
      lines.emplace_back("    " + std::to_string(var_to_ulong(v)) + " " + counters[i].first);
   }
}

std::vector<std::string> run_stats_mode(void *ss,
                                        SnmpNetstatOptState const &opts,
                                        std::string const &peername) {
   std::vector<std::string> lines;
   auto want = [&opts](char const *p) {
      return opts.proto_filter.empty() || opts.proto_filter == p;
   };

   if (want("ip") || want("ip6")) {
      append_stat_group(ss, "ip",
                        {
                            {"total packets received", {1, 3, 6, 1, 2, 1, 4, 3, 0}},
                            {"forwarded", {1, 3, 6, 1, 2, 1, 4, 6, 0}},
                            {"incoming packets delivered", {1, 3, 6, 1, 2, 1, 4, 9, 0}},
                            {"requests sent out", {1, 3, 6, 1, 2, 1, 4, 10, 0}},
                        },
                        peername, lines);
   }
   if (want("icmp") || want("icmp6")) {
      append_stat_group(ss, "icmp",
                        {
                            {"messages received", {1, 3, 6, 1, 2, 1, 5, 1, 0}},
                            {"input errors", {1, 3, 6, 1, 2, 1, 5, 2, 0}},
                            {"messages sent", {1, 3, 6, 1, 2, 1, 5, 14, 0}},
                            {"output errors", {1, 3, 6, 1, 2, 1, 5, 15, 0}},
                        },
                        peername, lines);
   }
   if (want("tcp") || want("tcp6")) {
      append_stat_group(ss, "tcp",
                        {
                            {"active opens", {1, 3, 6, 1, 2, 1, 6, 5, 0}},
                            {"passive opens", {1, 3, 6, 1, 2, 1, 6, 6, 0}},
                            {"segments received", {1, 3, 6, 1, 2, 1, 6, 10, 0}},
                            {"segments sent", {1, 3, 6, 1, 2, 1, 6, 11, 0}},
                            {"segments retransmitted", {1, 3, 6, 1, 2, 1, 6, 12, 0}},
                        },
                        peername, lines);
   }
   if (want("udp") || want("udp6")) {
      append_stat_group(ss, "udp",
                        {
                            {"datagrams received", {1, 3, 6, 1, 2, 1, 7, 1, 0}},
                            {"no port", {1, 3, 6, 1, 2, 1, 7, 2, 0}},
                            {"receive errors", {1, 3, 6, 1, 2, 1, 7, 3, 0}},
                            {"datagrams sent", {1, 3, 6, 1, 2, 1, 7, 4, 0}},
                        },
                        peername, lines);
   }
   return lines;
}

std::vector<std::string> run_connections_mode(void *ss,
                                              SnmpNetstatOptState const &opts,
                                              std::string const &peername) {
   static oid const kTcpConnState[] = {1, 3, 6, 1, 2, 1, 6, 13, 1, 1};
   static oid const kUdpLocalAddr[] = {1, 3, 6, 1, 2, 1, 7, 5, 1, 1};

   std::vector<std::string> lines;
   char hdr[160] = {};
   std::snprintf(hdr, sizeof(hdr), "%-6s %-24s %-24s %s", "Proto", "Local Address",
                 "Foreign Address", "(state)");
   lines.emplace_back(hdr);

   bool const want_tcp =
       opts.proto_filter.empty() || opts.proto_filter == "tcp" || opts.proto_filter == "tcp6";
   bool const want_udp =
       opts.proto_filter.empty() || opts.proto_filter == "udp" || opts.proto_filter == "udp6";

   if (want_tcp) {
      auto const tcp_rows = walk_subtree(ss, kTcpConnState, OID_LENGTH(kTcpConnState), peername);
      for (auto const &row : tcp_rows) {
         // tcpConnTable index: localIP(4).localPort(1).remIP(4).remPort(1) = 10 sub-ids
         if (row.suffix.size() < 10) {
            continue;
         }
         long const state = static_cast<long>(row.ulong_val);
         if (!opts.show_all && state == 2) {
            continue;
         }
         std::string const local =
             format_endpoint(format_ipv4_from_oids(&row.suffix[0]), row.suffix[4]);
         std::string const remote =
             format_endpoint(format_ipv4_from_oids(&row.suffix[5]), row.suffix[9]);
         char line[160] = {};
         std::snprintf(line, sizeof(line), "%-6s %-24s %-24s %s", "tcp", local.c_str(),
                       remote.c_str(), tcp_state_name(state));
         lines.emplace_back(line);
      }
   }

   if (want_udp) {
      auto const udp_rows = walk_subtree(ss, kUdpLocalAddr, OID_LENGTH(kUdpLocalAddr), peername);
      for (auto const &row : udp_rows) {
         // udpTable index: localIP(4).localPort(1) = 5 sub-ids
         if (row.suffix.size() < 5) {
            continue;
         }
         std::string const local =
             format_endpoint(format_ipv4_from_oids(&row.suffix[0]), row.suffix[4]);
         char line[160] = {};
         std::snprintf(line, sizeof(line), "%-6s %-24s %-24s", "udp", local.c_str(), "*.*");
         lines.emplace_back(line);
      }
   }
   return lines;
}

} // namespace

void snmpnetstat_usage(void) {
   // Library wrapper: usage text is surfaced via ParseErrorBase rather than stderr.
}

void snmpnetstat_optProc(int argc, char *const *argv, int opt) {
   if (opt != 'C') {
      return;
   }
   while (optarg && *optarg) {
      char const flag = *optarg++;
      switch (flag) {
         case 'a':
            g_snmpnetstat_opt.show_all = true;
            break;
         case 'b':
         case 'o':
            g_snmpnetstat_opt.show_bytes = true;
            break;
         case 'd':
            g_snmpnetstat_opt.show_dropped = true;
            break;
         case 'i':
            g_snmpnetstat_opt.show_interfaces = true;
            break;
         case 'I': {
            char const *val =
                (*optarg != '\0') ? optarg : (optind < argc ? argv[optind++] : nullptr);
            if (!val || val[0] == '\0') {
               g_snmpnetstat_opt.opt_error = "snmpnetstat: -CI requires an interface name\n";
               return;
            }
            g_snmpnetstat_opt.iface_filter = val;
            g_snmpnetstat_opt.show_interfaces = true;
            return;
         }
         case 'n':
            g_snmpnetstat_opt.numeric_only = true;
            break;
         case 'p': {
            char const *val =
                (*optarg != '\0') ? optarg : (optind < argc ? argv[optind++] : nullptr);
            if (!val || val[0] == '\0') {
               g_snmpnetstat_opt.opt_error = "snmpnetstat: -Cp requires a protocol name\n";
               return;
            }
            std::string const proto = to_lower_ascii(val);
            if (!is_known_protocol(proto)) {
               g_snmpnetstat_opt.opt_error =
                   "snmpnetstat: unknown protocol passed to -Cp: " + std::string(val) + "\n";
               return;
            }
            g_snmpnetstat_opt.proto_filter = proto;
            return;
         }
         case 'r':
            g_snmpnetstat_opt.show_routes = true;
            break;
         case 'R': {
            char const *val =
                (*optarg != '\0') ? optarg : (optind < argc ? argv[optind++] : nullptr);
            int rep = 0;
            if (!parse_positive_int(val, rep)) {
               g_snmpnetstat_opt.opt_error =
                   "snmpnetstat: -CR requires a positive integer max-repeaters value\n";
               return;
            }
            g_snmpnetstat_opt.max_repeaters = rep;
            return;
         }
         case 's':
            g_snmpnetstat_opt.show_stats = true;
            break;
         default:
            g_snmpnetstat_opt.opt_error =
                "Unknown flag passed to -C: " + std::string(1, flag) + "\n";
            return;
      }
   }
}

std::vector<std::string> snmpnetstat(std::vector<std::string> const &args,
                                     std::string const &init_app_name) {
   int argc = 0;
   std::unique_ptr<char *[], Deleter> argv = create_argv(args, argc);

   netsnmp_session session{};
   SnmpSessionCleanupGuard session_cleanup_guard(&session);

   netsnmp_thread_init(init_app_name);
   SOCK_STARTUP;
   SockCleanupGuard sock_cleanup_guard;

   int arg = 0;
   SnmpNetstatOptState local_opts;
   std::string parse_stderr;

   {
      std::lock_guard<std::mutex> lock(g_netsnmp_setup_mutex);
      g_snmpnetstat_opt = SnmpNetstatOptState{};
      arg = ezsnmp_parse_args(argc, argv.get(), &session, "C:", snmpnetstat_optProc, parse_stderr);
      local_opts = g_snmpnetstat_opt;
      g_snmpnetstat_opt.opt_error.clear();
   }

   if (!local_opts.opt_error.empty()) {
      throw ParseErrorBase(local_opts.opt_error);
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
      throw ParseErrorBase(
          "snmpnetstat: unexpected positional argument: " + std::string(argv[arg]) + "\n");
   }

   std::unique_ptr<void, SnmpSingleSessionCloser> ss(snmp_sess_open(&session));
   if (!ss) {
      snmp_sess_perror_exception("snmpnetstat", &session);
   }
   std::string const peername = session.peername ? session.peername : "unknown";

   if (local_opts.show_interfaces) {
      return run_interface_mode(ss.get(), local_opts, peername);
   }
   if (local_opts.show_routes) {
      return run_route_mode(ss.get(), peername);
   }
   if (local_opts.show_stats) {
      return run_stats_mode(ss.get(), local_opts, peername);
   }
   return run_connections_mode(ss.get(), local_opts, peername);
}
