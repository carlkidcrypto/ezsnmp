"""Unit tests for tools/bump_netsnmp_version.py."""

from __future__ import annotations

import sys
from pathlib import Path

import pytest

TOOLS_DIR = str(Path(__file__).resolve().parents[1] / "tools")
if TOOLS_DIR not in sys.path:
    sys.path.insert(0, TOOLS_DIR)

import bump_netsnmp_version as bumper  # noqa: E402


def test_parse_netsnmp_version_ordering() -> None:
    versions = [
        bumper.parse_netsnmp_version(v)
        for v in [
            "v5.10.pre1",
            "v5.10.pre2",
            "v5.10.rc1",
            "v5.10.rc2",
            "v5.10",
            "v5.10.1.rc1",
            "v5.10.1",
        ]
    ]
    assert all(v is not None for v in versions)
    assert versions == sorted(versions)
    assert versions[0].is_prerelease
    assert versions[3].is_prerelease
    assert not versions[4].is_prerelease
    assert versions[4].tag == "v5.10"


def test_select_latest_version_from_prerelease_follows_rc_and_stable() -> None:
    current = bumper.parse_netsnmp_version("5.10.rc1")
    assert current is not None

    # Prerelease baseline automatically advances to newer rc in same track
    tags = ["v5.11.pre1", "v5.10.rc2", "v5.10.rc1", "v5.9.5.2"]
    selected = bumper.select_latest_version(current, tags, include_prerelease=False)
    assert selected is not None
    assert selected.raw == "5.10.rc2"

    # Stable 5.10 beats 5.10.rc2
    tags_with_stable = ["v5.10", "v5.10.rc2", "v5.10.rc1"]
    selected_stable = bumper.select_latest_version(
        current, tags_with_stable, include_prerelease=False
    )
    assert selected_stable is not None
    assert selected_stable.raw == "5.10"


def test_select_latest_version_from_stable_skips_prereleases_by_default() -> None:
    current = bumper.parse_netsnmp_version("5.10")
    assert current is not None

    tags = ["v5.10.1.rc1", "v5.10", "v5.10.rc2"]
    assert bumper.select_latest_version(current, tags, include_prerelease=False) is None

    selected = bumper.select_latest_version(current, tags, include_prerelease=True)
    assert selected is not None
    assert selected.raw == "5.10.1.rc1"


def test_update_all_pins_updates_every_target_file(tmp_path: Path) -> None:
    old_ver = "5.10.rc1"
    new_ver = "5.10.rc2"
    old_tar_sha = "0" * 64
    new_tar_sha = "1" * 64
    old_zip_sha = "a" * 64
    new_zip_sha = "b" * 64

    files = {
        "tools/prepare_netsnmp_source.py": (
            f'NETSNMP_VERSION = "{old_ver}"\n'
            f'NETSNMP_EXPECTED_SHA256 = (\n    "{old_tar_sha}"\n)\n'
        ),
        "tools/prepare_linux_netsnmp.sh": (
            f'NETSNMP_VERSION="${{NETSNMP_VERSION:-{old_ver}}}"\n'
            f'EXPECTED_SHA256="${{EXPECTED_SHA256:-{old_tar_sha}}}"\n'
        ),
        "tools/prepare_macos_netsnmp.sh": (
            f'NETSNMP_VERSION="${{NETSNMP_VERSION:-{old_ver}}}"\n'
            f'EXPECTED_SHA256="${{EXPECTED_SHA256:-{old_tar_sha}}}"\n'
        ),
        "Formula/ezsnmp.rb": (
            '  resource "net-snmp" do\n'
            f'    url "https://github.com/net-snmp/net-snmp/archive/refs/tags/v{old_ver}.tar.gz"\n'
            f'    sha256 "{old_tar_sha}"\n'
            "  end\n"
        ),
        ".github/workflows/build_and_publish_to_pypi.yml": (
            f"      third-party-ref: 'v{old_ver}'\n"
            f"      wheel-net-snmp-version: '{old_ver}'\n"
            f"      wheel-net-snmp-sha256: '{old_zip_sha}'\n"
        ),
        ".github/workflows/build_and_publish_to_test_pypi.yml": (
            f"      third-party-ref: 'v{old_ver}'\n"
            f"      wheel-net-snmp-version: '{old_ver}'\n"
            f"      wheel-net-snmp-sha256: '{old_zip_sha}'\n"
        ),
        "docker/cache/download_build_cache.sh": f'NETSNMP_VERSION="{old_ver}"\n',
        "docker/debian13_netsnmp_5.10/Dockerfile": (
            f"# Copy and build NetSNMP {old_ver}\n"
            f"RUN tar -xzf /tmp/net-snmp-{old_ver}.tar.gz && cd net-snmp-{old_ver}\n"
        ),
        "ezsnmp/patches/fetch_net_snmp_versions.sh": (
            f'if [[ "$VERSION" == "5.10" ]]; then\n    TAG="v{old_ver}"\nfi\n'
        ),
        "sphinx_docs_build/source/software_requirements.rst": (
            f"Pin Net-SNMP 5.10 (``v{old_ver}``).\n"
        ),
    }

    for rel, content in files.items():
        path = tmp_path / rel
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(content, encoding="utf-8")

    changed = bumper.update_all_pins(
        tmp_path,
        old_version=old_ver,
        new_version=new_ver,
        tar_gz_sha256=new_tar_sha,
        zip_sha256=new_zip_sha,
    )
    assert len(changed) == len(files)
    assert new_tar_sha in (tmp_path / "tools/prepare_linux_netsnmp.sh").read_text(
        encoding="utf-8"
    )
    assert new_tar_sha in (tmp_path / "Formula/ezsnmp.rb").read_text(encoding="utf-8")
    assert new_zip_sha in (
        tmp_path / ".github/workflows/build_and_publish_to_pypi.yml"
    ).read_text(encoding="utf-8")
    assert new_zip_sha in (
        tmp_path / ".github/workflows/build_and_publish_to_test_pypi.yml"
    ).read_text(encoding="utf-8")
    assert f"v{new_ver}" in (
        tmp_path / "ezsnmp/patches/fetch_net_snmp_versions.sh"
    ).read_text(encoding="utf-8")
    assert f"net-snmp-{new_ver}.tar.gz" in (
        tmp_path / "docker/debian13_netsnmp_5.10/Dockerfile"
    ).read_text(encoding="utf-8")


def test_compute_url_sha256_rejects_unexpected_url() -> None:
    with pytest.raises(ValueError, match="Refusing unexpected archive URL"):
        bumper.compute_url_sha256("https://example.com/evil.tar.gz")


def test_write_github_output_appends_key_values(tmp_path: Path) -> None:
    out_file = tmp_path / "github_output.txt"
    bumper.write_github_output(out_file, {"foo": "bar", "update_needed": "true"})
    content = out_file.read_text(encoding="utf-8")
    assert "foo=bar\n" in content
    assert "update_needed=true\n" in content


def test_main_github_output_uses_env_var(
    tmp_path: Path, monkeypatch: pytest.MonkeyPatch
) -> None:
    prep = tmp_path / "tools" / "prepare_netsnmp_source.py"
    prep.parent.mkdir(parents=True, exist_ok=True)
    prep.write_text('NETSNMP_VERSION = "5.10.rc1"\n', encoding="utf-8")

    out_file = tmp_path / "gh_output.txt"
    monkeypatch.setenv("GITHUB_OUTPUT", str(out_file))

    rc = bumper.main(
        [
            "--repo-root",
            str(tmp_path),
            "--version",
            "5.10.rc2",
            "--github-output",
        ]
    )
    assert rc == 0
    content = out_file.read_text(encoding="utf-8")
    assert "current_version=5.10.rc1\n" in content
    assert "target_version=5.10.rc2\n" in content
    assert "target_tag=v5.10.rc2\n" in content
    assert "update_needed=true\n" in content


def test_main_github_output_errors_without_env_var(
    tmp_path: Path, monkeypatch: pytest.MonkeyPatch
) -> None:
    prep = tmp_path / "tools" / "prepare_netsnmp_source.py"
    prep.parent.mkdir(parents=True, exist_ok=True)
    prep.write_text('NETSNMP_VERSION = "5.10.rc1"\n', encoding="utf-8")

    monkeypatch.delenv("GITHUB_OUTPUT", raising=False)

    rc = bumper.main(
        [
            "--repo-root",
            str(tmp_path),
            "--version",
            "5.10.rc2",
            "--github-output",
        ]
    )
    assert rc == 2
