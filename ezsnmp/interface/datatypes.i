%module datatypes
%feature("autodoc", "0");

// Directly define the missing conversion macros for the C++ compiler.
// This ensures that any function returning a plain uint32_t or uint64_t
// can be correctly converted to a Python integer object.
%header %{
#define SWIG_From_uint32_t(val) PyLong_FromUnsignedLong(val)
#define SWIG_From_uint64_t(val) PyLong_FromUnsignedLongLong(val)
#define SWIG_From_double(val) PyFloat_FromDouble(val)
#define SWIG_From_int(val) PyLong_FromLong(val)
%}

%include <std_string.i>
%include <std_vector.i>
%include <typemaps.i>

%{
#include <optional>
#include <variant>
#include <string>
#include <vector>
#include <type_traits>
#include "datatypes.h"

// Forward-declare the SWIG helper function for std::string conversion
// to resolve potential compilation order issues.
SWIGINTERN PyObject* SWIG_From_std_string(const std::string& s);

// A visitor struct to convert a variant type to a PyObject*.
// This is a C++11/14 compatible alternative to a generic lambda and provides
// a clean way to organize the conversion logic.
struct variant_to_pyobject_visitor {
    using result_type = PyObject*;

    result_type operator()(int arg) const {
        return SWIG_From_int(arg);
    }
    result_type operator()(uint32_t arg) const {
        return SWIG_From_uint32_t(arg);
    }
    result_type operator()(uint64_t arg) const {
        return SWIG_From_uint64_t(arg);
    }
    result_type operator()(double arg) const {
        return SWIG_From_double(arg);
    }
    result_type operator()(const std::string& arg) const {
        // FIX: Check for and remove wrapping quotes from malformed SNMP strings.
        // https://github.com/carlkidcrypto/ezsnmp/issues/355
        if (arg.length() >= 2 && arg.front() == '"' && arg.back() == '"') {
            // Create a new C++ string containing just the inner content.
            std::string cleaned_str = arg.substr(1, arg.length() - 2);
            // Convert the *cleaned* string to a Python object.
            return SWIG_From_std_string(cleaned_str);
        }
        
        // If no wrapping quotes are found, convert the original string as usual.
        return SWIG_From_std_string(arg);
    }
    result_type operator()(const std::vector<unsigned char>& arg) const {
        return PyBytes_FromStringAndSize(reinterpret_cast<const char*>(arg.data()), arg.size());
    }
};

SWIGINTERN PyObject* ezsnmp_variant_to_pyobject(const Result::ConvertedValue& input) {
    variant_to_pyobject_visitor visitor;
    if (auto* val = std::get_if<int>(&input)) {
        return visitor(*val);
    } else if (auto* val = std::get_if<uint32_t>(&input)) {
        return visitor(*val);
    } else if (auto* val = std::get_if<uint64_t>(&input)) {
        return visitor(*val);
    } else if (auto* val = std::get_if<double>(&input)) {
        return visitor(*val);
    } else if (auto* val = std::get_if<std::string>(&input)) {
        return visitor(*val);
    } else if (auto* val = std::get_if<std::vector<unsigned char>>(&input)) {
        return visitor(*val);
    }
    PyErr_SetString(PyExc_TypeError, "Variant holds an unexpected or unhandled type.");
    return nullptr;
}
%}

// ---- START: ROBUST VARIANT SUPPORT ----
// Provide a simplified declaration for std::variant for SWIG's parser.
template<typename... Ts> class std::variant {};

// This is the core logic for converting a C++ variant to a Python object.
// It uses a series of `if-else if` checks with `std::get_if` as a robust
// alternative to `std::visit`, which is unavailable on older macOS targets.
%define VARIANT_OUT_LOGIC(INPUT)
  // Create an instance of our visitor to handle the type-specific conversions.
  variant_to_pyobject_visitor visitor;

  // Check the type held by the variant and call the appropriate visitor function.
  // std::get_if returns a pointer to the value if the variant holds that type,
  // otherwise it returns nullptr.
  if (auto* val = std::get_if<int>(&(INPUT))) {
    $result = visitor(*val);
  } else if (auto* val = std::get_if<uint32_t>(&(INPUT))) {
    $result = visitor(*val);
  } else if (auto* val = std::get_if<uint64_t>(&(INPUT))) {
    $result = visitor(*val);
  } else if (auto* val = std::get_if<double>(&(INPUT))) {
    $result = visitor(*val);
  } else if (auto* val = std::get_if<std::string>(&(INPUT))) {
    $result = visitor(*val);
  } else if (auto* val = std::get_if<std::vector<unsigned char>>(&(INPUT))) {
    $result = visitor(*val);
  } else {
    // This case should not be reached if the variant is valid.
    // Set a Python exception to indicate a problem.
    SWIG_exception_fail(SWIG_TypeError, "Variant holds an unexpected or unhandled type.");
  }
%enddef

// Define the full variant type for convenience and clarity.
// Typemap for returning a variant by VALUE or by CONST REFERENCE.
%typemap(out) std::variant<int, uint32_t, uint64_t, double, std::string, std::vector<unsigned char>>,
              const std::variant<int, uint32_t, uint64_t, double, std::string, std::vector<unsigned char>>& {
  VARIANT_OUT_LOGIC($1)
}

// Typemap for returning a variant by POINTER.
%typemap(out) std::variant<int, uint32_t, uint64_t, double, std::string, std::vector<unsigned char>>* {
  if (!$1) {
    $result = Py_None;
    Py_INCREF(Py_None);
  } else {
    // Note the dereference of the pointer: *$1
    VARIANT_OUT_LOGIC(*$1)
  }
}

// Tell SWIG to generate the wrapper for our specific variant instantiation.
%template(ConvertedValue) std::variant<int, uint32_t, uint64_t, double, std::string, std::vector<unsigned char>>;

// ---- END: ROBUST VARIANT SUPPORT ----

// Result accessors and helpers are pure in-memory C++ operations (no blocking I/O).
// Disable GIL release/reacquire churn across Result members and %extend helpers
// under SWIG -threads, then restore the default afterward so SessionBase I/O
// remains threaded when sessionbase.i includes datatypes.i.
%nothread;
%nothread Result::Result;
%nothread Result::~Result;

// Include the header file
%include "../include/datatypes.h"

// ---- START: FAST VECTOR TYPEMAPS ----
// Defined as a macro so modules that instantiate %template(...) for
// std::vector<std::string> / std::vector<Result> can re-apply these typemaps
// afterwards (SWIG's std_vector.i %template overwrites prior vector typemaps).
%define EZSNMP_FAST_VECTOR_TYPEMAPS
// Move-construct Result elements directly into a pre-sized Python tuple to avoid
// deep-copying all 4 std::string members + std::variant per Result on walks/gets.
%typemap(out) std::vector<Result> {
    const Py_ssize_t n = static_cast<Py_ssize_t>($1.size());
    PyObject* tuple = PyTuple_New(n);
    if (!tuple) {
        SWIG_fail;
    }
    for (Py_ssize_t i = 0; i < n; ++i) {
        Result* moved = new Result(std::move($1[static_cast<std::size_t>(i)]));
        PyObject* item = SWIG_NewPointerObj(moved, $descriptor(Result *), SWIG_POINTER_OWN);
        if (!item) {
            delete moved;
            Py_DECREF(tuple);
            SWIG_fail;
        }
        PyTuple_SET_ITEM(tuple, i, item);
    }
    $result = tuple;
}

// Zero-copy UTF-8 input conversion for std::vector<std::string> const& using
// PySequence_Fast + reserve() + PyUnicode_AsUTF8AndSize.
%typemap(typecheck, precedence=SWIG_TYPECHECK_VECTOR) const std::vector<std::string>&,
                                                      std::vector<std::string> const& {
    $1 = (!PyUnicode_Check($input) && !PyBytes_Check($input) && PySequence_Check($input)) ? 1 : 0;
}

%typemap(in) const std::vector<std::string>& (std::vector<std::string> temp),
             std::vector<std::string> const& (std::vector<std::string> temp) {
    if (PyUnicode_Check($input) || PyBytes_Check($input)) {
        SWIG_exception_fail(SWIG_TypeError, "Expected a sequence of strings, not a single string");
    }
    PyObject* seq = PySequence_Fast($input, "Expected a sequence of strings");
    if (!seq) {
        SWIG_fail;
    }
    const Py_ssize_t n = PySequence_Fast_GET_SIZE(seq);
    PyObject** items = PySequence_Fast_ITEMS(seq);
    temp.reserve(static_cast<std::size_t>(n));
    for (Py_ssize_t i = 0; i < n; ++i) {
        PyObject* elem = items[i];
        if (PyUnicode_Check(elem)) {
            Py_ssize_t len = 0;
            const char* ptr = PyUnicode_AsUTF8AndSize(elem, &len);
            if (!ptr) {
                Py_DECREF(seq);
                SWIG_fail;
            }
            temp.emplace_back(ptr, static_cast<std::size_t>(len));
        } else if (PyBytes_Check(elem)) {
            char* ptr = nullptr;
            Py_ssize_t len = 0;
            if (PyBytes_AsStringAndSize(elem, &ptr, &len) != 0) {
                Py_DECREF(seq);
                SWIG_fail;
            }
            temp.emplace_back(ptr, static_cast<std::size_t>(len));
        } else {
            Py_DECREF(seq);
            SWIG_exception_fail(SWIG_TypeError, "All sequence elements must be str or bytes");
        }
    }
    Py_DECREF(seq);
    $1 = &temp;
}

%typemap(freearg) const std::vector<std::string>&,
                  std::vector<std::string> const& {
    // Stack-allocated temp vector is destroyed automatically by C++ RAII.
}

// Fast output conversion for std::vector<std::string> const& (e.g. SessionBase::_get_args)
%typemap(out, fragment=SWIG_From_frag(std::string)) const std::vector<std::string>&,
                                                    std::vector<std::string> const& {
    const Py_ssize_t n = static_cast<Py_ssize_t>($1->size());
    PyObject* tuple = PyTuple_New(n);
    if (!tuple) {
        SWIG_fail;
    }
    for (Py_ssize_t i = 0; i < n; ++i) {
        const std::string& s = (*$1)[static_cast<std::size_t>(i)];
        PyObject* item = SWIG_From_std_string(s);
        if (!item) {
            Py_DECREF(tuple);
            SWIG_fail;
        }
        PyTuple_SET_ITEM(tuple, i, item);
    }
    $result = tuple;
}
%enddef

EZSNMP_FAST_VECTOR_TYPEMAPS
// ---- END: FAST VECTOR TYPEMAPS ----

// ---- START: PYTHON SPECIAL METHODS FOR RESULT ----
// Register native C-level Python slots & methods so they work under SWIG -builtin
%feature("python:slot", "tp_str", functype="reprfunc") Result::__str__;
%feature("python:slot", "tp_repr", functype="reprfunc") Result::__repr__;
%nothread Result::__str__;
%nothread Result::__repr__;
%nothread Result::to_dict;

%extend Result {
    std::string __str__() const {
        return $self->_to_string();
    }

    std::string __repr__() const {
        return "Result(" + $self->_to_string() + ")";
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
        if (!set_str("oid", $self->oid) ||
            !set_str("index", $self->index) ||
            !set_str("type", $self->type) ||
            !set_str("value", $self->value)) {
            Py_DECREF(dict);
            return nullptr;
        }
        PyObject* conv = ezsnmp_variant_to_pyobject($self->converted_value);
        if (!conv) {
            Py_DECREF(dict);
            return nullptr;
        }
        int rc = PyDict_SetItemString(dict, "converted_value", conv);
        Py_DECREF(conv);
        if (rc != 0) {
            Py_DECREF(dict);
            return nullptr;
        }
        return dict;
    }
}
// ---- END: PYTHON SPECIAL METHODS FOR RESULT ----

%clearnothread;