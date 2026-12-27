#ifndef EZSNMP_SNMPVACM_H
#define EZSNMP_SNMPVACM_H

#include <net-snmp/net-snmp-config.h>
#include <net-snmp/net-snmp-includes.h>

#include <string>
#include <vector>

/**
 * @brief Prints the usage information for the snmpvacm command.
 */
void snmpvacm_usage(void);

/**
 * @brief Processes command-line options for the snmpvacm command.
 *
 * @param argc The number of command-line arguments.
 * @param argv An array of C-style strings containing the command-line arguments.
 * @param opt The option character being processed.
 */
void snmpvacm_optProc(int argc, char *const *argv, int opt);

/**
 * @brief Performs an SNMPv3 VACM access control management operation.
 *
 * Provides a thread-safe C++ interface to the Net-SNMP snmpvacm utility,
 * supporting createSec2Group, deleteSec2Group, createAccess, deleteAccess,
 * createView, deleteView, createAuth, and deleteAuth operations.
 *
 * @param args A vector of strings containing the command-line arguments for
 *             the snmpvacm command.
 * @param init_app_name A string representing the initial application name.
 * @return A vector of strings containing the status/output lines.
 */
std::vector<std::string> snmpvacm(std::vector<std::string> const &args,
                                  std::string const &init_app_name);

#endif // EZSNMP_SNMPVACM_H
