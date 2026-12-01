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

// Re-apply fast vector typemaps after %template instantiations so SWIG's
// default std_vector.i typemaps do not override them.
EZSNMP_FAST_VECTOR_TYPEMAPS

%{
#include "sessionbase.h"
%}

// Now list ANSI C/C++ declarations
%include "../include/sessionbase.h"