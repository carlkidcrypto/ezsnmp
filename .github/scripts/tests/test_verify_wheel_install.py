"""Unit tests for .github/scripts/verify_wheel_install.py."""

from __future__ import annotations

import importlib.util
from pathlib import Path

import pytest

MODULE_PATH = Path(__file__).resolve().parents[1] / "verify_wheel_install.py"
SPEC = importlib.util.spec_from_file_location("verify_wheel_install", MODULE_PATH)
assert SPEC is not None and SPEC.loader is not None
mod = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(mod)


def test_assert_installed_from_site_packages_accepts_site_packages(
    tmp_path: Path,
) -> None:
    repo = tmp_path / "repo"
    repo.mkdir()
    installed = (
        tmp_path
        / "venv"
        / "lib"
        / "python3.13"
        / "site-packages"
        / "ezsnmp"
        / "__init__.py"
    )
    installed.parent.mkdir(parents=True)
    installed.write_text("", encoding="utf-8")

    resolved = mod.assert_installed_from_site_packages(str(installed), repo_root=repo)
    assert resolved == installed.resolve()


def test_assert_installed_from_site_packages_rejects_repo_checkout(
    tmp_path: Path,
) -> None:
    repo = tmp_path / "repo"
    in_tree = repo / "ezsnmp" / "__init__.py"
    in_tree.parent.mkdir(parents=True)
    in_tree.write_text("", encoding="utf-8")

    with pytest.raises(AssertionError, match="repository checkout"):
        mod.assert_installed_from_site_packages(str(in_tree), repo_root=repo)


def test_assert_installed_from_site_packages_rejects_non_site_packages(
    tmp_path: Path,
) -> None:
    other = tmp_path / "custom_dir" / "ezsnmp" / "__init__.py"
    other.parent.mkdir(parents=True)
    other.write_text("", encoding="utf-8")

    with pytest.raises(AssertionError, match="site-packages/dist-packages"):
        mod.assert_installed_from_site_packages(str(other))
