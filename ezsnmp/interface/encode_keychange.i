%module netsnmp
%include <argcargv.i>
%include <stl.i>
%include "exceptionsbase.i"

%{
#include "encode_keychange.h"
%}

// Now list ANSI C/C++ declarations
std::vector<std::string> encode_keychange(std::vector<std::string> const &args,
                                          std::string const &init_app_name);
