#ifndef EZSNMP_SNMPPS_H
#define EZSNMP_SNMPPS_H

#include <net-snmp/net-snmp-config.h>
#include <net-snmp/net-snmp-includes.h>

#include <string>
#include <vector>

/**
 * @brief Prints the usage information for the snmpps command.
 */
void snmpps_usage(void);

/**
 * @brief Processes command-line options for the snmpps command.
 *
 * @param argc The number of command-line arguments.
 * @param argv An array of C-style strings containing the command-line arguments.
 * @param opt The option character being processed.
 */
void snmpps_optProc(int argc, char *const *argv, int opt);

/**
 * @brief Displays the process table on a network entity via HOST-RESOURCES-MIB.
 *
 * Provides a thread-safe C++ interface to the Net-SNMP snmpps utility,
 * supporting ``-Cp`` (show path), ``-Ca`` (show parameters), ``-Ct`` (sort by
 * CPU), ``-Cm`` (sort by memory), and ``-Cn`` (sort by PID).
 *
 * @param args A vector of strings containing the command-line arguments for
 *             the snmpps command.
 * @param init_app_name A string representing the initial application name.
 * @return A vector of strings containing the header and formatted process rows.
 */
std::vector<std::string> snmpps(std::vector<std::string> const &args,
                                std::string const &init_app_name);

#endif // EZSNMP_SNMPPS_H
