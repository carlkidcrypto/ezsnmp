%module sessionbase
%feature("autodoc", "0");

%include <stl.i>
%include "datatypes.i"
%include "exceptionsbase.i"

%feature("python:annotations", "c");

// Tell SWIG how to handle our special return type(s) from C++
%template(_string_list) std::vector<std::string>;
%template(_result_list) std::vector<Result>;

// Re-apply fast vector typemaps after %template instantiations so SWIG's
// default std_vector.i typemaps do not override them.
EZSNMP_FAST_VECTOR_TYPEMAPS

%{
#include "sessionbase.h"
%}

// Disable GIL release/reacquire churn on pure in-memory SessionOptions and
// non-blocking SessionBase accessors.
// Blocking SNMP I/O (SessionBase ctor, _close, get, get_next, walk, bulk_get,
// bulk_walk, set) and SNMPv3 credential setters (_set_auth_protocol through
// _set_boots_time, which acquire g_snmp_v3_operation_mutex via SnmpV3SetterGuard)
// continue to release the GIL under SWIG -threads.
%nothread SessionOptions::SessionOptions;
%nothread SessionOptions::~SessionOptions;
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
%nothread SessionBase::_get_print_oid_suffix_only;
%nothread SessionBase::_get_print_oid_module_name;
%nothread SessionBase::_get_print_oid_ucd_style;
%nothread SessionBase::_get_print_ascii_strings;
%nothread SessionBase::_get_print_leading_zero_hex;
%nothread SessionBase::_get_print_hex_text;
%nothread SessionBase::_get_dont_breakdown_oids;
%nothread SessionBase::_get_escape_quotes_in_indexes;
%nothread SessionBase::_get_extended_index_format;
%nothread SessionBase::_get_dont_print_units;
%nothread SessionBase::_get_output_precision;
%nothread SessionBase::_get_regex_oid_matching;
%nothread SessionBase::_get_ignore_display_hints;
%nothread SessionBase::_get_dont_check_range;
%nothread SessionBase::_get_random_access_oid;
%nothread SessionBase::_get_read_ucd_style_oid;
%nothread SessionBase::_get_oid_suffix;
%nothread SessionBase::_get_oid_prefix;
%nothread SessionBase::_get_non_repeaters;
%nothread SessionBase::_get_walk_dont_check_lexicographic;
%nothread SessionBase::_get_walk_include_requested;
%nothread SessionBase::_get_walk_dont_get_requested;
%nothread SessionBase::_get_walk_end_oid;
%nothread SessionBase::_get_dont_fix_pdus;
%nothread SessionBase::_set_print_oid_suffix_only;
%nothread SessionBase::_set_print_oid_module_name;
%nothread SessionBase::_set_print_oid_ucd_style;
%nothread SessionBase::_set_print_ascii_strings;
%nothread SessionBase::_set_print_leading_zero_hex;
%nothread SessionBase::_set_print_hex_text;
%nothread SessionBase::_set_dont_breakdown_oids;
%nothread SessionBase::_set_escape_quotes_in_indexes;
%nothread SessionBase::_set_extended_index_format;
%nothread SessionBase::_set_dont_print_units;
%nothread SessionBase::_set_output_precision;
%nothread SessionBase::_set_regex_oid_matching;
%nothread SessionBase::_set_ignore_display_hints;
%nothread SessionBase::_set_dont_check_range;
%nothread SessionBase::_set_random_access_oid;
%nothread SessionBase::_set_read_ucd_style_oid;
%nothread SessionBase::_set_oid_suffix;
%nothread SessionBase::_set_oid_prefix;
%nothread SessionBase::_set_non_repeaters;
%nothread SessionBase::_set_walk_dont_check_lexicographic;
%nothread SessionBase::_set_walk_include_requested;
%nothread SessionBase::_set_walk_dont_get_requested;
%nothread SessionBase::_set_walk_end_oid;
%nothread SessionBase::_set_dont_fix_pdus;

// Expose SessionBase properties natively as C-level tp_getset descriptors under
// SWIG -builtin WITHOUT %ignore-ing _get_* / _set_* (preserving backwards
// compatibility with direct _get_* / _set_* callers such as issue #656).
// Enable %allowexception so C++ exceptions thrown by setters (e.g., ParseErrorBase
// from populate_args() on conflicting hostname/port) are caught by %exception and
// raised as Python exceptions instead of terminating the interpreter.
%define EZSNMP_SESSION_ATTR(Type, Name, Getter, Setter)
%allowexception SessionBase::Name;
%extend SessionBase {
    Type Name;
}
%{
#define SessionBase_##Name##_get(self_) ((self_)->Getter())
#define SessionBase_##Name##_set(self_, val_) ((self_)->Setter(val_))
%}
%enddef

EZSNMP_SESSION_ATTR(std::string, hostname, _get_hostname, _set_hostname)
EZSNMP_SESSION_ATTR(std::string, port_number, _get_port_number, _set_port_number)
EZSNMP_SESSION_ATTR(std::string, version, _get_version, _set_version)
EZSNMP_SESSION_ATTR(std::string, community, _get_community, _set_community)
EZSNMP_SESSION_ATTR(std::string, auth_protocol, _get_auth_protocol, _set_auth_protocol)
EZSNMP_SESSION_ATTR(std::string, auth_passphrase, _get_auth_passphrase, _set_auth_passphrase)
EZSNMP_SESSION_ATTR(std::string, security_engine_id, _get_security_engine_id, _set_security_engine_id)
EZSNMP_SESSION_ATTR(std::string, context_engine_id, _get_context_engine_id, _set_context_engine_id)
EZSNMP_SESSION_ATTR(std::string, security_level, _get_security_level, _set_security_level)
EZSNMP_SESSION_ATTR(std::string, context, _get_context, _set_context)
EZSNMP_SESSION_ATTR(std::string, security_username, _get_security_username, _set_security_username)
EZSNMP_SESSION_ATTR(std::string, privacy_protocol, _get_privacy_protocol, _set_privacy_protocol)
EZSNMP_SESSION_ATTR(std::string, privacy_passphrase, _get_privacy_passphrase, _set_privacy_passphrase)
EZSNMP_SESSION_ATTR(std::string, boots_time, _get_boots_time, _set_boots_time)
EZSNMP_SESSION_ATTR(std::string, retries, _get_retries, _set_retries)
EZSNMP_SESSION_ATTR(std::string, timeout, _get_timeout, _set_timeout)
EZSNMP_SESSION_ATTR(std::string, load_mibs, _get_load_mibs, _set_load_mibs)
EZSNMP_SESSION_ATTR(std::string, mib_directories, _get_mib_directories, _set_mib_directories)
EZSNMP_SESSION_ATTR(bool, print_enums_numerically, _get_print_enums_numerically, _set_print_enums_numerically)
EZSNMP_SESSION_ATTR(bool, print_full_oids, _get_print_full_oids, _set_print_full_oids)
EZSNMP_SESSION_ATTR(bool, print_oids_numerically, _get_print_oids_numerically, _set_print_oids_numerically)
EZSNMP_SESSION_ATTR(bool, print_timeticks_numerically, _get_print_timeticks_numerically, _set_print_timeticks_numerically)
EZSNMP_SESSION_ATTR(bool, print_hex_strings, _get_print_hex_strings, _set_print_hex_strings)
EZSNMP_SESSION_ATTR(std::string, set_max_repeaters_to_num, _get_set_max_repeaters_to_num, _set_max_repeaters_to_num)
EZSNMP_SESSION_ATTR(bool, print_oid_suffix_only, _get_print_oid_suffix_only, _set_print_oid_suffix_only)
EZSNMP_SESSION_ATTR(bool, print_oid_module_name, _get_print_oid_module_name, _set_print_oid_module_name)
EZSNMP_SESSION_ATTR(bool, print_oid_ucd_style, _get_print_oid_ucd_style, _set_print_oid_ucd_style)
EZSNMP_SESSION_ATTR(bool, print_ascii_strings, _get_print_ascii_strings, _set_print_ascii_strings)
EZSNMP_SESSION_ATTR(bool, print_leading_zero_hex, _get_print_leading_zero_hex, _set_print_leading_zero_hex)
EZSNMP_SESSION_ATTR(bool, print_hex_text, _get_print_hex_text, _set_print_hex_text)
EZSNMP_SESSION_ATTR(bool, dont_breakdown_oids, _get_dont_breakdown_oids, _set_dont_breakdown_oids)
EZSNMP_SESSION_ATTR(bool, escape_quotes_in_indexes, _get_escape_quotes_in_indexes, _set_escape_quotes_in_indexes)
EZSNMP_SESSION_ATTR(bool, extended_index_format, _get_extended_index_format, _set_extended_index_format)
EZSNMP_SESSION_ATTR(bool, dont_print_units, _get_dont_print_units, _set_dont_print_units)
EZSNMP_SESSION_ATTR(std::string, output_precision, _get_output_precision, _set_output_precision)
EZSNMP_SESSION_ATTR(bool, regex_oid_matching, _get_regex_oid_matching, _set_regex_oid_matching)
EZSNMP_SESSION_ATTR(bool, ignore_display_hints, _get_ignore_display_hints, _set_ignore_display_hints)
EZSNMP_SESSION_ATTR(bool, dont_check_range, _get_dont_check_range, _set_dont_check_range)
EZSNMP_SESSION_ATTR(bool, random_access_oid, _get_random_access_oid, _set_random_access_oid)
EZSNMP_SESSION_ATTR(bool, read_ucd_style_oid, _get_read_ucd_style_oid, _set_read_ucd_style_oid)
EZSNMP_SESSION_ATTR(std::string, oid_suffix, _get_oid_suffix, _set_oid_suffix)
EZSNMP_SESSION_ATTR(std::string, oid_prefix, _get_oid_prefix, _set_oid_prefix)
EZSNMP_SESSION_ATTR(std::string, non_repeaters, _get_non_repeaters, _set_non_repeaters)
EZSNMP_SESSION_ATTR(bool, walk_dont_check_lexicographic, _get_walk_dont_check_lexicographic, _set_walk_dont_check_lexicographic)
EZSNMP_SESSION_ATTR(bool, walk_include_requested, _get_walk_include_requested, _set_walk_include_requested)
EZSNMP_SESSION_ATTR(bool, walk_dont_get_requested, _get_walk_dont_get_requested, _set_walk_dont_get_requested)
EZSNMP_SESSION_ATTR(std::string, walk_end_oid, _get_walk_end_oid, _set_walk_end_oid)
EZSNMP_SESSION_ATTR(bool, dont_fix_pdus, _get_dont_fix_pdus, _set_dont_fix_pdus)

// Now list ANSI C/C++ declarations
%include "../include/sessionbase.h"

// Native C-level Python special methods & to_dict() for SWIG -builtin
%feature("python:slot", "tp_str", functype="reprfunc") SessionBase::__str__;
%feature("python:slot", "tp_repr", functype="reprfunc") SessionBase::__repr__;
%nothread SessionBase::__str__;
%nothread SessionBase::__repr__;
%nothread SessionBase::to_dict;

%extend SessionBase {
    std::string __str__() const {
        const std::string& port = $self->_get_port_number();
        return "SNMP Session: " + $self->_get_hostname() + ":" +
               (port.empty() ? "default" : port) +
               " (version=" + $self->_get_version() + ")";
    }

    PyObject* __repr__() const {
        PyObject* hostname = SWIG_From_std_string($self->_get_hostname());
        PyObject* port_number = SWIG_From_std_string($self->_get_port_number());
        PyObject* version = SWIG_From_std_string($self->_get_version());
        PyObject* community = PyUnicode_FromString($self->_get_community().empty() ? "" : "***");
        PyObject* username = SWIG_From_std_string($self->_get_security_username());
        PyObject* retries = SWIG_From_std_string($self->_get_retries());
        PyObject* timeout = SWIG_From_std_string($self->_get_timeout());
        PyObject* res = nullptr;
        if (hostname && port_number && version && community && username && retries && timeout) {
            res = PyUnicode_FromFormat(
                "Session(hostname=%R, port_number=%R, version=%R, community=%R, "
                "security_username=%R, retries=%R, timeout=%R)",
                hostname, port_number, version, community, username, retries, timeout);
        }
        Py_XDECREF(hostname);
        Py_XDECREF(port_number);
        Py_XDECREF(version);
        Py_XDECREF(community);
        Py_XDECREF(username);
        Py_XDECREF(retries);
        Py_XDECREF(timeout);
        return res;
    }

    PyObject* to_dict() const {
        PyObject* dict = PyDict_New();
        if (!dict) {
            return nullptr;
        }
        auto set_str = [dict](const char* key, const std::string& val) -> bool {
            PyObject* obj = SWIG_From_std_string(val);
            if (!obj) {
                return false;
            }
            int rc = PyDict_SetItemString(dict, key, obj);
            Py_DECREF(obj);
            return rc == 0;
        };
        auto set_cstr = [dict](const char* key, const char* val) -> bool {
            PyObject* obj = PyUnicode_FromString(val);
            if (!obj) {
                return false;
            }
            int rc = PyDict_SetItemString(dict, key, obj);
            Py_DECREF(obj);
            return rc == 0;
        };
        auto set_bool = [dict](const char* key, bool val) -> bool {
            return PyDict_SetItemString(dict, key, val ? Py_True : Py_False) == 0;
        };
        if (!set_str("hostname", $self->_get_hostname()) ||
            !set_str("port_number", $self->_get_port_number()) ||
            !set_str("version", $self->_get_version()) ||
            !set_cstr("community", $self->_get_community().empty() ? "" : "***") ||
            !set_str("auth_protocol", $self->_get_auth_protocol()) ||
            !set_cstr("auth_passphrase", $self->_get_auth_passphrase().empty() ? "" : "***") ||
            !set_str("security_engine_id", $self->_get_security_engine_id()) ||
            !set_str("context_engine_id", $self->_get_context_engine_id()) ||
            !set_str("security_level", $self->_get_security_level()) ||
            !set_str("context", $self->_get_context()) ||
            !set_str("security_username", $self->_get_security_username()) ||
            !set_str("privacy_protocol", $self->_get_privacy_protocol()) ||
            !set_cstr("privacy_passphrase", $self->_get_privacy_passphrase().empty() ? "" : "***") ||
            !set_str("boots_time", $self->_get_boots_time()) ||
            !set_str("retries", $self->_get_retries()) ||
            !set_str("timeout", $self->_get_timeout()) ||
            !set_str("load_mibs", $self->_get_load_mibs()) ||
            !set_str("mib_directories", $self->_get_mib_directories()) ||
            !set_bool("print_enums_numerically", $self->_get_print_enums_numerically()) ||
            !set_bool("print_full_oids", $self->_get_print_full_oids()) ||
            !set_bool("print_oids_numerically", $self->_get_print_oids_numerically()) ||
            !set_bool("print_timeticks_numerically", $self->_get_print_timeticks_numerically()) ||
            !set_bool("print_hex_strings", $self->_get_print_hex_strings()) ||
            !set_str("set_max_repeaters_to_num", $self->_get_set_max_repeaters_to_num()) ||
            !set_bool("print_oid_suffix_only", $self->_get_print_oid_suffix_only()) ||
            !set_bool("print_oid_module_name", $self->_get_print_oid_module_name()) ||
            !set_bool("print_oid_ucd_style", $self->_get_print_oid_ucd_style()) ||
            !set_bool("print_ascii_strings", $self->_get_print_ascii_strings()) ||
            !set_bool("print_leading_zero_hex", $self->_get_print_leading_zero_hex()) ||
            !set_bool("print_hex_text", $self->_get_print_hex_text()) ||
            !set_bool("dont_breakdown_oids", $self->_get_dont_breakdown_oids()) ||
            !set_bool("escape_quotes_in_indexes", $self->_get_escape_quotes_in_indexes()) ||
            !set_bool("extended_index_format", $self->_get_extended_index_format()) ||
            !set_bool("dont_print_units", $self->_get_dont_print_units()) ||
            !set_str("output_precision", $self->_get_output_precision()) ||
            !set_bool("regex_oid_matching", $self->_get_regex_oid_matching()) ||
            !set_bool("ignore_display_hints", $self->_get_ignore_display_hints()) ||
            !set_bool("dont_check_range", $self->_get_dont_check_range()) ||
            !set_bool("random_access_oid", $self->_get_random_access_oid()) ||
            !set_bool("read_ucd_style_oid", $self->_get_read_ucd_style_oid()) ||
            !set_str("oid_suffix", $self->_get_oid_suffix()) ||
            !set_str("oid_prefix", $self->_get_oid_prefix()) ||
            !set_str("non_repeaters", $self->_get_non_repeaters()) ||
            !set_bool("walk_dont_check_lexicographic", $self->_get_walk_dont_check_lexicographic()) ||
            !set_bool("walk_include_requested", $self->_get_walk_include_requested()) ||
            !set_bool("walk_dont_get_requested", $self->_get_walk_dont_get_requested()) ||
            !set_str("walk_end_oid", $self->_get_walk_end_oid()) ||
            !set_bool("dont_fix_pdus", $self->_get_dont_fix_pdus())) {
            Py_DECREF(dict);
            return nullptr;
        }
        return dict;
    }
}