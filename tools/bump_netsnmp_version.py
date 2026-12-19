#!/usr/bin/env python3
"""Deterministically discover and bump pinned upstream Net-SNMP versions across ezsnmp.

Updates all repository pins in lockstep:
  - tools/prepare_netsnmp_source.py (version + .tar.gz SHA-256)
  - tools/prepare_linux_netsnmp.sh (version + .tar.gz SHA-256)
  - tools/prepare_macos_netsnmp.sh (version + .tar.gz SHA-256)
  - Formula/ezsnmp.rb (net-snmp resource URL + .tar.gz SHA-256)
  - .github/actions/build-wheels/action.yml (version + .zip SHA-256)
  - .github/workflows/build_and_publish_to_pypi.yml (third-party-ref)
  - .github/workflows/build_and_publish_to_test_pypi.yml (third-party-ref)
  - docker/cache/download_build_cache.sh (NETSNMP_VERSION)
  - docker/*_netsnmp_*/Dockerfile (tarball + extracted directory + comments)
  - ezsnmp/patches/fetch_net_snmp_versions.sh (5.10 tag pin)
  - sphinx_docs_build/source/software_requirements.rst (pinned tag reference)
  - third_party/net-snmp git submodule commit pointer
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import urllib.error
import urllib.request
from dataclasses import dataclass
from pathlib import Path
from typing import Iterable

REPO_ROOT = Path(__file__).resolve().parent.parent
UPSTREAM_REPO = "net-snmp/net-snmp"
MIN_TRACK = (5, 10)

VERSION_RE = re.compile(
    r"^v?(?P<major>\d+)\.(?P<minor>\d+)"
    r"(?:\.(?P<patch>\d+))?"
    r"(?:[.\-]?(?P<stage>alpha|beta|pre|rc)(?P<stage_num>\d+))?$",
    re.IGNORECASE,
)

STAGE_RANK = {
    "alpha": 0,
    "beta": 1,
    "pre": 2,
    "rc": 3,
    None: 4,
}


@dataclass(frozen=True, order=True)
class ParsedVersion:
    """Sortable representation of a Net-SNMP upstream version."""

    major: int
    minor: int
    patch: int
    stage_rank: int
    stage_num: int
    raw: str

    @property
    def track(self) -> tuple[int, int]:
        return (self.major, self.minor)

    @property
    def is_prerelease(self) -> bool:
        return self.stage_rank < STAGE_RANK[None]

    @property
    def tag(self) -> str:
        return f"v{self.raw}"


def parse_netsnmp_version(value: str) -> ParsedVersion | None:
    """Parse a Net-SNMP version or tag string (e.g. 'v5.10.rc2', '5.10.1')."""
    cleaned = value.strip()
    match = VERSION_RE.match(cleaned)
    if not match:
        return None
    major = int(match.group("major"))
    minor = int(match.group("minor"))
    patch = int(match.group("patch")) if match.group("patch") is not None else 0
    stage_raw = match.group("stage")
    stage = stage_raw.lower() if stage_raw else None
    stage_num = (
        int(match.group("stage_num")) if match.group("stage_num") is not None else 0
    )
    raw = cleaned[1:] if cleaned.startswith(("v", "V")) else cleaned
    return ParsedVersion(
        major=major,
        minor=minor,
        patch=patch,
        stage_rank=STAGE_RANK[stage],
        stage_num=stage_num,
        raw=raw,
    )


def detect_current_version(repo_root: Path) -> ParsedVersion:
    """Read the currently pinned Net-SNMP version from tools/prepare_netsnmp_source.py."""
    source_py = repo_root / "tools" / "prepare_netsnmp_source.py"
    text = source_py.read_text(encoding="utf-8")
    match = re.search(r'^NETSNMP_VERSION\s*=\s*"([^"]+)"', text, re.MULTILINE)
    if not match:
        raise RuntimeError(f"Could not detect NETSNMP_VERSION in {source_py}")
    parsed = parse_netsnmp_version(match.group(1))
    if parsed is None:
        raise RuntimeError(f"Unparseable NETSNMP_VERSION={match.group(1)!r}")
    return parsed


def _github_api_json(url: str, token: str | None = None) -> object:
    if not url.startswith("https://api.github.com/"):
        raise ValueError(f"Refusing non-GitHub API URL: {url}")
    headers = {
        "Accept": "application/vnd.github+json",
        "User-Agent": "ezsnmp-bump-netsnmp-version",
    }
    if token:
        headers["Authorization"] = f"Bearer {token}"
    req = urllib.request.Request(url, headers=headers)
    with urllib.request.urlopen(req, timeout=30) as resp:  # noqa: S310
        return json.loads(resp.read().decode("utf-8"))


def fetch_upstream_tags(token: str | None = None, per_page: int = 100) -> list[str]:
    """Fetch recent tag names from net-snmp/net-snmp."""
    url = f"https://api.github.com/repos/{UPSTREAM_REPO}/tags?per_page={per_page}"
    data = _github_api_json(url, token=token)
    if not isinstance(data, list):
        raise RuntimeError(f"Unexpected GitHub tags payload: {type(data).__name__}")
    return [item["name"] for item in data if isinstance(item, dict) and "name" in item]


def resolve_tag_commit_sha(tag: str, token: str | None = None) -> str:
    """Resolve the underlying commit SHA for a tag on net-snmp/net-snmp."""
    url = f"https://api.github.com/repos/{UPSTREAM_REPO}/git/ref/tags/{tag}"
    data = _github_api_json(url, token=token)
    if not isinstance(data, dict) or "object" not in data:
        raise RuntimeError(f"Unexpected git/ref payload for tag {tag}: {data!r}")
    obj = data["object"]
    if obj.get("type") == "tag":
        tag_obj = _github_api_json(obj["url"], token=token)
        if not isinstance(tag_obj, dict) or "object" not in tag_obj:
            raise RuntimeError(f"Could not peel annotated tag {tag}: {tag_obj!r}")
        return str(tag_obj["object"]["sha"])
    return str(obj["sha"])


def select_latest_version(
    current: ParsedVersion,
    tags: Iterable[str],
    include_prerelease: bool = False,
) -> ParsedVersion | None:
    """Select the newest valid tag in the same major.minor track as `current`.

    When `current` is itself a prerelease (e.g. 5.10.rc1), newer prereleases
    and stable releases in the same track are both eligible. Once on a stable
    release (e.g. 5.10 or 5.10.1), prereleases are excluded unless
    `include_prerelease=True`.
    """
    allow_prerelease = include_prerelease or current.is_prerelease
    candidates: list[ParsedVersion] = []
    for tag in tags:
        parsed = parse_netsnmp_version(tag)
        if parsed is None:
            continue
        if parsed.track < MIN_TRACK:
            continue
        if parsed.track != current.track:
            continue
        if parsed.is_prerelease and not allow_prerelease:
            continue
        candidates.append(parsed)

    if not candidates:
        return None
    best = max(candidates)
    return best if best > current else None


def compute_url_sha256(url: str) -> str:
    """Stream an HTTPS archive URL and return its lowercase hex SHA-256 digest."""
    if not url.startswith("https://github.com/net-snmp/net-snmp/archive/refs/tags/"):
        raise ValueError(f"Refusing unexpected archive URL: {url}")
    req = urllib.request.Request(
        url, headers={"User-Agent": "ezsnmp-bump-netsnmp-version"}
    )
    digest = hashlib.sha256()
    with urllib.request.urlopen(req, timeout=120) as resp:  # noqa: S310
        while True:
            chunk = resp.read(65536)
            if not chunk:
                break
            digest.update(chunk)
    return digest.hexdigest()


def _replace_or_fail(
    path: Path, pattern: str, replacement: str, count: int = 0
) -> bool:
    """Apply a regex replacement to `path`, returning True if content changed."""
    original = path.read_text(encoding="utf-8")
    updated, num_subs = re.subn(
        pattern, replacement, original, count=count, flags=re.MULTILINE
    )
    if num_subs == 0:
        raise RuntimeError(f"Pattern {pattern!r} matched 0 times in {path}")
    if updated != original:
        path.write_text(updated, encoding="utf-8")
        return True
    return False


def update_all_pins(
    repo_root: Path,
    old_version: str,
    new_version: str,
    tar_gz_sha256: str,
    zip_sha256: str,
) -> list[str]:
    """Update all Net-SNMP version and SHA-256 pins across the repository."""
    changed: list[str] = []

    def _record(path: Path, did_change: bool) -> None:
        if did_change:
            rel = str(path.relative_to(repo_root))
            if rel not in changed:
                changed.append(rel)

    # 1. tools/prepare_netsnmp_source.py
    p = repo_root / "tools" / "prepare_netsnmp_source.py"
    c1 = _replace_or_fail(
        p, r'^(NETSNMP_VERSION\s*=\s*")[^"]+(")', rf"\g<1>{new_version}\2"
    )
    c2 = _replace_or_fail(
        p,
        r'^(NETSNMP_EXPECTED_SHA256\s*=\s*\(\s*\n\s*")[0-9a-f]{64}(")',
        rf"\g<1>{tar_gz_sha256}\2",
    )
    _record(p, c1 or c2)

    # 2. tools/prepare_linux_netsnmp.sh & tools/prepare_macos_netsnmp.sh
    for script_name in ("prepare_linux_netsnmp.sh", "prepare_macos_netsnmp.sh"):
        p = repo_root / "tools" / script_name
        c1 = _replace_or_fail(
            p,
            r'^(NETSNMP_VERSION="\$\{NETSNMP_VERSION:-)[^}]+(\}")',
            rf"\g<1>{new_version}\2",
        )
        c2 = _replace_or_fail(
            p,
            r'^(EXPECTED_SHA256="\$\{EXPECTED_SHA256:-)[0-9a-f]{64}(\}")',
            rf"\g<1>{tar_gz_sha256}\2",
        )
        _record(p, c1 or c2)

    # 3. Formula/ezsnmp.rb
    p = repo_root / "Formula" / "ezsnmp.rb"
    c1 = _replace_or_fail(
        p,
        r'(resource "net-snmp" do\s*\n\s*url "https://github\.com/net-snmp/net-snmp/archive/refs/tags/v)[^"]+(\.tar\.gz"\s*\n\s*sha256 ")[0-9a-f]{64}(")',
        rf"\g<1>{new_version}\g<2>{tar_gz_sha256}\3",
    )
    _record(p, c1)

    # 4. .github/actions/build-wheels/action.yml (.zip SHA-256 for Windows)
    p = repo_root / ".github" / "actions" / "build-wheels" / "action.yml"
    c1 = _replace_or_fail(
        p, r'^(\s*net-snmp-version:\s*")[^"]+(")', rf"\g<1>{new_version}\2"
    )
    c2 = _replace_or_fail(
        p, r'^(\s*net-snmp-sha256:\s*")[0-9a-f]{64}(")', rf"\g<1>{zip_sha256}\2"
    )
    _record(p, c1 or c2)

    # 5. PyPI & TestPyPI workflows (third-party-ref)
    for wf_name in (
        "build_and_publish_to_pypi.yml",
        "build_and_publish_to_test_pypi.yml",
    ):
        p = repo_root / ".github" / "workflows" / wf_name
        c1 = _replace_or_fail(
            p, r"^(\s*third-party-ref:\s*')v[^']+(')", rf"\g<1>v{new_version}\2"
        )
        _record(p, c1)

    # 6. docker/cache/download_build_cache.sh
    p = repo_root / "docker" / "cache" / "download_build_cache.sh"
    c1 = _replace_or_fail(p, r'^(NETSNMP_VERSION=")[^"]+(")', rf"\g<1>{new_version}\2")
    _record(p, c1)

    # 7. docker/*_netsnmp_*/Dockerfile
    escaped_old = re.escape(old_version)
    for dockerfile in sorted((repo_root / "docker").glob("*_netsnmp_*/Dockerfile")):
        c1 = _replace_or_fail(dockerfile, escaped_old, new_version)
        _record(dockerfile, c1)

    # 8. ezsnmp/patches/fetch_net_snmp_versions.sh
    p = repo_root / "ezsnmp" / "patches" / "fetch_net_snmp_versions.sh"
    c1 = _replace_or_fail(
        p, r'^(\s*TAG=")v[^"]+(")', rf"\g<1>v{new_version}\2", count=1
    )
    _record(p, c1)

    # 9. sphinx_docs_build/source/software_requirements.rst
    p = repo_root / "sphinx_docs_build" / "source" / "software_requirements.rst"
    if p.is_file():
        original = p.read_text(encoding="utf-8")
        updated = original.replace(f"``v{old_version}``", f"``v{new_version}``")
        if updated != original:
            p.write_text(updated, encoding="utf-8")
            _record(p, True)

    return changed


def update_submodule_gitlink(repo_root: Path, commit_sha: str) -> bool:
    """Update the third_party/net-snmp gitlink in the git index."""
    proc = subprocess.run(
        ["git", "ls-tree", "HEAD", "third_party/net-snmp"],
        cwd=repo_root,
        capture_output=True,
        text=True,
        check=True,
    )
    if commit_sha in proc.stdout:
        return False
    subprocess.run(
        [
            "git",
            "update-index",
            "--cacheinfo",
            f"160000,{commit_sha},third_party/net-snmp",
        ],
        cwd=repo_root,
        check=True,
    )
    return True


def regenerate_patches(repo_root: Path, track: tuple[int, int]) -> None:
    """Regenerate Net-SNMP patches against the newly pinned tag and clean temp dirs."""
    patches_dir = repo_root / "ezsnmp" / "patches"
    track_str = f"{track[0]}.{track[1]}"
    temp_clone = patches_dir / f"net-snmp-{track_str}"
    if temp_clone.exists():
        shutil.rmtree(temp_clone)
    try:
        subprocess.run(
            ["bash", "do_all_that_stuff.sh", track_str],
            cwd=patches_dir,
            check=True,
        )
    finally:
        if temp_clone.exists():
            shutil.rmtree(temp_clone, ignore_errors=True)


def write_github_output(output_path: Path, values: dict[str, str]) -> None:
    resolved = output_path.resolve()
    with resolved.open("a", encoding="utf-8") as fh:
        for key, val in values.items():
            fh.write(f"{key}={val}\n")


def parse_args(argv: list[str] | None = None) -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description="Check and bump pinned upstream Net-SNMP versions across ezsnmp."
    )
    parser.add_argument(
        "--repo-root",
        type=Path,
        default=REPO_ROOT,
        help="Path to the ezsnmp repository root (default: auto-detected).",
    )
    parser.add_argument(
        "--version",
        default="",
        help="Explicit target Net-SNMP version (e.g. 5.10.rc2 or v5.10.rc2).",
    )
    parser.add_argument(
        "--include-prerelease",
        action="store_true",
        help="Allow prerelease tags even when currently pinned on a stable release.",
    )
    parser.add_argument(
        "--apply",
        action="store_true",
        help="Download archives, verify SHA-256s, and update all repository pins.",
    )
    parser.add_argument(
        "--skip-submodule",
        action="store_true",
        help="Skip updating the third_party/net-snmp gitlink pointer.",
    )
    parser.add_argument(
        "--regenerate-patches",
        action="store_true",
        help="Run ezsnmp/patches/do_all_that_stuff.sh <major.minor> after bumping.",
    )
    parser.add_argument(
        "--github-output",
        action="store_true",
        help="Write workflow outputs to the GITHUB_OUTPUT environment file.",
    )
    parser.add_argument(
        "--json",
        action="store_true",
        help="Print machine-readable JSON summary.",
    )
    return parser.parse_args(argv)


def main(argv: list[str] | None = None) -> int:
    args = parse_args(argv)
    repo_root = args.repo_root.resolve()
    token = os.environ.get("GITHUB_TOKEN") or os.environ.get("GH_TOKEN") or None

    current = detect_current_version(repo_root)
    if args.version:
        target = parse_netsnmp_version(args.version)
        if target is None:
            print(f"ERROR: Invalid --version {args.version!r}", file=sys.stderr)
            return 2
        if target.track != current.track:
            print(
                f"ERROR: Target {target.raw} crosses track {current.track[0]}.{current.track[1]}",
                file=sys.stderr,
            )
            return 2
        update_needed = target != current
    else:
        tags = fetch_upstream_tags(token=token)
        target = select_latest_version(
            current, tags, include_prerelease=args.include_prerelease
        )
        update_needed = target is not None

    summary: dict[str, object] = {
        "current_version": current.raw,
        "target_version": target.raw if target else current.raw,
        "target_tag": target.tag if target else current.tag,
        "update_needed": update_needed,
        "changed_files": [],
    }

    if args.apply and update_needed and target is not None:
        tar_url = (
            f"https://github.com/{UPSTREAM_REPO}/archive/refs/tags/{target.tag}.tar.gz"
        )
        zip_url = (
            f"https://github.com/{UPSTREAM_REPO}/archive/refs/tags/{target.tag}.zip"
        )
        tar_sha256 = compute_url_sha256(tar_url)
        zip_sha256 = compute_url_sha256(zip_url)
        changed = update_all_pins(
            repo_root,
            old_version=current.raw,
            new_version=target.raw,
            tar_gz_sha256=tar_sha256,
            zip_sha256=zip_sha256,
        )
        if not args.skip_submodule:
            commit_sha = resolve_tag_commit_sha(target.tag, token=token)
            if update_submodule_gitlink(repo_root, commit_sha):
                changed.append("third_party/net-snmp")
            summary["submodule_commit_sha"] = commit_sha
        if args.regenerate_patches:
            regenerate_patches(repo_root, current.track)
        summary["tar_gz_sha256"] = tar_sha256
        summary["zip_sha256"] = zip_sha256
        summary["changed_files"] = changed

    if args.github_output:
        github_output_env = os.environ.get("GITHUB_OUTPUT", "").strip()
        if not github_output_env:
            print(
                "ERROR: --github-output was requested but GITHUB_OUTPUT is not set",
                file=sys.stderr,
            )
            return 2
        write_github_output(
            Path(github_output_env),
            {
                "current_version": str(summary["current_version"]),
                "target_version": str(summary["target_version"]),
                "target_tag": str(summary["target_tag"]),
                "update_needed": "true" if update_needed else "false",
            },
        )

    if args.json:
        print(json.dumps(summary, indent=2))
    else:
        if update_needed and target is not None:
            action = "Updated" if args.apply else "Update available"
            print(f"{action}: Net-SNMP {current.raw} -> {target.raw} ({target.tag})")
            if args.apply:
                print(f"  .tar.gz SHA-256: {summary['tar_gz_sha256']}")
                print(f"  .zip    SHA-256: {summary['zip_sha256']}")
                for rel in summary["changed_files"]:  # type: ignore[union-attr]
                    print(f"  - {rel}")
        else:
            print(f"Up to date: Net-SNMP {current.raw} ({current.tag})")

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
