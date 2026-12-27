#include <gtest/gtest.h>
#include <net-snmp/net-snmp-config.h>
#include <net-snmp/net-snmp-includes.h>

#include <cstring>
#include <string>
#include <vector>

#include "exceptionsbase.h"
#include "snmpping.h"
#include "test_snmp_response_helpers.h"

namespace {

enum class PingShimMode {
   kSuccess,
   kSuccessZeroSumSq,
   kSuccessDisabledAfterSent,
   kCleanupTimeout,
   kCleanupError,
   kCleanupPacketErr,
   kCleanupNullResp,
   kSetNullResp,
   kSetPacketErrWithIndex,
   kSetPacketErrBadIndex,
   kSetTimeout,
   kSetError,
   kWaitPacketErr,
   kWaitError,
   kStatsParseErr,
   kStatsZeroResponses,
};

PingShimMode g_mode = PingShimMode::kSuccess;
bool g_fail_parse_oid = false;
int g_set_call_count = 0;

void add_int_var(netsnmp_pdu *pdu, oid subid, long val, u_char type = ASN_INTEGER) {
   oid o[] = {1, 3, 6, 1, 2, 1, 80, 1, 3, 1, subid};
   if (type == SNMP_NOSUCHOBJECT || type == SNMP_NOSUCHINSTANCE) {
      snmp_varlist_add_variable(&pdu->variables, o, OID_LENGTH(o), type, nullptr, 0);
   } else {
      snmp_varlist_add_variable(&pdu->variables, o, OID_LENGTH(o), type,
                                reinterpret_cast<u_char *>(&val), sizeof(val));
   }
}

size_t count_vars(netsnmp_pdu const *pdu) {
   size_t n = 0;
   for (netsnmp_variable_list const *v = pdu ? pdu->variables : nullptr; v; v = v->next_variable) {
      ++n;
   }
   return n;
}

} // namespace

extern "C" oid *snmp_parse_oid(char const *argv, oid *root, size_t *rootlen) {
   (void)argv;
   if (g_fail_parse_oid || !root || !rootlen || *rootlen < 10) {
      return nullptr;
   }
   oid const fake[] = {1, 3, 6, 1, 2, 1, 80, 1, 2, 1};
   memcpy(root, fake, sizeof(fake));
   *rootlen = OID_LENGTH(fake);
   return root;
}

extern "C" int snmp_sess_synch_response(ezsnmp_test::session_handle sessp,
                                        netsnmp_pdu *pdu,
                                        netsnmp_pdu **response) {
   (void)sessp;
   int const cmd = pdu ? pdu->command : 0;
   size_t const nvars = count_vars(pdu);
   if (pdu) {
      snmp_free_pdu(pdu);
   }

   if (cmd == SNMP_MSG_SET) {
      ++g_set_call_count;
      // First SET in start_ping is cleanup_ctl_table (throw_on_error=false);
      // second SET is start_ping's RS_CREATEANDGO.
      if (g_set_call_count == 1) {
         if (g_mode == PingShimMode::kCleanupTimeout) {
            *response = nullptr;
            return STAT_TIMEOUT;
         }
         if (g_mode == PingShimMode::kCleanupError) {
            *response = nullptr;
            return STAT_ERROR;
         }
         if (g_mode == PingShimMode::kCleanupNullResp) {
            *response = nullptr;
            return STAT_SUCCESS;
         }
         if (g_mode == PingShimMode::kCleanupPacketErr) {
            netsnmp_pdu *resp = snmp_pdu_create(SNMP_MSG_RESPONSE);
            resp->errstat = SNMP_ERR_GENERR;
            *response = resp;
            return STAT_SUCCESS;
         }
      }
      if (g_set_call_count == 2) {
         switch (g_mode) {
            case PingShimMode::kSetNullResp:
               *response = nullptr;
               return STAT_SUCCESS;
            case PingShimMode::kSetPacketErrWithIndex: {
               netsnmp_pdu *resp = snmp_pdu_create(SNMP_MSG_RESPONSE);
               resp->errstat = SNMP_ERR_GENERR;
               resp->errindex = 1;
               add_int_var(resp, 1, 1);
               *response = resp;
               return STAT_SUCCESS;
            }
            case PingShimMode::kSetPacketErrBadIndex: {
               netsnmp_pdu *resp = snmp_pdu_create(SNMP_MSG_RESPONSE);
               resp->errstat = SNMP_ERR_GENERR;
               resp->errindex = 99;
               add_int_var(resp, 1, 1);
               *response = resp;
               return STAT_SUCCESS;
            }
            case PingShimMode::kSetTimeout:
               *response = nullptr;
               return STAT_TIMEOUT;
            case PingShimMode::kSetError:
               *response = nullptr;
               return STAT_ERROR;
            default:
               break;
         }
      }
      netsnmp_pdu *resp = snmp_pdu_create(SNMP_MSG_RESPONSE);
      resp->errstat = SNMP_ERR_NOERROR;
      resp->errindex = 0;
      *response = resp;
      return STAT_SUCCESS;
   }

   // GET for wait_for_completion (3 vars)
   if (nvars == 3) {
      if (g_mode == PingShimMode::kWaitError) {
         *response = nullptr;
         return STAT_ERROR;
      }
      netsnmp_pdu *resp = snmp_pdu_create(SNMP_MSG_RESPONSE);
      if (g_mode == PingShimMode::kWaitPacketErr) {
         resp->errstat = SNMP_ERR_GENERR;
         *response = resp;
         return STAT_SUCCESS;
      }
      resp->errstat = SNMP_ERR_NOERROR;
      // operStatus=3 (completed) or 2 (disabled) with sent=3, responses=3
      long const oper = (g_mode == PingShimMode::kSuccessDisabledAfterSent) ? 2 : 3;
      add_int_var(resp, 1, oper);
      add_int_var(resp, 2, 3);
      add_int_var(resp, 3, 3);
      *response = resp;
      return STAT_SUCCESS;
   }

   // GET for overall_stats (7 vars)
   netsnmp_pdu *resp = snmp_pdu_create(SNMP_MSG_RESPONSE);
   resp->errstat = SNMP_ERR_NOERROR;
   if (g_mode == PingShimMode::kStatsParseErr) {
      add_int_var(resp, 1, 0, SNMP_NOSUCHOBJECT);
      *response = resp;
      return STAT_SUCCESS;
   }
   long const responses = (g_mode == PingShimMode::kStatsZeroResponses) ? 0 : 3;
   long const sum_sq = (g_mode == PingShimMode::kSuccessZeroSumSq) ? 0 : 35;
   add_int_var(resp, 1, 3);         // operStatus
   add_int_var(resp, 2, 1);         // minRtt
   add_int_var(resp, 3, 5);         // maxRtt
   add_int_var(resp, 4, 3);         // avgRtt
   add_int_var(resp, 5, responses); // probeResponses
   add_int_var(resp, 6, 3);         // sentProbes
   add_int_var(resp, 7, sum_sq);    // rttSumOfSquares
   *response = resp;
   return STAT_SUCCESS;
}

TEST(SnmpPingShimTest, FullSuccessIpv4AndIpv6AndZeroSumSq) {
   snmpping_usage();

   g_fail_parse_oid = false;
   g_mode = PingShimMode::kSuccess;
   g_set_call_count = 0;
   auto lines = snmpping(
       {"-v", "2c", "-c", "public", "-Cc3", "-Cs64", "localhost:11161", "127.0.0.1"}, "test_ping");
   ASSERT_EQ(lines.size(), 4U);
   EXPECT_NE(lines[0].find("PING"), std::string::npos);
   EXPECT_NE(lines[1].find("ping statistics"), std::string::npos);
   EXPECT_NE(lines[2].find("3 packets transmitted, 3 received, 0% packet loss"), std::string::npos);
   EXPECT_NE(lines[3].find("rtt min/avg/max/stddev = 1/3/5/"), std::string::npos);

   // Clamp negative stddev to 0.0 and exercise -Cc1 (default probe count skipped)
   g_mode = PingShimMode::kSuccessZeroSumSq;
   g_set_call_count = 0;
   auto lines2 =
       snmpping({"-v", "2c", "-c", "public", "-Cc1", "localhost:11161", "::1"}, "test_ping_v6");
   ASSERT_EQ(lines2.size(), 4U);
   EXPECT_NE(lines2[3].find("/0 ms"), std::string::npos);

   // Zero responses omits RTT summary line
   g_mode = PingShimMode::kStatsZeroResponses;
   g_set_call_count = 0;
   auto lines3 = snmpping({"-v", "2c", "-c", "public", "-Cc2", "localhost:11161", "127.0.0.1"},
                          "test_ping_0");
   ASSERT_EQ(lines3.size(), 3U);
   EXPECT_NE(lines3[2].find("100% packet loss"), std::string::npos);
}

TEST(SnmpPingShimTest, CoversErrorAndCleanupPaths) {
   g_fail_parse_oid = false;

   g_mode = PingShimMode::kSetNullResp;
   g_set_call_count = 0;
   EXPECT_THROW(snmpping({"-v", "2c", "-c", "public", "localhost:11161", "127.0.0.1"}, "test_ping"),
                GenericErrorBase);

   g_mode = PingShimMode::kSetPacketErrWithIndex;
   g_set_call_count = 0;
   EXPECT_THROW(snmpping({"-v", "2c", "-c", "public", "localhost:11161", "127.0.0.1"}, "test_ping"),
                PacketErrorBase);

   g_mode = PingShimMode::kSetPacketErrBadIndex;
   g_set_call_count = 0;
   EXPECT_THROW(snmpping({"-v", "2c", "-c", "public", "localhost:11161", "127.0.0.1"}, "test_ping"),
                PacketErrorBase);

   g_mode = PingShimMode::kSetTimeout;
   g_set_call_count = 0;
   EXPECT_THROW(snmpping({"-v", "2c", "-c", "public", "localhost:11161", "127.0.0.1"}, "test_ping"),
                TimeoutErrorBase);

   g_mode = PingShimMode::kSetError;
   g_set_call_count = 0;
   EXPECT_THROW(snmpping({"-v", "2c", "-c", "public", "localhost:11161", "127.0.0.1"}, "test_ping"),
                GenericErrorBase);

   g_mode = PingShimMode::kWaitPacketErr;
   g_set_call_count = 0;
   EXPECT_THROW(snmpping({"-v", "2c", "-c", "public", "localhost:11161", "127.0.0.1"}, "test_ping"),
                PacketErrorBase);

   g_mode = PingShimMode::kWaitError;
   g_set_call_count = 0;
   EXPECT_THROW(snmpping({"-v", "2c", "-c", "public", "localhost:11161", "127.0.0.1"}, "test_ping"),
                GenericErrorBase);

   g_mode = PingShimMode::kStatsParseErr;
   g_set_call_count = 0;
   EXPECT_THROW(snmpping({"-v", "2c", "-c", "public", "localhost:11161", "127.0.0.1"}, "test_ping"),
                PacketErrorBase);

   // Unknown OID error
   g_fail_parse_oid = true;
   g_mode = PingShimMode::kSuccess;
   g_set_call_count = 0;
   EXPECT_THROW(snmpping({"-v", "2c", "-c", "public", "localhost:11161", "127.0.0.1"}, "test_ping"),
                UnknownObjectIDErrorBase);
   g_fail_parse_oid = false;

   // Parse exits (-v 999, -h, -V)
   EXPECT_THROW(snmpping({"-v", "999", "localhost:11161", "127.0.0.1"}, "test_ping"),
                ParseErrorBase);
   EXPECT_THROW(snmpping({"-h"}, "test_ping"), ParseErrorBase);
   EXPECT_THROW(snmpping({"-V"}, "test_ping"), ParseErrorBase);

   // Non-throwing cleanup_ctl_table error variants + DISABLED-after-sent + USM username > 32 chars
   for (auto mode : {PingShimMode::kSuccessDisabledAfterSent, PingShimMode::kCleanupTimeout,
                     PingShimMode::kCleanupError, PingShimMode::kCleanupPacketErr,
                     PingShimMode::kCleanupNullResp}) {
      g_mode = mode;
      g_set_call_count = 0;
      auto res = snmpping({"-v", "3", "-u", "very_long_snmpv3_usm_username_exceeding_32_chars",
                           "-l", "noAuthNoPriv", "-Cc1", "localhost:11161", "127.0.0.1"},
                          "test_ping_v3");
      ASSERT_EQ(res.size(), 4U);
   }
}
