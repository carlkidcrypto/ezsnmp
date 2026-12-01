%module sessionbase
%feature("autodoc", "0");

%include <stl.i>
%include "datatypes.i"
%include "exceptionsbase.i"

%feature("kwargs") SessionBase::SessionBase;
%feature("python:annotations", "c");

// Tell SWIG how to handle our special return type(s) from C++
%template(_string_list) std::vector<std::string>;
%template(_result_list) std::vector<Result>;

%{
#include "sessionbase.h"
%}

// Disable GIL release/reacquire churn on non-blocking SessionBase accessors.
// Blocking SNMP I/O (SessionBase ctor, _close, get, get_next, walk, bulk_get,
// bulk_walk, set) continues to release the GIL under SWIG -threads.
%nothread SessionBase::_get_args;
%nothread SessionBase::_get_hostname;
%nothread SessionBase::_get_port_number;
%nothread SessionBase::_get_version;
%nothread SessionBase::_get_community;
%nothread SessionBase::_get_auth_protocol;
%nothread SessionBase::_get_auth_passphrase;
%nothread SessionBase::_get_security_engine_id;
%nothread SessionBase::_get_context_engine_id;
%nothread SessionBase::_get_security_level;
%nothread SessionBase::_get_context;
%nothread SessionBase::_get_security_username;
%nothread SessionBase::_get_privacy_protocol;
%nothread SessionBase::_get_privacy_passphrase;
%nothread SessionBase::_get_boots_time;
%nothread SessionBase::_get_retries;
%nothread SessionBase::_get_timeout;
%nothread SessionBase::_get_load_mibs;
%nothread SessionBase::_get_mib_directories;
%nothread SessionBase::_get_print_enums_numerically;
%nothread SessionBase::_get_print_full_oids;
%nothread SessionBase::_get_print_oids_numerically;
%nothread SessionBase::_get_print_timeticks_numerically;
%nothread SessionBase::_get_print_hex_strings;
%nothread SessionBase::_get_set_max_repeaters_to_num;
%nothread SessionBase::_set_hostname;
%nothread SessionBase::_set_port_number;
%nothread SessionBase::_set_version;
%nothread SessionBase::_set_community;
%nothread SessionBase::_set_auth_protocol;
%nothread SessionBase::_set_auth_passphrase;
%nothread SessionBase::_set_security_engine_id;
%nothread SessionBase::_set_context_engine_id;
%nothread SessionBase::_set_security_level;
%nothread SessionBase::_set_context;
%nothread SessionBase::_set_security_username;
%nothread SessionBase::_set_privacy_protocol;
%nothread SessionBase::_set_privacy_passphrase;
%nothread SessionBase::_set_boots_time;
%nothread SessionBase::_set_retries;
%nothread SessionBase::_set_timeout;
%nothread SessionBase::_set_load_mibs;
%nothread SessionBase::_set_mib_directories;
%nothread SessionBase::_set_print_enums_numerically;
%nothread SessionBase::_set_print_full_oids;
%nothread SessionBase::_set_print_oids_numerically;
%nothread SessionBase::_set_print_timeticks_numerically;
%nothread SessionBase::_set_print_hex_strings;
%nothread SessionBase::_set_max_repeaters_to_num;

// Now list ANSI C/C++ declarations
%include "../include/sessionbase.h"