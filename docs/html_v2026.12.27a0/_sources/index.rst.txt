Welcome to EzSnmp's documentation!
===================================

Introduction
------------
EzSnmp provides pre-compiled, self-contained standalone wheels for Linux (``manylinux`` and ``musllinux``), macOS,
and Windows bundling Net-SNMP 5.10 — ``pip install ezsnmp`` works out of the box without requiring you to install
Net-SNMP separately.
For source builds (``pip install .``), EzSnmp automatically shallow-clones and builds Net-SNMP 5.10 under
``third_party/net-snmp`` when Net-SNMP 5.10 or newer is not already installed on your system.
All Python versions 3.11 and above are fully supported.


Installation via Homebrew (macOS)
---------------------------------
On macOS, the recommended way to install ezsnmp is via the Homebrew tap.
This installs the Python package and all its C library dependencies in one step:

.. code-block:: bash

    brew tap carlkidcrypto/ezsnmp
    brew install carlkidcrypto/ezsnmp/ezsnmp

If ``import ezsnmp`` fails after installation, add the formula's site-packages
to ``PYTHONPATH`` in your shell profile (``~/.zshrc`` or ``~/.bash_profile``):

.. code-block:: bash

    export PYTHONPATH="$(brew --prefix ezsnmp)/lib/python3.12/site-packages:$PYTHONPATH"

Installation via Package Manager
---------------------------------
If your OS ships with a supported version of net-snmp, then you can install it
without compiling it via your package manager:

On RHEL / CentOS systems:

.. code-block:: bash

    sudo yum install net-snmp-devel

On Debian / Ubuntu systems:

.. code-block:: bash
    
    sudo apt update && sudo apt upgrade -y;
    sudo apt install -y libsnmp-dev g++ python3-dev;

On macOS systems (alternative, using homebrew-core net-snmp):

.. code-block:: bash

    brew install net-snmp

On Windows systems:

Published Windows wheels bundle ``netsnmp.dll`` and its required DLL dependencies,
so most users can install EzSnmp directly:

.. code-block:: powershell

    py -m pip install ezsnmp

If you need to build EzSnmp from source on Windows, install a supported
Net-SNMP build that is available to MSVC. The upstream Net-SNMP project ships a
native ``win32/Configure`` flow for building ``netsnmp.lib`` / ``netsnmp.dll``.
After Net-SNMP is installed, point EzSnmp at the native headers and libraries:

.. code-block:: powershell

    $env:EZSNMP_NETSNMP_INCLUDE_DIR = 'C:\net-snmp\include'
    $env:EZSNMP_NETSNMP_LIB_DIR = 'C:\net-snmp\lib\release'
    py -m pip install --no-binary :all: ezsnmp

If you use a non-default import library set, also define
``EZSNMP_NETSNMP_LIBS`` as a semicolon-separated list. EzSnmp defaults to
``netsnmp;advapi32;ws2_32;kernel32;user32`` on Windows.
When linking against ``netsnmp.dll`` instead of the static library, also set
``EZSNMP_NETSNMP_USE_DLL=1`` so the Net-SNMP headers use the correct import
declarations.

Installation via Building net-snmp from Source
----------------------------------------------
If your OS doesn't ship with net-snmp 5.10 or newer, source builds (``pip install --no-binary ezsnmp .``)
automatically shallow-clone and statically build Net-SNMP 5.10 under ``third_party/net-snmp`` (linking
``libnetsnmp.a`` directly into the compiled extensions without embedding a build-tree ``rpath``), so resulting
installs and wheels stay self-contained across multi-stage Docker builds and wheel caches.

If you prefer to build against a prebuilt Net-SNMP 5.10+ installation (for example, following the
`net-snmp install page <https://www.net-snmp.org/docs/INSTALL.html>`_ into ``/opt/net-snmp``), point
``EZSNMP_NETSNMP_CONFIG`` to its ``net-snmp-config`` binary (the prefix's ``bin/`` directory does not need to
be on ``PATH``) and set ``EZSNMP_AUTO_BUILD_NETSNMP=0`` to disable the automatic vendored build:

.. code-block:: bash

    EZSNMP_NETSNMP_CONFIG=/opt/net-snmp/bin/net-snmp-config \
    EZSNMP_AUTO_BUILD_NETSNMP=0 \
    pip install --no-binary ezsnmp .

You'll also need to ensure that you have the following packages installed so
that EzSnmp installs correctly:

On RHEL / CentOS systems:

.. code-block:: bash

    sudo yum install gcc python3-devel

On Debian / Ubuntu systems:

.. code-block:: bash

    sudo apt-get install gcc python3-dev

On macOS systems:

.. code-block:: bash

    brew install gcc

Install EzSnmp via pip as follows:

.. code-block:: bash

    pip install ezsnmp

Installation Troubleshooting
----------------------------

Note: We use `cibuildwheel <https://pypi.org/project/cibuildwheel/>`_ to make EzSnmp compatible
with as many Linux distributions as possible. Occasionally it isn't perfect. If you have issues try
something like this:

.. code-block:: bash

    pip install --force-reinstall --no-binary :all: ezsnmp


If you have import issues like what's below, try reinstalling the package forcing a build from source.
First remove any lingering folders like ``build/`` or ``ezsnmp.egg-info/``.
Then run the same command that is shown above: ``pip install --force-reinstall --no-binary :all: ezsnmp``.

.. code-block:: python

    ImportError while loading conftest '/home/$USER/Documents/repos/ezsnmp/python_tests/conftest.py'.
    python_tests/conftest.py:3: in <module>
        import ezsnmp
    ../../../python3.12.venv/lib/python3.12/site-packages/ezsnmp/__init__.py:1: in <module>
        from .datatypes import Result
    E   ModuleNotFoundError: No module named 'ezsnmp.datatypes'


Quick Start
-----------
There are primarily two ways you can use the EzSnmp library.

The first is with the use of a Session object which is most suitable when you
are planning on requesting multiple pieces of SNMP data from a source.

.. code-block:: python

    from ezsnmp import Session

    # Create an SNMP session to be used for all our requests
    session = Session(hostname='localhost', community='public', version=2)

    # You may retrieve an individual OID using an SNMP GET
    # Note: get() always returns a tuple of Result objects, even for a single OID.
    # Access the first element to get the single result: location[0].value
    location = session.get('sysLocation.0')

    # You may also retrieve multiple OIDs at once by passing a list
    results = session.get(['sysContact.0', 'sysLocation.0'])

    # And of course, you may use the numeric OID too
    description = session.get('.1.3.6.1.2.1.1.1.0')

    # Set a variable using an SNMP SET
    # Each set requires: OID, type character, value
    # Type characters: 'i'=INTEGER, 's'=STRING, 'o'=OID, 'x'=HEX STRING, etc.
    session.set(['sysLocation.0', 's', 'The SNMP Lab'])

    # Perform an SNMP walk
    system_items = session.walk('system')

    # Each returned item is a Result object with oid, index, type, value (str),
    # and converted_value (typed Python int, float, str, or bytes) attributes
    for item in system_items:
        print('{}.{} {} = {}'.format(
            item.oid, item.index, item.type, item.value
        ))

You may also use EzSnmp via its simple interface which is intended for
one-off operations where you wish to specify all details in the request:

.. code-block:: python

    from ezsnmp import snmpget, snmpset, snmpwalk

    SNMP_ARGS = ["-v", "2c", "-c", "public", "localhost"]

    # Grab a single piece of information using an SNMP GET
    snmpget(SNMP_ARGS + ["sysDescr.0"])

    # Perform an SNMP SET to update data
    snmpset(SNMP_ARGS + ["sysLocation.0", "s", "My Cool Place"])

    # Perform an SNMP walk
    snmpwalk(SNMP_ARGS + ["system"])

Example Session Kwargs
----------------------

.. code-block:: python

    from ezsnmp import Session

    SESS_V1_ARGS = {
    "version": "1",
    "hostname": "localhost",
    "port_number": "11161",
    "community": "public",
    }

    SESS_V2_ARGS = {
        "version": "2",
        "hostname": "localhost",
        "port_number": "11161",
        "community": "public",
    }

    SESS_V3_MD5_DES_ARGS = {
        "version": "3",
        "hostname": "localhost",
        "port_number": "11161",
        "auth_protocol": "MD5",
        "security_level": "authPriv",
        "security_username": "initial_md5_des",
        "privacy_protocol": "DES",
        "privacy_passphrase": "priv_pass",
        "auth_passphrase": "auth_pass",
    }

    SESS_V3_MD5_AES_ARGS = {
        "version": "3",
        "hostname": "localhost",
        "port_number": "11161",
        "auth_protocol": "MD5",
        "security_level": "authPriv",
        "security_username": "initial_md5_aes",
        "privacy_protocol": "AES",
        "privacy_passphrase": "priv_pass",
        "auth_passphrase": "auth_pass",
    }

    SESS_V3_SHA_AES_ARGS = {
        "version": "3",
        "hostname": "localhost",
        "port_number": "11161",
        "auth_protocol": "SHA",
        "security_level": "authPriv",
        "security_username": "secondary_sha_aes",
        "privacy_protocol": "AES",
        "privacy_passphrase": "priv_second",
        "auth_passphrase": "auth_second",
    }

    SESS_V3_SHA_NO_PRIV_ARGS = {
        "version": "3",
        "hostname": "localhost",
        "port_number": "11161",
        "auth_protocol": "SHA",
        "security_level": "authNoPriv",
        "security_username": "secondary_sha_no_priv",
        "auth_passphrase": "auth_second",
    }

    SESS_V3_MD5_NO_PRIV_ARGS = {
        "version": "3",
        "hostname": "localhost",
        "port_number": "11161",
        "auth_protocol": "MD5",
        "security_level": "authNoPriv",
        "security_username": "initial_md5_no_priv",
        "auth_passphrase": "auth_pass",
    }

    # Use the kwargs you want. For example
    s = Session(**SESS_V3_MD5_NO_PRIV_ARGS)
    res = s.get("sysDescr.0")

    # Do stuff with res
    print(res)


Low-Level Net-SNMP Interface Notes
----------------------------------

When using the low-level ``snmpbulkget`` or ``snmpbulkwalk`` functions directly
(via ``from ezsnmp.netsnmp import snmpbulkget, snmpbulkwalk``), the ``-C``
sub-options (such as ``-Cr`` for max-repeaters and ``-Cn`` for non-repeaters)
**must** have their numeric value combined in the same string element as the flag.

.. code-block:: python

    from ezsnmp.netsnmp import snmpbulkget

    # Correct - flag and value combined:
    snmpbulkget(["-v", "2c", "-c", "public", "-Cr10", "localhost", "sysORDescr"], "myapp")

    # Wrong - flag and value separated (raises ParseError):
    snmpbulkget(["-v", "2c", "-c", "public", "-Cr", "10", "localhost", "sysORDescr"], "myapp")

When using the ``Session`` class, this is handled automatically via the
``set_max_repeaters_to_num`` constructor parameter, so no special formatting is
needed.

EzSnmp Exception Handling
-------------------------

EzSnmp provides custom exception classes contained in ``ezsnmp.exceptions`` to handle errors that may occur during SNMP operations.
This allows you to catch and manage exceptions specific to EzSnmp more effectively.

Here's an example of how to use one of the exception classes:

.. code-block:: python

    from ezsnmp import Session, exceptions

    try:
        session = Session(hostname='localhost', community='public', version=2)
        result = session.get('sysDescr.0')
        print(result)
    except exceptions.GenericError as e:
        print(f"An error occurred: {e}")

By catching exceptions, you can handle errors such as connection issues, authentication failures, or invalid OIDs in a more granular way, providing better control over your SNMP operations.

Documentation Structure
-----------------------

This documentation is organized into the following sections:

* **API Reference** - Detailed documentation of Python and C++ classes
* **Concurrency Guide** - Information about threading and multiprocessing support
* **Migration Guide** - Instructions for migrating from v1.x to v2.x
* **Development Guide** - Information for contributors and developers
* **Interface Documentation** - SWIG interface file documentation

For general project information, installation instructions for specific platforms,
and Docker configurations, please see the README files in the respective directories
of the `GitHub repository <https://github.com/carlkidcrypto/ezsnmp>`_.

.. toctree::
   :maxdepth: 2
   :caption: User Guide:

   threading-vs-multiprocessing
   migration_guide

.. toctree::
   :maxdepth: 2
   :caption: API Reference:

   modules

.. toctree::
   :maxdepth: 2
   :caption: Developer Documentation:

   development
   documentation_guide
   software_requirements

Indices and tables
==================

* :ref:`genindex`
* :ref:`modindex`
* :ref:`search`
