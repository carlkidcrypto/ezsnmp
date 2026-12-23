"""Tests for Net-SNMP -P MIB parser options on Session."""

from concurrent.futures import ThreadPoolExecutor

from ezsnmp import Session


def test_mib_parser_options_defaults_and_properties():
    with Session(hostname="localhost", port_number=11161, version=2) as session:
        assert session.allow_underlines_in_mib_symbols is False
        assert session.disallow_double_dash_to_terminate_comments is False
        assert session.replace_mib_symbols_from_latest_module is False
        assert "-P" not in session.args

        session.allow_underlines_in_mib_symbols = True
        session.disallow_double_dash_to_terminate_comments = True
        session.replace_mib_symbols_from_latest_module = True

        assert session.allow_underlines_in_mib_symbols is True
        assert session.disallow_double_dash_to_terminate_comments is True
        assert session.replace_mib_symbols_from_latest_module is True

        d = session.to_dict()
        assert d["allow_underlines_in_mib_symbols"] is True
        assert d["disallow_double_dash_to_terminate_comments"] is True
        assert d["replace_mib_symbols_from_latest_module"] is True

        pairs = list(zip(session.args, session.args[1:]))
        assert ("-P", "u") in pairs
        assert ("-P", "c") in pairs
        assert ("-P", "R") in pairs


def test_mib_parser_options_live_get_and_restore():
    with Session(
        hostname="localhost",
        port_number=11161,
        version=2,
        community="public",
        allow_underlines_in_mib_symbols=True,
        disallow_double_dash_to_terminate_comments=True,
        replace_mib_symbols_from_latest_module=True,
    ) as session:
        res = session.get("sysDescr.0")
        assert len(res) == 1
        assert res[0].oid == "SNMPv2-MIB::sysDescr"

    # Subsequent default session cleanly restores default MIB parser options.
    with Session(
        hostname="localhost",
        port_number=11161,
        version=2,
        community="public",
    ) as default_session:
        res = default_session.get("sysDescr.0")
        assert len(res) == 1
        assert res[0].oid == "SNMPv2-MIB::sysDescr"


def test_mib_parser_options_multithreaded_stress():
    def worker(idx: int) -> str:
        with Session(
            hostname="localhost",
            port_number=11161,
            version=2,
            community="public",
            allow_underlines_in_mib_symbols=(idx % 2 == 0),
            replace_mib_symbols_from_latest_module=(idx % 3 == 0),
        ) as session:
            res = session.get("sysDescr.0")
            return res[0].oid

    with ThreadPoolExecutor(max_workers=4) as pool:
        oids = list(pool.map(worker, range(8)))

    assert all(oid == "SNMPv2-MIB::sysDescr" for oid in oids)
