#ifndef EZSNMP_SNMPPING_H
#define EZSNMP_SNMPPING_H

#include <net-snmp/net-snmp-config.h>
#include <net-snmp/net-snmp-includes.h>

#include <string>
#include <vector>

/**
 * @brief Prints the usage information for the snmpping command.
 */
void snmpping_usage(void);

/**
 * @brief Processes command-line options for the snmpping command.
 *
 * @param argc The number of command-line arguments.
 * @param argv An array of C-style strings containing the command-line arguments.
 * @param opt The option character being processed.
 */
void snmpping_optProc(int argc, char *const *argv, int opt);

/**
 * @brief Instructs a remote SNMP agent to execute a DISMAN-PING-MIB ping test.
 *
 * Provides a thread-safe C++ interface to the Net-SNMP snmpping utility,
 * supporting ``-Cc<pings>`` (1-15) and ``-Cs<size>`` (0-65507).
 *
 * @param args A vector of strings containing the command-line arguments for
 *             the snmpping command.
 * @param init_app_name A string representing the initial application name.
 * @return A vector of strings containing the ping header and statistics lines.
 */
std::vector<std::string> snmpping(std::vector<std::string> const &args,
                                  std::string const &init_app_name);

#endif // EZSNMP_SNMPPING_H
