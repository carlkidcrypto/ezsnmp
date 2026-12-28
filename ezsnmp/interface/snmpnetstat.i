%module netsnmp
%include <argcargv.i>
%include <stl.i>
%include "exceptionsbase.i"

%{
#include "snmpnetstat.h"
%}

// Now list ANSI C/C++ declarations
std::vector<std::string> snmpnetstat(std::vector<std::string> const &args,
                                     std::string const &init_app_name);
