#!/usr/bin/env python3
"""Multi-threaded failing-stderr integration tests for ezsnmp.

Spins up configurable worker thread counts (default: 2, 4, 8, 16, 32) that
concurrently trigger Net-SNMP CLI argument parsing failures — including
oversized (>64 KiB) invalid `-v` values that write large diagnostics to stderr.

Verifies:
1. Every worker raises `ParseError` with the expected diagnostic (and bounded
   truncation marker `...` for oversized stderr output).
2. No pipe-buffer deadlocks or thread hangs occur under concurrent contention.
3. No file descriptors (Linux/macOS) or OS handles (Windows) leak.
4. Normal `sys.stderr` remains intact and writable after the storm.
"""

from __future__ import annotations

import argparse
import ctypes
import gc
import os
import sys
import threading
from pathlib import Path
from time import monotonic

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

from ezsnmp import ParseError, netsnmp  # noqa: E402

DEFAULT_THREAD_COUNTS = [2, 4, 8, 16, 32]
DEFAULT_ITERATIONS = 6
DEFAULT_OVERSIZED_BYTES = 100_000
MAX_EXPECTED_ERROR_LEN = 9_000
JOIN_TIMEOUT_SECONDS = 60.0
ALLOWED_FD_DELTA = 2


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


def run_concurrent_stderr_storm(
    num_threads: int,
    iterations: int,
    oversized_bytes: int,
) -> tuple[bool, str]:
    """Run `num_threads` concurrent workers triggering failing-stderr parses."""
    huge_version = "9" * oversized_bytes
    barrier = threading.Barrier(num_threads)
    errors: list[str] = []
    errors_lock = threading.Lock()
    completed_calls = 0
    calls_lock = threading.Lock()

    gc.collect()
    baseline_fds = count_open_fds()

    def worker(worker_id: int) -> None:
        nonlocal completed_calls
        try:
            barrier.wait(timeout=JOIN_TIMEOUT_SECONDS)
        except Exception as exc:
            with errors_lock:
                errors.append(f"worker {worker_id}: barrier failed: {exc}")
            return

        local_ok = 0
        for iteration in range(iterations):
            variant = (worker_id + iteration) % 4
            if variant == 0:
                args = ["-v", "999", "-c", "public", "localhost", "sysDescr.0"]
                expected_tokens = [
                    "NETSNMP_PARSE_ARGS_ERROR_USAGE",
                    "Invalid version specified after -v flag: 999",
                ]
            elif variant == 1:
                args = ["-v", huge_version, "-c", "public", "localhost", "sysDescr.0"]
                expected_tokens = [
                    "NETSNMP_PARSE_ARGS_ERROR_USAGE",
                    "Invalid version specified after -v flag:",
                    "...",
                ]
            elif variant == 2:
                args = [
                    "-v",
                    "3",
                    "-l",
                    "invalidLevel",
                    "localhost",
                    "sysDescr.0",
                ]
                expected_tokens = ["NETSNMP_PARSE_ARGS_ERROR"]
            else:
                args = ["-v", "2c", "-c", "public"]
                expected_tokens = ["NETSNMP_PARSE_ARGS_ERROR_USAGE"]

            try:
                netsnmp.snmpget(args)
            except ParseError as exc:
                msg = str(exc)
                missing = [tok for tok in expected_tokens if tok not in msg]
                if missing:
                    with errors_lock:
                        errors.append(
                            f"worker {worker_id} iter {iteration} variant {variant}: "
                            f"missing {missing} in {msg[:200]!r}"
                        )
                    continue
                if variant == 1 and len(msg) > MAX_EXPECTED_ERROR_LEN:
                    with errors_lock:
                        errors.append(
                            f"worker {worker_id} iter {iteration}: oversized error not bounded "
                            f"(len={len(msg)} > {MAX_EXPECTED_ERROR_LEN})"
                        )
                    continue
                local_ok += 1
            except Exception as exc:  # pragma: no cover - defensive integration check
                with errors_lock:
                    errors.append(
                        f"worker {worker_id} iter {iteration} variant {variant}: "
                        f"unexpected {type(exc).__name__}: {exc}"
                    )
            else:
                with errors_lock:
                    errors.append(
                        f"worker {worker_id} iter {iteration} variant {variant}: "
                        "expected ParseError but call succeeded"
                    )

        with calls_lock:
            completed_calls += local_ok

    start = monotonic()
    threads = [
        threading.Thread(target=worker, args=(idx,), name=f"stderr-worker-{idx}")
        for idx in range(num_threads)
    ]
    for thread in threads:
        thread.start()

    hung_threads: list[str] = []
    for thread in threads:
        thread.join(timeout=JOIN_TIMEOUT_SECONDS)
        if thread.is_alive():
            hung_threads.append(thread.name)

    elapsed = monotonic() - start
    gc.collect()
    after_fds = count_open_fds()
    fd_delta = after_fds - baseline_fds if baseline_fds >= 0 and after_fds >= 0 else 0

    if hung_threads:
        return (
            False,
            f"FAIL [{num_threads} threads]: deadlock/timeout in {hung_threads} "
            f"after {elapsed:.2f}s",
        )

    expected_total = num_threads * iterations
    if errors:
        preview = "; ".join(errors[:5])
        return (
            False,
            f"FAIL [{num_threads} threads]: {len(errors)} error(s) "
            f"({completed_calls}/{expected_total} passed, {elapsed:.2f}s): {preview}",
        )

    if completed_calls != expected_total:
        return (
            False,
            f"FAIL [{num_threads} threads]: completed {completed_calls}/{expected_total} "
            f"calls ({elapsed:.2f}s)",
        )

    if baseline_fds >= 0 and after_fds >= 0 and fd_delta > ALLOWED_FD_DELTA:
        return (
            False,
            f"FAIL [{num_threads} threads]: FD/handle leak detected "
            f"(before={baseline_fds}, after={after_fds}, delta=+{fd_delta})",
        )

    # Verify sys.stderr is still intact and writable after concurrent redirections.
    try:
        sys.stderr.write("")
        sys.stderr.flush()
    except Exception as exc:
        return (
            False,
            f"FAIL [{num_threads} threads]: sys.stderr corrupted after storm: {exc}",
        )

    return (
        True,
        f"PASS [{num_threads} threads]: {completed_calls}/{expected_total} failing-stderr "
        f"calls validated in {elapsed:.2f}s (fds: {baseline_fds} -> {after_fds}, "
        f"delta={fd_delta:+d})",
    )


def parse_args(argv: list[str]) -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description="Run multi-threaded failing-stderr integration tests for ezsnmp."
    )
    parser.add_argument(
        "output_dir",
        nargs="?",
        default=None,
        help="Optional output directory (accepted for compatibility with integration runners).",
    )
    parser.add_argument(
        "--threads",
        default=",".join(str(x) for x in DEFAULT_THREAD_COUNTS),
        help="Comma-separated thread counts to test (default: 2,4,8,16,32).",
    )
    parser.add_argument(
        "--iterations",
        type=int,
        default=DEFAULT_ITERATIONS,
        help=f"Failing-stderr iterations per thread (default: {DEFAULT_ITERATIONS}).",
    )
    parser.add_argument(
        "--oversized-bytes",
        type=int,
        default=DEFAULT_OVERSIZED_BYTES,
        help=f"Byte length of oversized -v payload (default: {DEFAULT_OVERSIZED_BYTES}).",
    )
    return parser.parse_args(argv)


def main(argv: list[str] | None = None) -> int:
    args = parse_args(sys.argv[1:] if argv is None else argv)
    thread_counts = [int(tok.strip()) for tok in args.threads.split(",") if tok.strip()]
    if not thread_counts or any(c < 1 for c in thread_counts):
        print("ERROR: --threads must contain positive integers", file=sys.stderr)
        return 2

    print("==========================================")
    print("Concurrent Failing-Stderr Integration Test")
    print(
        f"Thread counts: {thread_counts} | Iterations/thread: {args.iterations} | "
        f"Oversized payload: {args.oversized_bytes} bytes"
    )
    print("==========================================")

    # Warm up Net-SNMP library initialization once before measuring FD baselines.
    try:
        netsnmp.snmpget(["-v", "999", "localhost", "sysDescr.0"])
    except ParseError:
        pass

    all_passed = True
    for count in thread_counts:
        ok, summary = run_concurrent_stderr_storm(
            num_threads=count,
            iterations=args.iterations,
            oversized_bytes=args.oversized_bytes,
        )
        print(summary, flush=True)
        if not ok:
            all_passed = False

    return 0 if all_passed else 1


if __name__ == "__main__":
    raise SystemExit(main())
