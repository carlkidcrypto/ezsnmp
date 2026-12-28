"""Tests for Net-SNMP -s (local_address) and -T (transport_configuration) options."""

import pytest

from ezsnmp import GenericError, ParseError, Session, SessionOptions


def test_transport_options_defaults_and_properties():
    with Session(hostname="localhost", port_number=11161, version=2) as session:
        assert session.local_address == ""
        assert list(session.transport_configuration) == []
        assert "-s" not in session.args
        assert "-T" not in session.args

        session.local_address = "127.0.0.1"
        session.transport_configuration = ["sourceAddr=127.0.0.1", "defDomain=udp"]

        assert session.local_address == "127.0.0.1"
        assert list(session.transport_configuration) == [
            "sourceAddr=127.0.0.1",
            "defDomain=udp",
        ]

        d = session.to_dict()
        assert d["local_address"] == "127.0.0.1"
        assert d["transport_configuration"] == [
            "sourceAddr=127.0.0.1",
            "defDomain=udp",
        ]

        pairs = list(zip(session.args, session.args[1:]))
        assert ("-s", "127.0.0.1") in pairs
        assert ("-T", "sourceAddr=127.0.0.1") in pairs
        assert ("-T", "defDomain=udp") in pairs


def test_transport_configuration_normalization_and_validation():
    # Single string -> 1-element list
    with Session(
        hostname="localhost",
        port_number=11161,
        version=2,
        transport_configuration="sourceAddr=127.0.0.1",
    ) as s1:
        assert list(s1.transport_configuration) == ["sourceAddr=127.0.0.1"]

    # Empty string or None -> empty list
    with Session(
        hostname="localhost",
        port_number=11161,
        version=2,
        transport_configuration="",
    ) as s2:
        assert list(s2.transport_configuration) == []

    with Session(
        hostname="localhost",
        port_number=11161,
        version=2,
        transport_configuration=None,
    ) as s3:
        assert list(s3.transport_configuration) == []

    # Tuple -> list of strings
    with Session(
        hostname="localhost",
        port_number=11161,
        version=2,
        transport_configuration=("sourceAddr=127.0.0.1",),
    ) as s4:
        assert list(s4.transport_configuration) == ["sourceAddr=127.0.0.1"]

    # Non-str / non-sequence raises TypeError
    with pytest.raises(TypeError, match="transport_configuration"):
        Session(
            hostname="localhost",
            port_number=11161,
            version=2,
            transport_configuration=123,
        )


def test_transport_options_via_from_options_and_struct():
    opts = SessionOptions()
    opts.hostname = "localhost"
    opts.port_number = "11161"
    opts.version = "2c"
    opts.community = "public"
    opts.local_address = "127.0.0.1"
    opts.transport_configuration = ["sourceAddr=127.0.0.1"]

    with Session.from_options(opts) as s1:
        assert s1.local_address == "127.0.0.1"
        assert list(s1.transport_configuration) == ["sourceAddr=127.0.0.1"]

    with Session.from_options(
        connection={
            "hostname": "localhost",
            "port_number": 11161,
            "version": 2,
            "local_address": "127.0.0.1",
            "transport_configuration": ["sourceAddr=127.0.0.1"],
        },
        auth={"community": "public"},
    ) as s2:
        assert s2.local_address == "127.0.0.1"
        assert list(s2.transport_configuration) == ["sourceAddr=127.0.0.1"]


def test_transport_options_live_get_and_invalid_pair():
    # Live UDP GET with -s <LOCALNAME>
    with Session(
        hostname="localhost",
        port_number=11161,
        version=2,
        community="public",
        local_address="127.0.0.1",
    ) as session:
        res = session.get("sysDescr.0")
        assert len(res) == 1
        assert res[0].oid == "SNMPv2-MIB::sysDescr"

    # Valid -T NAME=VALUE pair reaches Net-SNMP's transport layer (UDP rejects
    # transport configuration pairs, which are used by TLS/DTLS/SSH transports).
    with Session(
        hostname="localhost",
        port_number=11161,
        version=2,
        community="public",
        retries=0,
        timeout=1,
        transport_configuration=["our_identity=test"],
    ) as t_session:
        with pytest.raises(GenericError, match="transport"):
            t_session.get("sysDescr.0")

    # Malformed -T entry without '=' raises ParseError with captured stderr.
    with Session(
        hostname="localhost",
        port_number=11161,
        version=2,
        community="public",
        retries=0,
        timeout=1,
        transport_configuration="not_a_pair",
    ) as bad_session:
        with pytest.raises(ParseError, match="NAME=VALUE"):
            bad_session.get("sysDescr.0")
