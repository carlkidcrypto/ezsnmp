project('ezsnmp_tests', 'cpp', version: '2026.12.27a0', default_options: ['cpp_std=c++17', 'b_coverage=true'])

# Find required dependencies
gtest_dep = dependency('gtest', main: true)
thread_dep = dependency('threads')
# Net-SNMP supplies the OpenSSL ABI it was built against. Linking a separate
# OpenSSL dependency here mixes incompatible libcrypto versions in legacy
# compatibility containers (for example OpenSSL 1.0 with OpenSSL 3).
openssl_dep = declare_dependency()
if host_machine.system() == 'darwin'
    # Homebrew keeps OpenSSL keg-only, while its net-snmp pkg-config metadata
    # omits the OpenSSL include directory required by public Net-SNMP headers.
    openssl_dep = dependency('openssl', required: true)
endif

# Find the netsnmp >= 5.10 dependency (auto-provisioning from the shallow
# third_party/net-snmp 5.10 sub-repo into third_party/net-snmp-install when the
# host pkg-config only provides Net-SNMP < 5.10).
netsnmp_dep = dependency('netsnmp', version: '>=5.10', required: false)
if not netsnmp_dep.found()
    repo_root = meson.project_source_root() / '..'
    vendored_prefix = repo_root / 'third_party/net-snmp-install'
    if host_machine.system() == 'darwin'
        prepare_script = repo_root / 'tools/prepare_macos_netsnmp.sh'
    else
        prepare_script = repo_root / 'tools/prepare_linux_netsnmp.sh'
    endif
    message('Host Net-SNMP < 5.10; provisioning Net-SNMP 5.10 via @0@ into @1@'.format(prepare_script, vendored_prefix))
    prep_env = environment()
    prep_env.set('PREFIX', vendored_prefix)
    prep_env.set('SKIP_PKG_INSTALL', '1')
    run_command('bash', prepare_script, env: prep_env, check: true)

    ns_cfg = vendored_prefix / 'bin/net-snmp-config'
    ns_ver = run_command(ns_cfg, '--version', check: true).stdout().strip()
    ns_libs = run_command(ns_cfg, '--libs', check: true).stdout().strip().split()
    ns_libdir = vendored_prefix / 'lib'
    ns_incdir = vendored_prefix / 'include'
    netsnmp_dep = declare_dependency(
        compile_args: ['-I' + ns_incdir],
        link_args: ['-Wl,-rpath,' + ns_libdir, '-L' + ns_libdir] + ns_libs,
        version: ns_ver,
    )
    netsnmp_config_bin = ns_cfg
else
    netsnmp_config_bin = 'net-snmp-config'
endif

# Net-SNMP sources directory (uses net-snmp-5.10-final-patched for Net-SNMP 5.10+)
netsnmp_version = netsnmp_dep.version()
snmp_source_dir = '../ezsnmp/src/net-snmp-5.10-final-patched'

message('Using Net-SNMP @0@ with sources from: @1@'.format(netsnmp_version, snmp_source_dir))

# Include parent directory for ezsnmp headers
include_dirs = include_directories('..', '../ezsnmp/include')
common_deps = [gtest_dep, thread_dep, netsnmp_dep, openssl_dep]

# Shared library source paths
datatypes_src = join_paths(snmp_source_dir, '../datatypes.cpp')
exceptionsbase_src = join_paths(snmp_source_dir, '../exceptionsbase.cpp')
helpers_src = join_paths(snmp_source_dir, '../helpers.cpp')
thread_safety_src = join_paths(snmp_source_dir, '../thread_safety.cpp')
sessionbase_src = join_paths(snmp_source_dir, '../sessionbase.cpp')
snmpbulkget_src = join_paths(snmp_source_dir, 'snmpbulkget.cpp')
snmpbulkwalk_src = join_paths(snmp_source_dir, 'snmpbulkwalk.cpp')
snmpdf_src = join_paths(snmp_source_dir, 'snmpdf.cpp')
snmpget_src = join_paths(snmp_source_dir, 'snmpget.cpp')
snmpgetnext_src = join_paths(snmp_source_dir, 'snmpgetnext.cpp')
snmpset_src = join_paths(snmp_source_dir, 'snmpset.cpp')
snmpstatus_src = join_paths(snmp_source_dir, 'snmpstatus.cpp')
snmptable_src = join_paths(snmp_source_dir, 'snmptable.cpp')
snmptranslate_src = join_paths(snmp_source_dir, 'snmptranslate.cpp')
snmptrap_src = join_paths(snmp_source_dir, 'snmptrap.cpp')
snmpusm_src = join_paths(snmp_source_dir, 'snmpusm.cpp')
encode_keychange_src = join_paths(snmp_source_dir, 'encode_keychange.cpp')
snmpvacm_src = join_paths(snmp_source_dir, 'snmpvacm.cpp')
snmpping_src = join_paths(snmp_source_dir, 'snmpping.cpp')
snmpps_src = join_paths(snmp_source_dir, 'snmpps.cpp')
snmpdelta_src = join_paths(snmp_source_dir, 'snmpdelta.cpp')
snmpnetstat_src = join_paths(snmp_source_dir, 'snmpnetstat.cpp')
snmpwalk_src = join_paths(snmp_source_dir, 'snmpwalk.cpp')

common_shim_sources = [
    helpers_src,
    datatypes_src,
    thread_safety_src,
    exceptionsbase_src,
]

sessionbase_all_sources = [
    sessionbase_src,
    exceptionsbase_src,
    helpers_src,
    thread_safety_src,
    snmpbulkget_src,
    snmpbulkwalk_src,
    snmpget_src,
    snmpgetnext_src,
    snmpset_src,
    snmpwalk_src,
    datatypes_src,
]

# Compile each core ezsnmp C++ source once and extract exact object subsets per test
# executable instead of recompiling shared sources 60+ times across 65 binaries.
ezsnmp_shared_objs = static_library(
    'ezsnmp_shared_objs',
    [
        datatypes_src,
        exceptionsbase_src,
        helpers_src,
        thread_safety_src,
        sessionbase_src,
        snmpbulkget_src,
        snmpbulkwalk_src,
        snmpdf_src,
        snmpget_src,
        snmpgetnext_src,
        snmpset_src,
        snmpstatus_src,
        snmptable_src,
        snmptranslate_src,
        snmptrap_src,
        snmpusm_src,
        encode_keychange_src,
        snmpvacm_src,
        snmpping_src,
        snmpps_src,
        snmpdelta_src,
        snmpnetstat_src,
        snmpwalk_src,
    ],
    include_directories: include_dirs,
    dependencies: [thread_dep, netsnmp_dep, openssl_dep],
    build_by_default: false,
)

# Create test executables
test_datatypes = executable(
    'test_datatypes',
    ['test_datatypes.cpp'],
    objects: ezsnmp_shared_objs.extract_objects(datatypes_src),
    include_directories: include_dirs,
    dependencies: common_deps
)

test_helpers = executable(
    'test_helpers',
    ['test_helpers.cpp'],
    objects: ezsnmp_shared_objs.extract_objects(common_shim_sources),
    include_directories: include_dirs,
    dependencies: common_deps
)

test_thread_safety = executable(
    'test_thread_safety',
    ['test_thread_safety.cpp'],
    objects: ezsnmp_shared_objs.extract_objects(thread_safety_src),
    include_directories: include_dirs,
    dependencies: common_deps
)

test_sessionbase = executable(
    'test_sessionbase',
    ['test_sessionbase.cpp'],
    objects: ezsnmp_shared_objs.extract_objects(sessionbase_all_sources),
    include_directories: include_dirs,
    dependencies: common_deps
)

test_sessionbase_addressing = executable(
    'test_sessionbase_addressing',
    ['test_sessionbase_addressing.cpp'],
    objects: ezsnmp_shared_objs.extract_objects(sessionbase_all_sources),
    include_directories: include_dirs,
    dependencies: common_deps
)

test_sessionbase_operations = executable(
    'test_sessionbase_operations',
    ['test_sessionbase_operations.cpp'],
    objects: ezsnmp_shared_objs.extract_objects(sessionbase_all_sources),
    include_directories: include_dirs,
    dependencies: common_deps
)

test_file_descriptors = executable(
    'test_file_descriptors',
    ['test_file_descriptors.cpp'],
    objects: ezsnmp_shared_objs.extract_objects(
        sessionbase_all_sources,
        snmpdf_src,
        snmpstatus_src,
        snmptable_src,
        snmptranslate_src,
    ),
    include_directories: include_dirs,
    dependencies: common_deps
)

test_sessionbase_parameters = executable(
    'test_sessionbase_parameters',
    ['test_sessionbase_parameters.cpp'],
    objects: ezsnmp_shared_objs.extract_objects(sessionbase_all_sources),
    include_directories: include_dirs,
    dependencies: common_deps
)

test_sessionbase_cli_options = executable(
    'test_sessionbase_cli_options',
    ['test_sessionbase_cli_options.cpp'],
    objects: ezsnmp_shared_objs.extract_objects(sessionbase_all_sources),
    include_directories: include_dirs,
    dependencies: common_deps
)

test_sessionbase_v3_guard_shim = executable(
    'test_sessionbase_v3_guard_shim',
    ['test_sessionbase_v3_guard_shim.cpp'],
    objects: ezsnmp_shared_objs.extract_objects(
        sessionbase_src,
        exceptionsbase_src,
        thread_safety_src,
    ),
    include_directories: include_dirs,
    dependencies: common_deps
)

test_snmpget = executable(
    'test_snmpget',
    ['test_snmpget.cpp'],
    objects: ezsnmp_shared_objs.extract_objects([snmpget_src] + common_shim_sources),
    include_directories: include_dirs,
    dependencies: common_deps
)

test_snmpget_shim = executable(
    'test_snmpget_shim',
    ['test_snmpget_shim.cpp'],
    objects: ezsnmp_shared_objs.extract_objects([snmpget_src] + common_shim_sources),
    include_directories: include_dirs,
    dependencies: common_deps
)

test_snmpgetnext = executable(
    'test_snmpgetnext',
    ['test_snmpgetnext.cpp'],
    objects: ezsnmp_shared_objs.extract_objects([snmpgetnext_src] + common_shim_sources),
    include_directories: include_dirs,
    dependencies: common_deps
)

test_snmpgetnext_shim = executable(
    'test_snmpgetnext_shim',
    ['test_snmpgetnext_shim.cpp'],
    objects: ezsnmp_shared_objs.extract_objects([snmpgetnext_src] + common_shim_sources),
    include_directories: include_dirs,
    dependencies: common_deps
)

test_snmpset = executable(
    'test_snmpset',
    ['test_snmpset.cpp'],
    objects: ezsnmp_shared_objs.extract_objects([snmpset_src] + common_shim_sources),
    include_directories: include_dirs,
    dependencies: common_deps
)

test_snmpstatus = executable(
    'test_snmpstatus',
    ['test_snmpstatus.cpp'],
    objects: ezsnmp_shared_objs.extract_objects([snmpstatus_src] + common_shim_sources),
    include_directories: include_dirs,
    dependencies: common_deps
)

test_snmpstatus_parse_args_shim = executable(
    'test_snmpstatus_parse_args_shim',
    ['test_snmpstatus_parse_args_shim.cpp'],
    objects: ezsnmp_shared_objs.extract_objects([snmpstatus_src] + common_shim_sources),
    include_directories: include_dirs,
    dependencies: common_deps
)

test_snmpstatus_stat_error_shim = executable(
    'test_snmpstatus_stat_error_shim',
    ['test_snmpstatus_stat_error_shim.cpp'],
    objects: ezsnmp_shared_objs.extract_objects([snmpstatus_src] + common_shim_sources),
    include_directories: include_dirs,
    dependencies: common_deps
)

test_snmptable = executable(
    'test_snmptable',
    ['test_snmptable.cpp'],
    objects: ezsnmp_shared_objs.extract_objects([snmptable_src] + common_shim_sources),
    include_directories: include_dirs,
    dependencies: common_deps
)

test_snmptranslate = executable(
    'test_snmptranslate',
    ['test_snmptranslate.cpp'],
    objects: ezsnmp_shared_objs.extract_objects([snmptranslate_src] + common_shim_sources),
    include_directories: include_dirs,
    dependencies: common_deps
)

test_snmpdf = executable(
    'test_snmpdf',
    ['test_snmpdf.cpp'],
    objects: ezsnmp_shared_objs.extract_objects([snmpdf_src] + common_shim_sources),
    include_directories: include_dirs,
    dependencies: common_deps
)

test_snmptrap = executable(
    'test_snmptrap',
    ['test_snmptrap.cpp'],
    objects: ezsnmp_shared_objs.extract_objects([snmptrap_src] + common_shim_sources),
    include_directories: include_dirs,
    dependencies: common_deps
)

snmpusm_deps = common_deps
if host_machine.system() != 'darwin'
    snmpusm_crypto_dep = dependency('libcrypto', required: false)
    if not snmpusm_crypto_dep.found()
        snmpusm_crypto_dep = meson.get_compiler('cpp').find_library('crypto', required: false)
    endif
    snmpusm_deps += [snmpusm_crypto_dep]
endif

test_snmpusm = executable(
    'test_snmpusm',
    ['test_snmpusm.cpp'],
    objects: ezsnmp_shared_objs.extract_objects([snmpusm_src] + common_shim_sources),
    include_directories: include_dirs,
    dependencies: snmpusm_deps
)

test_snmpusm_shim = executable(
    'test_snmpusm_shim',
    ['test_snmpusm_shim.cpp'],
    objects: ezsnmp_shared_objs.extract_objects([snmpusm_src] + common_shim_sources),
    include_directories: include_dirs,
    dependencies: snmpusm_deps
)

test_encode_keychange = executable(
    'test_encode_keychange',
    ['test_encode_keychange.cpp'],
    objects: ezsnmp_shared_objs.extract_objects([encode_keychange_src] + common_shim_sources),
    include_directories: include_dirs,
    dependencies: snmpusm_deps
)

test_snmpvacm = executable(
    'test_snmpvacm',
    ['test_snmpvacm.cpp'],
    objects: ezsnmp_shared_objs.extract_objects([snmpvacm_src] + common_shim_sources),
    include_directories: include_dirs,
    dependencies: common_deps
)

test_snmpping = executable(
    'test_snmpping',
    ['test_snmpping.cpp'],
    objects: ezsnmp_shared_objs.extract_objects([snmpping_src] + common_shim_sources),
    include_directories: include_dirs,
    dependencies: common_deps
)

test_snmpping_shim = executable(
    'test_snmpping_shim',
    ['test_snmpping_shim.cpp'],
    objects: ezsnmp_shared_objs.extract_objects([snmpping_src] + common_shim_sources),
    include_directories: include_dirs,
    dependencies: common_deps,
    link_args: host_machine.system() == 'linux' ? ['-Wl,--allow-multiple-definition'] : []
)

test_snmpps = executable(
    'test_snmpps',
    ['test_snmpps.cpp'],
    objects: ezsnmp_shared_objs.extract_objects([snmpps_src] + common_shim_sources),
    include_directories: include_dirs,
    dependencies: common_deps
)

test_snmpdelta = executable(
    'test_snmpdelta',
    ['test_snmpdelta.cpp'],
    objects: ezsnmp_shared_objs.extract_objects([snmpdelta_src] + common_shim_sources),
    include_directories: include_dirs,
    dependencies: common_deps
)

test_snmpnetstat = executable(
    'test_snmpnetstat',
    ['test_snmpnetstat.cpp'],
    objects: ezsnmp_shared_objs.extract_objects([snmpnetstat_src] + common_shim_sources),
    include_directories: include_dirs,
    dependencies: common_deps
)

test_snmpnetstat_shim = executable(
    'test_snmpnetstat_shim',
    ['test_snmpnetstat_shim.cpp'],
    objects: ezsnmp_shared_objs.extract_objects([snmpnetstat_src] + common_shim_sources),
    include_directories: include_dirs,
    dependencies: common_deps,
    link_args: host_machine.system() == 'linux' ? ['-Wl,--allow-multiple-definition'] : []
)

test_snmpwalk = executable(
    'test_snmpwalk',
    ['test_snmpwalk.cpp'],
    objects: ezsnmp_shared_objs.extract_objects([snmpwalk_src] + common_shim_sources),
    include_directories: include_dirs,
    dependencies: common_deps
)

test_snmpwalk_shim = executable(
    'test_snmpwalk_shim',
    ['test_snmpwalk_shim.cpp'],
    objects: ezsnmp_shared_objs.extract_objects([snmpwalk_src] + common_shim_sources),
    include_directories: include_dirs,
    dependencies: common_deps
)

test_snmpbulkget = executable(
    'test_snmpbulkget',
    ['test_snmpbulkget.cpp'],
    objects: ezsnmp_shared_objs.extract_objects([snmpbulkget_src] + common_shim_sources),
    include_directories: include_dirs,
    dependencies: common_deps
)

test_snmpbulkget_shim = executable(
    'test_snmpbulkget_shim',
    ['test_snmpbulkget_shim.cpp'],
    objects: ezsnmp_shared_objs.extract_objects([snmpbulkget_src] + common_shim_sources),
    include_directories: include_dirs,
    dependencies: common_deps
)

test_snmpbulkwalk = executable(
    'test_snmpbulkwalk',
    ['test_snmpbulkwalk.cpp'],
    objects: ezsnmp_shared_objs.extract_objects([snmpbulkwalk_src] + common_shim_sources),
    include_directories: include_dirs,
    dependencies: common_deps
)

test_exceptionsbase = executable(
    'test_exceptionsbase',
    ['test_exceptionsbase.cpp'],
    objects: ezsnmp_shared_objs.extract_objects(exceptionsbase_src),
    include_directories: include_dirs,
    dependencies: common_deps
)

test_helpers_session_perror_shim = executable(
    'test_helpers_session_perror_shim',
    ['test_helpers_session_perror_shim.cpp'],
    objects: ezsnmp_shared_objs.extract_objects(common_shim_sources),
    include_directories: include_dirs,
    dependencies: common_deps
)

# test_helpers_branches_shim interposes calloc()/strdup(), which conflicts with
# ASan's allocator interceptors when compiling with -Db_sanitize=address.
enable_allocator_interposition_shims = get_option('b_sanitize') == 'none'

if enable_allocator_interposition_shims
    test_helpers_branches_shim = executable(
        'test_helpers_branches_shim',
        ['test_helpers_branches_shim.cpp'],
        objects: ezsnmp_shared_objs.extract_objects(common_shim_sources),
        include_directories: include_dirs,
        dependencies: common_deps
    )
endif

test_helpers_single_sess_perror_shim = executable(
    'test_helpers_single_sess_perror_shim',
    ['test_helpers_single_sess_perror_shim.cpp'],
    objects: ezsnmp_shared_objs.extract_objects(common_shim_sources),
    include_directories: include_dirs,
    dependencies: common_deps
)

test_helpers_snmp_perror_shim = executable(
    'test_helpers_snmp_perror_shim',
    ['test_helpers_snmp_perror_shim.cpp'],
    objects: ezsnmp_shared_objs.extract_objects(common_shim_sources),
    include_directories: include_dirs,
    dependencies: common_deps
)

test_helpers_connection_error_variants_shim = executable(
    'test_helpers_connection_error_variants_shim',
    ['test_helpers_connection_error_variants_shim.cpp'],
    objects: ezsnmp_shared_objs.extract_objects(common_shim_sources),
    include_directories: include_dirs,
    dependencies: common_deps
)

test_snmpget_null_shim = executable(
    'test_snmpget_null_shim',
    ['test_snmpget_null_shim.cpp'],
    objects: ezsnmp_shared_objs.extract_objects([snmpget_src] + common_shim_sources),
    include_directories: include_dirs,
    dependencies: common_deps
)

test_snmpgetnext_null_shim = executable(
    'test_snmpgetnext_null_shim',
    ['test_snmpgetnext_null_shim.cpp'],
    objects: ezsnmp_shared_objs.extract_objects([snmpgetnext_src] + common_shim_sources),
    include_directories: include_dirs,
    dependencies: common_deps
)

test_snmpset_null_shim = executable(
    'test_snmpset_null_shim',
    ['test_snmpset_null_shim.cpp'],
    objects: ezsnmp_shared_objs.extract_objects([snmpset_src] + common_shim_sources),
    include_directories: include_dirs,
    dependencies: common_deps
)

test_snmpbulkget_null_shim = executable(
    'test_snmpbulkget_null_shim',
    ['test_snmpbulkget_null_shim.cpp'],
    objects: ezsnmp_shared_objs.extract_objects([snmpbulkget_src] + common_shim_sources),
    include_directories: include_dirs,
    dependencies: common_deps
)

test_snmpwalk_null_shim = executable(
    'test_snmpwalk_null_shim',
    ['test_snmpwalk_null_shim.cpp'],
    objects: ezsnmp_shared_objs.extract_objects([snmpwalk_src] + common_shim_sources),
    include_directories: include_dirs,
    dependencies: common_deps
)

test_snmpbulkwalk_shim = executable(
    'test_snmpbulkwalk_shim',
    ['test_snmpbulkwalk_shim.cpp'],
    objects: ezsnmp_shared_objs.extract_objects([snmpbulkwalk_src] + common_shim_sources),
    include_directories: include_dirs,
    dependencies: common_deps
)

test_snmpbulkwalk_null_shim = executable(
    'test_snmpbulkwalk_null_shim',
    ['test_snmpbulkwalk_null_shim.cpp'],
    objects: ezsnmp_shared_objs.extract_objects([snmpbulkwalk_src] + common_shim_sources),
    include_directories: include_dirs,
    dependencies: common_deps
)

# ----- New shim executables for coverage improvement -----

new_shim_tests_map = {
    'snmpwalk': ['_timeout', '_nosuchname', '_get_and_print', '_with_data', '_parse_args', '_stat_error', '_order'],
    'snmpbulkwalk': ['_timeout', '_nosuchname', '_get_and_print', '_with_data', '_parse_args', '_stat_error', '_order'],
    'snmpbulkget': ['_nosuchname', '_timeout', '_parse_args', '_stat_error'],
    'snmpget': ['_timeout', '_parse_args', '_stat_error', '_errindex'],
    'snmpgetnext': ['_timeout', '_parse_args', '_stat_error', '_errindex'],
    'snmpset': ['', '_timeout', '_parse_args', '_stat_error', '_addvar'],
    'snmptable': ['_null', '_with_data'],
    'snmptrap': ['_parse_args', '_null', '_stat_error', '_v1_branch'],
}

new_shim_executables = {}
foreach op, suffixes : new_shim_tests_map
    op_source = join_paths(snmp_source_dir, op + '.cpp')
    foreach suffix : suffixes
        test_name = 'test_' + op + suffix + '_shim'
        exe = executable(
            test_name,
            [test_name + '.cpp'],
            objects: ezsnmp_shared_objs.extract_objects([op_source] + common_shim_sources),
            include_directories: include_dirs,
            dependencies: common_deps
        )
        new_shim_executables += {test_name: exe}
    endforeach
endforeach

# Register tests
test_env = environment()

# Ensure SNMP MIBs are loaded during tests so that symbolic OID names
# (e.g. SNMPv2-MIB::sysORDescr) resolve correctly on all platforms.
test_env.set('MIBS', 'ALL')
mibdirs_cmd = run_command(netsnmp_config_bin, '--default-mibdirs', check: false)
if mibdirs_cmd.returncode() == 0 and mibdirs_cmd.stdout().strip() != ''
  test_env.set('MIBDIRS', mibdirs_cmd.stdout().strip())
else
  test_env.set('MIBDIRS', '/usr/share/snmp/mibs:/usr/share/snmp/mibs/iana:/usr/share/snmp/mibs/ietf')
endif

# Apple Clang's gcov runtime does not lock shared .gcda files across concurrent
# processes, so parallel test binaries sharing ezsnmp_shared_objs can corrupt
# .gcda files and SIGSEGV at process exit on macOS coverage builds.
tests_is_parallel = not (host_machine.system() == 'darwin' and get_option('b_coverage'))

test('datatypes_test', test_datatypes, env: test_env, is_parallel: tests_is_parallel)
test('helpers_test', test_helpers, env: test_env, is_parallel: tests_is_parallel)
test('thread_safety_test', test_thread_safety, env: test_env, is_parallel: tests_is_parallel)
test('sessionbase_test', test_sessionbase, env: test_env, is_parallel: tests_is_parallel)
test('sessionbase_addressing_test', test_sessionbase_addressing, env: test_env, is_parallel: tests_is_parallel)
test('sessionbase_operations_test', test_sessionbase_operations, env: test_env, is_parallel: tests_is_parallel)
test('file_descriptors_test', test_file_descriptors, env: test_env, is_parallel: tests_is_parallel)
test('sessionbase_parameters_test', test_sessionbase_parameters, env: test_env, is_parallel: tests_is_parallel)
test('sessionbase_cli_options_test', test_sessionbase_cli_options, env: test_env, is_parallel: tests_is_parallel)
test('sessionbase_v3_guard_shim_test', test_sessionbase_v3_guard_shim, env: test_env, is_parallel: tests_is_parallel)
test('snmpget_test', test_snmpget, env: test_env, is_parallel: tests_is_parallel)
test('snmpget_shim_test', test_snmpget_shim, env: test_env, is_parallel: tests_is_parallel)
test('snmpget_null_shim_test', test_snmpget_null_shim, env: test_env, is_parallel: tests_is_parallel)
test('snmpgetnext_test', test_snmpgetnext, env: test_env, is_parallel: tests_is_parallel)
test('snmpgetnext_shim_test', test_snmpgetnext_shim, env: test_env, is_parallel: tests_is_parallel)
test('snmpgetnext_null_shim_test', test_snmpgetnext_null_shim, env: test_env, is_parallel: tests_is_parallel)
test('snmpset_test', test_snmpset, env: test_env, is_parallel: tests_is_parallel)
test('snmpset_null_shim_test', test_snmpset_null_shim, env: test_env, is_parallel: tests_is_parallel)
test('snmptrap_test', test_snmptrap, env: test_env, is_parallel: tests_is_parallel)
test('snmpdf_test', test_snmpdf, env: test_env, is_parallel: tests_is_parallel)
test('snmpstatus_test', test_snmpstatus, env: test_env, is_parallel: tests_is_parallel)
test('snmpstatus_parse_args_shim_test', test_snmpstatus_parse_args_shim, env: test_env, is_parallel: tests_is_parallel)
test('snmpstatus_stat_error_shim_test', test_snmpstatus_stat_error_shim, env: test_env, is_parallel: tests_is_parallel)
test('snmptable_test', test_snmptable, env: test_env, is_parallel: tests_is_parallel)
test('snmptranslate_test', test_snmptranslate, env: test_env, is_parallel: tests_is_parallel)
test('snmpusm_test', test_snmpusm, env: test_env, is_parallel: tests_is_parallel)
test('snmpusm_shim_test', test_snmpusm_shim, env: test_env, is_parallel: tests_is_parallel)
test('encode_keychange_test', test_encode_keychange, env: test_env, is_parallel: tests_is_parallel)
test('snmpvacm_test', test_snmpvacm, env: test_env, is_parallel: tests_is_parallel)
test('snmpping_test', test_snmpping, env: test_env, is_parallel: tests_is_parallel)
test('snmpping_shim_test', test_snmpping_shim, env: test_env, is_parallel: tests_is_parallel)
test('snmpps_test', test_snmpps, env: test_env, is_parallel: tests_is_parallel)
test('snmpdelta_test', test_snmpdelta, env: test_env, is_parallel: tests_is_parallel)
test('snmpnetstat_test', test_snmpnetstat, env: test_env, is_parallel: tests_is_parallel)
test('snmpnetstat_shim_test', test_snmpnetstat_shim, env: test_env, is_parallel: tests_is_parallel)
test('snmpwalk_test', test_snmpwalk, env: test_env, timeout: 120, is_parallel: tests_is_parallel)
test('snmpwalk_shim_test', test_snmpwalk_shim, env: test_env, is_parallel: tests_is_parallel)
test('snmpwalk_null_shim_test', test_snmpwalk_null_shim, env: test_env, is_parallel: tests_is_parallel)
test('snmpbulkget_test', test_snmpbulkget, env: test_env, is_parallel: tests_is_parallel)
test('snmpbulkget_shim_test', test_snmpbulkget_shim, env: test_env, is_parallel: tests_is_parallel)
test('snmpbulkget_null_shim_test', test_snmpbulkget_null_shim, env: test_env, is_parallel: tests_is_parallel)
test('snmpbulkwalk_test', test_snmpbulkwalk, env: test_env, is_parallel: tests_is_parallel)
test('snmpbulkwalk_shim_test', test_snmpbulkwalk_shim, env: test_env, is_parallel: tests_is_parallel)
test('snmpbulkwalk_null_shim_test', test_snmpbulkwalk_null_shim, env: test_env, is_parallel: tests_is_parallel)
test('exceptionsbase_test', test_exceptionsbase, env: test_env, is_parallel: tests_is_parallel)
test('helpers_session_perror_shim_test', test_helpers_session_perror_shim, env: test_env, is_parallel: tests_is_parallel)
if enable_allocator_interposition_shims
    test('helpers_branches_shim_test', test_helpers_branches_shim, env: test_env, is_parallel: tests_is_parallel)
endif
test('helpers_single_sess_perror_shim_test', test_helpers_single_sess_perror_shim, env: test_env, is_parallel: tests_is_parallel)
test('helpers_snmp_perror_shim_test', test_helpers_snmp_perror_shim, env: test_env, is_parallel: tests_is_parallel)
test('helpers_connection_error_variants_shim_test', test_helpers_connection_error_variants_shim, env: test_env, is_parallel: tests_is_parallel)

# New shim tests for coverage improvement
foreach test_name, exe : new_shim_executables
    test(test_name + '_test', exe, env: test_env, is_parallel: tests_is_parallel)
endforeach
