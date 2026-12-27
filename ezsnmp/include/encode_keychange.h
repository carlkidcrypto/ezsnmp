#ifndef EZSNMP_ENCODE_KEYCHANGE_H
#define EZSNMP_ENCODE_KEYCHANGE_H

#include <net-snmp/net-snmp-config.h>
#include <net-snmp/net-snmp-includes.h>

#include <string>
#include <vector>

/**
 * @brief Prints the usage information for the encode_keychange command.
 */
void encode_keychange_usage(void);

/**
 * @brief Generates an RFC 3414 USM KeyChange hex string from old and new passphrases.
 *
 * Provides a thread-safe C++ interface to the Net-SNMP encode_keychange utility,
 * supporting `-t <auth_protocol>`, `-O <old_passphrase>`, `-N <new_passphrase>`,
 * `-E [0x]<engineID>`, `-v` (verbose), and `$HOME/.snmp/passphrase.ek` fallback.
 *
 * @param args A vector of strings containing the command-line arguments.
 * @param init_app_name A string representing the initial application name.
 * @return A vector of output lines (the KeyChange hex string, plus verbose info if `-v`).
 */
std::vector<std::string> encode_keychange(std::vector<std::string> const &args,
                                          std::string const &init_app_name);

#endif // EZSNMP_ENCODE_KEYCHANGE_H
