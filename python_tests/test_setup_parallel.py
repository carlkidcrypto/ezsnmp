import os
import threading
import time
from pathlib import Path
from setuptools import Distribution, Extension

import pytest

import build_utils
import setup as ezsnmp_setup


def test_resolve_build_jobs_defaults_to_cpus_minus_one(monkeypatch):
    monkeypatch.delenv("EZSNMP_BUILD_JOBS", raising=False)
    assert build_utils.resolve_build_jobs(cpu_count=8) == 7
    assert build_utils.resolve_build_jobs(cpu_count=4) == 3
    assert build_utils.resolve_build_jobs(cpu_count=1) == 1


def test_resolve_build_jobs_honors_explicit_parallel(monkeypatch):
    monkeypatch.delenv("EZSNMP_BUILD_JOBS", raising=False)
    assert build_utils.resolve_build_jobs(explicit_jobs=True, cpu_count=6) == 5
    assert build_utils.resolve_build_jobs(explicit_jobs=2, cpu_count=6) == 2


def test_resolve_build_jobs_env_override_and_validation(monkeypatch):
    monkeypatch.setenv("EZSNMP_BUILD_JOBS", "4")
    assert build_utils.resolve_build_jobs(explicit_jobs=2, cpu_count=8) == 4

    monkeypatch.setenv("EZSNMP_BUILD_JOBS", "auto")
    assert build_utils.resolve_build_jobs(explicit_jobs=2, cpu_count=6) == 5

    monkeypatch.setenv("EZSNMP_BUILD_JOBS", "0")
    with pytest.raises(ValueError, match="must be >= 1"):
        build_utils.resolve_build_jobs(cpu_count=4)

    monkeypatch.setenv("EZSNMP_BUILD_JOBS", "not-an-int")
    with pytest.raises(ValueError, match="expected a positive integer"):
        build_utils.resolve_build_jobs(cpu_count=4)


def test_is_up_to_date_tracks_timestamps_and_missing_files(tmp_path):
    inp = tmp_path / "input.cpp"
    out = tmp_path / "output.o"

    assert not build_utils.is_up_to_date([], [str(inp)])
    inp.write_text("int x = 1;\n", encoding="utf-8")
    assert not build_utils.is_up_to_date([str(out)], [str(inp)])

    out.write_text("obj", encoding="utf-8")
    now = time.time()
    os.utime(inp, (now - 10, now - 10))
    os.utime(out, (now, now))
    assert build_utils.is_up_to_date([str(out)], [str(inp)])

    os.utime(inp, (now + 5, now + 5))
    assert not build_utils.is_up_to_date([str(out)], [str(inp)])


def test_is_python_independent_source():
    assert build_utils.is_python_independent_source("ezsnmp/src/datatypes.cpp")
    assert build_utils.is_python_independent_source(
        "ezsnmp/src/net-snmp-5.9-final-patched/snmpwalk.cpp"
    )
    assert not build_utils.is_python_independent_source(
        "ezsnmp/src/ezsnmp_sessionbase.cpp"
    )


def test_windows_debug_configuration_adds_fs_flag(tmp_path, monkeypatch):
    include_dir = tmp_path / "include"
    lib_dir = tmp_path / "lib"
    header_path = include_dir / "net-snmp" / "net-snmp-config.h"
    header_path.parent.mkdir(parents=True)
    header_path.write_text('#define PACKAGE_VERSION "5.9.4"\n', encoding="utf-8")
    lib_dir.mkdir()

    monkeypatch.setattr(build_utils, "platform", "win32")
    monkeypatch.setattr(build_utils, "argv", ["setup.py", "--debug"])
    monkeypatch.setenv("EZSNMP_NETSNMP_INCLUDE_DIR", str(include_dir))
    monkeypatch.setenv("EZSNMP_NETSNMP_LIB_DIR", str(lib_dir))

    cfg = build_utils.gather_build_configuration()
    assert "/Zi" in cfg["compile_args"]
    assert "/FS" in cfg["compile_args"]


def test_linux_gather_skips_missing_brew_shells(monkeypatch):
    for variable in (
        "EZSNMP_NETSNMP_CONFIG",
        "EZSNMP_OPENSSL_INCLUDE_DIR",
        "EZSNMP_OPENSSL_LIB_DIR",
        "OPENSSL_INCLUDE_DIR",
        "OPENSSL_LIB_DIR",
    ):
        monkeypatch.delenv(variable, raising=False)
    called_commands = []

    def fake_check_output(command, **kwargs):
        called_commands.append(command)
        if command == "net-snmp-config --version":
            return b"5.9.4\n"
        if command == "net-snmp-config --libs":
            return b"-L/usr/lib/x86_64-linux-gnu -lnetsnmp\n"
        raise AssertionError(f"Unexpected shell probe: {command}")

    monkeypatch.setattr(build_utils, "platform", "linux")
    monkeypatch.setattr(build_utils, "argv", ["setup.py"])
    monkeypatch.setattr(build_utils, "check_output", fake_check_output)
    monkeypatch.setattr(build_utils, "_default_check_output", fake_check_output)
    monkeypatch.setattr(build_utils, "which", lambda binary: None)

    cfg = build_utils.gather_build_configuration()
    assert cfg["system_netsnmp_version"] == "5.9.4"
    assert cfg["homebrew_version"] is None
    assert called_commands == ["net-snmp-config --version", "net-snmp-config --libs"]


class _DummyCompiler:
    compiler_type = "unix"
    compiler_so_cxx = ["g++", "-O3", "-fPIC"]

    def __init__(self, compile_delay=0.0):
        self.initialized = False
        self.init_thread = None
        self.compiled_sources = []
        self.linked_targets = []
        self.lock = threading.Lock()
        self.compile_delay = compile_delay
        self.macros = []
        self.include_dirs = []

    def initialize(self):
        self.initialized = True
        self.init_thread = threading.get_ident()

    def object_filenames(self, source_filenames, strip_dir=False, output_dir=""):
        return [
            os.path.join(output_dir, f"{os.path.splitext(src)[0]}.o")
            for src in source_filenames
        ]

    def detect_language(self, sources):
        return "c++"

    def compile(
        self,
        sources,
        output_dir=None,
        macros=None,
        include_dirs=None,
        debug=False,
        extra_postargs=None,
        depends=None,
    ):
        if self.compile_delay:
            time.sleep(self.compile_delay)
        objs = self.object_filenames(sources, output_dir=output_dir or "")
        for src, obj in zip(sources, objs):
            os.makedirs(os.path.dirname(obj), exist_ok=True)
            Path(obj).write_text(f"compiled:{src}", encoding="utf-8")
            with self.lock:
                self.compiled_sources.append((src, list(extra_postargs or [])))
        return objs

    def link_shared_object(self, objects, output_filename, **kwargs):
        os.makedirs(os.path.dirname(output_filename), exist_ok=True)
        Path(output_filename).write_text(",".join(objects), encoding="utf-8")
        self.linked_targets.append((output_filename, list(objects)))


def test_swig_build_ext_deduplicates_sources_and_initializes_msvc_on_main_thread(
    tmp_path, monkeypatch
):
    monkeypatch.chdir(tmp_path)
    monkeypatch.setenv("EZSNMP_BUILD_JOBS", "3")
    monkeypatch.delenv("EZSNMP_OBJECT_CACHE_DIR", raising=False)

    inc_dir = tmp_path / "ezsnmp" / "include"
    src_dir = tmp_path / "ezsnmp" / "src"
    inc_dir.mkdir(parents=True)
    src_dir.mkdir(parents=True)
    (inc_dir / "datatypes.h").write_text("#pragma once\n", encoding="utf-8")

    files = {
        "ezsnmp/src/datatypes.cpp": "int dt = 1;\n",
        "ezsnmp/src/helpers.cpp": "int hp = 2;\n",
        "ezsnmp/src/ezsnmp_datatypes.cpp": "int swig_dt = 3;\n" * 20,
        "ezsnmp/src/ezsnmp_sessionbase.cpp": "int swig_sb = 4;\n" * 100,
    }
    now = time.time() - 5
    for rel, content in files.items():
        p = tmp_path / rel
        p.write_text(content, encoding="utf-8")
        os.utime(p, (now, now))
    os.utime(inc_dir / "datatypes.h", (now, now))

    exts = [
        Extension(
            "ezsnmp._datatypes",
            sources=["ezsnmp/src/ezsnmp_datatypes.cpp", "ezsnmp/src/datatypes.cpp"],
            include_dirs=["ezsnmp/include/"],
            extra_compile_args=["/Zi"],
        ),
        Extension(
            "ezsnmp._sessionbase",
            sources=[
                "ezsnmp/src/ezsnmp_sessionbase.cpp",
                "ezsnmp/src/datatypes.cpp",
                "ezsnmp/src/helpers.cpp",
            ],
            include_dirs=["ezsnmp/include/"],
            extra_compile_args=["/Zi"],
        ),
    ]

    dist = Distribution({"name": "ezsnmp", "ext_modules": exts})
    cmd = ezsnmp_setup.SwigBuildExt(dist)
    cmd.initialize_options()
    cmd.build_temp = str(tmp_path / "build" / "temp")
    cmd.build_lib = str(tmp_path / "build" / "lib")
    cmd.finalize_options()

    compiler = _DummyCompiler(compile_delay=0.01)
    compiler.compiler_type = "msvc"
    cmd.compiler = compiler

    main_tid = threading.get_ident()
    cmd.build_extensions()

    assert compiler.initialized is True
    assert compiler.init_thread == main_tid
    # 5 total source entries across 2 extensions -> deduplicated to 4 unique compiles!
    assert len(compiler.compiled_sources) == 4
    assert {src for src, _ in compiler.compiled_sources} == set(files.keys())
    # MSVC with /Zi automatically receives /FS to prevent PDB locking across threads
    for _, extra_args in compiler.compiled_sources:
        assert "/FS" in extra_args
    assert len(compiler.linked_targets) == 2

    # Incremental second run with unchanged files skips compilation and linking completely
    compiler.compiled_sources.clear()
    compiler.linked_targets.clear()
    cmd.build_extensions()
    assert compiler.compiled_sources == []
    assert compiler.linked_targets == []


def test_swig_build_ext_reuses_python_independent_object_cache(tmp_path, monkeypatch):
    monkeypatch.chdir(tmp_path)
    cache_dir = tmp_path / "obj_cache"
    monkeypatch.setenv("EZSNMP_BUILD_JOBS", "2")
    monkeypatch.setenv("EZSNMP_OBJECT_CACHE_DIR", str(cache_dir))

    inc_dir = tmp_path / "ezsnmp" / "include"
    src_dir = tmp_path / "ezsnmp" / "src"
    inc_dir.mkdir(parents=True)
    src_dir.mkdir(parents=True)
    (inc_dir / "datatypes.h").write_text("#pragma once\n", encoding="utf-8")
    (src_dir / "datatypes.cpp").write_text("int dt = 1;\n", encoding="utf-8")
    (src_dir / "ezsnmp_datatypes.cpp").write_text("int swig = 2;\n", encoding="utf-8")

    def run_for_abi(abi_tag):
        ext = Extension(
            "ezsnmp._datatypes",
            sources=["ezsnmp/src/ezsnmp_datatypes.cpp", "ezsnmp/src/datatypes.cpp"],
            include_dirs=["ezsnmp/include/"],
        )
        dist = Distribution({"name": "ezsnmp", "ext_modules": [ext]})
        cmd = ezsnmp_setup.SwigBuildExt(dist)
        cmd.initialize_options()
        cmd.build_temp = str(tmp_path / "build" / f"temp.{abi_tag}")
        cmd.build_lib = str(tmp_path / "build" / f"lib.{abi_tag}")
        cmd.plat_name = "linux-x86_64"
        cmd.finalize_options()
        compiler = _DummyCompiler()
        cmd.compiler = compiler
        cmd.build_extensions()
        return [src for src, _ in compiler.compiled_sources]

    first_compiled = run_for_abi("cpython-311")
    assert set(first_compiled) == {
        "ezsnmp/src/datatypes.cpp",
        "ezsnmp/src/ezsnmp_datatypes.cpp",
    }

    # Second Python ABI in a fresh build_temp reuses datatypes.o from cache and only compiles SWIG wrapper!
    second_compiled = run_for_abi("cpython-312")
    assert second_compiled == ["ezsnmp/src/ezsnmp_datatypes.cpp"]


def test_is_netsnmp_5_10_or_newer():
    assert not build_utils.is_netsnmp_5_10_or_newer("")
    assert not build_utils.is_netsnmp_5_10_or_newer("5.8")
    assert not build_utils.is_netsnmp_5_10_or_newer("5.9.4.pre2")
    assert not build_utils.is_netsnmp_5_10_or_newer("5.9.5.2")
    assert build_utils.is_netsnmp_5_10_or_newer("5.10.rc1")
    assert build_utils.is_netsnmp_5_10_or_newer("5.10")
    assert build_utils.is_netsnmp_5_10_or_newer("5.11.0")


def test_ensure_netsnmp_5_10_configuration_upgrades_older_system_netsnmp(
    tmp_path, monkeypatch
):
    prefix = tmp_path / "third_party" / "net-snmp-install"
    bin_dir = prefix / "bin"
    inc_dir = prefix / "include"
    lib_dir = prefix / "lib"
    bin_dir.mkdir(parents=True)
    inc_dir.mkdir(parents=True)
    lib_dir.mkdir(parents=True)
    cfg_bin = bin_dir / "net-snmp-config"
    cfg_bin.write_text("#!/bin/sh\n", encoding="utf-8")
    cfg_bin.chmod(0o755)
    static_lib = lib_dir / "libnetsnmp.a"
    static_lib.write_bytes(b"!<arch>\n")

    monkeypatch.setattr(build_utils, "platform", "linux")
    monkeypatch.setattr(build_utils, "argv", ["setup.py"])
    monkeypatch.delenv("EZSNMP_AUTO_BUILD_NETSNMP", raising=False)
    monkeypatch.setattr(
        build_utils,
        "ensure_vendored_netsnmp_install",
        lambda repo_root=None: str(cfg_bin),
    )

    def fake_check_output(command, **kwargs):
        if command == f"{cfg_bin} --version":
            return b"5.10.rc1\n"
        if command == f"{cfg_bin} --libs":
            return f"-L{lib_dir} -lnetsnmp -lcrypto\n".encode()
        raise AssertionError(f"Unexpected command: {command}")

    monkeypatch.setattr(build_utils, "check_output", fake_check_output)

    old_cfg = {
        "in_tree": False,
        "compile_args": ["-std=c++17"],
        "link_args": [],
        "extra_objects": [],
        "libs": ["netsnmp"],
        "libdirs": ["/usr/lib"],
        "incdirs": ["ezsnmp/include/"],
        "system_netsnmp_version": "5.9.4.pre2",
        "homebrew_version": None,
        "homebrew_netsnmp_version": None,
        "homebrew_openssl_version": None,
    }

    upgraded = build_utils.ensure_netsnmp_5_10_configuration(
        old_cfg, repo_root=tmp_path
    )
    assert upgraded["system_netsnmp_version"] == "5.10.rc1"
    assert str(inc_dir.resolve()) in upgraded["incdirs"]
    assert str(static_lib.resolve()) in upgraded["extra_objects"]
    assert "netsnmp" not in upgraded["libs"]
    assert "crypto" in upgraded["libs"]
    assert not any(arg.startswith("-Wl,-rpath,") for arg in upgraded["link_args"])


def test_gather_build_configuration_non_vendored_netsnmp_config_prefix(
    tmp_path, monkeypatch
):
    # Case 1: Custom non-vendored prefix with shared libnetsnmp.so (not on PATH)
    prefix = tmp_path / "opt" / "net-snmp"
    bin_dir = prefix / "bin"
    inc_dir = prefix / "include"
    lib_dir = prefix / "lib"
    bin_dir.mkdir(parents=True)
    inc_dir.mkdir(parents=True)
    lib_dir.mkdir(parents=True)
    cfg_bin = bin_dir / "net-snmp-config"
    cfg_bin.write_text("#!/bin/sh\n", encoding="utf-8")
    cfg_bin.chmod(0o755)
    (lib_dir / "libnetsnmp.so").write_bytes(b"\x7fELF")

    monkeypatch.setattr(build_utils, "platform", "linux")
    monkeypatch.setattr(build_utils, "argv", ["setup.py"])
    monkeypatch.setenv("EZSNMP_NETSNMP_CONFIG", str(cfg_bin))
    monkeypatch.delenv("EZSNMP_OPENSSL_INCLUDE_DIR", raising=False)
    monkeypatch.delenv("EZSNMP_OPENSSL_LIB_DIR", raising=False)
    monkeypatch.delenv("OPENSSL_INCLUDE_DIR", raising=False)
    monkeypatch.delenv("OPENSSL_LIB_DIR", raising=False)

    def fake_check_output(command, **kwargs):
        if command == f"{cfg_bin} --version":
            return b"5.10.rc1\n"
        if command == f"{cfg_bin} --libs":
            return f"-L{lib_dir.resolve()} -lnetsnmp -lcrypto\n".encode()
        raise AssertionError(f"Unexpected command: {command}")

    monkeypatch.setattr(build_utils, "check_output", fake_check_output)

    cfg = build_utils.gather_build_configuration()
    assert str(inc_dir.resolve()) in cfg["incdirs"]
    assert str(lib_dir.resolve()) in cfg["libdirs"]
    assert f"-Wl,-rpath,{lib_dir.resolve()}" in cfg["link_args"]
    assert cfg["extra_objects"] == []
    assert cfg["libs"] == ["netsnmp", "crypto"]

    # Case 2: Custom non-vendored prefix with static-only libnetsnmp.a
    static_prefix = tmp_path / "opt" / "net-snmp-static"
    s_bin = static_prefix / "bin"
    s_inc = static_prefix / "include"
    s_lib = static_prefix / "lib"
    s_bin.mkdir(parents=True)
    s_inc.mkdir(parents=True)
    s_lib.mkdir(parents=True)
    s_cfg_bin = s_bin / "net-snmp-config"
    s_cfg_bin.write_text("#!/bin/sh\n", encoding="utf-8")
    s_cfg_bin.chmod(0o755)
    s_static = s_lib / "libnetsnmp.a"
    s_static.write_bytes(b"!<arch>\n")

    monkeypatch.setenv("EZSNMP_NETSNMP_CONFIG", str(s_cfg_bin))

    def fake_static_check_output(command, **kwargs):
        if command == f"{s_cfg_bin} --version":
            return b"5.10.rc1\n"
        if command == f"{s_cfg_bin} --libs":
            return f"-L{s_lib.resolve()} -lnetsnmp -lcrypto -lm\n".encode()
        raise AssertionError(f"Unexpected command: {command}")

    monkeypatch.setattr(build_utils, "check_output", fake_static_check_output)

    static_cfg = build_utils.gather_build_configuration()
    assert str(s_inc.resolve()) in static_cfg["incdirs"]
    assert str(s_static.resolve()) in static_cfg["extra_objects"]
    assert "netsnmp" not in static_cfg["libs"]
    assert "crypto" in static_cfg["libs"]
    assert not any(arg.startswith("-Wl,-rpath,") for arg in static_cfg["link_args"])

    # Case 3: System prefix /usr/bin/net-snmp-config never adds /usr/include or /usr/lib rpath
    monkeypatch.setenv("EZSNMP_NETSNMP_CONFIG", "/usr/bin/net-snmp-config")

    def fake_usr_check_output(command, **kwargs):
        if command == "/usr/bin/net-snmp-config --version":
            return b"5.10.rc1\n"
        if command == "/usr/bin/net-snmp-config --libs":
            return b"-L/usr/lib -lnetsnmp -lcrypto\n"
        raise AssertionError(f"Unexpected command: {command}")

    monkeypatch.setattr(build_utils, "check_output", fake_usr_check_output)

    usr_cfg = build_utils.gather_build_configuration()
    assert "/usr/include" not in usr_cfg["incdirs"]
    assert not any(arg.startswith("-Wl,-rpath,") for arg in usr_cfg["link_args"])

    # Case 4: Custom prefix with both lib/ and lib64/, shared Net-SNMP only in lib64/
    dual_shared_prefix = tmp_path / "opt" / "net-snmp-lib64-shared"
    ds_bin = dual_shared_prefix / "bin"
    ds_inc = dual_shared_prefix / "include"
    ds_lib = dual_shared_prefix / "lib"
    ds_lib64 = dual_shared_prefix / "lib64"
    ds_bin.mkdir(parents=True)
    ds_inc.mkdir(parents=True)
    ds_lib.mkdir(parents=True)
    ds_lib64.mkdir(parents=True)
    ds_cfg_bin = ds_bin / "net-snmp-config"
    ds_cfg_bin.write_text("#!/bin/sh\n", encoding="utf-8")
    ds_cfg_bin.chmod(0o755)
    (ds_lib64 / "libnetsnmp.so").write_bytes(b"\x7fELF")

    monkeypatch.setenv("EZSNMP_NETSNMP_CONFIG", str(ds_cfg_bin))

    def fake_dual_shared_check_output(command, **kwargs):
        if command == f"{ds_cfg_bin} --version":
            return b"5.10.rc1\n"
        if command == f"{ds_cfg_bin} --libs":
            return f"-L{ds_lib64.resolve()} -lnetsnmp -lcrypto\n".encode()
        raise AssertionError(f"Unexpected command: {command}")

    monkeypatch.setattr(build_utils, "check_output", fake_dual_shared_check_output)

    ds_cfg = build_utils.gather_build_configuration()
    assert str(ds_lib64.resolve()) in ds_cfg["libdirs"]
    assert f"-Wl,-rpath,{ds_lib64.resolve()}" in ds_cfg["link_args"]
    assert f"-Wl,-rpath,{ds_lib.resolve()}" not in ds_cfg["link_args"]
    assert ds_cfg["extra_objects"] == []
    assert ds_cfg["libs"] == ["netsnmp", "crypto"]

    # Case 5: Custom prefix with both lib/ and lib64/, static-only Net-SNMP in lib64/
    dual_static_prefix = tmp_path / "opt" / "net-snmp-lib64-static"
    dst_bin = dual_static_prefix / "bin"
    dst_inc = dual_static_prefix / "include"
    dst_lib = dual_static_prefix / "lib"
    dst_lib64 = dual_static_prefix / "lib64"
    dst_bin.mkdir(parents=True)
    dst_inc.mkdir(parents=True)
    dst_lib.mkdir(parents=True)
    dst_lib64.mkdir(parents=True)
    dst_cfg_bin = dst_bin / "net-snmp-config"
    dst_cfg_bin.write_text("#!/bin/sh\n", encoding="utf-8")
    dst_cfg_bin.chmod(0o755)
    dst_static = dst_lib64 / "libnetsnmp.a"
    dst_static.write_bytes(b"!<arch>\n")

    monkeypatch.setenv("EZSNMP_NETSNMP_CONFIG", str(dst_cfg_bin))

    def fake_dual_static_check_output(command, **kwargs):
        if command == f"{dst_cfg_bin} --version":
            return b"5.10.rc1\n"
        if command == f"{dst_cfg_bin} --libs":
            return f"-L{dst_lib64.resolve()} -lnetsnmp -lcrypto\n".encode()
        raise AssertionError(f"Unexpected command: {command}")

    monkeypatch.setattr(build_utils, "check_output", fake_dual_static_check_output)

    dst_cfg = build_utils.gather_build_configuration()
    assert str(dst_static.resolve()) in dst_cfg["extra_objects"]
    assert "netsnmp" not in dst_cfg["libs"]
    assert "crypto" in dst_cfg["libs"]
    assert not any(arg.startswith("-Wl,-rpath,") for arg in dst_cfg["link_args"])


def test_ensure_netsnmp_5_10_configuration_respects_auto_build_disabled(
    tmp_path, monkeypatch
):
    monkeypatch.setattr(build_utils, "platform", "linux")
    monkeypatch.setenv("EZSNMP_AUTO_BUILD_NETSNMP", "0")

    def fail_if_called(repo_root=None):
        raise AssertionError("ensure_vendored_netsnmp_install should not be called")

    monkeypatch.setattr(build_utils, "ensure_vendored_netsnmp_install", fail_if_called)

    old_cfg = {
        "in_tree": False,
        "compile_args": ["-std=c++17"],
        "link_args": [],
        "extra_objects": [],
        "libs": ["netsnmp"],
        "libdirs": ["/usr/lib"],
        "incdirs": ["ezsnmp/include/"],
        "system_netsnmp_version": "5.9.4.pre2",
        "homebrew_version": None,
        "homebrew_netsnmp_version": None,
        "homebrew_openssl_version": None,
    }
    assert (
        build_utils.ensure_netsnmp_5_10_configuration(old_cfg, repo_root=tmp_path)
        is old_cfg
    )


def test_ensure_vendored_netsnmp_install_uses_static_mode_and_checks_archive(
    tmp_path, monkeypatch
):
    tools_dir = tmp_path / "tools"
    tools_dir.mkdir(parents=True)
    script = tools_dir / "prepare_linux_netsnmp.sh"
    script.write_text("#!/usr/bin/env bash\n", encoding="utf-8")

    monkeypatch.setattr(build_utils, "platform", "linux")

    captured = {}

    def fake_run(cmd, env=None, check=False):
        captured["cmd"] = cmd
        captured["env"] = env
        prefix = Path(env["PREFIX"])
        (prefix / "bin").mkdir(parents=True, exist_ok=True)
        (prefix / "lib").mkdir(parents=True, exist_ok=True)
        cfg_bin = prefix / "bin" / "net-snmp-config"
        cfg_bin.write_text("#!/bin/sh\necho 5.10.rc1\n", encoding="utf-8")
        cfg_bin.chmod(0o755)
        (prefix / "lib" / "libnetsnmp.a").write_bytes(b"!<arch>\n")

    monkeypatch.setattr(build_utils, "run", fake_run)

    result = build_utils.ensure_vendored_netsnmp_install(repo_root=tmp_path)
    expected_cfg = (
        tmp_path.resolve()
        / "third_party"
        / "net-snmp-install"
        / "bin"
        / "net-snmp-config"
    )
    assert result == str(expected_cfg)
    assert captured["env"]["EZSNMP_NETSNMP_STATIC"] == "1"

    # Verify missing libnetsnmp.a raises RuntimeError
    missing_root = tmp_path / "missing_archive"
    (missing_root / "tools").mkdir(parents=True)
    (missing_root / "tools" / "prepare_linux_netsnmp.sh").write_text(
        "#!/usr/bin/env bash\n", encoding="utf-8"
    )

    def fake_run_no_archive(cmd, env=None, check=False):
        prefix = Path(env["PREFIX"])
        (prefix / "bin").mkdir(parents=True, exist_ok=True)
        cfg_bin = prefix / "bin" / "net-snmp-config"
        cfg_bin.write_text("#!/bin/sh\necho 5.10.rc1\n", encoding="utf-8")
        cfg_bin.chmod(0o755)

    monkeypatch.setattr(build_utils, "run", fake_run_no_archive)

    with pytest.raises(RuntimeError, match="static build did not produce"):
        build_utils.ensure_vendored_netsnmp_install(repo_root=missing_root)


@pytest.mark.parametrize(
    ("script_name", "shared_lib_name"),
    [
        ("prepare_linux_netsnmp.sh", "libnetsnmp.so"),
        ("prepare_macos_netsnmp.sh", "libnetsnmp.dylib"),
    ],
)
def test_prepare_netsnmp_scripts_skip_check_requires_shared_lib(
    tmp_path, script_name, shared_lib_name
):
    import os
    import subprocess

    repo_root = Path(build_utils.__file__).resolve().parent
    script_path = repo_root / "tools" / script_name
    content = script_path.read_text(encoding="utf-8")
    assert f'if [[ -f "${{PREFIX}}/lib/{shared_lib_name}" ]]; then' in content

    # Verify running the script in shared mode skips when shared lib exists
    prefix = tmp_path / "prefix"
    (prefix / "bin").mkdir(parents=True)
    (prefix / "lib" / "pkgconfig").mkdir(parents=True)
    cfg = prefix / "bin" / "net-snmp-config"
    cfg.write_text("#!/bin/sh\necho 5.10.rc1\n", encoding="utf-8")
    cfg.chmod(0o755)
    (prefix / "lib" / "pkgconfig" / "netsnmp.pc").write_text(
        "Name: netsnmp\n", encoding="utf-8"
    )
    (prefix / "lib" / shared_lib_name).write_bytes(b"shared")

    env = os.environ.copy()
    env["PREFIX"] = str(prefix)
    env["EZSNMP_NETSNMP_STATIC"] = "0"
    res = subprocess.run(
        ["bash", str(script_path)],
        env=env,
        capture_output=True,
        text=True,
        check=False,
    )
    assert res.returncode == 0
    assert "Skipping build." in res.stdout


def test_prepare_netsnmp_source_reuses_existing_valid_tree(tmp_path, monkeypatch):
    import sys

    tools_dir = str(Path(build_utils.__file__).resolve().parent / "tools")
    if tools_dir not in sys.path:
        sys.path.insert(0, tools_dir)
    import prepare_netsnmp_source

    vendored = tmp_path / "net-snmp"
    (vendored / "include" / "net-snmp").mkdir(parents=True)
    (vendored / "configure").write_text("#!/bin/sh\n", encoding="utf-8")

    monkeypatch.setenv("EZSNMP_NETSNMP_SOURCE_DIR", str(vendored))
    resolved = prepare_netsnmp_source.ensure_netsnmp_source()
    assert resolved == vendored.resolve()

    assert (
        prepare_netsnmp_source._resolve_safe_tag(prepare_netsnmp_source.NETSNMP_TAG)[0]
        == prepare_netsnmp_source.NETSNMP_TAG
    )
    assert (
        prepare_netsnmp_source._resolve_safe_tag(
            prepare_netsnmp_source.NETSNMP_VERSION
        )[0]
        == prepare_netsnmp_source.NETSNMP_TAG
    )
    with pytest.raises(ValueError, match="Unsupported Net-SNMP tag"):
        prepare_netsnmp_source._resolve_safe_tag("--upload-pack=evil")
    with pytest.raises(ValueError, match="must remain within repository root"):
        prepare_netsnmp_source._resolve_safe_dest(Path("/tmp/outside-repo"))


def test_check_valgrind_leaks_filters_pyinit_and_detects_runtime_leaks(tmp_path):
    import sys

    tools_dir = str(Path(build_utils.__file__).resolve().parent / "tools")
    if tools_dir not in sys.path:
        sys.path.insert(0, tools_dir)
    import check_valgrind_leaks

    clean_log = tmp_path / "valgrind_clean.out"
    clean_log.write_text(
        "==100== Memcheck\n"
        "==100== \n"
        "==100== 53 bytes in 1 blocks are definitely lost in loss record 1 of 10\n"
        "==100==    at 0x484F888: malloc (vg_replace_malloc.c:447)\n"
        "==100==    by 0xACBDD32: PyInit__netsnmpbase (ezsnmp_netsnmpbase.cpp:19000)\n"
        "==100== \n"
        "==100== 53 bytes in 1 blocks are definitely lost in loss record 2 of 10\n"
        "==100==    at 0x484F888: malloc (vg_replace_malloc.c:447)\n"
        "==100==    by 0xADABE2F: SWIG_mod_exec(_object*) (ezsnmp_netsnmpbase.cpp:21384)\n"
        "==100== \n",
        encoding="utf-8",
    )
    assert check_valgrind_leaks.check_valgrind_log_files([str(clean_log)]) == 0

    leak_log = tmp_path / "valgrind_leak.out"
    leak_log.write_text(
        "==101== Memcheck\n"
        "==101== \n"
        "==101== 4,800 bytes in 1 blocks are definitely lost in loss record 2 of 10\n"
        "==101==    at 0x4856FD3: calloc (vg_replace_malloc.c:1678)\n"
        "==101==    by 0xAD12345: netsnmp_init_mib_internals (parse.c:4618)\n"
        "==101== \n",
        encoding="utf-8",
    )
    assert check_valgrind_leaks.check_valgrind_log_files([str(leak_log)]) == 1
