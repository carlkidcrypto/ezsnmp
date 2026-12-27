Development Guide
=================

How to Generate the Sphinx Documentation
----------------------------------------

.. note::
   Documentation is automatically built and deployed to GitHub Pages when changes are pushed to the main branch.
   Current build outputs are not committed to the repository to avoid bloat and merge conflicts.
   However, versioned documentation folders (``docs/html_v1.1.0/``, ``docs/html_v2.0.1/``, etc.) are kept in the repository for historical reference.

For local documentation builds, first run doxygen to generate the XML files needed by Breathe.

.. code-block:: bash

    rm -drf doxygen_docs_build/ html/ latex/ && mkdir doxygen_docs_build && doxygen .doxygen

Next you may generate the documentation as follows:

.. code:: bash

    # Install Sphinx
    # See this website for install instructions https://www.sphinx-doc.org/en/master/usage/installation.html

    # Build the documentation into static HTML pages (treat warnings as errors)
    cd sphinx_docs_build
    python3 -m pip install -r requirements.txt
    make html SPHINXOPTS="-W"

The generated documentation will be built into the ``docs/`` directory. The current build outputs (``docs/html/``, ``docs/_static/``, etc.) are ignored by git, but versioned documentation folders are kept for historical reference.
The documentation is automatically deployed to https://carlkidcrypto.github.io/ezsnmp/ via GitHub Actions.

Making The SWIG Interface Files
-------------------------------

Step 1: Look for the netsnmp app file under the `net-snmp apps directory <https://github.com/net-snmp/net-snmp/tree/5e691a85bcd95a42872933515698309e57832cfc/apps>`_.

Step 2: Copy the C file over, for example ``snmpwalk.c``. Then rename it to change the extension to ``.cpp``.

Step 3: Make a header file for it ``snmpwalk.h`` and extract methods/functions from the source code.

Step 4: Run the command below to generate the wrap file.

.. code-block:: bash

    swig -c++ -python -builtin -threads -doxygen -std=c++17 -outdir ezsnmp/. -o ezsnmp/src/ezsnmp_netsnmpbase.cpp ezsnmp/interface/netsnmpbase.i &&
    swig -c++ -python -builtin -threads -doxygen -std=c++17 -outdir ezsnmp/. -o ezsnmp/src/ezsnmp_sessionbase.cpp ezsnmp/interface/sessionbase.i &&
    swig -c++ -python -builtin -threads -doxygen -std=c++17 -outdir ezsnmp/. -o ezsnmp/src/ezsnmp_datatypes.cpp ezsnmp/interface/datatypes.i &&
    swig -c++ -python -builtin -threads -doxygen -std=c++17 -outdir ezsnmp/. -o ezsnmp/src/ezsnmp_exceptionsbase.cpp ezsnmp/interface/exceptionsbase.i


* ``-c++`` to force generation of a ``.cpp`` file
* ``-python`` to build a Python module
* ``-builtin`` to build with native Python data types. `Python_builtin_types <https://swig.org/Doc4.0/Python.html#Python_builtin_types>`_
* ``-doxygen`` converts C++ doxygen comments to pydoc comments in proxy classes. `Python_commandline <https://swig.org/Doc4.0/Python.html#Python_commandline>`_
* ``-std=c++17`` to compile the generated wrapper using the C++17 standard
* ``-threads`` adds thread support for all modules. `Support for Multithreaded Applications <https://swig.org/Doc4.0/Python.html#Support_for_Multithreaded_Applications>`_

Step 5: Run

.. code-block:: bash

    clear && rm -drf build ezsnmp.egg-info && python3 -m pip install .

Step 6: Run it in python3

.. code-block:: pycon

    >>> import ezsnmp
    >>> args = ["-v" , "3", "-u", "secondary_sha_aes", "-a", "SHA", "-A", "auth_second", "-x", "AES", "-X" ,"priv_second", "-l", "authPriv", "localhost:11161"]
    >>> retval = ezsnmp.snmpwalk(args)
    >>> print(retval)

Updating Net-SNMP Patch Files
-----------------------------

Net-SNMP 5.10 and newer are supported. The ``master_src/`` directory under
``ezsnmp/patches/`` is the canonical C++ template used to generate the patch files
for the twelve wrapped Net-SNMP applications.

To generate patches for a Net-SNMP version, fetch its source and run
``make_patches.sh`` from the patches directory. The generated files are written
to ``net-snmp-<version>-patches/``:

.. code-block:: bash

    cd ezsnmp/patches
    ./fetch_net_snmp_versions.sh 5.10
    ./make_patches.sh 5.10

Apply the generated patches and copy the resulting C++ application sources into
``ezsnmp/src/`` with ``apply_patches.sh``. The manual workflow is:

.. code-block:: bash

    ./apply_patches.sh 5.10

To run the complete fetch, patch-generation, and patch-application workflow
automatically (defaulting to Net-SNMP 5.10), use:

.. code-block:: bash

    ./do_all_that_stuff.sh

For a future supported release, pass its version (5.10 or newer) to the same
scripts. See ``ezsnmp/patches/README.rst`` for the full patch workflow.

Running Tests
-------------

Python Tests
~~~~~~~~~~~~

Tests use `Pytest <https://github.com/pytest-dev/pytest>`_. You can run
them with the following on Linux:

.. code:: bash

    git clone https://github.com/carlkidcrypto/ezsnmp.git;
    cd ezsnmp;
    sudo apt update && sudo apt upgrade -y;
    sudo apt install -y snmp snmpd libsnmp-dev libperl-dev snmp-mibs-downloader valgrind;
    sudo apt install -y python3-pip python3-dev python3-setuptools gdb;
    sudo systemctl stop snmpd;
    sudo mv /etc/snmp/snmpd.conf /etc/snmp/snmpd.conf.orig;
    sudo cp configs/snmpd.conf /etc/snmp/snmpd.conf;
    sudo download-mibs;
    mkdir -p -m 0755 ~/.snmp;
    echo 'mibs +ALL' > ~/.snmp/snmp.conf;
    sudo systemctl start snmpd;
    rm -drf build/ ezsnmp.egg-info/ .pytest_cache/ python_tests/__pycache__/ ezsnmp/__pycache__/ dist/;
    python3 -m pip install -r python_tests/requirements.txt;
    python3 -m pip install .;
    mv ezsnmp _ezsnmp;
    pytest -v -s -n auto --dist loadfile python_tests/;
    mv _ezsnmp ezsnmp;
    # Bottom one for debug. Replace the top one with it if needed.
    # python3 -m pip install . && gdb -ex run -ex bt -ex quit --args python3 -m pytest .;
    # Bottom one for valgrind. Replace the top one with it if needed.
    # python3 -m pip install . && valgrind --tool=memcheck --leak-check=full --show-leak-kinds=definite,indirect,possible python3 -m pytest .
    # Bottom one for valgrind using helgrind. Replace the top one with it if needed.
    # python3 -m pip install . && valgrind --tool=helgrind --free-is-write=yes python3 -m pytest .

C++ Tests
~~~~~~~~~

C++ tests use Google Test and Meson/Ninja build system. To run C++ tests:

.. code:: bash

    # Install prerequisites (on Ubuntu/Debian)
    sudo apt install -y meson ninja-build libgtest-dev lcov

    # Build and run C++ tests
    cd cpp_tests
    meson setup build
    ninja -C build
    meson test -C build --verbose

    # Generate coverage report
    ./get_test_coverage.sh

The C++ tests include a compatibility macro ``EZSNMP_SKIP_TEST_AND_RETURN_IF_NO_DATA`` that works with both older and newer versions of Google Test. This macro gracefully skips tests when SNMP data is unavailable.

For more details on C++ tests, see the `C++ Tests README <../../cpp_tests/README.rst>`_.

Sanitizer Testing (ASan & UBSan)
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

You can compile and run the C++ GoogleTest suite with AddressSanitizer (ASan)
and UndefinedBehaviorSanitizer (UBSan) via Meson's built-in ``b_sanitize``
option:

.. code:: bash

    meson setup cpp_tests/build-asan cpp_tests \
      -Db_sanitize=address,undefined \
      -Db_coverage=false \
      -Dbuildtype=debugoptimized
    ninja -C cpp_tests/build-asan

    ASAN_OPTIONS="detect_leaks=1:strict_string_checks=1:detect_stack_use_after_return=1:halt_on_error=1:abort_on_error=0" \
    UBSAN_OPTIONS="print_stacktrace=1:halt_on_error=1" \
    LSAN_OPTIONS="suppressions=$(pwd)/cpp_tests/lsan.supp" \
      meson test -C cpp_tests/build-asan --print-errorlogs

The suppression file ``cpp_tests/lsan.supp`` filters known third-party
allocations inside Net-SNMP's one-time MIB/library initialization so LeakSanitizer
focuses on ``ezsnmp`` wrapper allocations.

For Python extension builds, ``setup.py`` (via ``build_utils.py``) supports
opt-in sanitizer instrumentation through environment variables:

* ``EZSNMP_SANITIZERS``: comma-separated list of sanitizers from
  ``address``, ``undefined``, ``leak``, ``thread`` (for example,
  ``EZSNMP_SANITIZERS=address,undefined``).
* ``EZSNMP_ENABLE_ASAN``: truthy shorthand (``1``, ``true``, ``yes``, ``on``)
  equivalent to ``EZSNMP_SANITIZERS=address``.

Because the system CPython binary is not linked against ``libasan``, preload the
ASan runtime when running ``pytest`` against an ASan-instrumented extension:

.. code:: bash

    EZSNMP_SANITIZERS=address,undefined python3 -m pip install --no-build-isolation --no-deps .
    LD_PRELOAD="$(gcc -print-file-name=libasan.so)" \
    ASAN_OPTIONS="detect_leaks=0:halt_on_error=1" \
    UBSAN_OPTIONS="print_stacktrace=1:halt_on_error=1" \
      pytest -v python_tests/

The CI workflow ``.github/workflows/tests_cpp_asan.yml`` runs the Meson ASan +
UBSan C++ suite automatically on pull requests modifying C++ or build files.

Integration Tests & Performance Benchmarks
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

The ``integration_tests/`` suite exercises real-world concurrency (threads and
processes), file descriptor hygiene, and SWIG/C++ hot-path performance against a
local ``snmpd`` instance:

.. code:: bash

    cd integration_tests
    bash run_integration_tests.sh
    python3 summarize_logs.py

To run the SWIG/C++ performance benchmarks (``test_swig_perf.py``) standalone:

.. code:: bash

    # In-memory hot-path benchmarks (5 trials, median/min/max)
    python3 test_swig_perf.py

    # Emit machine-readable JSON output
    python3 test_swig_perf.py --repeats 5 --json

    # Include live snmpd multi-OID get and bulk_walk benchmarks (localhost:11161)
    python3 test_swig_perf.py --live-snmp

    # Write results to a directory (creates swig_perf_test_output.log) or file
    python3 test_swig_perf.py --live-snmp /path/to/log_dir
    python3 test_swig_perf.py --live-snmp /path/to/custom_log.log

Set ``EZSNMP_PERF_REPEATS`` to override the default number of trials (5). When
running the full suite, ``summarize_logs.py`` aggregates ``test_swig_perf.log``
into ``integration_summary.rst``, and both the native (``integration_tests.yml``)
and Docker (``integration_tests_docker.yml``) GitHub Actions workflows
automatically aggregate results into their maintained PR summary comments.


Running Tests with Docker
--------------------------

EzSnmp provides pre-built Docker images for testing across multiple Linux distributions. This ensures consistent testing environments. The project supports the following distributions:

All listed Docker test images use Net-SNMP 5.10:

* **almalinux10_netsnmp_5.10** - AlmaLinux 10 with Python 3.11-3.15 and g++ 14.x
* **archlinux_netsnmp_5.10** - Arch Linux with Python 3.11-3.15 and g++ 14.x
* **debian13_netsnmp_5.10** - Debian 13 (Trixie) with Python 3.11-3.15, g++ 14.x, and Valgrind
* **fedora42_netsnmp_5.10** - Fedora 42 with GCC 14.x and Python 3.11-3.15
* **rockylinux9_netsnmp_5.10** - Rocky Linux 9 with gcc-toolset-13 and Python 3.11-3.15

Docker Python Tests
~~~~~~~~~~~~~~~~~~~

To run Python tests in Docker:

.. code:: bash

    # Run all Python tests across all distributions (parallel)
    cd docker/
    chmod +x run_python_tests_in_all_dockers.sh
    ./run_python_tests_in_all_dockers.sh

    # Run tests in a specific distribution only
    ./run_python_tests_in_all_dockers.sh almalinux10_netsnmp_5.10

    # Run a specific distribution image manually for Python tests
    sudo docker pull carlkidcrypto/ezsnmp_test_images:almalinux10_netsnmp_5.10-latest
    sudo docker run -d \
      --name "almalinux10_netsnmp_5.10_test_container" \
      -v "$(pwd):/ezsnmp" \
      carlkidcrypto/ezsnmp_test_images:almalinux10_netsnmp_5.10-latest \
      /bin/bash -c "/usr/local/bin/DockerEntry.sh false & tail -f /dev/null"

    # Execute Python tests inside the container using pytest
    sudo docker exec -t almalinux10_netsnmp_5.10_test_container bash -c '
      export PATH=/usr/local/bin:$PATH;
      export LD_LIBRARY_PATH=/usr/local/lib:/usr/local/lib64:${LD_LIBRARY_PATH:-};
      python3.14 -m venv /tmp/venv_test;
      /tmp/venv_test/bin/pip install -r /ezsnmp/python_tests/requirements.txt;
      cd /ezsnmp && /tmp/venv_test/bin/pip install .;
      /tmp/venv_test/bin/pytest -v -s -n auto --dist loadfile /ezsnmp/python_tests/;
    '

Docker C++ Tests
~~~~~~~~~~~~~~~~

To run C++ tests in Docker:

.. code:: bash

    # Run C++ tests across all distributions
    cd docker/
    chmod +x run_cpp_tests_in_all_dockers.sh
    ./run_cpp_tests_in_all_dockers.sh

    # Run C++ tests in a specific distribution
    ./run_cpp_tests_in_all_dockers.sh rockylinux9_netsnmp_5.10

    # Run C++ tests in multiple specific distributions
    ./run_cpp_tests_in_all_dockers.sh almalinux10_netsnmp_5.10 rockylinux9_netsnmp_5.10

    # Show help and usage examples
    ./run_cpp_tests_in_all_dockers.sh --help

The script now accepts zero or more distribution names:

* **No arguments**: Tests all distributions
* **One or more names**: Tests only the specified distributions
* **--help**: Shows detailed usage information

For more information on Docker testing, see the `Docker README <../../docker/README.rst>`_.


Python Tests on macOS
~~~~~~~~~~~~~~~~~~~~~

.. code:: bash

    git clone https://github.com/carlkidcrypto/ezsnmp.git;
    cd ezsnmp;
    sudo mv /etc/snmp/snmpd.conf /etc/snmp/snmpd.conf.orig;
    sudo cp configs/snmpd.conf /etc/snmp/snmpd.conf;
    sudo launchctl unload /System/Library/LaunchDaemons/org.net-snmp.snmpd.plist;
    sudo launchctl load -w /System/Library/LaunchDaemons/org.net-snmp.snmpd.plist;
    rm -drf build/ ezsnmp.egg-info/ .pytest_cache/ python_tests/__pycache__/ ezsnmp/__pycache__/ dist/;
    python3 -m pip install -r python_tests/requirements.txt;
    python3 -m pip install .;
    pytest -v -s -n auto --dist loadfile python_tests/


Note: If you have issues installing the Python package without Homebrew or Ports, try to update your Xcode Command Line Tools:

.. code:: bash

    # List available software updates
    softwareupdate --list

    # Example output:
    # Software Update found the following new or updated software:
    # * Label: Command Line Tools for Xcode-16.4
    #         Title: Command Line Tools for Xcode, Version: 16.4, Size: 861558KiB, Recommended: YES

    # Install the Command Line Tools for Xcode (use quotes around the label)
    softwareupdate -i "Command Line Tools for Xcode-16.4"

Running cibuildwheel
--------------------

For Linux builds on a Linux machine

.. code:: bash

    clear && rm -drf wheelhouse/ build/ ezsnmp.egg-info/  && python3 -m cibuildwheel --output-dir wheelhouse --platform linux


For macOS builds on a macOS machine

.. code:: bash

    clear && rm -drf wheelhouse/ build/ ezsnmp.egg-info/  && python3 -m cibuildwheel --output-dir wheelhouse --platform macos


For Windows builds on a Windows machine

.. code:: powershell

    # Make sure EZSNMP_NETSNMP_INCLUDE_DIR, EZSNMP_NETSNMP_LIB_DIR and the
    # Net-SNMP/OpenSSL DLL search paths are configured first.
    Remove-Item wheelhouse, build, ezsnmp.egg-info -Recurse -Force -ErrorAction SilentlyContinue
    py -m cibuildwheel --output-dir wheelhouse --platform windows


Formatting
----------

For C++ code using clang-format 20+:

.. code:: bash

    find . -iname '*.h' -o -iname '*.cpp' | xargs clang-format-20 -i --style=file:.clang-format

For Python code:

.. code:: bash

    python3 -m black .

Generating The CHANGELOG.md
---------------------------
To generate the changelog, run the following command:

.. code:: bash

    sudo snap install go --classic
    go install github.com/git-chglog/git-chglog/cmd/git-chglog@latest
    rm -rf CHANGELOG.md
    ~/go/bin/git-chglog --config .chglog/config.yml -o CHANGELOG.md
    git add CHANGELOG.md
    git commit -m "Updated CHANGELOG.md"