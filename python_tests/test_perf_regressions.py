"""Regression tests covering SWIG/C++ performance issues #1578-#1582.

Each test group validates the functional invariants, native SWIG bindings,
and hot-path repro loops introduced by:
  - #1578 / PR #1583: Zero-allocation numeric & Hex-STRING parsing in datatypes.cpp
  - #1579 / PR #1584: %nothread on non-blocking Result and SessionBase accessors
  - #1580 / PR #1585: Move-constructed std::vector<Result> & fast std::vector<std::string> typemaps
  - #1581 / PR #1587: Native SWIG SessionBase tp_getset properties, __str__, __repr__, to_dict
  - #1582 / PR #1588: Direct public ezsnmp.exceptions classes raised from exceptionsbase.i
"""

from __future__ import annotations

import inspect
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import pytest

from ezsnmp import (
    ConnectionError as EzConnectionError,
    GenericError,
    ParseError,
    Result,
    Session,
    TimeoutError as EzTimeoutError,
)
from ezsnmp import exceptions as ez_exceptions
from ezsnmp import netsnmp
from ezsnmp.sessionbase import Result as SessionBaseResult, SessionBase, SessionOptions

REPO_ROOT = Path(__file__).resolve().parents[1]

SESSION_PROPERTIES = (
    "hostname",
    "port_number",
    "version",
    "community",
    "auth_protocol",
    "auth_passphrase",
    "security_engine_id",
    "context_engine_id",
    "security_level",
    "context",
    "security_username",
    "privacy_protocol",
    "privacy_passphrase",
    "boots_time",
    "retries",
    "timeout",
    "load_mibs",
    "mib_directories",
    "print_enums_numerically",
    "print_full_oids",
    "print_oids_numerically",
    "print_timeticks_numerically",
    "print_hex_strings",
    "set_max_repeaters_to_num",
    "print_only_last_symbolic_element_of_oid",
    "print_mib_module_id_plus_last_element",
    "print_oids_ucd_style",
    "print_ascii_strings",
    "print_leading_zero_for_hex",
    "print_text_along_with_hex_strings",
    "dont_break_oid_indexes_down",
    "escape_quotes_in_string_indices",
    "extended_index_format",
    "dont_print_units",
    "display_float_precision",
    "do_regex_matching_for_mib_node",
    "dont_apply_display_hints",
    "dont_check_values_for_range",
    "do_random_access_to_oid_labels",
    "top_level_oids_must_have_dot_prefix",
    "append_oid_suffix",
    "prepend_oid_prefix",
    "set_non_repeaters_to_num",
    "dont_check_returned_oids_are_increasing",
    "include_given_oid_in_search_range",
    "dont_include_given_oid",
    "end_walk_at_oid",
    "dont_fix_errors_and_retry",
    "allow_underlines_in_mib_symbols",
    "disallow_double_dash_to_terminate_comments",
    "replace_mib_symbols_from_latest_module",
    "local_address",
    "transport_configuration",
)


# ---------------------------------------------------------------------------
# Issue #1578 / PR #1583: zero-allocation numeric & Hex-STRING parsing
# ---------------------------------------------------------------------------


@pytest.mark.parametrize(
    ("snmp_type", "raw_value", "expected"),
    [
        ("Counter32", "up(123456)", 123456),
        ("INTEGER", "down(2)", 2),
        ("INTEGER", "-42", -42),
        ("INTEGER", "42", 42),
        ("Gauge32", "100000000", 100000000),
        ("Counter64", "18446744073709551615", 18446744073709551615),
        ("Timeticks", "(12345678) 1 day, 10:17:36.78", 12345678),
        (
            "Hex-STRING",
            "01 23 45 67 89 AB CD EF",
            b"\x01\x23\x45\x67\x89\xab\xcd\xef",
        ),
        (
            "Hex-STRING",
            "de ad be ef\n00 ff",
            b"\xde\xad\xbe\xef\x00\xff",
        ),
    ],
)
def test_1578_zero_alloc_datatypes_conversion(
    snmp_type: str, raw_value: str, expected: object
) -> None:
    r = Result()
    r.oid = "ifInOctets"
    r.index = "1"
    r.type = snmp_type
    r.value = raw_value
    r.update_converted_value()
    assert r.converted_value == expected


def test_1578_hot_path_repro_loop() -> None:
    """Exercise the PR #1583 microbenchmark hot loop for numeric and Hex-STRING varbinds."""
    r_num = Result()
    r_num.oid = "ifInOctets"
    r_num.index = "1"
    r_num.type = "Counter32"
    r_num.value = "up(123456)"
    for _ in range(2000):
        r_num.update_converted_value()
    assert r_num.converted_value == 123456

    r_hex = Result()
    r_hex.oid = "ifPhysAddress"
    r_hex.index = "1"
    r_hex.type = "Hex-STRING"
    r_hex.value = "01 23 45 67 89 AB CD EF 10 32 54 76 98 BA DC FE"
    for _ in range(2000):
        r_hex.update_converted_value()
    assert r_hex.converted_value == bytes.fromhex("0123456789ABCDEF1032547698BADCFE")
    assert "01 23 45 67" in str(r_hex).lower() or "01234567" in repr(r_hex).lower()


# ---------------------------------------------------------------------------
# Issue #1579 / PR #1584: %nothread on non-blocking Result & SessionBase accessors
# ---------------------------------------------------------------------------


def test_1579_nothread_hot_path_and_concurrent_reads() -> None:
    """Verify repeated and multi-threaded Result/SessionBase accessor reads."""
    r = Result()
    r.oid = "ifInOctets"
    r.index = "1"
    r.type = "Counter32"
    r.value = "up(123456)"
    r.update_converted_value()

    s = Session(hostname="localhost", community="public", version=2)
    try:
        for _ in range(2000):
            oid, idx, typ, val, conv = (
                r.oid,
                r.index,
                r.type,
                r.value,
                r.converted_value,
            )
            assert oid == "ifInOctets"
            assert idx == "1"
            assert typ == "Counter32"
            assert val == "up(123456)"
            assert conv == 123456
            assert s.hostname == "localhost"

        def reader(_: int) -> tuple[str, int, str]:
            out = ("", 0, "")
            for _ in range(500):
                out = (r.oid, r.converted_value, s.hostname)
            return out

        with ThreadPoolExecutor(max_workers=4) as pool:
            results = list(pool.map(reader, range(4)))
        assert results == [("ifInOctets", 123456, "localhost")] * 4
    finally:
        s.close()


def test_1579_interface_files_preserve_nothread_guards() -> None:
    """Guard against accidentally stripping %nothread directives from SWIG interfaces."""
    datatypes_i = REPO_ROOT / "ezsnmp" / "interface" / "datatypes.i"
    sessionbase_i = REPO_ROOT / "ezsnmp" / "interface" / "sessionbase.i"
    if not datatypes_i.is_file() or not sessionbase_i.is_file():
        pytest.skip("SWIG interface sources not present outside source checkout")

    dt_text = datatypes_i.read_text(encoding="utf-8")
    sb_text = sessionbase_i.read_text(encoding="utf-8")
    assert "%nothread;" in dt_text
    assert "%nothread Result::Result;" in dt_text
    assert "%nothread SessionBase::_get_hostname;" in sb_text
    assert "%nothread SessionBase::to_dict;" in sb_text
    # Ensure SNMPv3 mutex-guarded setters are NOT marked %nothread
    assert "%nothread SessionBase::_set_auth_protocol;" not in sb_text
    assert "%nothread SessionBase::_set_privacy_passphrase;" not in sb_text


# ---------------------------------------------------------------------------
# Issue #1580 / PR #1585: move-construct std::vector<Result> & fast vector<string>
# ---------------------------------------------------------------------------


def test_1580_vector_string_typemap_marshaling_and_overload_dispatch() -> None:
    """Verify fast std::vector<std::string> typemaps and single-str overload preservation."""
    s = Session(hostname="localhost", community="public", version=2)
    try:
        args_out = s._get_args()
        assert isinstance(args_out, tuple)
        assert all(isinstance(a, str) for a in args_out)
        assert "-v" in args_out
        assert "localhost" in args_out
    finally:
        s.close()

    # Single str must NOT match vector<string> overload (raises TypeError on netsnmp.snmpget)
    with pytest.raises((TypeError, ParseError, GenericError)):
        netsnmp.snmpget("-v")  # type: ignore[arg-type]

    # List and tuple of str/bytes should both marshal into std::vector<std::string>
    for seq in (
        ["-v", "999", "127.0.0.1", "1.3.6.1.2.1.1.1.0"],
        ("-v", "999", "127.0.0.1", "1.3.6.1.2.1.1.1.0"),
        [b"-v", b"999", b"127.0.0.1", b"1.3.6.1.2.1.1.1.0"],
    ):
        with pytest.raises(ParseError):
            netsnmp.snmpget(seq)  # type: ignore[arg-type]


def test_1580_vector_result_tuple_ownership_live(sess) -> None:
    """Verify live walk returns an owned tuple of Result objects with intact fields."""
    try:
        results = sess.walk("system")
    except (EzTimeoutError, EzConnectionError) as exc:
        pytest.skip(f"Local snmpd unavailable: {exc}")

    assert isinstance(results, tuple)
    assert len(results) > 0
    for item in results:
        assert isinstance(item, (Result, SessionBaseResult))
        assert isinstance(item.oid, str) and len(item.oid) > 0
        assert isinstance(item.type, str)
        assert isinstance(item.value, str)
        as_dict = item.to_dict()
        assert as_dict["oid"] == item.oid


# ---------------------------------------------------------------------------
# Issue #1581 / PR #1587: native SWIG SessionBase properties & special methods
# ---------------------------------------------------------------------------


def test_1581_native_sessionbase_descriptors_and_special_methods() -> None:
    """Verify SessionBase exposes native C tp_getset descriptors and __str__/__repr__/to_dict."""
    for prop in SESSION_PROPERTIES:
        assert hasattr(
            SessionBase, prop
        ), f"SessionBase missing native attribute {prop!r}"
        desc = getattr(SessionBase, prop)
        assert inspect.isgetsetdescriptor(desc), (
            f"Expected native C getset_descriptor for SessionBase.{prop}, "
            f"got {type(desc).__name__}"
        )
        assert prop not in Session.__dict__, (
            f"Session should inherit native C descriptor {prop!r} from SessionBase "
            "instead of wrapping it in a Python @property"
        )

    for method in ("__str__", "__repr__", "to_dict"):
        assert (
            method not in Session.__dict__
        ), f"Session should inherit native C {method} from SessionBase"

    s = Session(
        hostname="127.0.0.1",
        port_number=11161,
        community="secret_comm",
        version=2,
        auth_passphrase="secret_auth",
        privacy_passphrase="secret_priv",
    )
    try:
        assert s.hostname == "127.0.0.1"
        assert s._get_hostname() == "127.0.0.1"
        assert s.port_number == "11161"

        s_str = str(s)
        s_repr = repr(s)
        s_dict = s.to_dict()
        assert "127.0.0.1:11161" in s_str
        assert "secret_comm" not in s_repr
        assert "community='***'" in s_repr
        assert isinstance(s_dict, dict)
        assert len(s_dict) == len(SESSION_PROPERTIES)
        assert s_dict["hostname"] == "127.0.0.1"
        assert s_dict["community"] == "***"
        assert s_dict["auth_passphrase"] == "***"
        assert s_dict["privacy_passphrase"] == "***"

        # Verify %allowexception on native property setters raises catchable Python exception
        with pytest.raises(ParseError):
            s.hostname = "127.0.0.1:161"
    finally:
        s.close()


# ---------------------------------------------------------------------------
# Issue #1582 / PR #1588: direct public ezsnmp.exceptions from exceptionsbase.i
# ---------------------------------------------------------------------------


def test_1582_direct_public_exceptions_without_rewrapping() -> None:
    """Verify C++ raises exact canonical ezsnmp.exceptions classes directly."""
    # 1. Direct from SessionBase (bypassing Session wrapper completely)
    opts = SessionOptions()
    opts.hostname = "127.0.0.1"
    opts.version = "999"
    opts.community = "public"
    base = SessionBase(opts)
    try:
        with pytest.raises(ParseError) as exc_info:
            base.get("1.3.6.1.2.1.1.1.0")
        assert type(exc_info.value) is ez_exceptions.ParseError
    finally:
        base._close()

    # 2. Direct from netsnmp module
    with pytest.raises(ParseError) as net_exc:
        netsnmp.snmpget(["-v", "999", "127.0.0.1", "1.3.6.1.2.1.1.1.0"])
    assert type(net_exc.value) is ez_exceptions.ParseError

    # 3. Ensure Session hot-path methods do not wrap calls in _handle_error
    for method_name in ("get", "get_next", "walk", "bulk_get", "bulk_walk", "set"):
        src = inspect.getsource(getattr(Session, method_name))
        assert "_handle_error" not in src, (
            f"Session.{method_name} should rely on direct C++ public exceptions "
            "instead of _handle_error"
        )

    # 4. Tight exception loop sanity check
    s = Session(hostname="127.0.0.1", version="999", community="public")
    try:
        for _ in range(25):
            with pytest.raises(ParseError) as loop_exc:
                s.get("1.3.6.1.2.1.1.1.0")
            assert type(loop_exc.value) is ParseError
    finally:
        s.close()


# ---------------------------------------------------------------------------
# Integration benchmark harness & summarize_logs.py contract
# ---------------------------------------------------------------------------


def test_swig_perf_integration_log_and_summary_contract(tmp_path: Path) -> None:
    """Verify test_swig_perf.py writes integration-style logs parseable by summarize_logs.py."""
    import importlib.util
    import json

    perf_path = REPO_ROOT / "integration_tests" / "test_swig_perf.py"
    summ_path = REPO_ROOT / "integration_tests" / "summarize_logs.py"

    perf_spec = importlib.util.spec_from_file_location("test_swig_perf", perf_path)
    assert perf_spec is not None and perf_spec.loader is not None
    perf_mod = importlib.util.module_from_spec(perf_spec)
    perf_spec.loader.exec_module(perf_mod)

    summ_spec = importlib.util.spec_from_file_location("summarize_logs", summ_path)
    assert summ_spec is not None and summ_spec.loader is not None
    summ_mod = importlib.util.module_from_spec(summ_spec)
    summ_spec.loader.exec_module(summ_mod)

    # 0. Verify defaults: 100 repeats and both simulated + live SNMP enabled by default
    assert perf_mod.DEFAULT_REPEATS == 100
    default_args = perf_mod.parse_args([])
    assert default_args.repeats == 100
    assert default_args.live_snmp is True
    assert perf_mod.parse_args(["--no-live-snmp"]).live_snmp is False

    # 1. Positional directory log mode (matching test_file_descriptors.py)
    rc = perf_mod.main(
        [
            str(tmp_path),
            "--no-live-snmp",
            "--iterations",
            "100",
            "--dict-iterations",
            "50",
            "--error-iterations",
            "10",
            "--vector-iterations",
            "50",
            "--repeats",
            "2",
        ]
    )
    assert rc == 0
    log_file = tmp_path / "swig_perf_test_output.log"
    assert log_file.is_file()
    content = log_file.read_text(encoding="utf-8")
    assert "[SWIG Perf]" in content
    assert "swig_perf: Total execution time:" in content

    # 2. summarize_logs.py parses and aggregates all 8 in-memory metrics
    records = summ_mod.parse_swig_perf_records(log_file)
    assert len(records) == 8
    rows = summ_mod.aggregate_swig_perf_records(records)
    assert len(rows) == 8
    metric_names = {row[0] for row in rows}
    assert {
        "conv_numeric_s",
        "conv_hex_s",
        "fields_s",
        "prop_s",
        "to_dict_s",
        "str_repr_s",
        "vec_out_s",
        "direct_exc_s",
    } <= metric_names

    # 3. JSON output mode writes valid JSON with total_execution_time_s
    json_out = tmp_path / "perf.json"
    rc_json = perf_mod.main(
        [
            str(json_out),
            "--json",
            "--no-live-snmp",
            "--iterations",
            "50",
            "--dict-iterations",
            "20",
            "--error-iterations",
            "5",
            "--vector-iterations",
            "20",
            "--repeats",
            "1",
        ]
    )
    assert rc_json == 0
    payload = json.loads(json_out.read_text(encoding="utf-8"))
    assert "total_execution_time_s" in payload
    assert "conv_numeric_s" in payload["metrics"]
