"""Unit tests for analysis/scripts/collect_valgrind_history.py."""

from __future__ import annotations

import importlib.util
from pathlib import Path

MODULE_PATH = (
    Path(__file__).resolve().parents[1]
    / "analysis"
    / "scripts"
    / "collect_valgrind_history.py"
)
SPEC = importlib.util.spec_from_file_location("collect_valgrind_history", MODULE_PATH)
assert SPEC is not None and SPEC.loader is not None
mod = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(mod)


def test_parse_valgrind_comment_with_leak_summary_verdict_and_artifacts() -> None:
    pr = {
        "number": 1560,
        "title": "chore(release): v2026.11.28",
        "html_url": "https://github.com/carlkidcrypto/ezsnmp/pull/1560",
    }
    comment = {
        "html_url": "https://github.com/carlkidcrypto/ezsnmp/pull/1560#issuecomment-1",
        "updated_at": "2026-11-28T20:00:00Z",
        "body": """## Valgrind (Homebrew) 🔍
<!-- ezsnmp-homebrew-valgrind -->
<details>
<summary>📊 Valgrind Results (click to expand)</summary>

📥 [Download raw Valgrind logs (workflow artifacts)](https://github.com/carlkidcrypto/ezsnmp/actions/runs/46212020276#artifacts)

| Python Version  | Results         | OS Version    |
| --------------- | --------------- | ------------- |
| 3.11            | ```sh Valgrind ezsnmp/Net-SNMP native leak check: PASS (0 matching leak blocks across 1 file(s)) ==32718== LEAK SUMMARY: ==32718==    definitely lost: 0 bytes in 0 blocks ==32718==    indirectly lost: 0 bytes in 0 blocks ==32718==      possibly lost: 6,990,933 bytes in 55,777 blocks ==32718==    still reachable: 406,975 bytes in 3,031 blocks ==32718==         suppressed: 283,495 bytes in 386 blocks ==32718== ERROR SUMMARY: 5785 errors from 5785 contexts (suppressed: 0 from 0) ```   | ubuntu-latest |
| 3.12            | ```sh Valgrind ezsnmp/Net-SNMP native leak check: PASS (0 matching leak blocks across 1 file(s)) ==32875== LEAK SUMMARY: ==32875==    definitely lost: 1,253,709 bytes in 23,648 blocks ==32875==    indirectly lost: 0 bytes in 0 blocks ==32875==      possibly lost: 3,970,753 bytes in 34,300 blocks ==32875==    still reachable: 220,852 bytes in 1,324 blocks ==32875==         suppressed: 281,965 bytes in 384 blocks ==32875== ERROR SUMMARY: 6531 errors from 6531 contexts (suppressed: 0 from 0) ```   | ubuntu-latest |

</details>
""",
    }

    overview, rows = mod.parse_valgrind_comment(pr, comment)
    assert overview["overall_verdict"] == "PASS"
    assert overview["python_rows"] == "2"
    assert overview["leak_summary_rows"] == "2"
    assert (
        overview["artifacts_url"]
        == "https://github.com/carlkidcrypto/ezsnmp/actions/runs/46212020276#artifacts"
    )
    assert len(rows) == 2
    assert rows[0]["python_version"] == "3.11"
    assert rows[0]["definitely_lost_bytes"] == "0"
    assert rows[0]["error_summary_errors"] == "5785"
    assert rows[1]["python_version"] == "3.12"
    assert rows[1]["definitely_lost_bytes"] == "1253709"
    assert rows[1]["possibly_lost_bytes"] == "3970753"


def test_parse_legacy_valgrind_comment_and_merge_deduplication(tmp_path: Path) -> None:
    pr = {
        "number": 1553,
        "title": "chore(ci): bump shared-workflows",
        "html_url": "https://github.com/carlkidcrypto/ezsnmp/pull/1553",
    }
    legacy_comment = {
        "html_url": "https://github.com/carlkidcrypto/ezsnmp/pull/1553#issuecomment-2",
        "updated_at": "2026-11-27T12:00:00Z",
        "body": """## Valgrind (Homebrew) 🔍
<!-- ezsnmp-homebrew-valgrind -->
| Python Version | Results | OS Version |
| --- | --- | --- |
| 3.15 | ```sh ==5967== ERROR SUMMARY: 192 errors from 192 contexts (suppressed: 0 from 0) ``` | ubuntu-latest |
""",
    }
    ov, rows = mod.parse_valgrind_comment(pr, legacy_comment)
    assert ov["overall_verdict"] == "Legacy/Unknown"
    assert ov["leak_summary_rows"] == "0"
    assert rows[0]["definitely_lost_bytes"] == ""
    assert rows[0]["error_summary_errors"] == "192"

    ov_csv = tmp_path / "overview.csv"
    raw_csv = tmp_path / "raw.csv"
    rst_out = tmp_path / "report.rst"

    added1 = mod.merge_and_save([ov], rows, "append", ov_csv, raw_csv, rst_out)
    assert added1 == (1, 1)
    assert "Valgrind Results History" in rst_out.read_text(encoding="utf-8")

    # Second append with identical (pr_number, updated_at) deduplicates cleanly
    added2 = mod.merge_and_save([ov], rows, "append", ov_csv, raw_csv, rst_out)
    assert added2 == (0, 0)
