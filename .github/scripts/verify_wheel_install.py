#!/usr/bin/env python3
"""Verify that a pip-installed ezsnmp binary wheel is fully self-contained.

Run this script from a temporary directory outside the ezsnmp source tree
(e.g. ``$RUNNER_TEMP``) so Python is guaranteed to import the wheel installed
into ``site-packages`` rather than local repository sources.
"""

from __future__ import annotations

import argparse
import importlib
import importlib.metadata
import os
import platform
import shutil
import sys
from pathlib import Path


def assert_installed_from_site_packages(
    module_file: str,
    repo_root: Path | None = None,
) -> Path:
    """Ensure *module_file* resides in site-packages and not inside *repo_root*."""
    resolved = Path(module_file).resolve()
    if repo_root is not None:
        resolved_repo = repo_root.resolve()
        if resolved.is_relative_to(resolved_repo):
            raise AssertionError(
                f"ezsnmp was imported from the repository checkout ({resolved}) "
                f"instead of an installed wheel in site-packages."
            )
    parts_lower = {p.lower() for p in resolved.parts}
    if "site-packages" not in parts_lower and "dist-packages" not in parts_lower:
        raise AssertionError(
            f"Expected ezsnmp to be imported from site-packages/dist-packages, "
            f"got: {resolved}"
        )
    return resolved


def verify_wheel_install(
    expected_version: str = "",
    repo_root: Path | None = None,
) -> None:
    """Run self-contained wheel import, SWIG native, and Net-SNMP runtime checks."""
    print(f"Platform: {platform.platform()}")
    print(f"Python:   {sys.version}")
    print(f"CWD:      {Path.cwd()}")
    print(
        f"System snmpget on PATH: {shutil.which('snmpget') or 'none (vanilla runner)'}"
    )

    ezsnmp = importlib.import_module("ezsnmp")
    module_file = getattr(ezsnmp, "__file__", None)
    if not module_file:
        raise AssertionError("ezsnmp.__file__ is empty")
    resolved_pkg = assert_installed_from_site_packages(module_file, repo_root=repo_root)
    print(f"Imported ezsnmp from: {resolved_pkg}")

    installed_version = importlib.metadata.version("ezsnmp")
    print(f"Installed ezsnmp version: {installed_version}")
    if expected_version and installed_version != expected_version:
        raise AssertionError(
            f"Version mismatch: expected {expected_version!r}, got {installed_version!r}"
        )

    # Verify all 4 native SWIG C++ extension modules load cleanly with bundled Net-SNMP
    for ext_mod in (
        "ezsnmp._datatypes",
        "ezsnmp._exceptionsbase",
        "ezsnmp._netsnmpbase",
        "ezsnmp._sessionbase",
    ):
        mod = importlib.import_module(ext_mod)
        print(
            f"Loaded native extension {ext_mod}: {getattr(mod, '__file__', 'builtin')}"
        )

    from ezsnmp import (
        ConnectionError as EzConnectionError,
        ParseError,
        Session,
        TimeoutError as EzTimeoutError,
    )
    from ezsnmp.sessionbase import Result, SessionBase

    # 1. Verify Session wrapper & C++ SessionBase / Result construction
    session = Session(
        hostname="127.0.0.1",
        port_number=19999,
        community="public",
        version="2c",
        retries=0,
        timeout=1,
    )
    assert session.hostname == "127.0.0.1"
    assert str(session.port_number) == "19999"
    assert "127.0.0.1" in str(session)
    assert "Session(" in repr(session)
    session_dict = session.to_dict()
    assert session_dict["hostname"] == "127.0.0.1"

    base = SessionBase(hostname="127.0.0.1", community="public", version="2c")
    assert base._get_hostname() == "127.0.0.1"

    res = Result()
    assert hasattr(res, "oid")
    assert hasattr(res, "value")

    # 2. Exercise bundled Net-SNMP argument parsing (C++ -> Python ParseError)
    bad_session = Session(hostname="127.0.0.1", version="999")
    try:
        bad_session.get("1.3.6.1.2.1.1.1.0")
    except ParseError as exc:
        print(f"Verified bundled Net-SNMP ParseError path: {exc}")
    else:
        raise AssertionError("Expected ParseError for invalid SNMP version '999'")

    # 3. Exercise bundled Net-SNMP UDP transport against an unreachable local port
    try:
        session.get("1.3.6.1.2.1.1.1.0")
    except (EzTimeoutError, EzConnectionError) as exc:
        print(f"Verified bundled Net-SNMP transport path: {type(exc).__name__}: {exc}")
    else:
        raise AssertionError(
            "Expected TimeoutError or ConnectionError against unreachable local port 19999"
        )

    print("Self-contained ezsnmp wheel verification PASSED!")


def parse_args(argv: list[str] | None = None) -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description="Verify pip-installed ezsnmp wheel is self-contained on a vanilla runner."
    )
    parser.add_argument(
        "--expected-version",
        default="",
        help="Optional exact ezsnmp package version expected to be installed.",
    )
    parser.add_argument(
        "--repo-root",
        type=Path,
        default=None,
        help="Optional repository checkout root that ezsnmp must NOT be imported from.",
    )
    return parser.parse_args(argv)


def main(argv: list[str] | None = None) -> int:
    args = parse_args(argv)
    # Remove CWD and repo_root from sys.path so Python only resolves installed packages
    blocked = {str(Path.cwd().resolve())}
    if args.repo_root is not None:
        blocked.add(str(args.repo_root.resolve()))
    sys.path = [p for p in sys.path if p and str(Path(p).resolve()) not in blocked]
    verify_wheel_install(
        expected_version=args.expected_version.strip(),
        repo_root=args.repo_root,
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
