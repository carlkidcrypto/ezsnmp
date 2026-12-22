#!/usr/bin/env python3
"""Cross-platform file descriptor / OS handle leak integration tests for ezsnmp.

Verifies that neither Python (`Session`, `ezsnmp.netsnmp.*`) nor direct C++
(`SessionBase`) calling paths leak file descriptors (Linux `/proc/<pid>/fd`,
macOS `/dev/fd`) or OS handles (Windows `GetProcessHandleCount`).

Exits non-zero if any check leaks file descriptors/handles, encounters an
unexpected error, or cannot measure open descriptors on the current platform.
"""

from __future__ import annotations

import argparse
import ctypes
import datetime
import gc
import multiprocessing
import os
import sys
from pathlib import Path
from time import time
from typing import Any, Callable

# Allow running from either repo root or integration_tests/ without shadowing
# a pip/Homebrew-installed ezsnmp in site-packages with the uncompiled source tree.
_THIS_DIR = Path(__file__).resolve().parent
if str(_THIS_DIR) not in sys.path:
    sys.path.insert(0, str(_THIS_DIR))

try:
    import ezsnmp as _ezsnmp_probe  # noqa: F401
except ModuleNotFoundError:
    _REPO_ROOT = _THIS_DIR.parent
    if (_REPO_ROOT / "ezsnmp").is_dir() and str(_REPO_ROOT) not in sys.path:
        sys.path.append(str(_REPO_ROOT))

from globals import (  # noqa: E402
    SESS_TYPES,
    SESS_V1_ARGS,
    SESS_V2_ARGS,
    SESS_V3_MD5_AES_ARGS,
    SESS_V3_MD5_DES_ARGS,
    SESS_V3_MD5_NO_PRIV_ARGS,
    SESS_V3_SHA_AES_ARGS,
    SESS_V3_SHA_NO_PRIV_ARGS,
)
from ezsnmp import GenericError, ParseError, Session, netsnmp  # noqa: E402
from ezsnmp.sessionbase import SessionBase, SessionOptions  # noqa: E402

SESS_TYPES_NAMES = [
    "SESS_V1_ARGS",
    "SESS_V2_ARGS",
    "SESS_V3_MD5_DES_ARGS",
    "SESS_V3_MD5_AES_ARGS",
    "SESS_V3_SHA_AES_ARGS",
    "SESS_V3_SHA_NO_PRIV_ARGS",
    "SESS_V3_MD5_NO_PRIV_ARGS",
]

TOTAL_CALLS = int(os.environ.get("EZSNMP_FD_TEST_CALLS", "100"))
if TOTAL_CALLS < 1:
    raise ValueError("EZSNMP_FD_TEST_CALLS must be a positive integer")

GET_OIDS = ["sysUpTime.0", "sysContact.0", "sysLocation.0"]
GETNEXT_OIDS = ["sysUpTime.0", "sysContact.0", "sysLocation.0"]
BULK_OIDS = ["sysUpTime.0", "sysContact.0", "sysLocation.0"]
WALK_BASE_OID = "1.3.6.1.2.1.1"
SET_OID = ".1.3.6.1.2.1.1.6.0"

OPERATIONS = [
    "get",
    "get_next",
    "walk",
    "bulk_get",
    "bulk_walk",
    "set",
]

BASE_V2C_CLI_ARGS = [
    "-v",
    str(SESS_V2_ARGS["version"]),
    "-c",
    str(SESS_V2_ARGS["community"]),
    f"{SESS_V2_ARGS['hostname']}:{SESS_V2_ARGS['port_number']}",
]


def count_open_fds() -> int:
    """Count open file descriptors (Linux/macOS) or OS handles (Windows)."""
    if sys.platform == "win32":
        try:
            import ctypes.wintypes as wintypes

            kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
            kernel32.GetCurrentProcess.argtypes = []
            kernel32.GetCurrentProcess.restype = wintypes.HANDLE
            kernel32.GetProcessHandleCount.argtypes = [
                wintypes.HANDLE,
                ctypes.POINTER(wintypes.DWORD),
            ]
            kernel32.GetProcessHandleCount.restype = wintypes.BOOL
            handle_count = wintypes.DWORD(0)
            ok = kernel32.GetProcessHandleCount(
                kernel32.GetCurrentProcess(), ctypes.byref(handle_count)
            )
            return int(handle_count.value) if ok else -1
        except Exception:
            return -1

    fd_dir = "/dev/fd" if sys.platform == "darwin" else f"/proc/{os.getpid()}/fd"
    try:
        return len(os.listdir(fd_dir))
    except Exception:
        return -1


def should_skip_operation(operation: str, sess_args: dict[str, Any]) -> bool:
    version = str(sess_args.get("version", ""))
    if operation in {"bulk_get", "bulk_walk"} and version == "1":
        return True
    return False


def run_operation(session: Session, operation: str) -> Any:
    if operation == "get":
        return session.get(GET_OIDS)
    if operation == "get_next":
        return session.get_next(GETNEXT_OIDS)
    if operation == "walk":
        return session.walk(WALK_BASE_OID)
    if operation == "bulk_get":
        return session.bulk_get(BULK_OIDS)
    if operation == "bulk_walk":
        return session.bulk_walk([WALK_BASE_OID])
    if operation == "set":
        current = session.get([SET_OID])
        current_value = current[0].value if current else ""
        return session.set([SET_OID, "s", current_value])
    raise ValueError(f"Unknown operation: {operation}")


def _run_session_worker(
    sess_args: dict[str, Any],
    sess_name: str,
    operation: str,
    log_file_path: str,
    close_explicitly: bool,
) -> None:
    with open(log_file_path, "a+", encoding="utf-8") as log_file:

        def log_print(*args: Any, **kwargs: Any) -> None:
            print(*args, **kwargs)
            print(*args, **kwargs, file=log_file)
            log_file.flush()

        log_print(f"Subprocess PID: {os.getpid()} [{sess_name}] [{operation}]")

        if should_skip_operation(operation, sess_args):
            fds_now = count_open_fds()
            log_print(
                f"Subprocess PID: Open FDs before: {fds_now} [{sess_name}] [{operation}]"
            )
            log_print(f"Skipping operation [{operation}] for [{sess_name}]")
            log_print(
                f"Subprocess PID Open FDs after: {fds_now} [{sess_name}] [{operation}]"
            )
            return

        # 1-call warmup so one-time Net-SNMP/MIB/Winsock initialization does not
        # skew the steady-state FD baseline.
        warmup_sess = Session(**sess_args)
        try:
            run_operation(warmup_sess, operation)
        finally:
            warmup_sess.close()
        del warmup_sess
        gc.collect()

        fds_before = count_open_fds()
        log_print(
            f"Subprocess PID: Open FDs before: {fds_before} [{sess_name}] [{operation}]"
        )
        if fds_before < 0:
            log_print(
                f"FAIL: count_open_fds() unavailable on {sys.platform} [{sess_name}] [{operation}]"
            )
            sys.exit(2)

        errors = 0
        for i in range(TOTAL_CALLS):
            session = Session(**sess_args)
            try:
                run_operation(session, operation)
            except Exception as exc:
                errors += 1
                log_print(f"Error on iteration {i} for [{operation}]: {exc}")
            if close_explicitly:
                session.close()
            del session

        gc.collect()
        fds_after = count_open_fds()
        log_print(
            f"Subprocess PID Open FDs after: {fds_after} [{sess_name}] [{operation}]"
        )

        if errors > 0:
            log_print(
                f"FAIL: {errors} unexpected error(s) during [{sess_name}] [{operation}]"
            )
            sys.exit(1)
        if fds_after > fds_before:
            log_print(
                f"FAIL: FD/handle leak detected ({fds_before} -> {fds_after}, "
                f"delta=+{fds_after - fds_before}) for [{sess_name}] [{operation}]"
            )
            sys.exit(1)


def work_op_no_close(
    sess_args: dict[str, Any], sess_name: str, operation: str, log_file_path: str
) -> None:
    _run_session_worker(
        sess_args, sess_name, operation, log_file_path, close_explicitly=False
    )


def work_op_close(
    sess_args: dict[str, Any], sess_name: str, operation: str, log_file_path: str
) -> None:
    _run_session_worker(
        sess_args, sess_name, operation, log_file_path, close_explicitly=True
    )


def _exec_direct_case(case_name: str) -> None:
    if case_name == "session_ctx_get":
        with Session(**SESS_V2_ARGS) as s:
            s.get(GET_OIDS)
    elif case_name == "session_parse_error":
        s = Session(hostname="127.0.0.1", port_number="11161", version="999")
        try:
            s.get("1.3.6.1.2.1.1.1.0")
        except ParseError:
            pass
        finally:
            s.close()
    elif case_name == "sessionbase_direct_close":
        opts = SessionOptions()
        opts.hostname = str(SESS_V2_ARGS["hostname"])
        opts.port_number = str(SESS_V2_ARGS["port_number"])
        opts.version = str(SESS_V2_ARGS["version"])
        opts.community = str(SESS_V2_ARGS["community"])
        sb = SessionBase(opts)
        try:
            sb.get("sysDescr.0")
        finally:
            sb._close()
    elif case_name == "sessionbase_parse_error":
        opts = SessionOptions()
        opts.hostname = "127.0.0.1"
        opts.port_number = "11161"
        opts.version = "999"
        sb = SessionBase(opts)
        try:
            sb.get("1.3.6.1.2.1.1.1.0")
        except ParseError:
            pass
        finally:
            sb._close()
    elif case_name == "netsnmp_snmptranslate":
        netsnmp.snmptranslate(["-On", "1.3.6.1.2.1.1.1.0"])
    elif case_name == "netsnmp_parse_error":
        try:
            netsnmp.snmpget(["-v", "999", "127.0.0.1", "1.3.6.1.2.1.1.1.0"])
        except ParseError:
            pass
    elif case_name == "netsnmp_snmpget":
        netsnmp.snmpget(BASE_V2C_CLI_ARGS + ["sysDescr.0"])
    elif case_name == "netsnmp_snmpgetnext":
        netsnmp.snmpgetnext(BASE_V2C_CLI_ARGS + ["sysDescr.0"])
    elif case_name == "netsnmp_snmpwalk":
        netsnmp.snmpwalk(BASE_V2C_CLI_ARGS + ["system"])
    elif case_name == "netsnmp_snmpbulkget":
        netsnmp.snmpbulkget(BASE_V2C_CLI_ARGS + ["sysDescr.0"])
    elif case_name == "netsnmp_snmpbulkwalk":
        netsnmp.snmpbulkwalk(BASE_V2C_CLI_ARGS + ["system"])
    elif case_name == "netsnmp_snmpstatus":
        netsnmp.snmpstatus(BASE_V2C_CLI_ARGS)
    elif case_name == "netsnmp_snmptable":
        netsnmp.snmptable(BASE_V2C_CLI_ARGS + ["sysORTable"])
    elif case_name == "netsnmp_snmpdf":
        try:
            netsnmp.snmpdf(BASE_V2C_CLI_ARGS)
        except GenericError as exc:
            # Windows Net-SNMP snmpd.exe does not populate POSIX disk/hrStorage
            # partitions for configs/snmpd.conf (`disk / 10000`), so snmpdf
            # raises "Failed to locate any partitions." after completing the
            # SNMP walk. Accept that specific error on Windows so the handle
            # leak check still verifies 0 leaks across the error path.
            if (
                sys.platform != "win32"
                or "failed to locate any partitions" not in str(exc).lower()
            ):
                raise
    else:
        raise ValueError(f"Unknown direct FD case: {case_name}")


def work_direct_case(group_name: str, case_name: str, log_file_path: str) -> None:
    with open(log_file_path, "a+", encoding="utf-8") as log_file:

        def log_print(*args: Any, **kwargs: Any) -> None:
            print(*args, **kwargs)
            print(*args, **kwargs, file=log_file)
            log_file.flush()

        log_print(f"Subprocess PID: {os.getpid()} [{group_name}] [{case_name}]")

        # Warmup pass
        _exec_direct_case(case_name)
        gc.collect()

        fds_before = count_open_fds()
        log_print(
            f"Subprocess PID: Open FDs before: {fds_before} [{group_name}] [{case_name}]"
        )
        if fds_before < 0:
            log_print(
                f"FAIL: count_open_fds() unavailable on {sys.platform} [{group_name}] [{case_name}]"
            )
            sys.exit(2)

        errors = 0
        for i in range(TOTAL_CALLS):
            try:
                _exec_direct_case(case_name)
            except Exception as exc:
                errors += 1
                log_print(f"Error on iteration {i} for [{case_name}]: {exc}")

        gc.collect()
        fds_after = count_open_fds()
        log_print(
            f"Subprocess PID Open FDs after: {fds_after} [{group_name}] [{case_name}]"
        )

        if errors > 0:
            log_print(
                f"FAIL: {errors} unexpected error(s) during [{group_name}] [{case_name}]"
            )
            sys.exit(1)
        if fds_after > fds_before:
            log_print(
                f"FAIL: FD/handle leak detected ({fds_before} -> {fds_after}, "
                f"delta=+{fds_after - fds_before}) for [{group_name}] [{case_name}]"
            )
            sys.exit(1)


DIRECT_CASES = [
    ("DIRECT_API", "session_ctx_get"),
    ("DIRECT_API", "session_parse_error"),
    ("DIRECT_API", "sessionbase_direct_close"),
    ("DIRECT_API", "sessionbase_parse_error"),
    ("DIRECT_API", "netsnmp_snmptranslate"),
    ("DIRECT_API", "netsnmp_parse_error"),
    ("DIRECT_API", "netsnmp_snmpget"),
    ("DIRECT_API", "netsnmp_snmpgetnext"),
    ("DIRECT_API", "netsnmp_snmpwalk"),
    ("DIRECT_API", "netsnmp_snmpbulkget"),
    ("DIRECT_API", "netsnmp_snmpbulkwalk"),
    ("DIRECT_API", "netsnmp_snmpstatus"),
    ("DIRECT_API", "netsnmp_snmptable"),
    ("DIRECT_API", "netsnmp_snmpdf"),
]


def _run_subprocess(
    target: Callable[..., None],
    proc_args: tuple[Any, ...],
    mode_label: str,
    group_name: str,
    operation: str,
    log_print: Callable[..., None],
) -> int:
    log_print(f"\nRunning {mode_label}: {operation} {group_name}")
    start_time = time()
    test_proc = multiprocessing.Process(target=target, args=proc_args)
    test_proc.start()
    test_proc.join()
    execution_time = time() - start_time

    close_label = "no close" if "no_close" in mode_label else "with close"
    log_print(
        f"Parent PID Open FDs after {mode_label} "
        f"[{group_name}] [{operation}]: {count_open_fds()}"
    )
    log_print(
        f"{mode_label} [{group_name}] [{operation}]: "
        f"Total execution time: {execution_time} seconds"
    )
    avg_time_per_call = execution_time / TOTAL_CALLS
    log_print(
        f"Average time per SNMP call ({close_label}) "
        f"[{group_name}] [{operation}]: {avg_time_per_call:.6f} seconds"
    )
    return int(test_proc.exitcode or 0)


def parse_args(argv: list[str] | None = None) -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description="Cross-platform SNMP FD/handle leak integration test"
    )
    parser.add_argument(
        "log",
        nargs="?",
        help="Path to log file or directory to place snmp_fd_test_output.log",
        default=None,
    )
    return parser.parse_args(argv)


def main(argv: list[str] | None = None) -> int:
    args = parse_args(argv)

    log_file_path = None
    if args.log:
        if os.path.isdir(args.log):
            log_file_path = os.path.join(args.log, "snmp_fd_test_output.log")
        else:
            log_file_path = args.log

    if not log_file_path:
        timestamp = datetime.datetime.now().strftime("%Y%m%d_%H%M%S")
        log_file_path = f"snmp_fd_test_output_{timestamp}.log"

    failures: list[str] = []

    with open(log_file_path, "a+", encoding="utf-8") as log_file:

        def log_print(*print_args: Any, **kwargs: Any) -> None:
            print(*print_args, **kwargs)
            print(*print_args, **kwargs, file=log_file)
            log_file.flush()

        log_print(f"Parent PID: {os.getpid()} (platform={sys.platform})")
        parent_fds_before = count_open_fds()
        log_print(f"Parent PID: Open FDs before: {parent_fds_before}")
        if parent_fds_before < 0:
            log_print(f"FAIL: count_open_fds() unavailable on {sys.platform}")
            return 2

        for sess_args, sess_name in zip(SESS_TYPES, SESS_TYPES_NAMES):
            for operation in OPERATIONS:
                rc = _run_subprocess(
                    work_op_no_close,
                    (sess_args, sess_name, operation, log_file_path),
                    "work_op_no_close",
                    sess_name,
                    operation,
                    log_print,
                )
                if rc != 0:
                    failures.append(f"work_op_no_close:{sess_name}:{operation}")

                rc = _run_subprocess(
                    work_op_close,
                    (sess_args, sess_name, operation, log_file_path),
                    "work_op_close",
                    sess_name,
                    operation,
                    log_print,
                )
                if rc != 0:
                    failures.append(f"work_op_close:{sess_name}:{operation}")

        for group_name, case_name in DIRECT_CASES:
            rc = _run_subprocess(
                work_direct_case,
                (group_name, case_name, log_file_path),
                "work_op_close",
                group_name,
                case_name,
                log_print,
            )
            if rc != 0:
                failures.append(f"{group_name}:{case_name}")

        if failures:
            log_print(f"\nFAIL: {len(failures)} FD/handle leak check(s) failed:")
            for item in failures:
                log_print(f"  - {item}")
            return 1

        log_print("\nPASS: All FD/handle leak checks passed with 0 leaks.")
        return 0


if __name__ == "__main__":
    raise SystemExit(main())
