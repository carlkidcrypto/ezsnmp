#!/usr/bin/env python3
"""Reproducible SWIG/C++ performance integration benchmark for ezsnmp (#1578-#1582).

Runs deterministic in-memory microbenchmarks (matching the PR #1583-#1588 macOS
reproduction methodology) plus extended coverage for all five performance issues:

  - #1578 (PR #1583): Result.update_converted_value() numeric & Hex-STRING parsing
  - #1579 (PR #1584): %nothread Result field reads & SessionBase accessors
  - #1580 (PR #1585): std::vector<std::string> marshaling & live std::vector<Result> walk
  - #1581 (PR #1587): Native SWIG SessionBase properties, __str__, __repr__, to_dict()
  - #1582 (PR #1588): Direct public ezsnmp.exceptions raising from C++

Usage:
    python3 integration_tests/test_swig_perf.py [LOG_PATH_OR_DIR]
    python3 integration_tests/test_swig_perf.py --repeats 100 --json
    python3 integration_tests/test_swig_perf.py --live-snmp /path/to/log_dir
    python3 integration_tests/test_swig_perf.py --no-live-snmp
"""

from __future__ import annotations

import argparse
import contextlib
import json
import os
import platform
import statistics
import sys
import time
from collections.abc import Iterator
from pathlib import Path
from typing import Any

try:
    from globals import SESS_V2_ARGS as _DEFAULT_LIVE_SESS_ARGS
except ImportError:
    _DEFAULT_LIVE_SESS_ARGS = {
        "version": "2c",
        "hostname": "localhost",
        "port_number": "11161",
        "community": "public",
    }

DEFAULT_REPEATS = max(1, int(os.environ.get("EZSNMP_PERF_REPEATS", "100")))


@contextlib.contextmanager
def _suppress_c_stderr() -> Iterator[None]:
    """Temporarily redirect OS fd 2 to devnull so Net-SNMP error logs don't pollute benchmarks."""
    try:
        saved_fd = os.dup(2)
        devnull_fd = os.open(os.devnull, os.O_WRONLY)
    except OSError:
        yield
        return
    try:
        os.dup2(devnull_fd, 2)
        yield
    finally:
        os.dup2(saved_fd, 2)
        os.close(saved_fd)
        os.close(devnull_fd)


def _ensure_ezsnmp_importable() -> None:
    try:
        import ezsnmp  # noqa: F401
    except ModuleNotFoundError:
        repo_root = Path(__file__).resolve().parents[1]
        if (repo_root / "ezsnmp").is_dir() and str(repo_root) not in sys.path:
            sys.path.insert(0, str(repo_root))


def _time_ms(fn: Any, iterations: int) -> float:
    t0 = time.perf_counter()
    for _ in range(iterations):
        fn()
    return (time.perf_counter() - t0) * 1000.0


def run_once(
    iterations: int,
    dict_iterations: int,
    error_iterations: int,
    vector_iterations: int,
    live_snmp: bool = True,
    live_iterations: int = 25,
    live_sess: Any | None = None,
    live_sample_walk_len: int | None = None,
) -> tuple[dict[str, float], int | None]:
    """Execute one full benchmark pass and return timings in seconds plus optional walk varbind count."""
    _ensure_ezsnmp_importable()
    from ezsnmp import GenericError, ParseError, Result, Session, netsnmp

    # #1578: Result.update_converted_value() — numeric (exact PR #1583 repro)
    r_num = Result()
    r_num.oid = "ifInOctets"
    r_num.index = "1"
    r_num.type = "Counter32"
    r_num.value = "up(123456)"

    t0 = time.perf_counter()
    for _ in range(iterations):
        r_num.update_converted_value()
    conv_numeric_s = time.perf_counter() - t0

    # #1578: Result.update_converted_value() — Hex-STRING
    r_hex = Result()
    r_hex.oid = "ifPhysAddress"
    r_hex.index = "1"
    r_hex.type = "Hex-STRING"
    r_hex.value = "01 23 45 67 89 AB CD EF 10 32 54 76 98 BA DC FE"

    t0 = time.perf_counter()
    for _ in range(iterations):
        r_hex.update_converted_value()
    conv_hex_s = time.perf_counter() - t0

    # #1579: Result 5-field read tuple (exact PR #1584 repro)
    t0 = time.perf_counter()
    for _ in range(iterations):
        _ = (r_num.oid, r_num.index, r_num.type, r_num.value, r_num.converted_value)
    fields_s = time.perf_counter() - t0

    s = Session(hostname="localhost", community="public", version=2)
    try:
        # #1579 / #1581: Session.hostname read (exact PR #1584 / #1587 repro)
        t0 = time.perf_counter()
        for _ in range(iterations):
            _ = s.hostname
        prop_s = time.perf_counter() - t0

        # #1579 / #1581: Session.to_dict() (exact PR #1584 / #1587 repro)
        t0 = time.perf_counter()
        for _ in range(dict_iterations):
            _ = s.to_dict()
        to_dict_s = time.perf_counter() - t0

        # #1581: Session.__str__() + Session.__repr__()
        t0 = time.perf_counter()
        for _ in range(dict_iterations):
            _ = (str(s), repr(s))
        str_repr_s = time.perf_counter() - t0

        # #1580: std::vector<std::string> output conversion via _get_args()
        t0 = time.perf_counter()
        for _ in range(vector_iterations):
            _ = s._get_args()
        vec_out_s = time.perf_counter() - t0
    finally:
        s.close()

    # #1580 + #1582: std::vector<std::string> input marshaling + direct ParseError raising
    bad_args = ["-v", "999", "127.0.0.1", "1.3.6.1.2.1.1.1.0"]
    with _suppress_c_stderr():
        t0 = time.perf_counter()
        for _ in range(error_iterations):
            try:
                netsnmp.snmpget(bad_args)
            except ParseError:
                pass
        direct_exc_s = time.perf_counter() - t0

    metrics: dict[str, float] = {
        "conv_numeric_s": conv_numeric_s,
        "conv_hex_s": conv_hex_s,
        "fields_s": fields_s,
        "prop_s": prop_s,
        "to_dict_s": to_dict_s,
        "str_repr_s": str_repr_s,
        "vec_out_s": vec_out_s,
        "direct_exc_s": direct_exc_s,
    }
    live_walk_varbinds: int | None = None

    # Live snmpd benchmark (exercises #1580 std::vector<Result> move-construct + multi-OID input)
    if live_snmp:
        owns_sess = live_sess is None
        sess_to_use = live_sess
        if owns_sess:
            sess_to_use = Session(
                **_DEFAULT_LIVE_SESS_ARGS,
                retries=0,
                timeout=1,
            )
        try:
            # Warmup & check reachability if not already verified by caller
            if live_sample_walk_len is None:
                sample_walk = sess_to_use.walk("system")
                expected_walk_len = len(sample_walk)
            else:
                expected_walk_len = live_sample_walk_len
            oids = [
                "sysDescr.0",
                "sysObjectID.0",
                "sysUpTime.0",
                "sysContact.0",
                "sysName.0",
                "sysLocation.0",
            ]

            t0 = time.perf_counter()
            for _ in range(live_iterations):
                res = sess_to_use.get(oids)
                assert len(res) == len(oids)
            metrics["live_multi_get_s"] = time.perf_counter() - t0

            t0 = time.perf_counter()
            for _ in range(live_iterations):
                res = sess_to_use.bulk_walk("system")
                assert len(res) >= expected_walk_len
            metrics["live_bulk_walk_s"] = time.perf_counter() - t0
            live_walk_varbinds = expected_walk_len
        except (GenericError, OSError) as exc:
            print(f"[SWIG Perf] Live snmpd benchmark skipped: {exc}", file=sys.stderr)
        finally:
            if owns_sess and sess_to_use is not None:
                sess_to_use.close()

    return metrics, live_walk_varbinds


def run_benchmark(
    iterations: int = 50000,
    dict_iterations: int = 10000,
    error_iterations: int = 2000,
    vector_iterations: int = 20000,
    repeats: int = DEFAULT_REPEATS,
    live_snmp: bool = True,
    live_iterations: int = 25,
) -> dict[str, Any]:
    """Run *repeats* trials after a brief warmup and aggregate min/max/avg/median in seconds."""
    # Warmup pass (small) to populate caches/imports
    run_once(
        iterations=min(1000, iterations),
        dict_iterations=min(200, dict_iterations),
        error_iterations=min(100, error_iterations),
        vector_iterations=min(500, vector_iterations),
        live_snmp=False,
    )

    live_sess: Any | None = None
    live_sample_walk_len: int | None = None
    effective_live_snmp = live_snmp
    if live_snmp:
        _ensure_ezsnmp_importable()
        from ezsnmp import GenericError, Session

        candidate_sess = Session(
            **_DEFAULT_LIVE_SESS_ARGS,
            retries=0,
            timeout=1,
        )
        try:
            sample_walk = candidate_sess.walk("system")
            live_sample_walk_len = len(sample_walk)
            live_sess = candidate_sess
        except (GenericError, OSError) as exc:
            print(f"[SWIG Perf] Live snmpd benchmark skipped: {exc}", file=sys.stderr)
            candidate_sess.close()
            effective_live_snmp = False

    trials: list[dict[str, float]] = []
    live_walk_varbinds: int | None = live_sample_walk_len
    try:
        for _ in range(repeats):
            trial_metrics, vb_count = run_once(
                iterations=iterations,
                dict_iterations=dict_iterations,
                error_iterations=error_iterations,
                vector_iterations=vector_iterations,
                live_snmp=effective_live_snmp,
                live_iterations=live_iterations,
                live_sess=live_sess,
                live_sample_walk_len=live_sample_walk_len,
            )
            trials.append(trial_metrics)
            if vb_count is not None:
                live_walk_varbinds = vb_count
    finally:
        if live_sess is not None:
            live_sess.close()

    summary: dict[str, dict[str, float]] = {}
    for key in trials[0]:
        vals = [t[key] for t in trials if key in t]
        summary[key] = {
            "min": round(min(vals), 6),
            "max": round(max(vals), 6),
            "avg": round(statistics.mean(vals), 6),
            "median": round(statistics.median(vals), 6),
        }

    return {
        "python": platform.python_version(),
        "platform": f"{platform.system()} ({platform.machine()})",
        "iterations": iterations,
        "dict_iterations": dict_iterations,
        "error_iterations": error_iterations,
        "vector_iterations": vector_iterations,
        "repeats": repeats,
        "live_snmp": live_snmp,
        "live_iterations": live_iterations if live_snmp else 0,
        "live_walk_varbinds": live_walk_varbinds,
        "metrics": summary,
    }


def parse_args(argv: list[str] | None = None) -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description="Run reproducible SWIG/C++ performance benchmarks for ezsnmp (#1578-#1582)."
    )
    parser.add_argument(
        "log",
        nargs="?",
        default=None,
        help="Optional path to log file or directory to place swig_perf_test_output.log",
    )
    parser.add_argument(
        "--iterations",
        type=int,
        default=50000,
        help="Iterations for update_converted_value, Result fields, and Session.hostname (default: 50000)",
    )
    parser.add_argument(
        "--dict-iterations",
        type=int,
        default=10000,
        help="Iterations for Session.to_dict() and str/repr (default: 10000)",
    )
    parser.add_argument(
        "--error-iterations",
        type=int,
        default=2000,
        help="Iterations for direct ParseError raising (default: 2000)",
    )
    parser.add_argument(
        "--vector-iterations",
        type=int,
        default=20000,
        help="Iterations for std::vector<std::string> _get_args() marshaling (default: 20000)",
    )
    parser.add_argument(
        "--repeats",
        type=int,
        default=DEFAULT_REPEATS,
        help=f"Number of repeated trials to aggregate median/min/max (default: {DEFAULT_REPEATS}, or EZSNMP_PERF_REPEATS)",
    )
    parser.add_argument(
        "--live-snmp",
        action=argparse.BooleanOptionalAction,
        default=True,
        help="Benchmark live local snmpd multi-OID get and bulk_walk on localhost:11161 in addition to simulated data (default: enabled; pass --no-live-snmp to disable)",
    )
    parser.add_argument(
        "--live-iterations",
        type=int,
        default=25,
        help="Iterations for live snmpd get/bulk_walk benchmarks (default: 25)",
    )
    parser.add_argument(
        "--json",
        action="store_true",
        help="Emit machine-readable JSON output",
    )
    return parser.parse_args(argv)


def _resolve_log_path(log_arg: str | None) -> Path | None:
    if not log_arg:
        return None
    p = Path(log_arg)
    if p.is_dir():
        return p / "swig_perf_test_output.log"
    return p


def main(argv: list[str] | None = None) -> int:
    args = parse_args(argv)
    start_time = time.perf_counter()
    result = run_benchmark(
        iterations=args.iterations,
        dict_iterations=args.dict_iterations,
        error_iterations=args.error_iterations,
        vector_iterations=args.vector_iterations,
        repeats=args.repeats,
        live_snmp=args.live_snmp,
        live_iterations=args.live_iterations,
    )
    total_execution_time = time.perf_counter() - start_time
    result["total_execution_time_s"] = round(total_execution_time, 3)

    log_path = _resolve_log_path(args.log)

    if args.json:
        output_text = json.dumps(result, indent=2)
        print(output_text)
        if log_path is not None:
            log_path.parent.mkdir(parents=True, exist_ok=True)
            log_path.write_text(output_text + "\n", encoding="utf-8")
        return 0

    m = result["metrics"]
    lines = [
        (
            f"[SWIG Perf] Python {result['python']} on {result['platform']} "
            f"(repeats={result['repeats']}, N={result['iterations']}, dict_N={result['dict_iterations']})"
        ),
        (
            f"[SWIG Perf] PR-compat summary: "
            f"conv={m['conv_numeric_s']['median']:.6f}s "
            f"fields={m['fields_s']['median']:.6f}s "
            f"prop={m['prop_s']['median']:.6f}s "
            f"to_dict={m['to_dict_s']['median']:.6f}s"
        ),
    ]
    if result.get("live_walk_varbinds") is not None:
        lines.append(
            f"[SWIG Perf] Live snmpd walk varbinds: {result['live_walk_varbinds']}"
        )
    for key, stats in m.items():
        lines.append(
            f"  {key:<20} median={stats['median']:.6f}s "
            f"(min={stats['min']:.6f}s, max={stats['max']:.6f}s, avg={stats['avg']:.6f}s)"
        )
    lines.append(f"swig_perf: Total execution time: {total_execution_time:.6f} seconds")

    output_text = "\n".join(lines)
    print(output_text)
    if log_path is not None:
        log_path.parent.mkdir(parents=True, exist_ok=True)
        with log_path.open("a", encoding="utf-8") as fh:
            fh.write(output_text + "\n")
            fh.flush()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
