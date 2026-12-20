"""Unit tests for compile-time sanitizer configuration in build_utils.py."""

from __future__ import annotations

import pytest

from build_utils import resolve_sanitizer_flags


def test_resolve_sanitizer_flags_disabled_by_default() -> None:
    assert resolve_sanitizer_flags("linux", env={}) == ([], [])
    assert resolve_sanitizer_flags("darwin", env={}) == ([], [])
    assert resolve_sanitizer_flags("win32", env={}) == ([], [])


def test_resolve_sanitizer_flags_enable_asan_shorthand_linux() -> None:
    compile_args, link_args = resolve_sanitizer_flags(
        "linux", env={"EZSNMP_ENABLE_ASAN": "1"}
    )
    assert compile_args == [
        "-fsanitize=address",
        "-fno-omit-frame-pointer",
        "-g",
        "-shared-libasan",
    ]
    assert link_args == ["-fsanitize=address", "-shared-libasan"]


def test_resolve_sanitizer_flags_address_and_undefined_macos() -> None:
    compile_args, link_args = resolve_sanitizer_flags(
        "darwin", env={"EZSNMP_SANITIZERS": "address, undefined, address"}
    )
    assert compile_args == [
        "-fsanitize=address,undefined",
        "-fno-omit-frame-pointer",
        "-g",
    ]
    assert link_args == ["-fsanitize=address,undefined"]


def test_resolve_sanitizer_flags_msvc_windows() -> None:
    compile_args, link_args = resolve_sanitizer_flags(
        "win32", env={"EZSNMP_SANITIZERS": "address"}
    )
    assert compile_args == ["/fsanitize=address", "/Zi"]
    assert link_args == []


def test_resolve_sanitizer_flags_rejects_invalid_and_unsupported_msvc() -> None:
    with pytest.raises(ValueError, match="Unsupported sanitizer"):
        resolve_sanitizer_flags("linux", env={"EZSNMP_SANITIZERS": "bogus"})

    with pytest.raises(ValueError, match="MSVC only supports 'address'"):
        resolve_sanitizer_flags("win32", env={"EZSNMP_SANITIZERS": "address,undefined"})
