#ifndef EZSNMP_SNMPNETSTAT_H
#define EZSNMP_SNMPNETSTAT_H

#include <net-snmp/net-snmp-config.h>
#include <net-snmp/net-snmp-includes.h>

#include <string>
#include <vector>

/**
 * @brief Prints the usage information for the snmpnetstat command.
 */
void snmpnetstat_usage(void);

/**
 * @brief Processes command-line options for the snmpnetstat command.
 *
 * @param argc The number of command-line arguments.
 * @param argv An array of C-style strings containing the command-line arguments.
 * @param opt The option character being processed.
 */
void snmpnetstat_optProc(int argc, char *const *argv, int opt);

/**
 * @brief Displays network status information from a remote host via SNMP.
 *
 * Provides a thread-safe C++ interface to the Net-SNMP snmpnetstat utility,
 * supporting active TCP/UDP connections (default, ``-Ca`` for listening
 * sockets), interface statistics (``-Ci``, ``-CI <iface>``, ``-Cb``, ``-Co``,
 * ``-Cd``), routing table (``-Cr``), protocol statistics (``-Cs``), protocol
 * filtering (``-Cp <proto>``), numeric display (``-Cn``), and GETBULK
 * max-repeaters (``-CR <num>``).
 *
 * @param args A vector of strings containing the command-line arguments for
 *             the snmpnetstat command.
 * @param init_app_name A string representing the initial application name.
 * @return A vector of strings containing the formatted output lines.
 */
std::vector<std::string> snmpnetstat(std::vector<std::string> const &args,
                                     std::string const &init_app_name);

#endif // EZSNMP_SNMPNETSTAT_H
