%module exceptionsbase
%feature("autodoc", "0");

%{
#include <stdexcept>
#include "exceptionsbase.h"

static PyObject *pGenericErrorBase;
static PyObject *pConnectionErrorBase;
static PyObject *pTimeoutErrorBase;
static PyObject *pUnknownObjectIDErrorBase;
static PyObject *pNoSuchNameErrorBase;
static PyObject *pNoSuchObjectErrorBase;
static PyObject *pNoSuchInstanceErrorBase;
static PyObject *pUndeterminedTypeErrorBase;
static PyObject *pParseErrorBase;
static PyObject *pPacketErrorBase;
%}

%include <std_string.i>
%include <std_except.i> 


%init %{
{
    PyObject *exc_mod = PyImport_ImportModule("ezsnmp.exceptions");
    auto load_exc = [&](const char *pub_name, const char *base_name,
                        const char *fallback_fqn, PyObject *parent) -> PyObject * {
        PyObject *cls = nullptr;
        if (exc_mod) {
            cls = PyObject_GetAttrString(exc_mod, pub_name);
        }
        if (!cls) {
            PyErr_Clear();
            cls = PyErr_NewException(fallback_fqn, parent, NULL);
        }
        if (cls) {
            Py_INCREF(cls);
            PyModule_AddObject(m, base_name, cls);
        }
        return cls;
    };

    pGenericErrorBase = load_exc("GenericError", "GenericErrorBase", "_exceptionsbase.GenericErrorBase", NULL);
    pConnectionErrorBase = load_exc("ConnectionError", "ConnectionErrorBase", "_exceptionsbase.ConnectionErrorBase", pGenericErrorBase);
    pTimeoutErrorBase = load_exc("TimeoutError", "TimeoutErrorBase", "_exceptionsbase.TimeoutErrorBase", pGenericErrorBase);
    pUnknownObjectIDErrorBase = load_exc("UnknownObjectIDError", "UnknownObjectIDErrorBase", "_exceptionsbase.UnknownObjectIDErrorBase", pGenericErrorBase);
    pNoSuchNameErrorBase = load_exc("NoSuchNameError", "NoSuchNameErrorBase", "_exceptionsbase.NoSuchNameErrorBase", pGenericErrorBase);
    pNoSuchObjectErrorBase = load_exc("NoSuchObjectError", "NoSuchObjectErrorBase", "_exceptionsbase.NoSuchObjectErrorBase", pGenericErrorBase);
    pNoSuchInstanceErrorBase = load_exc("NoSuchInstanceError", "NoSuchInstanceErrorBase", "_exceptionsbase.NoSuchInstanceErrorBase", pGenericErrorBase);
    pUndeterminedTypeErrorBase = load_exc("UndeterminedTypeError", "UndeterminedTypeErrorBase", "_exceptionsbase.UndeterminedTypeErrorBase", pGenericErrorBase);
    pParseErrorBase = load_exc("ParseError", "ParseErrorBase", "_exceptionsbase.ParseErrorBase", pGenericErrorBase);
    pPacketErrorBase = load_exc("PacketError", "PacketErrorBase", "_exceptionsbase.PacketErrorBase", pGenericErrorBase);
    Py_XDECREF(exc_mod);
}
%}


// Tell SWIG we want C++ ErrorBases converted to proper high-level language ErrorBases
%exception {
    try {
    $action
    } catch (const ConnectionErrorBase& e) {
    PyErr_SetString(pConnectionErrorBase, const_cast<char*>(e.what()));
    SWIG_fail;
    } catch (const TimeoutErrorBase& e) {
    PyErr_SetString(pTimeoutErrorBase, const_cast<char*>(e.what()));
    SWIG_fail;
    } catch (const UnknownObjectIDErrorBase& e) {
    PyErr_SetString(pUnknownObjectIDErrorBase, const_cast<char*>(e.what()));
    SWIG_fail;
    } catch (const NoSuchNameErrorBase& e) {
    PyErr_SetString(pNoSuchNameErrorBase, const_cast<char*>(e.what()));
    SWIG_fail;
    } catch (const NoSuchObjectErrorBase& e) {
    PyErr_SetString(pNoSuchObjectErrorBase, const_cast<char*>(e.what()));
    SWIG_fail;
    } catch (const NoSuchInstanceErrorBase& e) {
    PyErr_SetString(pNoSuchInstanceErrorBase, const_cast<char*>(e.what()));
    SWIG_fail;
    } catch (const UndeterminedTypeErrorBase& e) {
    PyErr_SetString(pUndeterminedTypeErrorBase, const_cast<char*>(e.what()));
    SWIG_fail;
    } catch (const ParseErrorBase& e) {
    PyErr_SetString(pParseErrorBase, const_cast<char*>(e.what()));
    SWIG_fail;
    } catch (const PacketErrorBase& e) {
    PyErr_SetString(pPacketErrorBase, const_cast<char*>(e.what()));
    SWIG_fail;
    } catch (const GenericErrorBase& e) {
    PyErr_SetString(pGenericErrorBase, const_cast<char*>(e.what()));
    SWIG_fail;
    } catch (const std::invalid_argument& e) {
    PyErr_SetString(PyExc_ValueError, e.what());
    SWIG_fail;
    } catch (const std::out_of_range& e) {
    PyErr_SetString(PyExc_IndexError, e.what());
    SWIG_fail;
    } catch (const std::exception& e) {
    PyErr_SetString(PyExc_RuntimeError, e.what());
    SWIG_fail;
    }
};

// Include the header file
%include "../include/exceptionsbase.h"