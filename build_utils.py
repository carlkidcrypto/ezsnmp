"""Build utility helpers for ezsnmp.

This module contains helper functions used by both setup.py and the test suite
to configure and query the build environment.  Keeping them here (rather than
inline in setup.py) avoids the need for tests to load setup.py via importlib,
which can trigger packaging-time side effects.
"""

import hashlib
import json
import os
from pathlib import Path
from re import search
from shlex import split as s_split
from shutil import which
from subprocess import check_output, CalledProcessError, DEVNULL, run
from sys import argv, executable, platform

_default_check_output = check_output


def _command_available(binary_name):
    """Return True when *binary_name* is on PATH or ``check_output`` is patched in tests."""
    if check_output is not _default_check_output:
        return True
    return which(binary_name) is not None


# ---------------------------------------------------------------------------
# Parallel & incremental build helpers
# ---------------------------------------------------------------------------


def resolve_build_jobs(explicit_jobs=None, cpu_count=None):
    """Resolve the number of worker threads to use for C++/SWIG compilation.

    Precedence:
    1. ``EZSNMP_BUILD_JOBS`` environment variable (positive integer or ``"auto"``).
    2. *explicit_jobs* from ``build_ext --parallel`` / ``-j`` (``True`` -> ``cpus - 1``).
    3. Default: ``max(1, cpus - 1)`` so builds leave one core free on local and CI hosts.
    """
    cpus = cpu_count if cpu_count is not None else (os.cpu_count() or 1)
    default_jobs = max(1, cpus - 1)

    raw_env = os.environ.get("EZSNMP_BUILD_JOBS")
    if raw_env is not None and raw_env.strip():
        cleaned = raw_env.strip().lower()
        if cleaned == "auto":
            return default_jobs
        try:
            parsed = int(cleaned)
        except ValueError as exc:
            raise ValueError(
                f"Invalid EZSNMP_BUILD_JOBS={raw_env!r}; expected a positive integer or 'auto'."
            ) from exc
        if parsed < 1:
            raise ValueError(
                f"Invalid EZSNMP_BUILD_JOBS={raw_env!r}; value must be >= 1."
            )
        return parsed

    if explicit_jobs is True:
        return default_jobs
    if explicit_jobs not in (None, False):
        parsed = int(explicit_jobs)
        if parsed >= 1:
            return parsed

    return default_jobs


def is_up_to_date(outputs, inputs):
    """Return True when all *outputs* exist and are strictly newer than all *inputs*."""
    if not outputs:
        return False
    try:
        output_mtimes = [
            os.path.getmtime(out) for out in outputs if os.path.isfile(out)
        ]
        if len(output_mtimes) != len(outputs):
            return False
        if not inputs:
            return True
        input_mtimes = [os.path.getmtime(inp) for inp in inputs if os.path.isfile(inp)]
        if len(input_mtimes) != len(inputs):
            return False
        return min(output_mtimes) > max(input_mtimes)
    except OSError:
        return False


def collect_files_with_suffixes(directories, suffixes):
    """Collect sorted file paths matching *suffixes* recursively under *directories*."""
    collected = []
    for directory in directories:
        root_path = Path(directory)
        if not root_path.is_dir():
            continue
        for candidate in root_path.rglob("*"):
            if candidate.is_file() and candidate.suffix in suffixes:
                collected.append(str(candidate))
    return sorted(set(collected))


def is_python_independent_source(src_path):
    """Return True for pure C++ sources that do not include Python headers (non-SWIG)."""
    return not os.path.basename(src_path).startswith("ezsnmp_")


def _hash_file_sha256(file_path):
    hasher = hashlib.sha256()
    with open(file_path, "rb") as handle:
        for chunk in iter(lambda: handle.read(65536), b""):
            hasher.update(chunk)
    return hasher.hexdigest()


def compute_object_cache_key(
    src_path,
    header_files,
    compiler_identity,
    macros,
    non_python_incdirs,
    extra_args,
    debug,
    plat_name,
):
    """Compute a deterministic SHA-256 cache key for a Python-independent C++ object."""
    payload = {
        "plat_name": plat_name or platform,
        "compiler_identity": compiler_identity,
        "macros": [list(item) for item in (macros or [])],
        "non_python_incdirs": list(non_python_incdirs or []),
        "extra_args": list(extra_args or []),
        "debug": bool(debug),
        "src_path": os.path.normpath(src_path).replace("\\", "/"),
        "src_sha256": _hash_file_sha256(src_path),
        "headers": [
            [
                os.path.normpath(hdr).replace("\\", "/"),
                _hash_file_sha256(hdr),
            ]
            for hdr in sorted(header_files)
            if os.path.isfile(hdr)
        ],
    }
    encoded = json.dumps(payload, sort_keys=True, separators=(",", ":")).encode("utf-8")
    return hashlib.sha256(encoded).hexdigest()


# ---------------------------------------------------------------------------
# macOS package-manager helpers
# ---------------------------------------------------------------------------


def resolve_macos_deployment_target(product_version):
    """Return the wheel deployment target that matches the active macOS runner.

    GitHub's macOS runners may report patch releases (for example ``15.6.1``) or
    newer major versions that are not yet explicitly enumerated in workflow
    shell scripts.  For macOS 11+, wheels in this repository should track the
    runner major version as ``<major>.0``.  For macOS 10.x, preserve the major
    and minor version because the historical deployment target is ``10.15``.
    """
    match = search(r"^\s*(\d+)(?:\.(\d+))?", product_version or "")
    if not match:
        raise ValueError(f"Unsupported macOS version string: {product_version!r}")

    major = int(match.group(1))
    minor = int(match.group(2) or 0)
    if major >= 11:
        return f"{major}.0"
    return f"{major}.{minor}"


def get_homebrew_info():
    """
    Checks if Homebrew is installed and retrieves its version.

    :return: Homebrew version, or ``None`` if Homebrew is not installed.
    :rtype: str or None
    """
    if not _command_available("brew"):
        return None
    try:
        homebrew_version_output = check_output(
            "brew --version", shell=True, stderr=DEVNULL
        ).decode()
        match = search(r"Homebrew (\d+\.\d+\.\d+)", homebrew_version_output)
        if match:
            return match.group(1)
        else:
            return None
    except CalledProcessError:
        return None


def get_homebrew_net_snmp_info(homebrew_version=None):
    """
    Retrieves net-snmp and its OpenSSL dependency information from Homebrew.

    :return: A 5-tuple ``(homebrew_version, net_snmp_version, openssl_version,
        libdirs, incdirs)`` if net-snmp is installed via Homebrew,
        ``None`` otherwise (including when Homebrew is not installed).
    :rtype: tuple or None
    """
    if homebrew_version is None:
        homebrew_version = get_homebrew_info()
    if not homebrew_version:
        return None

    try:
        brew_output = check_output(
            "brew list net-snmp", shell=True, stderr=DEVNULL
        ).decode()
        lines = brew_output.splitlines()

        if not lines:
            return None

        # Extract the upstream version, excluding Homebrew's optional revision suffix.
        pattern = r"/Cellar/net-snmp/(\d+\.\d+(?:\.\d+)*)(?:_\d+)?/"
        match = search(pattern, lines[0])
        if not match:
            return None
        net_snmp_version = match.group(1)

        # Get include directory
        include_dir = next((l for l in lines if "include/net-snmp" in l), None)
        if not include_dir:
            return None
        # Extract the parent include directory (e.g., /path/to/formula/include)
        idx = include_dir.find("/include/net-snmp")
        if idx != -1:
            incdirs = [include_dir[:idx] + "/include"]
        else:
            incdirs = [os.path.dirname(os.path.dirname(include_dir))]

        # Get library directory
        libdirs = []
        lib_ext = "dylib" if platform == "darwin" else "so"
        lib_file_name = f"libnetsnmp.{lib_ext}"
        lib_file_path = next((l for l in lines if f"lib/{lib_file_name}" in l), None)
        if lib_file_path:
            libdirs.append(os.path.dirname(lib_file_path))

        # Get OpenSSL dependency information
        # Look for any OpenSSL version (e.g., openssl@3, openssl@1.1, etc.)
        brew_info_output = check_output("brew info net-snmp", shell=True).decode()
        openssl_version = None
        for line in brew_info_output.splitlines():
            if "openssl@" in line:
                for part in line.split():
                    if "openssl@" in part:
                        openssl_version = part.strip(",()\"'✔")
                        break
                if openssl_version:
                    break

        if not openssl_version:
            return None

        # Find the installation path
        try:
            openssl_path = (
                check_output(
                    f"brew --prefix {openssl_version}", shell=True, stderr=DEVNULL
                )
                .decode()
                .strip()
            )
        except CalledProcessError:
            openssl_path = None

        if not openssl_path or not os.path.isdir(openssl_path):
            openssl_info_output = check_output(
                f"brew info {openssl_version}", shell=True
            ).decode()
            openssl_lines = openssl_info_output.splitlines()

            # Find the installation path by looking for lines containing /Cellar/
            # This is more robust than using a magic index
            openssl_path = None
            for line in openssl_lines:
                if "/Cellar/" in line and openssl_version in line:
                    # Extract the path before any parentheses or additional info
                    openssl_path = line.split("(")[0].strip()
                    break

            # Fallback to line 4 (index 4) if pattern not found (backward compatibility)
            if not openssl_path and len(openssl_lines) > 4:
                openssl_path = openssl_lines[4].split("(")[0].strip()

        if openssl_path:
            libdirs.append(openssl_path + "/lib")
            incdirs.append(openssl_path + "/include")
        else:
            return None

        return homebrew_version, net_snmp_version, openssl_version, libdirs, incdirs

    except (CalledProcessError, IndexError, ValueError):
        return None


# ---------------------------------------------------------------------------
# Generic env-var helpers
# ---------------------------------------------------------------------------


def split_env_list(raw_value):
    """Split an environment variable value into a list of entries.

    Accepts semicolons, commas, and ``os.pathsep`` as delimiters.
    Empty entries (after stripping whitespace) are discarded.

    :return: Non-empty, whitespace-stripped entries, or an empty list
        when *raw_value* is falsy.
    :rtype: list[str]
    """
    if not raw_value:
        return []
    normalized_value = raw_value.replace(";", os.pathsep).replace(",", os.pathsep)
    return [
        entry.strip() for entry in normalized_value.split(os.pathsep) if entry.strip()
    ]


def env_truthy(*names):
    """Return True when the first matching environment variable holds a truthy string.

    Accepted truthy values (case-insensitive): ``"1"``, ``"true"``, ``"yes"``, ``"on"``.
    Falls back through *names* in order until a non-empty variable is found;
    returns False if all are unset or empty.

    :param names: One or more environment variable names to check in order.
    :return: ``True`` when the resolved value is truthy, ``False`` otherwise.
    :rtype: bool
    """
    value = get_first_env(*names)
    if value is None:
        return False
    return value.strip().lower() in {"1", "true", "yes", "on"}


def get_first_env(*names):
    """Return the value of the first non-empty environment variable.

    Iterates through *names* and returns the value of the first variable
    that is set and non-empty.

    :param names: One or more environment variable names to check in order.
    :return: The first non-empty value found, or ``None`` if all are unset or empty.
    :rtype: str or None
    """
    for name in names:
        value = os.environ.get(name)
        if value:
            return value
    return None


# ---------------------------------------------------------------------------
# Windows-specific build configuration
# ---------------------------------------------------------------------------


def resolve_windows_netsnmp_version(include_dirs):
    configured_version = get_first_env(
        "EZSNMP_NETSNMP_VERSION",
        "NETSNMP_VERSION",
    )
    if configured_version:
        return configured_version

    for include_dir in include_dirs:
        header_candidates = (
            Path(include_dir) / "net-snmp" / "net-snmp-config.h",
            Path(include_dir) / "net-snmp-config.h",
        )
        for header_path in header_candidates:
            if not header_path.is_file():
                continue
            match = search(
                r'#define\s+PACKAGE_VERSION\s+"([^"]+)"',
                header_path.read_text(encoding="utf-8", errors="ignore"),
            )
            if match:
                return match.group(1)

    raise RuntimeError(
        "Unable to determine the Net-SNMP version on Windows. "
        "Set EZSNMP_NETSNMP_VERSION (or NETSNMP_VERSION) or ensure "
        "net-snmp-config.h is available under the configured include directory."
    )


def gather_windows_build_configuration():
    include_dirs = split_env_list(
        get_first_env(
            "EZSNMP_NETSNMP_INCLUDE_DIR",
            "EZSNMP_NETSNMP_INCLUDEDIR",
            "NETSNMP_INCLUDE_DIR",
            "NETSNMP_INCLUDEDIR",
        )
    )
    library_dirs = split_env_list(
        get_first_env(
            "EZSNMP_NETSNMP_LIB_DIR",
            "EZSNMP_NETSNMP_LIBDIR",
            "NETSNMP_LIB_DIR",
            "NETSNMP_LIBDIR",
        )
    )
    openssl_include_dirs = split_env_list(
        get_first_env("EZSNMP_OPENSSL_INCLUDE_DIR", "OPENSSL_INCLUDE_DIR")
    )
    openssl_library_dirs = split_env_list(
        get_first_env("EZSNMP_OPENSSL_LIB_DIR", "OPENSSL_LIB_DIR")
    )

    if not include_dirs or not library_dirs:
        raise RuntimeError(
            "Windows builds require Net-SNMP headers and libraries to be configured. "
            "Set EZSNMP_NETSNMP_INCLUDE_DIR and EZSNMP_NETSNMP_LIB_DIR "
            "(or the NETSNMP_* equivalents) before building ezsnmp."
        )

    libraries = split_env_list(
        get_first_env("EZSNMP_NETSNMP_LIBS", "NETSNMP_LIBS")
    ) or ["netsnmp", "advapi32", "ws2_32", "kernel32", "user32"]
    compile_args = []

    if env_truthy("EZSNMP_NETSNMP_USE_DLL", "NETSNMP_USE_DLL"):
        compile_args.append("/DNETSNMP_USE_DLL")

    return {
        "compile_args": compile_args,
        "link_args": [],
        "extra_objects": [],
        "libs": libraries,
        "libdirs": library_dirs + openssl_library_dirs,
        "incdirs": ["ezsnmp/include/"] + include_dirs + openssl_include_dirs,
        "system_netsnmp_version": resolve_windows_netsnmp_version(include_dirs),
        "homebrew_version": None,
        "homebrew_netsnmp_version": None,
        "homebrew_openssl_version": None,
    }


# ---------------------------------------------------------------------------
# Shallow Net-SNMP 5.10 sub-repo provisioning & local build helpers
# ---------------------------------------------------------------------------


def is_netsnmp_5_10_or_newer(version_str):
    """Return True when *version_str* represents Net-SNMP 5.10 or newer."""
    if not version_str:
        return False
    cleaned = "".join(
        ch if (ch.isdigit() or ch == ".") else " " for ch in str(version_str)
    )
    for token in cleaned.split():
        parts = [part for part in token.split(".") if part.isdigit()]
        if len(parts) >= 2:
            return (int(parts[0]), int(parts[1])) >= (5, 10)
    return False


def ensure_vendored_netsnmp_install(repo_root=None):
    """Ensure Net-SNMP 5.10 is built statically from the shallow third_party/net-snmp sub-repo.

    Returns the path to the local ``net-snmp-config`` binary under
    ``third_party/net-snmp-install/bin/net-snmp-config``.
    """
    root = Path(repo_root).resolve() if repo_root else Path(__file__).resolve().parent
    install_prefix = root / "third_party" / "net-snmp-install"
    config_bin = install_prefix / "bin" / "net-snmp-config"
    static_lib = install_prefix / "lib" / "libnetsnmp.a"

    if config_bin.is_file() and os.access(config_bin, os.X_OK) and static_lib.is_file():
        try:
            ver = (
                _default_check_output([str(config_bin), "--version"], stderr=DEVNULL)
                .decode()
                .strip()
            )
            if is_netsnmp_5_10_or_newer(ver):
                return str(config_bin)
        except (CalledProcessError, OSError):
            pass

    prepare_py = root / "tools" / "prepare_netsnmp_source.py"
    if prepare_py.is_file():
        run([executable, str(prepare_py)], check=True)

    if platform == "darwin":
        script = root / "tools" / "prepare_macos_netsnmp.sh"
    else:
        script = root / "tools" / "prepare_linux_netsnmp.sh"

    if not script.is_file():
        raise RuntimeError(f"Net-SNMP build helper script not found: {script}")

    env = os.environ.copy()
    env["PREFIX"] = str(install_prefix)
    env["EZSNMP_NETSNMP_STATIC"] = "1"
    if hasattr(os, "geteuid") and os.geteuid() != 0:
        env["SKIP_PKG_INSTALL"] = "1"

    run(["bash", str(script)], env=env, check=True)

    if not (config_bin.is_file() and os.access(config_bin, os.X_OK)):
        raise RuntimeError(f"Vendored Net-SNMP 5.10 build did not produce {config_bin}")
    if not static_lib.is_file():
        raise RuntimeError(
            f"Vendored Net-SNMP 5.10 static build did not produce {static_lib}"
        )
    return str(config_bin)


def ensure_netsnmp_5_10_configuration(cfg, repo_root=None):
    """Upgrade *cfg* to use the shallow vendored Net-SNMP 5.10 build when system Net-SNMP < 5.10."""
    if cfg.get("in_tree") or platform == "win32":
        return cfg

    version_str = (
        cfg.get("homebrew_netsnmp_version") or cfg.get("system_netsnmp_version") or ""
    )
    if is_netsnmp_5_10_or_newer(version_str):
        return cfg

    if os.environ.get("EZSNMP_AUTO_BUILD_NETSNMP", "1").strip() == "0":
        return cfg

    config_bin = ensure_vendored_netsnmp_install(repo_root=repo_root)

    prev_env = os.environ.get("EZSNMP_NETSNMP_CONFIG")
    os.environ["EZSNMP_NETSNMP_CONFIG"] = config_bin
    try:
        updated_cfg = gather_build_configuration()
    finally:
        if prev_env is None:
            os.environ.pop("EZSNMP_NETSNMP_CONFIG", None)
        else:
            os.environ["EZSNMP_NETSNMP_CONFIG"] = prev_env

    return updated_cfg


# ---------------------------------------------------------------------------
# Top-level build configuration
# ---------------------------------------------------------------------------


_ALLOWED_SANITIZERS = frozenset({"address", "undefined", "leak", "thread"})


def resolve_sanitizer_flags(
    platform_name: str,
    env: dict[str, str] | None = None,
) -> tuple[list[str], list[str]]:
    """Return opt-in (compile_args, link_args) for compile-time sanitizers.

    Controlled by:
      - ``EZSNMP_SANITIZERS``: comma-separated list (e.g. ``address``, ``address,undefined``)
      - ``EZSNMP_ENABLE_ASAN``: truthy shorthand (``1``, ``true``, ``yes``, ``on``) for ``address``
    """
    source_env = os.environ if env is None else env
    raw = (source_env.get("EZSNMP_SANITIZERS") or "").strip()
    if not raw:
        enable_asan = (source_env.get("EZSNMP_ENABLE_ASAN") or "").strip().lower()
        if enable_asan in ("1", "true", "yes", "on"):
            raw = "address"
        else:
            return [], []

    tokens: list[str] = []
    for part in raw.split(","):
        token = part.strip().lower()
        if not token:
            continue
        if token not in _ALLOWED_SANITIZERS:
            raise ValueError(
                f"Unsupported sanitizer {token!r} in EZSNMP_SANITIZERS={raw!r}. "
                f"Allowed values: {', '.join(sorted(_ALLOWED_SANITIZERS))}."
            )
        if token not in tokens:
            tokens.append(token)

    if not tokens:
        return [], []

    if platform_name == "win32":
        unsupported = [t for t in tokens if t != "address"]
        if unsupported:
            raise ValueError(
                f"MSVC only supports 'address' sanitizer; unsupported: {', '.join(unsupported)}."
            )
        return ["/fsanitize=address", "/Zi"], []

    joined = ",".join(tokens)
    san_compile = [f"-fsanitize={joined}", "-fno-omit-frame-pointer", "-g"]
    san_link = [f"-fsanitize={joined}"]
    if platform_name.startswith("linux") and "address" in tokens:
        san_compile.append("-shared-libasan")
        san_link.append("-shared-libasan")
    return san_compile, san_link


def gather_build_configuration():
    basedir = None
    in_tree = False
    compile_args = ["/std:c++17", "/EHsc"] if platform == "win32" else ["-std=c++17"]
    link_args = []
    extra_objects = []
    libs = []
    libdirs = []
    incdirs = []

    for arg in argv:
        if arg.startswith("--debug"):
            compile_args.extend(
                ["/W3", "/Od", "/Zi", "/FS"]
                if platform == "win32"
                else ["-Wall", "-O0", "-g"]
            )
        elif arg.startswith("--basedir="):
            basedir = arg.split("=", 1)[1]
            in_tree = True

    if platform == "win32":
        if in_tree:
            raise RuntimeError("--basedir is not supported for Windows builds.")
        windows_cfg = gather_windows_build_configuration()
        windows_cfg.update(
            {
                "basedir": basedir,
                "in_tree": in_tree,
                "compile_args": compile_args + windows_cfg["compile_args"],
            }
        )
        return windows_cfg

    configured_net_snmp_cmd = os.environ.get("EZSNMP_NETSNMP_CONFIG")
    net_snmp_cmd = configured_net_snmp_cmd or "net-snmp-config"
    if platform == "darwin" and not configured_net_snmp_cmd:
        for prefix in (
            "/opt/homebrew/opt/net-snmp",
            "/opt/homebrew",
            "/usr/local/opt/net-snmp",
            "/usr/local",
        ):
            candidate = f"{prefix}/bin/net-snmp-config"
            if os.path.isfile(candidate) and os.access(candidate, os.X_OK):
                net_snmp_cmd = candidate
                break

    try:
        system_netsnmp_version = check_output(
            f"{net_snmp_cmd} --version", shell=True
        ).decode()
    except (CalledProcessError, FileNotFoundError, OSError):
        if (
            not in_tree
            and check_output is _default_check_output
            and os.environ.get("EZSNMP_AUTO_BUILD_NETSNMP", "1").strip() != "0"
        ):
            net_snmp_cmd = ensure_vendored_netsnmp_install()
            configured_net_snmp_cmd = net_snmp_cmd
            system_netsnmp_version = check_output(
                f"{net_snmp_cmd} --version", shell=True
            ).decode()
        else:
            raise

    homebrew_version = None
    homebrew_netsnmp_version = None
    homebrew_openssl_version = None

    if in_tree:
        base_cmd = f"{basedir}/net-snmp-config {{}}"
        netsnmp_libs = check_output(base_cmd.format("--libs"), shell=True).decode()
        libdirs_raw = check_output(
            base_cmd.format(f"--build-lib-dirs {basedir}"), shell=True
        ).decode()
        incdirs_raw = check_output(
            base_cmd.format(f"--build-includes {basedir}"), shell=True
        ).decode()
        libs = [flag[2:] for flag in s_split(netsnmp_libs) if flag.startswith("-l")]
        libdirs = [flag[2:] for flag in s_split(libdirs_raw) if flag.startswith("-L")]
        incdirs = [flag[2:] for flag in s_split(incdirs_raw) if flag.startswith("-I")]
    else:
        netsnmp_libs = check_output(f"{net_snmp_cmd} --libs", shell=True).decode()
        pass_next = False
        for flag in s_split(netsnmp_libs):
            if pass_next:
                link_args.append(flag)
                pass_next = False
            elif flag in ("-framework",):
                link_args.append(flag)
                pass_next = True
            elif flag == "-flat_namespace":
                link_args.append(flag)
        libs = [flag[2:] for flag in s_split(netsnmp_libs) if flag.startswith("-l")]
        libdirs = [flag[2:] for flag in s_split(netsnmp_libs) if flag.startswith("-L")]
        incdirs = ["ezsnmp/include/"]

        if not configured_net_snmp_cmd:
            homebrew_version = get_homebrew_info()
        homebrew_info = (
            get_homebrew_net_snmp_info(homebrew_version) if homebrew_version else None
        )
        if homebrew_info:
            (
                homebrew_version,
                homebrew_netsnmp_version,
                homebrew_openssl_version,
                temp_libdirs,
                temp_incdirs,
            ) = homebrew_info
            libdirs.extend(temp_libdirs)
            incdirs.extend(temp_incdirs)
            if homebrew_netsnmp_version:
                system_netsnmp_version = homebrew_netsnmp_version
        elif not configured_net_snmp_cmd:
            netsnmp_incdir = None
            for directory in libdirs:
                if "net-snmp" in directory:
                    netsnmp_incdir = directory.replace("lib", "include")
                    incdirs.append(netsnmp_incdir)
                    break
                elif "x86_64-linux-gnu" in directory:
                    netsnmp_incdir = "/usr/include/net-snmp"
                    incdirs.append(netsnmp_incdir)
                    break
        elif configured_net_snmp_cmd:
            resolved_config = Path(configured_net_snmp_cmd).resolve()
            if resolved_config.parent.name == "bin":
                install_prefix = str(resolved_config.parent.parent)
            else:
                install_prefix = None
                for directory in libdirs:
                    dir_path = Path(directory)
                    if dir_path.name in ("lib", "lib64"):
                        install_prefix = str(dir_path.parent)
                        break

            is_vendored = "third_party/net-snmp-install" in str(
                configured_net_snmp_cmd
            ).replace("\\", "/")

            if install_prefix:
                prefix_inc = os.path.join(install_prefix, "include")
                if (
                    prefix_inc != "/usr/include"
                    and prefix_inc not in incdirs
                    and os.path.isdir(prefix_inc)
                ):
                    incdirs.append(prefix_inc)

                shared_lib_name = (
                    "libnetsnmp.dylib" if platform == "darwin" else "libnetsnmp.so"
                )
                candidate_libdirs = [
                    os.path.join(install_prefix, "lib"),
                    os.path.join(install_prefix, "lib64"),
                ]
                prefix_lib = next(
                    (
                        candidate
                        for candidate in candidate_libdirs
                        if os.path.isfile(os.path.join(candidate, "libnetsnmp.a"))
                        or os.path.isfile(os.path.join(candidate, shared_lib_name))
                    ),
                    next(
                        (
                            candidate
                            for candidate in candidate_libdirs
                            if os.path.isdir(candidate)
                        ),
                        candidate_libdirs[0],
                    ),
                )

                static_lib = os.path.join(prefix_lib, "libnetsnmp.a")
                shared_lib = os.path.join(prefix_lib, shared_lib_name)

                if os.path.isfile(static_lib) and (
                    is_vendored or not os.path.isfile(shared_lib)
                ):
                    if static_lib not in extra_objects:
                        extra_objects.append(static_lib)
                    libs = [lib for lib in libs if lib != "netsnmp"]
                else:
                    if os.path.isdir(prefix_lib) and prefix_lib not in libdirs:
                        libdirs.insert(0, prefix_lib)
                    standard_libdirs = {
                        "/lib",
                        "/lib64",
                        "/usr/lib",
                        "/usr/lib64",
                        "/usr/local/lib",
                        "/usr/local/lib64",
                    }
                    if prefix_lib not in standard_libdirs and (
                        is_vendored or os.path.isfile(shared_lib)
                    ):
                        rpath_flag = f"-Wl,-rpath,{prefix_lib}"
                        if rpath_flag not in link_args:
                            link_args.append(rpath_flag)

    openssl_include_dirs = split_env_list(
        get_first_env("EZSNMP_OPENSSL_INCLUDE_DIR", "OPENSSL_INCLUDE_DIR")
    )
    openssl_library_dirs = split_env_list(
        get_first_env("EZSNMP_OPENSSL_LIB_DIR", "OPENSSL_LIB_DIR")
    )
    incdirs.extend(
        directory for directory in openssl_include_dirs if directory not in incdirs
    )
    libdirs = [
        *openssl_library_dirs,
        *(directory for directory in libdirs if directory not in openssl_library_dirs),
    ]

    san_compile_args, san_link_args = resolve_sanitizer_flags(platform)
    for flag in san_compile_args:
        if flag not in compile_args:
            compile_args.append(flag)
    for flag in san_link_args:
        if flag not in link_args:
            link_args.append(flag)

    return {
        "basedir": basedir,
        "in_tree": in_tree,
        "compile_args": compile_args,
        "link_args": link_args,
        "extra_objects": extra_objects,
        "libs": libs,
        "libdirs": libdirs,
        "incdirs": incdirs,
        "system_netsnmp_version": system_netsnmp_version.strip(),
        "homebrew_version": homebrew_version,
        "homebrew_netsnmp_version": homebrew_netsnmp_version,
        "homebrew_openssl_version": homebrew_openssl_version,
    }
