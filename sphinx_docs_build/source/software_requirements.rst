Software Requirements
=====================

This document defines the software requirements for EzSnmp. Each requirement is
identified by a unique feature-grouped ID in the format ``[PREFIX-nn]``, where
the prefix indicates the feature area:

.. list-table::
   :header-rows: 1
   :widths: 15 85

   * - Prefix
     - Feature Area
   * - ``SNMP``
     - Core SNMP protocol operations
   * - ``API``
     - Python API surface (Session class, functional wrappers, Result type)
   * - ``CFG``
     - Session configuration and output formatting
   * - ``ERR``
     - Exception and error handling
   * - ``THREAD``
     - Thread safety
   * - ``BUILD``
     - Build system and SWIG bindings
   * - ``WHEELS``
     - Binary wheel distribution and packaging
   * - ``TEST``
     - Testing and code coverage
   * - ``QUAL``
     - Code quality and static analysis
   * - ``DOCS``
     - Documentation
   * - ``CICD``
     - CI/CD pipelines and maintenance automation

Functional Requirements
-----------------------

SNMP Operations
~~~~~~~~~~~~~~~

[SNMP-01] The system shall provide a Python library (installable via pip) for
performing SNMP operations against network agents.

[SNMP-02] The system shall support SNMP protocol versions 1, 2c, and 3.

[SNMP-03] The system shall implement SNMP GET operations to retrieve the value
of a single specified OID.

[SNMP-04] The system shall implement SNMP GETNEXT operations to retrieve the
next OID in the MIB tree relative to a specified OID.

[SNMP-05] The system shall implement SNMP WALK operations to traverse and
retrieve all OIDs in a subtree.

[SNMP-06] The system shall implement SNMP BULKGET operations (SNMPv2c/v3 only)
to retrieve multiple OIDs in a single request.

[SNMP-07] The system shall implement SNMP BULKWALK operations (SNMPv2c/v3 only)
to efficiently traverse MIB subtrees using GETBULK PDUs.

[SNMP-08] The system shall implement SNMP SET operations to write a value to a
specified OID on an agent.

[SNMP-09] The system shall implement SNMP TRAP sending capability.

[SNMP-10] The system shall implement ``snmpdf`` disk space usage reporting via
HOST-RESOURCES-MIB and UCD-SNMP-MIB.

[SNMP-11] The system shall implement ``snmpusm`` SNMPv3 USM user management
capability.

[SNMP-12] The system shall implement ``snmpstatus`` network entity status
querying capability.

[SNMP-13] The system shall implement ``snmptable`` SNMP table retrieval and
formatting capability.

[SNMP-14] The system shall implement ``snmptranslate`` OID translation and MIB
query capability.

[SNMP-15] The system shall implement ``encode_keychange`` RFC 3414 USM KeyChange
hex string generation capability.

[SNMP-16] The system shall implement ``snmpvacm`` SNMPv3 VACM access control
management capability.

[SNMP-17] The system shall implement ``snmpping`` remote DISMAN-PING-MIB ping
execution capability.

[SNMP-18] The system shall implement ``snmpps`` remote process table querying
capability via HOST-RESOURCES-MIB.

[SNMP-19] The system shall implement ``snmpdelta`` bounded counter/integer delta
and rate polling capability (``-Cc <count>``, default 1 sample).

[SNMP-20] The system shall implement ``snmpnetstat`` remote network status
querying capability (active connections, interfaces, routing table, and protocol
statistics).

Python API
~~~~~~~~~~

[API-01] The system shall expose a high-level ``Session`` class that
encapsulates all SNMP session parameters and supports GET, GETNEXT, WALK,
BULKGET, BULKWALK, and SET operations as named methods.

[API-02] The ``Session`` class shall support use as a Python context manager
(``with`` statement) to automatically release resources on exit.

[API-03] The system shall expose low-level functional wrappers (``snmpget``,
``snmpgetnext``, ``snmpwalk``, ``snmpbulkget``, ``snmpbulkwalk``, ``snmpset``,
``snmpdf``, ``snmpstatus``, ``snmptable``, ``snmptranslate``, ``snmpusm``,
``snmpvacm``, ``encode_keychange``, ``snmpping``, ``snmpps``, ``snmpdelta``,
``snmpnetstat``, ``snmptrap``) that accept raw Net-SNMP CLI-style argument
lists.

[API-04] Each SNMP operation shall return results as a sequence of ``Result``
objects containing the following fields: ``oid``, ``index``, ``type``,
``value``, and ``converted_value``.

[API-05] The ``converted_value`` field of a ``Result`` object shall contain a
Python-native typed value (``int``, ``float``, ``str``, ``bytes``, etc.) derived
from the SNMP type string and raw value string.

[API-06] The ``Session`` constructor shall accept all session configuration
parameters as keyword arguments backed by the C++ ``SessionOptions`` struct
(retaining deprecated positional-argument compatibility only for the 24 legacy
shipped parameters), and shall provide ``Session.from_options()`` (backed by
``SessionBase::from_options()``) for grouped construction using ``connection``,
``auth``, ``mib``, ``output``, ``input_options``, and ``app`` dictionaries.

Session Configuration
~~~~~~~~~~~~~~~~~~~~~

[CFG-01] The system shall support SNMPv3 authentication protocols: MD5, SHA,
SHA-224, SHA-256, SHA-384, and SHA-512.

[CFG-02] The system shall support SNMPv3 privacy (encryption) protocols: DES,
AES, AES-192, and AES-256.

[CFG-03] The system shall support SNMPv3 security levels: ``noAuthNoPriv``,
``authNoPriv``, and ``authPriv``.

[CFG-04] The system shall accept configurable session parameters including
hostname, port number, community string, authentication passphrase, privacy
passphrase, security username, context, security engine ID, context engine ID,
boots/time, retries, timeout, MIB list, and MIB directory paths.

[CFG-05] The system shall support configurable Net-SNMP output formatting
options (``-O``): numeric OIDs (``-O n``), full OIDs (``-O f``), numeric enums
(``-O e``), numeric timeticks (``-O t``), hex strings (``-O x``), short/module
symbolic OIDs (``-O s``, ``-O S``), UCD-style OIDs (``-O u``), ASCII strings
(``-O a``), leading zero hex (``-O 0``), text alongside hex (``-O T``),
unbroken/escaped/extended indexes (``-O b``, ``-O E``, ``-O X``), suppressed
units (``-O U``), and float display precision (``-O p``).

[CFG-06] The system shall support configuring application-specific (``-C``)
options across GET, GETNEXT, WALK, BULKGET, and BULKWALK operations, including
``set_max_repeaters_to_num`` (``-C r``), ``set_non_repeaters_to_num`` (``-C
n``), ``dont_check_returned_oids_are_increasing`` (``-C c``),
``include_given_oid_in_search_range`` (``-C i``), ``dont_include_given_oid``
(``-C I``), ``end_walk_at_oid`` (``-C E``), and ``dont_fix_errors_and_retry``
(``-C f``).

[CFG-07] The system shall support loading custom MIB files and searching
user-specified MIB directory paths at session creation time.

[CFG-08] The system shall support Net-SNMP input OID parsing options (``-I``):
``do_regex_matching_for_mib_node`` (``-I b``), ``dont_apply_display_hints``
(``-I h``), ``dont_check_values_for_range`` (``-I r``),
``do_random_access_to_oid_labels`` (``-I R``),
``top_level_oids_must_have_dot_prefix`` (``-I u``), ``append_oid_suffix`` (``-I
s``), and ``prepend_oid_prefix`` (``-I S``), isolated per thread under
``FormattingScope``.

[CFG-09] The system shall support Net-SNMP MIB parser options (``-P``):
``allow_underlines_in_mib_symbols`` (``-P u``),
``disallow_double_dash_to_terminate_comments`` (``-P c``), and
``replace_mib_symbols_from_latest_module`` (``-P R``), triggering a thread-safe
MIB reload under ``g_netsnmp_mib_mutex`` when parser flags change.

[CFG-10] The system shall support Net-SNMP transport options: ``local_address``
(``-s <LOCALNAME>``) and repeatable ``transport_configuration`` (``-T
<NAME=VALUE>``) pairs on ``SessionBase`` and ``Session``.

Error Handling
~~~~~~~~~~~~~~

[ERR-01] The system shall raise typed Python exceptions corresponding to
distinct SNMP error conditions: ``ConnectionError``, ``GenericError``,
``NoSuchInstanceError``, ``NoSuchNameError``, ``NoSuchObjectError``,
``PacketError``, ``ParseError``, ``TimeoutError``, ``UndeterminedTypeError``,
and ``UnknownObjectIDError``.

[ERR-02] All exception types shall inherit from a common ``GenericError`` base
class.

[ERR-03] The system shall handle all internal operational, parsing, parameter
validation, and Net-SNMP CLI-style errors across all core C++ operations
(``snmpget``, ``snmpgetnext``, ``snmpwalk``, ``snmpbulkget``, ``snmpbulkwalk``,
``snmpset``, ``snmpdf``, ``snmpstatus``, ``snmptable``, ``snmptranslate``,
``snmpusm``, ``snmpvacm``, ``encode_keychange``, ``snmpping``, ``snmpps``,
``snmpdelta``, ``snmpnetstat``, and ``snmptrap``) by throwing typed C++
exceptions (such as ``GenericErrorBase``, ``ParseErrorBase``, or
``PacketErrorBase``) that propagate directly into Python exceptions, eliminating
calls to ``printf``, ``fprintf(stderr, ...)``, and process ``exit()``.

[ERR-04] The system shall provide centralized C++ error helper functions
(``throw_type_value_error``, ``throw_missing_value_error``,
``throw_generic_error_from_snmp``) to ensure consistent exception types, error
messages, and exception dispatch across all Net-SNMP CLI wrapper
implementations.

Non-Functional Requirements
----------------------------

Thread Safety
~~~~~~~~~~~~~

[THREAD-01] The system shall be thread-safe; concurrent SNMP operations from
multiple Python threads shall not corrupt Net-SNMP global state.

[THREAD-02] The system shall use reference counting and mutexes to initialize
Net-SNMP (``init_snmp``) once per process on the first operation (tracked via
``g_netsnmp_library_active``) and register a process-exit shutdown handler
(``std::atexit`` invoking ``snmp_shutdown``), while maintaining
per-session/request reference counts (``g_netsnmp_init_count``) without calling
``snmp_shutdown`` during runtime ``1 -> 0`` transitions, eliminating repeated
``init_snmp`` / ``snmp_shutdown`` lifecycle leaks (such as ``tclist``
allocations in Net-SNMP 5.9.x) and avoiding MIB re-initialization churn across
per-request ``Session`` open/close cycles.

[THREAD-03] The system shall isolate per-session output formatting
configurations across concurrent SNMP operations in multi-threaded environments
using thread-local storage (``FormattingScope``). Output formatting options
(such as ``print_enums_numerically``, ``print_full_oids``,
``print_oids_numerically``, ``print_timeticks_numerically``, and
``print_hex_strings``) shall be applied to Net-SNMP default store flags
atomically under ``g_netsnmp_mib_mutex`` only during in-memory variable and OID
string rendering (``print_variable_to_string`` and ``print_objid_to_string``).
Coarse mutex locks shall not be held across network I/O
(``snmp_sess_synch_response``), allowing concurrent SNMPv1 and SNMPv2c
operations to execute simultaneously across threads without serialization.

[THREAD-04] The system shall serialize SNMPv3 operations and setter mutations
using a dedicated mutex (``g_snmp_v3_operation_mutex``) to safely remove cached
USM users (``remove_v3_user_from_cache``) before and after operations,
preventing race conditions and engine time cache corruption across concurrent
SNMPv3 sessions without serializing SNMPv1 or SNMPv2c operations.

[THREAD-05] All C++ Net-SNMP CLI wrapper functions (``snmpget``,
``snmpgetnext``, ``snmpwalk``, ``snmpbulkget``, ``snmpbulkwalk``, ``snmpset``,
and ``snmptrap``) shall guarantee deterministic, leak-free native resource
cleanup across both normal execution and C++ exception unwinding:

- Stack-allocated ``netsnmp_session`` template structures shall be
  zero-initialized and guarded by ``SnmpSessionCleanupGuard`` (which calls
  ``netsnmp_cleanup_session`` and zeroes the structure via ``std::memset`` on
  scope exit), ensuring ``peername``, ``community``, and SNMPv3 heap fields
  allocated by ``snmp_parse_args`` are always freed.
- Request and response ``netsnmp_pdu`` pointers allocated via
  ``snmp_pdu_create`` or returned by ``snmp_sess_synch_response`` shall be
  guarded by ``std::unique_ptr<netsnmp_pdu, SnmpPduDeleter>`` so PDUs are freed
  even when OID parsing, variable binding, or packet error handling throws.
- Environment mutations (``putenv("POSIXLY_CORRECT=1")``) shall use static
  storage rather than heap-allocated ``strdup`` buffers.
- Option parser callbacks (``*_optProc``) invoked by C ``netsnmp_parse_args``
  shall record parse errors in thread-local storage and defer throwing
  ``ParseErrorBase`` until ``snmp_parse_args`` returns to C++, allowing
  ``netsnmp_parse_args`` to execute its internal ``out:`` cleanup of temporary
  option buffers (``Cpsz``, ``Apsz``, ``Xpsz``).

Build and Distribution
~~~~~~~~~~~~~~~~~~~~~~

[BUILD-01] The C++ core shall be built as a Python extension module using SWIG
4.5.1 to auto-generate Python ↔ C++ bindings.

[BUILD-02] The build system and all CI test workflows (including Python, C++
Meson, Homebrew, Docker, and integration test suites) shall strictly require and
link against Net-SNMP 5.10 and newer, pin Net-SNMP 5.10 (``v5.10.rc2``) as a
shallow Git submodule at ``third_party/net-snmp``, automatically build and
statically link Net-SNMP 5.10 (PIC ``libnetsnmp.a`` with no build-tree
``rpath``) out-of-tree into ``third_party/net-snmp-install`` (including a
``netsnmp.pc`` pkg-config manifest) when Net-SNMP 5.10+ is not already installed
on the host (unless disabled via ``EZSNMP_AUTO_BUILD_NETSNMP=0`` or overridden
with ``EZSNMP_NETSNMP_CONFIG``), and provide self-contained pre-compiled wheels
bundling Net-SNMP 5.10 across Linux (``manylinux`` and ``musllinux``), macOS,
and Windows.

[BUILD-03] The system shall support Python versions 3.11, 3.12, 3.13, 3.14, and
3.15.

[BUILD-04] The system shall support Homebrew (macOS) as a Net-SNMP installation
source for source builds.

[BUILD-05] Windows wheel builds shall build Net-SNMP from source via a dedicated
composite GitHub Action (``perl Configure`` + ``nmake``) rather than relying on
a pre-packaged Net-SNMP distribution, since none is available for MSVC.

[BUILD-06] The Windows Net-SNMP source build shall apply the following
compatibility patches before compilation:

- Replace ``snmp_openssl.c`` direct ``ASN1_STRING`` member access with the
  ``ASN1_STRING_*`` accessor functions, since OpenSSL 3.0 made ``ASN1_STRING``
  opaque.
- Replace the ``<openssl/ossl_typ.h>`` include in ``scapi.h`` with
  ``<openssl/types.h>``, since OpenSSL 3.5 removed the deprecated forwarding
  header.
- Guard the unconditional ``#define inline __inline`` in the generated
  ``net-snmp-config.h`` with ``#ifndef __cplusplus``, since MSVC's C++ standard
  library forbids macroizing the ``inline`` keyword. This patch shall be applied
  after ``perl Configure`` runs (Configure regenerates this file from a
  template) and shall tolerate CRLF line endings.

[BUILD-07] The Net-SNMP 5.10 single-session API (``snmp_sess_open``,
``snmp_sess_close``, ``snmp_sess_synch_response``, ``snmp_sess_error``) shall be
treated by ezsnmp's C++ wrapper code as an opaque handle. Wrapper code shall
store this handle as ``void *`` and apply an explicit ``static_cast<struct
session_list *>`` at each call site that requires it.

[BUILD-08] C++ extension modules shall be declared using dotted Python package
notation (for example ``ezsnmp._datatypes``), not path-separator notation, since
the latter produces an invalid exported ``PyInit_`` symbol name under MSVC.

[BUILD-09] Standalone wheels shall be provided across platforms (Linux via
``auditwheel``, macOS via ``delocate-wheel``, and Windows via ``delvewheel``)
with Net-SNMP 5.10 compiled from the shallow ``third_party/net-snmp`` sub-repo
and stripped of debug symbols, requiring no pre-installed Net-SNMP libraries on
target user systems. The C++ operation sources shall reside in
``ezsnmp/src/net-snmp-5.10-final-patched/``, while Net-SNMP 5.10 patches and
patching scripts are maintained under ``ezsnmp/patches/`` for future version
bumps.

[BUILD-10] The Windows Net-SNMP source build shall additionally patch
``include/net-snmp/library/lcd_time.h`` to add the ``NETSNMP_IMPORT`` decoration
to the ``free_enginetime`` declaration, since that function otherwise lacks the
export decoration and is silently omitted from ``netsnmp.dll``'s export table
(unlike POSIX shared libraries, which export it implicitly). ezsnmp's C++
wrapper code calls this function directly when removing a cached SNMPv3 USM
user.

[BUILD-11] The repository shall maintain an official Homebrew formula
(``Formula/ezsnmp.rb``) supporting local source builds and installation of
ezsnmp into Homebrew Python environments, automatically configured against
Homebrew-installed Net-SNMP and OpenSSL dependencies.

[BUILD-12] The repository versioning and release automation shall follow
SemVer-compliant Calendar Versioning (CalSemVer) using ``YYYY.M.D`` for stable
releases and ``YYYY.M.DaN`` / ``YYYY.M.DbN`` / ``YYYY.M.DrcN`` for pre-releases,
without leading zeroes, complying with PEP 440 and PyPI registry publication
requirements.

Binary Wheels
~~~~~~~~~~~~~

[WHEELS-01] The system shall be installable on Linux (x86_64 and aarch64), macOS
(arm64), and Windows (AMD64, x86, and ARM64) via pre-built binary wheels
distributed on PyPI.

[WHEELS-02] Windows wheels shall support AMD64, x86, and ARM64 native
architectures and bundle all required Net-SNMP and OpenSSL DLLs so that no
separate Net-SNMP installation is required.

[WHEELS-03] The Windows wheel build shall pass the Net-SNMP include directory,
the OpenSSL include directory, and the OpenSSL library directory to the Python
extension compiler and linker, since ezsnmp's own C++ sources transitively
include Net-SNMP headers that reference OpenSSL types, and the generated
``net-snmp-config.h`` embeds ``#pragma comment(lib, ...)`` directives requiring
``libcrypto.lib``/``libssl.lib`` to be resolvable on the linker's library path.

Testing
~~~~~~~

[TEST-01] The system shall provide a Python unit test suite (pytest) covering
session operations, SNMP functional wrappers, data types, exceptions,
authentication/privacy variants, multithreading, caching, logging, and
platform-specific setup.

[TEST-02] The system shall provide a C++ unit test suite (Google Test) covering
the C++ core components, incorporating backwards-compatibility fallback
mechanisms (such as ``EZSNMP_SKIP_TEST_AND_RETURN``) to support older Google
Test distributions (< 1.10.0, e.g. on CentOS 7 and Rocky Linux 8) where
``GTEST_SKIP()`` is not available.

[TEST-03] The system shall provide integration tests that run against a live
SNMP agent and validate real GET, WALK, and BULKWALK operations.

[TEST-04] The system shall maintain code coverage reporting for both Python and
C++ components via Codecov across all CI test workflows, including Codecov Test
Analytics for tracking test suite duration and failure trends.

[TEST-05] The test infrastructure shall provide coverage path normalization
utilities (``python_tests/normalize_coverage_paths.py``) to reconcile differing
source file paths between Docker container mount points and host workspaces
prior to uploading coverage reports to Codecov.

[TEST-06] Dockerized test matrices running Python test suites across supported
Linux distributions and Python versions shall partition tests into consolidated
logical test groups (such as session operations, walk operations, SNMP ops, and
core utilities) ensuring 100% test file coverage across all test files without
exceeding workflow matrix limits.

[TEST-07] The integration test runner
(``integration_tests/run_integration_tests.sh``) shall enforce cooldown pauses
(such as 1-second delays) between distinct test phases (such as between GET,
WALK, and BULKWALK tests) to allow sockets and simulated SNMP agent daemons to
settle, preventing false-positive socket exhaustion and timeout errors under
high-concurrency multi-process and multi-threaded test runs.

[TEST-08] The system shall provide deterministic Python performance regression
tests (``python_tests/test_perf_regressions.py``) and a reproducible SWIG/C++
integration benchmark harness (``integration_tests/test_swig_perf.py``)
verifying zero-allocation datatype parsing, ``%nothread`` non-blocking
accessors, ``std::vector`` marshaling, native ``SessionBase`` properties and
special methods, and direct public C++ exceptions. ``test_swig_perf.py`` shall
report durations in seconds (6-decimal precision), follow the
``integration_tests/`` log-destination and ``summarize_logs.py`` conventions,
and be aggregated into the maintained PR summary comments posted by
``integration_tests.yml`` and ``integration_tests_docker.yml``.

[TEST-09] Automated pytest PR summary comments (``tests_native.yml``,
``tests_homebrew.yml``, ``tests_docker_python_tests.yml``) shall publish test
counts and durations under ``Pytest Test Report`` headings with the empty
``Coverage`` column removed, deferring all coverage tracking to Codecov
(``[TEST-04]``).

[TEST-10] Cross-platform file descriptor and OS handle leak tests
(``integration_tests/test_file_descriptors.py`` and
``cpp_tests/test_file_descriptors.cpp``) shall run against a live ``snmpd``
daemon and verify zero descriptor/handle growth across Python (``Session``,
``ezsnmp.netsnmp.*``) and C++ (``SessionBase``, native Net-SNMP wrappers)
calling paths—including error paths—on Linux (``/proc/self/fd``), macOS
(``/dev/fd``), and Windows (``GetProcessHandleCount`` against live ``snmpd.exe``
provisioned by ``prepare-windows-netsnmp``), exiting non-zero on any detected
leak.

Code Quality
~~~~~~~~~~~~

[QUAL-01] The system shall enforce Python code style using Black (default line
length 88, targeting all supported Python versions).

[QUAL-02] The system shall enforce C++ code style using clang-format.

[QUAL-03] The system shall perform static security analysis on the codebase
using CodeQL in CI.

[QUAL-04] The system shall perform memory safety analysis using Valgrind on
Linux builds in CI (``tests_homebrew.yml``) via
``tools/check_valgrind_leaks.py`` and provide a Debian 13 (Trixie) Docker test
environment (``docker/debian13_netsnmp_5.10/``) built against Net-SNMP 5.10 with
Valgrind installed. The Valgrind check shall inspect ``memcheck`` output and
fail the build if any runtime ``definitely lost`` or ``indirectly lost`` blocks
originate from ``ezsnmp`` extensions (``_sessionbase``, ``_netsnmpbase``,
``SessionBase::``) or Net-SNMP lifecycle/argument parsing
(``netsnmp_init_mib_internals``, ``netsnmp_parse_args``).

[QUAL-05] The system shall run C++ tests compiled with LLVM/Clang sanitizers
(including AddressSanitizer, UndefinedBehaviorSanitizer, and MemorySanitizer) in
CI and Docker test environments to detect memory corruption, memory leaks, and
undefined behavior.

Documentation
~~~~~~~~~~~~~

[DOCS-01] The system shall provide Sphinx-based HTML documentation including
installation instructions, API reference, and a development guide.

[DOCS-02] The documentation system shall maintain versioned documentation
archives for each published release, served alongside development documentation
via GitHub Pages with an automated version-selector landing page. When a new
stable release is published, its documentation archive shall replace and retire
all former prerelease archives (alpha, beta, rc) of that version series from
disk and from the landing page version list.

[DOCS-03] The documentation build system shall execute in a dedicated Python
3.14 runner environment (supporting dependencies requiring Python >=3.13, such
as Sphinx 9.2+) to build and publish both release and development documentation
archives.

[DOCS-04] Repository and subdirectory ``README.rst`` files shall remain concise
TLDR overviews that direct readers to the Sphinx documentation (such as
``sphinx_docs_build/source/development.rst``) for detailed CLI flags,
environment variables, log summarization, and CI reporting details.

CI/CD and Maintenance
~~~~~~~~~~~~~~~~~~~~~

[CICD-01] The system shall publish release distributions to both PyPI and
TestPyPI via CI workflows triggered on release events.

[CICD-02] The system shall publish Docker images for use in testing across
multiple Linux distributions.

[CICD-03] The CHANGELOG shall be automatically generated and maintained by a CI
workflow.

[CICD-04] The system shall automatically sync open pull requests with the main
branch via a scheduled CI workflow.

[CICD-05] The system shall monitor supported Python versions and raise alerts or
auto-update when a new supported version is added or an old one reaches
end-of-life.

[CICD-06] The TestPyPI publishing workflow shall support manual triggering
(``workflow_dispatch``) in addition to push-triggered builds, and shall bypass
the changed-files gate when manually dispatched.

[CICD-07] CI steps that run platform-specific commands through a third-party
wrapper action (for example one that dispatches to a shell based on the runner
OS) shall explicitly propagate the wrapped command's exit code (for example ``if
($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }`` on Windows/PowerShell) rather
than relying on the wrapper to do so, since a PowerShell script invoked via
``pwsh -command "& '{0}'"`` does not automatically surface a failed native
command's ``$LASTEXITCODE`` as the process exit code, which would otherwise let
a failing build report a false-positive success.

[CICD-08] The system shall automatically update and deploy the official Homebrew
formula (``Formula/ezsnmp.rb``) with release tags, source tarball URLs, and
SHA-256 checksums upon publication of new releases.

[CICD-09] CI workflows shall utilize build caching for C++ compilation artifacts
and Python dependencies (pip and tox caches) with invalidation based on
dependency file hashes, providing fallback mechanisms to clean builds when
incremental builds fail.

[CICD-10] All CI workflows utilizing matrix strategies (including Dockerized
Python and C++ test matrices, native test matrices, and integration test
matrices) shall enforce that the total number of matrix job combinations remains
strictly below the GitHub Actions platform limit of 256 jobs per matrix
strategy:

- **Matrix Dimension Upper Bound**: For every workflow matrix strategy, the
  total Cartesian product of all dimensions (such as ``distributions`` ×
  ``python_versions`` × ``test_groups``, accounting for any ``include`` or
  ``exclude`` rules) shall not exceed 256 jobs.
- **Future Additions & Re-Architecting**: Whenever future changes expand matrix
  dimensions—such as adding support for newer Python versions (e.g. Python
  3.15+), new Linux distributions, or additional test suites—the workflow
  configuration shall be audited and kept strictly under the 256-job limit. If
  any future addition would cause the product to reach or exceed 256 (for
  example, 11 distributions × 6 Python versions × 4 test groups = 264 jobs), the
  workflow shall be re-partitioned (e.g. by consolidating test groups into fewer
  groups, splitting versions or distributions across separate workflow files, or
  using workflow dispatch/matrix chunking) so that all jobs can be scheduled and
  executed.
- **Test Coverage Guarantee**: Consolidation of matrix dimensions or test groups
  shall never reduce test coverage; all test files must continue to run across
  all matrix targets.
- **Downstream Safety Guards**: Downstream reporting and coverage aggregation
  jobs shall explicitly check for the existence of upstream test result and
  coverage artifacts before attempting uploads or posting comments, preventing
  empty coverage reports or missing JUnit XML warnings if upstream jobs are
  skipped or fail.

[CICD-11] All GitHub Actions CI/CD workflows shall enforce concurrency groups
named after their respective workflow file (for example ``group:
build_and_publish_to_test_pypi``) with ``cancel-in-progress: true`` enabled:

- **Single Active Workflow Execution**: Concurrency groups shall be scoped
  directly to the workflow file name (without the ``.yml`` extension) rather
  than per-branch or per-ref keys, ensuring that only one instance of any given
  workflow executes at a time across the repository and preventing runner queue
  exhaustion.
- **Immediate Cancellation on Pull Request Pushes**: Any fresh push to an open
  pull request branch shall immediately cancel all running or queued workflow
  executions for that workflow and start a new run against the latest commit.
- **Immediate Cancellation on Main Pushes**: Any push to the ``main`` branch
  shall likewise immediately cancel any obsolete in-progress workflow runs for
  that workflow and execute against the latest commit on ``main``.
- **Reusable Workflow Isolation**: Reusable workflows (such as
  ``verify_syntax.yml``) that are invoked by other workflows via
  ``workflow_call`` shall dynamically evaluate their concurrency group using
  caller context (e.g. ``group: ${{ github.workflow == 'Validate Workflow Files'
  && 'verify_syntax' ||`` ``github.workflow }}``) so that standalone executions
  are scoped to the file name while caller-invoked executions inherit the parent
  workflow's context without cross-cancelling concurrent parent workflows.

[CICD-12] Wheel building and distribution packaging across PyPI and TestPyPI
workflows shall be modularized into shared composite GitHub Actions under
``.github/actions/``:

- **Common Distribution Packaging**: The ``build-distribution`` composite action
  shall centralize Python environment setup (using Python 3.14), dependency
  installation, source tarball (``sdist``) compilation, and wheel artifact
  retrieval into the distribution directory for publishing.
- **Trusted Publishing Compliance**: Workflows shall invoke
  ``pypa/gh-action-pypi-publish`` directly at the job step level to preserve
  top-level action repository context required by GitHub Actions runner and PyPI
  OpenID Connect (OIDC) Trusted Publishing configurations.
- **Common Wheel Building**: The ``build-wheels`` composite action shall
  centralize cross-platform wheel building using ``cibuildwheel`` across Linux,
  macOS, and Windows matrix targets, including host runner Python setup (using
  Python 3.14), dependency caching (pip, vcpkg, and compiled Net-SNMP Windows
  binaries) and artifact uploads.

[CICD-13] CI workflow validation and automated diagnostic tooling (including
workflow syntax validation via ``verify_syntax.yml`` and historical Valgrind
reporting via ``valgrind_pr_history_report.yml``) shall configure and execute in
a dedicated Python 3.14 runner environment to maintain toolchain consistency and
prevent unpinned runner dependency conflicts.

[CICD-14] The Docker test image workflow shall validate container image builds
on pull requests modifying ``docker/**`` or the workflow configuration without
pushing images to external container registries.

[CICD-15] Containerized Python source builds across Docker test images shall
verify ``ssl`` and ``hashlib`` standard library extension availability against
system OpenSSL 3.x and 4.x libraries during image construction.

[CICD-16] A post-publish PyPI wheel integration workflow shall trigger via
``workflow_run`` exclusively after ``PyPI Distributions`` succeeds and verify
``pip install --only-binary ezsnmp`` across vanilla Linux, macOS, and Windows
runners (Python 3.11-3.15) without system Net-SNMP libraries installed.

[CICD-17] A post-publish TestPyPI wheel integration workflow shall trigger via
``workflow_run`` exclusively after ``TestPyPI Distributions`` succeeds and
verify ``pip install --pre --only-binary ezsnmp`` from TestPyPI across vanilla
Linux, macOS, and Windows runners (Python 3.11-3.15) without system Net-SNMP
libraries installed.
