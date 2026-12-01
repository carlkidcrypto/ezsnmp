#!/usr/bin/env python3
"""Collect Valgrind PR comment history from GitHub into analysis/ CSVs and RST.

Scans pull request comments posted by ``github-actions[bot]`` containing the
``<!-- ezsnmp-homebrew-valgrind -->`` marker, parses both the updated format
(native leak-check verdict, ``LEAK SUMMARY:`` byte counts, ``ERROR SUMMARY:``,
and raw workflow artifact link) and legacy 5-line ``ERROR SUMMARY:`` comments,
and writes/appends canonical CSVs under ``analysis/data/`` plus an RST report at
``analysis/valgrind_results_history.rst``.
"""

from __future__ import annotations

import argparse
import csv
import json
import os
import re
import sys
from datetime import datetime, timezone
from pathlib import Path
from typing import Any, Iterable
from urllib.parse import urlencode
from urllib.request import Request, urlopen

COMMENT_MARKER = "<!-- ezsnmp-homebrew-valgrind -->"
BOT_AUTHOR = "github-actions[bot]"
API_BASE = "https://api.github.com"

SCRIPT_DIR = Path(__file__).resolve().parent
DATA_DIR = SCRIPT_DIR.parent / "data"
REPORT_RST = SCRIPT_DIR.parent / "valgrind_results_history.rst"

CSV_OVERVIEW = DATA_DIR / "valgrind_results_history_overview.csv"
CSV_RAW = DATA_DIR / "valgrind_results_history_raw.csv"

ROW_RE = re.compile(
    r"^\|\s*(3\.\d+)\s*\|\s*(.+?)\s*\|\s*([a-zA-Z0-9_.-]+)\s*\|$",
    re.MULTILINE,
)
ARTIFACTS_URL_RE = re.compile(
    r"\[Download raw Valgrind logs[^\]]*\]\((https?://[^)\s]+)\)"
)
VERDICT_RE = re.compile(r"native leak check:\s*(PASS|FAIL)", re.IGNORECASE)
DEFINITELY_RE = re.compile(r"definitely\s+lost:\s*([0-9,]+)\s+bytes", re.IGNORECASE)
INDIRECTLY_RE = re.compile(r"indirectly\s+lost:\s*([0-9,]+)\s+bytes", re.IGNORECASE)
POSSIBLY_RE = re.compile(r"possibly\s+lost:\s*([0-9,]+)\s+bytes", re.IGNORECASE)
REACHABLE_RE = re.compile(r"still\s+reachable:\s*([0-9,]+)\s+bytes", re.IGNORECASE)
SUPPRESSED_RE = re.compile(r"suppressed:\s*([0-9,]+)\s+bytes", re.IGNORECASE)
ERROR_SUMMARY_RE = re.compile(
    r"ERROR SUMMARY:\s*([0-9,]+)\s+errors\s+from\s+([0-9,]+)\s+contexts",
    re.IGNORECASE,
)

OVERVIEW_FIELDS = [
    "pr_number",
    "pr_title",
    "pr_url",
    "comment_url",
    "updated_at",
    "artifacts_url",
    "python_rows",
    "leak_summary_rows",
    "overall_verdict",
]

RAW_FIELDS = [
    "pr_number",
    "pr_title",
    "pr_url",
    "comment_url",
    "updated_at",
    "artifacts_url",
    "python_version",
    "os_version",
    "verdict",
    "definitely_lost_bytes",
    "indirectly_lost_bytes",
    "possibly_lost_bytes",
    "still_reachable_bytes",
    "suppressed_bytes",
    "error_summary_errors",
    "error_summary_contexts",
]


def _opt_int(pattern: re.Pattern[str], text: str) -> str:
    match = pattern.search(text)
    return match.group(1).replace(",", "") if match else ""


def parse_valgrind_comment(
    pr: dict[str, Any],
    comment: dict[str, Any],
) -> tuple[dict[str, Any], list[dict[str, Any]]]:
    """Parse a single Homebrew Valgrind bot comment into overview + per-Python rows."""
    body = comment.get("body") or ""
    artifacts_match = ARTIFACTS_URL_RE.search(body)
    artifacts_url = artifacts_match.group(1) if artifacts_match else ""
    updated_at = comment.get("updated_at") or comment.get("created_at") or ""

    rows: list[dict[str, Any]] = []
    verdicts: set[str] = set()
    leak_summary_rows = 0

    for match in ROW_RE.finditer(body):
        py_ver, cell, os_ver = match.group(1), match.group(2), match.group(3)
        verdict_m = VERDICT_RE.search(cell)
        verdict = verdict_m.group(1).upper() if verdict_m else "Unknown"
        verdicts.add(verdict)

        definite = _opt_int(DEFINITELY_RE, cell)
        indirect = _opt_int(INDIRECTLY_RE, cell)
        possible = _opt_int(POSSIBLY_RE, cell)
        reachable = _opt_int(REACHABLE_RE, cell)
        suppressed = _opt_int(SUPPRESSED_RE, cell)
        if definite != "" or indirect != "" or possible != "":
            leak_summary_rows += 1

        err_m = ERROR_SUMMARY_RE.search(cell)
        err_count = err_m.group(1).replace(",", "") if err_m else ""
        err_ctx = err_m.group(2).replace(",", "") if err_m else ""

        rows.append(
            {
                "pr_number": str(pr["number"]),
                "pr_title": pr.get("title", ""),
                "pr_url": pr.get("html_url", ""),
                "comment_url": comment.get("html_url", ""),
                "updated_at": updated_at,
                "artifacts_url": artifacts_url,
                "python_version": py_ver,
                "os_version": os_ver,
                "verdict": verdict,
                "definitely_lost_bytes": definite,
                "indirectly_lost_bytes": indirect,
                "possibly_lost_bytes": possible,
                "still_reachable_bytes": reachable,
                "suppressed_bytes": suppressed,
                "error_summary_errors": err_count,
                "error_summary_contexts": err_ctx,
            }
        )

    if "FAIL" in verdicts:
        overall = "FAIL"
    elif verdicts == {"PASS"}:
        overall = "PASS"
    else:
        overall = "Legacy/Unknown"

    overview = {
        "pr_number": str(pr["number"]),
        "pr_title": pr.get("title", ""),
        "pr_url": pr.get("html_url", ""),
        "comment_url": comment.get("html_url", ""),
        "updated_at": updated_at,
        "artifacts_url": artifacts_url,
        "python_rows": str(len(rows)),
        "leak_summary_rows": str(leak_summary_rows),
        "overall_verdict": overall,
    }
    return overview, rows


def _api_get(token: str, url: str) -> Any:
    req = Request(
        url,
        headers={
            "Accept": "application/vnd.github+json",
            "Authorization": f"Bearer {token}",
            "X-GitHub-Api-Version": "2022-11-28",
            "User-Agent": "ezsnmp-valgrind-history-collector",
        },
    )
    with urlopen(req, timeout=30) as resp:
        return json.loads(resp.read().decode("utf-8"))


def _iter_prs(token: str, repo: str, max_prs: int) -> Iterable[dict[str, Any]]:
    page = 1
    fetched = 0
    while fetched < max_prs:
        per_page = min(100, max_prs - fetched)
        qs = urlencode(
            {
                "state": "all",
                "sort": "updated",
                "direction": "desc",
                "per_page": per_page,
                "page": page,
            }
        )
        batch = _api_get(token, f"{API_BASE}/repos/{repo}/pulls?{qs}")
        if not batch:
            break
        for pr in batch:
            yield pr
            fetched += 1
            if fetched >= max_prs:
                break
        if len(batch) < per_page:
            break
        page += 1


def _load_existing_csv(path: Path) -> list[dict[str, str]]:
    if not path.is_file():
        return []
    with path.open("r", encoding="utf-8", newline="") as handle:
        return list(csv.DictReader(handle))


def _write_csv(path: Path, fieldnames: list[str], rows: list[dict[str, Any]]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("w", encoding="utf-8", newline="") as handle:
        writer = csv.DictWriter(handle, fieldnames=fieldnames)
        writer.writeheader()
        writer.writerows(rows)


def render_rst_report(
    overview_rows: list[dict[str, Any]],
    raw_rows: list[dict[str, Any]],
    generated_at: str,
) -> str:
    """Render a concise Sphinx-compatible RST summary report."""
    lines = [
        "Valgrind Results History",
        "========================",
        "",
        f":Report generated: {generated_at}",
        f":PR comments recorded: {len(overview_rows)}",
        f":Python matrix rows recorded: {len(raw_rows)}",
        "",
        "Recent Valgrind Runs",
        "--------------------",
        "",
        ".. list-table::",
        "   :header-rows: 1",
        "",
        "   * - PR",
        "     - Updated (UTC)",
        "     - Verdict",
        "     - Python Rows",
        "     - Leak Summary Rows",
    ]
    for row in overview_rows[:20]:
        lines.extend(
            [
                f"   * - #{row['pr_number']}",
                f"     - {row['updated_at']}",
                f"     - {row['overall_verdict']}",
                f"     - {row['python_rows']}",
                f"     - {row['leak_summary_rows']}",
            ]
        )
    lines.append("")
    return "\n".join(lines)


def merge_and_save(
    new_overviews: list[dict[str, Any]],
    new_raws: list[dict[str, Any]],
    mode: str,
    overview_csv: Path = CSV_OVERVIEW,
    raw_csv: Path = CSV_RAW,
    report_rst: Path = REPORT_RST,
) -> tuple[int, int]:
    """Deduplicate by (pr_number, updated_at), write CSVs and RST, return added counts."""
    existing_overviews = [] if mode == "full" else _load_existing_csv(overview_csv)
    existing_raws = [] if mode == "full" else _load_existing_csv(raw_csv)

    seen_overview = {(r["pr_number"], r["updated_at"]) for r in existing_overviews}
    added_overviews = [
        r
        for r in new_overviews
        if (r["pr_number"], r["updated_at"]) not in seen_overview
    ]
    merged_overviews = sorted(
        [*existing_overviews, *added_overviews],
        key=lambda r: (r["updated_at"], int(r["pr_number"])),
        reverse=True,
    )

    seen_raw = {
        (r["pr_number"], r["updated_at"], r["python_version"]) for r in existing_raws
    }
    added_raws = [
        r
        for r in new_raws
        if (r["pr_number"], r["updated_at"], r["python_version"]) not in seen_raw
    ]
    merged_raws = sorted(
        [*existing_raws, *added_raws],
        key=lambda r: (r["updated_at"], int(r["pr_number"]), r["python_version"]),
        reverse=True,
    )

    _write_csv(overview_csv, OVERVIEW_FIELDS, merged_overviews)
    _write_csv(raw_csv, RAW_FIELDS, merged_raws)

    generated_at = datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")
    report_rst.write_text(
        render_rst_report(merged_overviews, merged_raws, generated_at),
        encoding="utf-8",
    )
    return len(added_overviews), len(added_raws)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description="Collect Homebrew Valgrind PR comment history into analysis/ CSVs and RST."
    )
    parser.add_argument(
        "--repo",
        default=os.environ.get("GITHUB_REPOSITORY", "carlkidcrypto/ezsnmp"),
        help="GitHub repository in owner/repo format.",
    )
    parser.add_argument(
        "--token",
        default=os.environ.get("GITHUB_TOKEN", ""),
        help="GitHub token (defaults to GITHUB_TOKEN env var).",
    )
    parser.add_argument(
        "--mode",
        choices=("append", "full"),
        default="append",
        help="append (default) deduplicates against existing CSVs; full overwrites.",
    )
    parser.add_argument(
        "--max-prs",
        type=int,
        default=100,
        help="Maximum number of recent PRs to scan (default: 100).",
    )
    args = parser.parse_args(argv)
    if not args.token:
        print("Error: GITHUB_TOKEN or --token is required.", file=sys.stderr)
        return 2

    overviews: list[dict[str, Any]] = []
    raws: list[dict[str, Any]] = []
    for pr in _iter_prs(args.token, args.repo, args.max_prs):
        comments = _api_get(
            args.token,
            f"{API_BASE}/repos/{args.repo}/issues/{pr['number']}/comments?per_page=100",
        )
        for comment in comments:
            user = (comment.get("user") or {}).get("login", "")
            body = comment.get("body") or ""
            if user == BOT_AUTHOR and COMMENT_MARKER in body:
                ov, rows = parse_valgrind_comment(pr, comment)
                overviews.append(ov)
                raws.extend(rows)

    added_ov, added_raw = merge_and_save(overviews, raws, mode=args.mode)
    print(f"Recorded {added_ov} new Valgrind PR comment(s) ({added_raw} Python rows).")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
