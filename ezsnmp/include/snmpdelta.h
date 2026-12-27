#ifndef EZSNMP_SNMPDELTA_H
#define EZSNMP_SNMPDELTA_H

#include <net-snmp/net-snmp-config.h>
#include <net-snmp/net-snmp-includes.h>

#include <string>
#include <vector>

/**
 * @brief Prints the usage information for the snmpdelta command.
 */
void snmpdelta_usage(void);

/**
 * @brief Processes command-line options for the snmpdelta command.
 *
 * @param argc The number of command-line arguments.
 * @param argv An array of C-style strings containing the command-line arguments.
 * @param opt The option character being processed.
 */
void snmpdelta_optProc(int argc, char *const *argv, int opt);

/**
 * @brief Monitors bounded deltas/rates of integer or counter SNMP variables.
 *
 * Provides a thread-safe C++ interface to the Net-SNMP snmpdelta utility.
 * Unlike the unbounded CLI daemon, ``ezsnmp`` bounds execution to ``-Cc <count>``
 * delta samples (default ``1``) so library calls always terminate cleanly.
 *
 * @param args A vector of strings containing the command-line arguments for
 *             the snmpdelta command.
 * @param init_app_name A string representing the initial application name.
 * @return A vector of strings containing the formatted delta output lines.
 */
std::vector<std::string> snmpdelta(std::vector<std::string> const &args,
                                   std::string const &init_app_name);

#endif // EZSNMP_SNMPDELTA_H
