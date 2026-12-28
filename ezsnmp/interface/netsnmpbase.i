%module netsnmpbase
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

%include "encode_keychange.i"
%include "snmpbulkget.i"
%include "snmpbulkwalk.i"
%include "snmpdelta.i"
%include "snmpdf.i"
%include "snmpget.i"
%include "snmpgetnext.i"
%include "snmpnetstat.i"
%include "snmpping.i"
%include "snmpps.i"
%include "snmpset.i"
%include "snmpstatus.i"
%include "snmptable.i"
%include "snmptranslate.i"
%include "snmptrap.i"
%include "snmpusm.i"
%include "snmpvacm.i"
%include "snmpwalk.i"