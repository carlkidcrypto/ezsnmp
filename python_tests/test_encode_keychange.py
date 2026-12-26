"""Tests for ezsnmp.encode_keychange (RFC 3414 USM KeyChange helper)."""

import re
from concurrent.futures import ThreadPoolExecutor

import pytest

from ezsnmp import ParseError, encode_keychange


def test_encode_keychange_sha1_and_md5():
    out_sha1 = encode_keychange(
        [
            "-t",
            "sha1",
            "-E",
            "0x80001f888001020304",
            "-O",
            "old_passphrase_1",
            "-N",
            "new_passphrase_2",
        ]
    )
    assert len(out_sha1) == 1
    assert len(out_sha1[0]) == 80
    assert re.fullmatch(r"[0-9a-fA-F]{80}", out_sha1[0])

    out_md5 = encode_keychange(
        [
            "-t",
            "md5",
            "-v",
            "-E",
            "text_engine_id",
            "-O",
            "old_passphrase_1",
            "-N",
            "new_passphrase_2",
        ]
    )
    assert len(out_md5) == 2
    assert "Hash:" in out_md5[0]
    assert "KeyChange string:" in out_md5[1]


def test_encode_keychange_validation_errors():
    with pytest.raises(ParseError):
        encode_keychange([])
    with pytest.raises(ParseError):
        encode_keychange(
            ["-t", "bogus", "-O", "old_passphrase_1", "-N", "new_passphrase_2"]
        )
    with pytest.raises(ParseError):
        encode_keychange(["-t", "sha1", "-O", "short", "-N", "new_passphrase_2"])
    with pytest.raises(ParseError):
        encode_keychange(["-t", "sha1", "-f"])


def test_encode_keychange_multithreaded():
    def worker(_: int) -> str:
        res = encode_keychange(
            [
                "-t",
                "sha1",
                "-E",
                "0x80001f888001020304",
                "-O",
                "old_passphrase_1",
                "-N",
                "new_passphrase_2",
            ]
        )
        return res[0]

    with ThreadPoolExecutor(max_workers=4) as pool:
        results = list(pool.map(worker, range(8)))

    assert all(len(r) == 80 for r in results)
    # Each call uses fresh random bits so results should not all be identical
    assert len(set(results)) > 1
