"""Tests for ezsnmp.snmpvacm (SNMPv3 VACM management)."""

import pytest

from ezsnmp import PacketError, ParseError, TimeoutError, UnknownObjectIDError, snmpvacm


def test_snmpvacm_validation_errors():
    with pytest.raises(ParseError):
        snmpvacm(["-v", "2c", "-c", "public", "localhost:11161"])
    with pytest.raises(ParseError):
        snmpvacm(["-v", "2c", "-c", "public", "localhost:11161", "bogusCmd"])
    with pytest.raises(ParseError):
        snmpvacm(
            [
                "-v",
                "2c",
                "-c",
                "public",
                "-Cx",
                "localhost:11161",
                "createView",
                "v",
                ".1.3",
            ]
        )
    with pytest.raises(ParseError):
        snmpvacm(
            [
                "-v",
                "2c",
                "-c",
                "public",
                "localhost:11161",
                "createView",
                "v",
                ".1.3.6.1",
                "zzzz",
            ]
        )
    with pytest.raises(UnknownObjectIDError):
        snmpvacm(
            [
                "-v",
                "2c",
                "-c",
                "public",
                "localhost:11161",
                "createView",
                "v",
                "NONEXISTENT-MIB::definitelyNotAnOid",
            ]
        )


def test_snmpvacm_live_create_and_delete_view():
    try:
        created = snmpvacm(
            [
                "-v",
                "2c",
                "-c",
                "public",
                "-r",
                "0",
                "-t",
                "1",
                "-Ce",
                "localhost:11161",
                "createView",
                "ezsnmp_py_test_view",
                ".1.3.6.1.2.1",
                "ff:a0",
            ]
        )
        assert created == ("View successfully created.",)

        deleted = snmpvacm(
            [
                "-v",
                "2c",
                "-c",
                "public",
                "-r",
                "0",
                "-t",
                "1",
                "localhost:11161",
                "deleteView",
                "ezsnmp_py_test_view",
                ".1.3.6.1.2.1",
            ]
        )
        assert deleted == ("View successfully deleted.",)
    except PacketError as exc:
        # Read-only community/VACM config returns a clean SNMP PacketError
        assert "Error in packet" in str(exc)
    except TimeoutError:
        pytest.skip("Local snmpd not reachable on localhost:11161")
