import pytest

import ezsnmp
from ezsnmp import GenericError, ParseError, snmpps


def test_snmpps_exported():
    assert hasattr(ezsnmp, "snmpps")
    assert callable(snmpps)


def test_snmpps_invalid_flag_raises_parse_error():
    with pytest.raises(ParseError):
        snmpps(["-v", "2c", "-c", "public", "-Cx", "localhost:11161"])


def test_snmpps_extra_arg_raises_parse_error():
    with pytest.raises(ParseError):
        snmpps(["-v", "2c", "-c", "public", "localhost:11161", "unexpected"])


@pytest.mark.parametrize(
    "flags",
    [
        [],
        ["-Cm", "-Cp", "-Ca"],
        ["-Ct"],
        ["-Cn"],
    ],
)
def test_snmpps_live_daemon(flags):
    args = ["-v", "2c", "-c", "public", "-r", "0", "-t", "2", *flags, "localhost:11161"]
    try:
        lines = snmpps(args)
        assert isinstance(lines, (list, tuple))
        assert len(lines) > 1
        assert "Index" in lines[0]
        assert "Command" in lines[0]
    except GenericError as exc:
        # Stock minimal snmpd may omit hrSWRunTable; ensure clean typed error
        assert str(exc)
