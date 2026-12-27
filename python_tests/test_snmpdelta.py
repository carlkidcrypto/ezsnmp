import pytest

import ezsnmp
from ezsnmp import ParseError, UnknownObjectIDError, snmpdelta


def test_snmpdelta_exported():
    assert hasattr(ezsnmp, "snmpdelta")
    assert callable(snmpdelta)


def test_snmpdelta_missing_oids_raises_parse_error():
    with pytest.raises(ParseError):
        snmpdelta(["-v", "2c", "-c", "public", "localhost:11161"])


@pytest.mark.parametrize(
    "bad_flags",
    [
        ["-Cx"],
        ["-Cp", "0"],
        ["-Cc", "0"],
        ["-Cv", "invalid"],
    ],
)
def test_snmpdelta_invalid_flags_raise_parse_error(bad_flags):
    with pytest.raises(ParseError):
        snmpdelta(
            ["-v", "2c", "-c", "public", *bad_flags, "localhost:11161", "sysUpTime.0"]
        )


def test_snmpdelta_unknown_oid_raises():
    with pytest.raises(UnknownObjectIDError):
        snmpdelta(
            [
                "-v",
                "2c",
                "-c",
                "public",
                "localhost:11161",
                "NONEXISTENT-MIB::definitelyInvalid.0",
            ]
        )


def test_snmpdelta_live_daemon_bounded_sample():
    lines = snmpdelta(
        [
            "-v",
            "2c",
            "-c",
            "public",
            "-r",
            "0",
            "-t",
            "2",
            "-Cp",
            "1",
            "-Cc",
            "1",
            "-Cs",
            "-Cm",
            "localhost:11161",
            "sysUpTime.0",
        ]
    )
    assert isinstance(lines, (list, tuple))
    assert len(lines) == 1
    assert "sysUpTime" in lines[0]
    assert "/1 sec:" in lines[0]


def test_snmpdelta_live_daemon_tabular_and_agent_rate():
    lines = snmpdelta(
        [
            "-v",
            "2c",
            "-c",
            "public",
            "-r",
            "0",
            "-t",
            "2",
            "-Cp",
            "1",
            "-Cc",
            "1",
            "-Ct",
            "-CT",
            "-Cs",
            "localhost:11161",
            "sysUpTime.0",
        ]
    )
    assert len(lines) == 2
    assert "localhost:11161" in lines[0]
    assert "\t" in lines[1]
