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
#include <stdexcept>
#include "sessionbase.h"

static PyObject* ezsnmp_string_vector_to_py_list(const std::vector<std::string>& vals) {
    PyObject* lst = PyList_New(static_cast<Py_ssize_t>(vals.size()));
    if (!lst) {
        return nullptr;
    }
    for (size_t i = 0; i < vals.size(); ++i) {
        PyObject* item = SWIG_From_std_string(vals[i]);
        if (!item) {
            Py_DECREF(lst);
            return nullptr;
        }
        PyList_SET_ITEM(lst, static_cast<Py_ssize_t>(i), item);
    }
    return lst;
}

static std::vector<std::string> ezsnmp_py_to_string_vector(PyObject* val) {
    std::vector<std::string> out;
    if (!val || val == Py_None) {
        return out;
    }
    if (PyUnicode_Check(val)) {
        Py_ssize_t len = 0;
        const char* data = PyUnicode_AsUTF8AndSize(val, &len);
        if (!data) {
            PyErr_Clear();
            throw std::invalid_argument("transport_configuration string could not be encoded as UTF-8");
        }
        if (len > 0) {
            out.emplace_back(data, static_cast<size_t>(len));
        }
        return out;
    }
    if (!PySequence_Check(val) || PyBytes_Check(val)) {
        throw std::invalid_argument("transport_configuration must be a str or sequence of strings");
    }
    PyObject* fast = PySequence_Fast(val, "transport_configuration must be a sequence of strings");
    if (!fast) {
        PyErr_Clear();
        throw std::invalid_argument("transport_configuration must be a sequence of strings");
    }
    Py_ssize_t n = PySequence_Fast_GET_SIZE(fast);
    out.reserve(static_cast<size_t>(n));
    for (Py_ssize_t i = 0; i < n; ++i) {
        PyObject* item = PySequence_Fast_GET_ITEM(fast, i);
        if (!PyUnicode_Check(item)) {
            Py_DECREF(fast);
            throw std::invalid_argument("transport_configuration entries must be strings");
        }
        Py_ssize_t len = 0;
        const char* data = PyUnicode_AsUTF8AndSize(item, &len);
        if (!data) {
            PyErr_Clear();
            Py_DECREF(fast);
            throw std::invalid_argument("transport_configuration entry could not be encoded as UTF-8");
        }
        out.emplace_back(data, static_cast<size_t>(len));
    }
    Py_DECREF(fast);
    return out;
}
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
%nothread SessionBase::_get_print_only_last_symbolic_element_of_oid;
%nothread SessionBase::_get_print_mib_module_id_plus_last_element;
%nothread SessionBase::_get_print_oids_ucd_style;
%nothread SessionBase::_get_print_ascii_strings;
%nothread SessionBase::_get_print_leading_zero_for_hex;
%nothread SessionBase::_get_print_text_along_with_hex_strings;
%nothread SessionBase::_get_dont_break_oid_indexes_down;
%nothread SessionBase::_get_escape_quotes_in_string_indices;
%nothread SessionBase::_get_extended_index_format;
%nothread SessionBase::_get_dont_print_units;
%nothread SessionBase::_get_display_float_precision;
%nothread SessionBase::_get_do_regex_matching_for_mib_node;
%nothread SessionBase::_get_dont_apply_display_hints;
%nothread SessionBase::_get_dont_check_values_for_range;
%nothread SessionBase::_get_do_random_access_to_oid_labels;
%nothread SessionBase::_get_top_level_oids_must_have_dot_prefix;
%nothread SessionBase::_get_append_oid_suffix;
%nothread SessionBase::_get_prepend_oid_prefix;
%nothread SessionBase::_get_set_non_repeaters_to_num;
%nothread SessionBase::_get_dont_check_returned_oids_are_increasing;
%nothread SessionBase::_get_include_given_oid_in_search_range;
%nothread SessionBase::_get_dont_include_given_oid;
%nothread SessionBase::_get_end_walk_at_oid;
%nothread SessionBase::_get_dont_fix_errors_and_retry;
%nothread SessionBase::_get_allow_underlines_in_mib_symbols;
%nothread SessionBase::_get_disallow_double_dash_to_terminate_comments;
%nothread SessionBase::_get_replace_mib_symbols_from_latest_module;
%nothread SessionBase::_get_local_address;
%nothread SessionBase::_get_transport_configuration;
%nothread SessionBase::_set_print_only_last_symbolic_element_of_oid;
%nothread SessionBase::_set_print_mib_module_id_plus_last_element;
%nothread SessionBase::_set_print_oids_ucd_style;
%nothread SessionBase::_set_print_ascii_strings;
%nothread SessionBase::_set_print_leading_zero_for_hex;
%nothread SessionBase::_set_print_text_along_with_hex_strings;
%nothread SessionBase::_set_dont_break_oid_indexes_down;
%nothread SessionBase::_set_escape_quotes_in_string_indices;
%nothread SessionBase::_set_extended_index_format;
%nothread SessionBase::_set_dont_print_units;
%nothread SessionBase::_set_display_float_precision;
%nothread SessionBase::_set_do_regex_matching_for_mib_node;
%nothread SessionBase::_set_dont_apply_display_hints;
%nothread SessionBase::_set_dont_check_values_for_range;
%nothread SessionBase::_set_do_random_access_to_oid_labels;
%nothread SessionBase::_set_top_level_oids_must_have_dot_prefix;
%nothread SessionBase::_set_append_oid_suffix;
%nothread SessionBase::_set_prepend_oid_prefix;
%nothread SessionBase::_set_set_non_repeaters_to_num;
%nothread SessionBase::_set_dont_check_returned_oids_are_increasing;
%nothread SessionBase::_set_include_given_oid_in_search_range;
%nothread SessionBase::_set_dont_include_given_oid;
%nothread SessionBase::_set_end_walk_at_oid;
%nothread SessionBase::_set_dont_fix_errors_and_retry;
%nothread SessionBase::_set_allow_underlines_in_mib_symbols;
%nothread SessionBase::_set_disallow_double_dash_to_terminate_comments;
%nothread SessionBase::_set_replace_mib_symbols_from_latest_module;
%nothread SessionBase::_set_local_address;
%nothread SessionBase::_set_transport_configuration;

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
EZSNMP_SESSION_ATTR(bool, print_only_last_symbolic_element_of_oid, _get_print_only_last_symbolic_element_of_oid, _set_print_only_last_symbolic_element_of_oid)
EZSNMP_SESSION_ATTR(bool, print_mib_module_id_plus_last_element, _get_print_mib_module_id_plus_last_element, _set_print_mib_module_id_plus_last_element)
EZSNMP_SESSION_ATTR(bool, print_oids_ucd_style, _get_print_oids_ucd_style, _set_print_oids_ucd_style)
EZSNMP_SESSION_ATTR(bool, print_ascii_strings, _get_print_ascii_strings, _set_print_ascii_strings)
EZSNMP_SESSION_ATTR(bool, print_leading_zero_for_hex, _get_print_leading_zero_for_hex, _set_print_leading_zero_for_hex)
EZSNMP_SESSION_ATTR(bool, print_text_along_with_hex_strings, _get_print_text_along_with_hex_strings, _set_print_text_along_with_hex_strings)
EZSNMP_SESSION_ATTR(bool, dont_break_oid_indexes_down, _get_dont_break_oid_indexes_down, _set_dont_break_oid_indexes_down)
EZSNMP_SESSION_ATTR(bool, escape_quotes_in_string_indices, _get_escape_quotes_in_string_indices, _set_escape_quotes_in_string_indices)
EZSNMP_SESSION_ATTR(bool, extended_index_format, _get_extended_index_format, _set_extended_index_format)
EZSNMP_SESSION_ATTR(bool, dont_print_units, _get_dont_print_units, _set_dont_print_units)
EZSNMP_SESSION_ATTR(std::string, display_float_precision, _get_display_float_precision, _set_display_float_precision)
EZSNMP_SESSION_ATTR(bool, do_regex_matching_for_mib_node, _get_do_regex_matching_for_mib_node, _set_do_regex_matching_for_mib_node)
EZSNMP_SESSION_ATTR(bool, dont_apply_display_hints, _get_dont_apply_display_hints, _set_dont_apply_display_hints)
EZSNMP_SESSION_ATTR(bool, dont_check_values_for_range, _get_dont_check_values_for_range, _set_dont_check_values_for_range)
EZSNMP_SESSION_ATTR(bool, do_random_access_to_oid_labels, _get_do_random_access_to_oid_labels, _set_do_random_access_to_oid_labels)
EZSNMP_SESSION_ATTR(bool, top_level_oids_must_have_dot_prefix, _get_top_level_oids_must_have_dot_prefix, _set_top_level_oids_must_have_dot_prefix)
EZSNMP_SESSION_ATTR(std::string, append_oid_suffix, _get_append_oid_suffix, _set_append_oid_suffix)
EZSNMP_SESSION_ATTR(std::string, prepend_oid_prefix, _get_prepend_oid_prefix, _set_prepend_oid_prefix)
EZSNMP_SESSION_ATTR(std::string, set_non_repeaters_to_num, _get_set_non_repeaters_to_num, _set_set_non_repeaters_to_num)
EZSNMP_SESSION_ATTR(bool, dont_check_returned_oids_are_increasing, _get_dont_check_returned_oids_are_increasing, _set_dont_check_returned_oids_are_increasing)
EZSNMP_SESSION_ATTR(bool, include_given_oid_in_search_range, _get_include_given_oid_in_search_range, _set_include_given_oid_in_search_range)
EZSNMP_SESSION_ATTR(bool, dont_include_given_oid, _get_dont_include_given_oid, _set_dont_include_given_oid)
EZSNMP_SESSION_ATTR(std::string, end_walk_at_oid, _get_end_walk_at_oid, _set_end_walk_at_oid)
EZSNMP_SESSION_ATTR(bool, dont_fix_errors_and_retry, _get_dont_fix_errors_and_retry, _set_dont_fix_errors_and_retry)
EZSNMP_SESSION_ATTR(bool, allow_underlines_in_mib_symbols, _get_allow_underlines_in_mib_symbols, _set_allow_underlines_in_mib_symbols)
EZSNMP_SESSION_ATTR(bool, disallow_double_dash_to_terminate_comments, _get_disallow_double_dash_to_terminate_comments, _set_disallow_double_dash_to_terminate_comments)
EZSNMP_SESSION_ATTR(bool, replace_mib_symbols_from_latest_module, _get_replace_mib_symbols_from_latest_module, _set_replace_mib_symbols_from_latest_module)
EZSNMP_SESSION_ATTR(std::string, local_address, _get_local_address, _set_local_address)

%nothread SessionBase::transport_configuration;
%allowexception SessionBase::transport_configuration;
%extend SessionBase {
    PyObject* transport_configuration;
}
%{
static PyObject* SessionBase_transport_configuration_get(SessionBase* self_) {
    return ezsnmp_string_vector_to_py_list(self_->_get_transport_configuration());
}
static void SessionBase_transport_configuration_set(SessionBase* self_, PyObject* val_) {
    self_->_set_transport_configuration(ezsnmp_py_to_string_vector(val_));
}
%}

%ignore SessionOptions::transport_configuration;

// Now list ANSI C/C++ declarations
%include "../include/sessionbase.h"

%rename("%s") SessionOptions::transport_configuration;
%nothread SessionOptions::transport_configuration;
%allowexception SessionOptions::transport_configuration;
%extend SessionOptions {
    PyObject* transport_configuration;
}
%{
static PyObject* SessionOptions_transport_configuration_get(SessionOptions* self_) {
    return ezsnmp_string_vector_to_py_list(self_->transport_configuration);
}
static void SessionOptions_transport_configuration_set(SessionOptions* self_, PyObject* val_) {
    self_->transport_configuration = ezsnmp_py_to_string_vector(val_);
}
%}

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
        auto set_str_list = [dict](const char* key, const std::vector<std::string>& vals) -> bool {
            PyObject* lst = ezsnmp_string_vector_to_py_list(vals);
            if (!lst) {
                return false;
            }
            int rc = PyDict_SetItemString(dict, key, lst);
            Py_DECREF(lst);
            return rc == 0;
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
            !set_bool("print_only_last_symbolic_element_of_oid", $self->_get_print_only_last_symbolic_element_of_oid()) ||
            !set_bool("print_mib_module_id_plus_last_element", $self->_get_print_mib_module_id_plus_last_element()) ||
            !set_bool("print_oids_ucd_style", $self->_get_print_oids_ucd_style()) ||
            !set_bool("print_ascii_strings", $self->_get_print_ascii_strings()) ||
            !set_bool("print_leading_zero_for_hex", $self->_get_print_leading_zero_for_hex()) ||
            !set_bool("print_text_along_with_hex_strings", $self->_get_print_text_along_with_hex_strings()) ||
            !set_bool("dont_break_oid_indexes_down", $self->_get_dont_break_oid_indexes_down()) ||
            !set_bool("escape_quotes_in_string_indices", $self->_get_escape_quotes_in_string_indices()) ||
            !set_bool("extended_index_format", $self->_get_extended_index_format()) ||
            !set_bool("dont_print_units", $self->_get_dont_print_units()) ||
            !set_str("display_float_precision", $self->_get_display_float_precision()) ||
            !set_bool("do_regex_matching_for_mib_node", $self->_get_do_regex_matching_for_mib_node()) ||
            !set_bool("dont_apply_display_hints", $self->_get_dont_apply_display_hints()) ||
            !set_bool("dont_check_values_for_range", $self->_get_dont_check_values_for_range()) ||
            !set_bool("do_random_access_to_oid_labels", $self->_get_do_random_access_to_oid_labels()) ||
            !set_bool("top_level_oids_must_have_dot_prefix", $self->_get_top_level_oids_must_have_dot_prefix()) ||
            !set_str("append_oid_suffix", $self->_get_append_oid_suffix()) ||
            !set_str("prepend_oid_prefix", $self->_get_prepend_oid_prefix()) ||
            !set_str("set_non_repeaters_to_num", $self->_get_set_non_repeaters_to_num()) ||
            !set_bool("dont_check_returned_oids_are_increasing", $self->_get_dont_check_returned_oids_are_increasing()) ||
            !set_bool("include_given_oid_in_search_range", $self->_get_include_given_oid_in_search_range()) ||
            !set_bool("dont_include_given_oid", $self->_get_dont_include_given_oid()) ||
            !set_str("end_walk_at_oid", $self->_get_end_walk_at_oid()) ||
            !set_bool("dont_fix_errors_and_retry", $self->_get_dont_fix_errors_and_retry()) ||
            !set_bool("allow_underlines_in_mib_symbols", $self->_get_allow_underlines_in_mib_symbols()) ||
            !set_bool("disallow_double_dash_to_terminate_comments", $self->_get_disallow_double_dash_to_terminate_comments()) ||
            !set_bool("replace_mib_symbols_from_latest_module", $self->_get_replace_mib_symbols_from_latest_module()) ||
            !set_str("local_address", $self->_get_local_address()) ||
            !set_str_list("transport_configuration", $self->_get_transport_configuration())) {
            Py_DECREF(dict);
            return nullptr;
        }
        return dict;
    }
}