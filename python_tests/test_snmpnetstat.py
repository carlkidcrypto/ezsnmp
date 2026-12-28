"""Tests for the Tier 2 snmpnetstat Net-SNMP wrapper."""

import pytest

from ezsnmp import ParseError, TimeoutError, snmpnetstat


def test_snmpnetstat_interfaces():
    lines = snmpnetstat(["-v2c", "-c", "public", "-Ci", "localhost:11161"])
    assert len(lines) >= 2
    assert "Name" in lines[0]
    assert "Ipkts" in lines[0]

    byte_lines = snmpnetstat(
        ["-v2c", "-c", "public", "-Ci", "-Cb", "-Cd", "localhost:11161"]
    )
    assert len(byte_lines) >= 2
    assert "Ibytes" in byte_lines[0]
    assert "Drop" in byte_lines[0]

    lo_lines = snmpnetstat(["-v2c", "-c", "public", "-CI", "lo", "localhost:11161"])
    assert len(lo_lines) >= 1
    assert "Name" in lo_lines[0]


def test_snmpnetstat_routes():
    lines = snmpnetstat(["-v2c", "-c", "public", "-Cr", "localhost:11161"])
    assert len(lines) >= 1
    assert "Destination" in lines[0]
    assert "Gateway" in lines[0]


def test_snmpnetstat_stats():
    lines = snmpnetstat(["-v2c", "-c", "public", "-Cs", "localhost:11161"])
    assert any(line == "ip:" for line in lines)
    assert any(line == "tcp:" for line in lines)
    assert any(line == "udp:" for line in lines)

    udp_only = snmpnetstat(
        ["-v2c", "-c", "public", "-Cs", "-Cp", "udp", "localhost:11161"]
    )
    assert udp_only[0] == "udp:"
    assert not any(line == "tcp:" for line in udp_only)


def test_snmpnetstat_connections():
    lines = snmpnetstat(["-v2c", "-c", "public", "-Ca", "localhost:11161"])
    assert len(lines) >= 2
    assert "Proto" in lines[0]
    assert "Local Address" in lines[0]

    tcp_lines = snmpnetstat(
        ["-v2c", "-c", "public", "-Ca", "-Cp", "tcp", "localhost:11161"]
    )
    assert len(tcp_lines) >= 1
    for row in tcp_lines[1:]:
        assert row.startswith("tcp")


def test_snmpnetstat_parse_and_timeout_errors():
    with pytest.raises(ParseError, match="Unknown flag"):
        snmpnetstat(["-v2c", "-c", "public", "-Cz", "localhost:11161"])

    with pytest.raises(ParseError, match="unknown protocol"):
        snmpnetstat(["-v2c", "-c", "public", "-Cp", "invalid", "localhost:11161"])

    with pytest.raises(ParseError, match="-CR"):
        snmpnetstat(["-v2c", "-c", "public", "-CR", "0", "localhost:11161"])

    with pytest.raises(TimeoutError):
        snmpnetstat(
            ["-v2c", "-c", "public", "-r", "0", "-t", "1", "-Ci", "127.0.0.1:19999"]
        )
