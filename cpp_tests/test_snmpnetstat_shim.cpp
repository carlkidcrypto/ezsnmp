#include <gtest/gtest.h>
#include <net-snmp/net-snmp-config.h>
#include <net-snmp/net-snmp-includes.h>

#include <cstring>
#include <deque>
#include <functional>
#include <string>
#include <vector>

#include "exceptionsbase.h"
#include "snmpnetstat.h"

namespace {

struct MockReply {
   int status = STAT_SUCCESS;
   long errstat = SNMP_ERR_NOERROR;
   std::function<void(netsnmp_pdu *)> populate;
};

bool g_fail_open = false;
std::deque<MockReply> g_replies;
int g_dummy_session = 42;

void add_int_var(netsnmp_pdu *pdu, std::vector<oid> const &name, u_char type, long val) {
   snmp_pdu_add_variable(pdu, name.data(), name.size(), type, &val, sizeof(val));
}

void add_str_var(netsnmp_pdu *pdu, std::vector<oid> const &name, std::string const &val) {
   snmp_pdu_add_variable(pdu, name.data(), name.size(), ASN_OCTET_STR, val.data(), val.size());
}

void add_ip_var(netsnmp_pdu *pdu, std::vector<oid> const &name, unsigned char const ip[4]) {
   snmp_pdu_add_variable(pdu, name.data(), name.size(), ASN_IPADDRESS, ip, 4);
}

void add_end_of_mib(netsnmp_pdu *pdu, std::vector<oid> const &name) {
   snmp_pdu_add_variable(pdu, name.data(), name.size(), SNMP_ENDOFMIBVIEW, nullptr, 0);
}

} // namespace

extern "C" {

struct session_list *snmp_sess_open(netsnmp_session * /*session*/) {
   return g_fail_open ? nullptr : reinterpret_cast<struct session_list *>(&g_dummy_session);
}

int snmp_sess_close(struct session_list * /*sessp*/) { return 0; }

void snmp_sess_error(struct session_list * /*sessp*/,
                     int *pcliberr,
                     int *psnmperr,
                     char **pperrstring) {
   if (pcliberr) {
      *pcliberr = 0;
   }
   if (psnmperr) {
      *psnmperr = SNMPERR_GENERR;
   }
   if (pperrstring) {
      *pperrstring = strdup("mock session error");
   }
}

int snmp_sess_synch_response(struct session_list * /*sessp*/,
                             netsnmp_pdu *pdu,
                             netsnmp_pdu **response) {
   snmp_free_pdu(pdu);
   if (g_replies.empty()) {
      *response = nullptr;
      return STAT_TIMEOUT;
   }
   MockReply reply = std::move(g_replies.front());
   g_replies.pop_front();
   if (reply.status != STAT_SUCCESS) {
      *response = nullptr;
      return reply.status;
   }
   netsnmp_pdu *resp = snmp_pdu_create(SNMP_MSG_RESPONSE);
   resp->errstat = reply.errstat;
   if (reply.populate) {
      reply.populate(resp);
   }
   *response = resp;
   return STAT_SUCCESS;
}

} // extern "C"

class SnmpNetstatShimTest : public ::testing::Test {
  protected:
   void SetUp() override {
      g_fail_open = false;
      g_replies.clear();
   }
};

TEST_F(SnmpNetstatShimTest, AllTcpStatesAndUdpRows) {
   // Queue 13 TCP states (1..12 + unknown 99) + end of MIB
   for (long st = 1; st <= 13; ++st) {
      long const state_val = (st == 13) ? 99 : st;
      g_replies.push_back({STAT_SUCCESS, SNMP_ERR_NOERROR, [st, state_val](netsnmp_pdu *p) {
                              std::vector<oid> o = {
                                  1,   3, 6,  1, 2,
                                  1,   6, 13, 1, 1,
                                  127, 0, 0,  1, static_cast<oid>(st == 1 ? 0 : 80 + st),
                                  10,  0, 0,  1, static_cast<oid>(4000 + st)};
                              add_int_var(p, o, ASN_INTEGER, state_val);
                           }});
   }
   g_replies.push_back({STAT_SUCCESS, SNMP_ERR_NOERROR, [](netsnmp_pdu *p) {
                           add_end_of_mib(p, {1, 3, 6, 1, 2, 1, 6, 13, 1, 1});
                        }});
   // UDP short suffix (ignored) + valid UDP row + end of MIB
   g_replies.push_back({STAT_SUCCESS, SNMP_ERR_NOERROR, [](netsnmp_pdu *p) {
                           unsigned char const ip[4] = {0, 0, 0, 0};
                           add_ip_var(p, {1, 3, 6, 1, 2, 1, 7, 5, 1, 1, 1}, ip);
                        }});
   g_replies.push_back({STAT_SUCCESS, SNMP_ERR_NOERROR, [](netsnmp_pdu *p) {
                           unsigned char const ip[4] = {0, 0, 0, 0};
                           add_ip_var(p, {1, 3, 6, 1, 2, 1, 7, 5, 1, 1, 0, 0, 0, 0, 53}, ip);
                        }});
   g_replies.push_back({STAT_SUCCESS, SNMP_ERR_NOERROR,
                        [](netsnmp_pdu *p) { add_end_of_mib(p, {1, 3, 6, 1, 2, 1, 7, 5, 1, 1}); }});

   auto const rows =
       snmpnetstat({"-v2c", "-c", "public", "-Ca", "localhost:11161"}, "shim_tcp_states");
   ASSERT_EQ(rows.size(), 15u); // 1 header + 13 tcp + 1 udp
   EXPECT_NE(rows[1].find("CLOSED"), std::string::npos);
   EXPECT_NE(rows[2].find("LISTEN"), std::string::npos);
   EXPECT_NE(rows[5].find("ESTABLISHED"), std::string::npos);
   EXPECT_NE(rows[13].find("UNKNOWN"), std::string::npos);
   EXPECT_NE(rows[14].find("udp"), std::string::npos);
}

TEST_F(SnmpNetstatShimTest, RouteTypesAndFlags) {
   unsigned char const dest1[4] = {0, 0, 0, 0};
   unsigned char const dest2[4] = {10, 0, 0, 0};
   unsigned char const dest3[4] = {192, 168, 1, 0};
   unsigned char const gw[4] = {10, 0, 0, 1};
   unsigned char const mask[4] = {255, 255, 255, 0};

   g_replies.push_back({STAT_SUCCESS, SNMP_ERR_NOERROR, [&](netsnmp_pdu *p) {
                           add_ip_var(p, {1, 3, 6, 1, 2, 1, 4, 21, 1, 1, 0, 0, 0, 0}, dest1);
                        }});
   g_replies.push_back({STAT_SUCCESS, SNMP_ERR_NOERROR, [&](netsnmp_pdu *p) {
                           add_ip_var(p, {1, 3, 6, 1, 2, 1, 4, 21, 1, 1, 10, 0, 0, 0}, dest2);
                        }});
   g_replies.push_back({STAT_SUCCESS, SNMP_ERR_NOERROR, [&](netsnmp_pdu *p) {
                           add_ip_var(p, {1, 3, 6, 1, 2, 1, 4, 21, 1, 1, 192, 168, 1, 0}, dest3);
                        }});
   g_replies.push_back({STAT_SUCCESS, SNMP_ERR_NOSUCHNAME, [](netsnmp_pdu *) {}});

   long const rtypes[3] = {3, 4, 1};
   for (int i = 0; i < 3; ++i) {
      long const rt = rtypes[i];
      g_replies.push_back({STAT_SUCCESS, SNMP_ERR_NOERROR, [rt, gw, mask](netsnmp_pdu *p) {
                              add_ip_var(p, {1, 3, 6, 1, 2, 1, 4, 21, 1, 7, 0}, gw);
                              add_ip_var(p, {1, 3, 6, 1, 2, 1, 4, 21, 1, 11, 0}, mask);
                              add_int_var(p, {1, 3, 6, 1, 2, 1, 4, 21, 1, 8, 0}, ASN_INTEGER, rt);
                              add_int_var(p, {1, 3, 6, 1, 2, 1, 4, 21, 1, 2, 0}, ASN_INTEGER, 2);
                           }});
   }

   auto const rows = snmpnetstat({"-v2c", "-c", "public", "-Cr", "localhost:11161"}, "shim_rt");
   ASSERT_EQ(rows.size(), 4u);
   EXPECT_NE(rows[2].find("UG"), std::string::npos);
}

TEST_F(SnmpNetstatShimTest, ErrorPathsPacketStatAndOpenFail) {
   // PacketErrorBase on non-NOSUCHNAME error
   g_replies.push_back({STAT_SUCCESS, SNMP_ERR_GENERR, [](netsnmp_pdu *) {}});
   EXPECT_THROW((void)snmpnetstat({"-v2c", "-c", "public", "-Ci", "localhost:11161"}, "shim_pkt"),
                PacketErrorBase);

   // STAT_ERROR in walk
   g_replies.push_back({STAT_ERROR, SNMP_ERR_NOERROR, [](netsnmp_pdu *) {}});
   EXPECT_THROW((void)snmpnetstat({"-v2c", "-c", "public", "-Ci", "localhost:11161"}, "shim_err"),
                GenericErrorBase);

   // STAT_TIMEOUT & STAT_ERROR in fetch_row_columns (stats mode)
   g_replies.push_back({STAT_TIMEOUT, SNMP_ERR_NOERROR, [](netsnmp_pdu *) {}});
   EXPECT_THROW((void)snmpnetstat({"-v2c", "-c", "public", "-Cs", "-Cp", "udp", "localhost:11161"},
                                  "shim_to"),
                TimeoutErrorBase);

   g_replies.push_back({STAT_ERROR, SNMP_ERR_NOERROR, [](netsnmp_pdu *) {}});
   EXPECT_THROW((void)snmpnetstat({"-v2c", "-c", "public", "-Cs", "-Cp", "udp", "localhost:11161"},
                                  "shim_ferr"),
                GenericErrorBase);

   // Stats mode skipping SNMP_NOSUCHOBJECT
   g_replies.push_back({STAT_SUCCESS, SNMP_ERR_NOERROR, [](netsnmp_pdu *p) {
                           snmp_pdu_add_variable(p, nullptr, 0, SNMP_NOSUCHOBJECT, nullptr, 0);
                           add_str_var(p, {1, 3, 6, 1, 2, 1, 7, 2, 0}, "non_int");
                        }});
   auto const stats =
       snmpnetstat({"-v2c", "-c", "public", "-Cs", "-Cp", "udp", "localhost:11161"}, "shim_nosuch");
   ASSERT_GE(stats.size(), 1u);

   // snmp_sess_open returns nullptr
   g_fail_open = true;
   EXPECT_THROW((void)snmpnetstat({"-v2c", "-c", "public", "-Ci", "localhost:11161"}, "shim_open"),
                GenericErrorBase);
}
