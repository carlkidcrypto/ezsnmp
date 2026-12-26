import pytest

import ezsnmp
from ezsnmp import GenericError, ParseError, snmpping


def test_snmpping_exported():
    assert hasattr(ezsnmp, "snmpping")
    assert callable(snmpping)


def test_snmpping_missing_destination_raises_parse_error():
    with pytest.raises(ParseError):
        snmpping(["-v", "2c", "-c", "public", "localhost:11161"])


@pytest.mark.parametrize("flag", ["-Cx", "-Cc0", "-Cc16", "-Cs70000"])
def test_snmpping_invalid_c_flags_raise_parse_error(flag):
    with pytest.raises(ParseError):
        snmpping(["-v", "2c", "-c", "public", flag, "localhost:11161", "127.0.0.1"])


def test_snmpping_unresolvable_destination_raises_generic_error():
    with pytest.raises(GenericError):
        snmpping(
            [
                "-v",
                "2c",
                "-c",
                "public",
                "-Cc1",
                "localhost:11161",
                "nonexistent.invalid.test.tld",
            ]
        )


def test_snmpping_live_daemon_handles_mib_cleanly():
    try:
        lines = snmpping(
            [
                "-v",
                "2c",
                "-c",
                "public",
                "-r",
                "0",
                "-t",
                "1",
                "-Cc1",
                "-Cs32",
                "localhost:11161",
                "127.0.0.1",
            ]
        )
        assert isinstance(lines, (list, tuple))
        assert len(lines) > 0
    except GenericError as exc:
        # Stock local snmpd may not expose writable DISMAN-PING-MIB; ensure typed error
        assert str(exc)
