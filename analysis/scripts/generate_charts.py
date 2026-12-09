#!/usr/bin/env python3
"""Generate all-time SVG charts from analysis/data/ CSV files.

Uses only the Python standard library so it runs anywhere without matplotlib
or third-party packages. Plots ALL historical samples across ALL time from:

* ``analysis/data/integration_test_results_history_overview.csv``
* ``analysis/data/integration_test_results_history_performance_raw.csv``
* ``analysis/data/integration_test_results_history_fd_raw.csv``
* ``analysis/data/integration_test_results_history_multi_process_tests_summary.csv``
* ``analysis/data/integration_test_results_history_multi_thread_tests_summary.csv``

Outputs vector SVG charts under ``analysis/charts/`` suitable for embedding in
GitHub-rendered and Sphinx-built ``.rst`` reports.
"""

from __future__ import annotations

import argparse
import csv
import math
from collections import defaultdict
from datetime import datetime, timezone
from html import escape
from pathlib import Path
from statistics import mean
from typing import Iterable

SCRIPT_DIR = Path(__file__).resolve().parent
ANALYSIS_DIR = SCRIPT_DIR.parent
DATA_DIR = ANALYSIS_DIR / "data"
CHARTS_DIR = ANALYSIS_DIR / "charts"

CSV_OVERVIEW = DATA_DIR / "integration_test_results_history_overview.csv"
CSV_PERF_RAW = DATA_DIR / "integration_test_results_history_performance_raw.csv"
CSV_FD_RAW = DATA_DIR / "integration_test_results_history_fd_raw.csv"
CSV_MP_SUMMARY = (
    DATA_DIR / "integration_test_results_history_multi_process_tests_summary.csv"
)
CSV_MT_SUMMARY = (
    DATA_DIR / "integration_test_results_history_multi_thread_tests_summary.csv"
)

# Colorblind-friendly palette (Okabe-Ito inspired)
WORKER_COLORS = {
    2: "#0072B2",
    4: "#009E73",
    8: "#E69F00",
    16: "#D55E00",
    32: "#CC79A7",
}

OP_COLORS = {
    "Get": "#0072B2",
    "Walk": "#D55E00",
    "Bulkwalk": "#009E73",
}

SESSION_COLORS = {
    "V1": "#0072B2",
    "V2": "#009E73",
    "V3_MD5_DES": "#E69F00",
    "V3_MD5_AES": "#D55E00",
    "V3_SHA_AES": "#CC79A7",
    "V3_MD5_NO_PRIV": "#56B4E9",
    "V3_SHA_NO_PRIV": "#8C564B",
    "DIRECT_API": "#333333",
}


def _read_csv(path: Path) -> list[dict[str, str]]:
    if not path.is_file():
        return []
    with path.open("r", encoding="utf-8", newline="") as fh:
        return list(csv.DictReader(fh))


def _parse_iso(ts: str) -> datetime | None:
    if not ts:
        return None
    try:
        return datetime.fromisoformat(ts.replace("Z", "+00:00"))
    except ValueError:
        return None


def _safe_float(value: str | None) -> float | None:
    if value is None:
        return None
    s = value.strip()
    if not s or s.upper() == "N/A":
        return None
    try:
        return float(s)
    except ValueError:
        return None


def _nice_ticks(max_val: float, count: int = 5) -> list[float]:
    if max_val <= 0:
        return [0.0, 1.0]
    raw_step = max_val / count
    magnitude = 10 ** math.floor(math.log10(raw_step))
    norm = raw_step / magnitude
    if norm <= 1.0:
        step = 1.0 * magnitude
    elif norm <= 2.0:
        step = 2.0 * magnitude
    elif norm <= 5.0:
        step = 5.0 * magnitude
    else:
        step = 10.0 * magnitude
    ticks = []
    cur = 0.0
    while cur < max_val + step * 0.01:
        ticks.append(cur)
        cur += step
        if len(ticks) > 12:
            break
    if ticks[-1] < max_val:
        ticks.append(ticks[-1] + step)
    return ticks


def _fmt_num(val: float) -> str:
    if val == 0:
        return "0"
    if abs(val) >= 100:
        return f"{val:.0f}"
    if abs(val) >= 10:
        return f"{val:.1f}"
    if abs(val) >= 1:
        return f"{val:.2f}"
    return f"{val:.3f}"


def _svg_header(width: int, height: int, title: str, subtitle: str) -> list[str]:
    return [
        f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {width} {height}" '
        f'width="{width}" height="{height}" role="img" aria-label="{escape(title)}">',
        "<style>",
        "  .bg { fill: #ffffff; }",
        "  .panel { fill: #fafbfc; stroke: #d0d7de; stroke-width: 1; }",
        "  .grid { stroke: #e6ebf1; stroke-width: 1; }",
        "  .axis { stroke: #57606a; stroke-width: 1.2; }",
        "  .title { font: 700 18px -apple-system, BlinkMacSystemFont, 'Segoe UI', Helvetica, Arial, sans-serif; fill: #1f2328; }",
        "  .subtitle { font: 400 12px -apple-system, BlinkMacSystemFont, 'Segoe UI', Helvetica, Arial, sans-serif; fill: #57606a; }",
        "  .panel-title { font: 600 14px -apple-system, BlinkMacSystemFont, 'Segoe UI', Helvetica, Arial, sans-serif; fill: #1f2328; }",
        "  .tick { font: 400 11px -apple-system, BlinkMacSystemFont, 'Segoe UI', Helvetica, Arial, sans-serif; fill: #57606a; }",
        "  .axis-label { font: 600 11px -apple-system, BlinkMacSystemFont, 'Segoe UI', Helvetica, Arial, sans-serif; fill: #24292f; }",
        "  .legend { font: 500 11px -apple-system, BlinkMacSystemFont, 'Segoe UI', Helvetica, Arial, sans-serif; fill: #24292f; }",
        "</style>",
        f'<rect class="bg" x="0" y="0" width="{width}" height="{height}" rx="8"/>',
        f'<text class="title" x="28" y="34">{escape(title)}</text>',
        f'<text class="subtitle" x="28" y="54">{escape(subtitle)}</text>',
    ]


def _date_ticks(t_min: float, t_max: float, count: int = 6) -> list[tuple[float, str]]:
    if t_max <= t_min:
        dt = datetime.fromtimestamp(t_min, tz=timezone.utc)
        return [(t_min, dt.strftime("%Y-%m-%d"))]
    span = t_max - t_min
    out = []
    for i in range(count):
        ts = t_min + span * (i / max(count - 1, 1))
        dt = datetime.fromtimestamp(ts, tz=timezone.utc)
        out.append((ts, dt.strftime("%Y-%m-%d")))
    return out


def _render_time_series_perf(
    perf_rows: list[dict[str, str]],
    category: str,
    title: str,
    out_path: Path,
) -> None:
    filtered = [r for r in perf_rows if r.get("category") == category]
    ops = ["Get", "Walk", "Bulkwalk"]
    workers_order = [2, 4, 8, 16, 32]

    parsed_points: dict[str, dict[int, list[tuple[float, float, str]]]] = {
        op: defaultdict(list) for op in ops
    }
    all_ts: list[float] = []
    pr_set: set[str] = set()

    for row in filtered:
        op = (row.get("operation") or "").strip()
        if op not in parsed_points:
            continue
        dt = _parse_iso(row.get("updated_at", ""))
        avg_s = _safe_float(row.get("avg_seconds"))
        try:
            w = int(row.get("workers", ""))
        except ValueError:
            continue
        if dt is None or avg_s is None or w not in WORKER_COLORS:
            continue
        ts = dt.timestamp()
        all_ts.append(ts)
        pr_set.add(f"{row.get('pr_number')}@{row.get('updated_at')}")
        parsed_points[op][w].append((ts, avg_s, row.get("pr_number", "")))

    width = 1040
    panel_h = 220
    gap = 42
    top_y = 92
    height = top_y + len(ops) * panel_h + (len(ops) - 1) * gap + 50

    if not all_ts:
        lines = _svg_header(width, 200, title, "No performance data available.")
        lines.append("</svg>")
        out_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
        return

    t_min, t_max = min(all_ts), max(all_ts)
    if t_max == t_min:
        t_max = t_min + 86400.0
    d_min = datetime.fromtimestamp(t_min, tz=timezone.utc).strftime("%Y-%m-%d")
    d_max = datetime.fromtimestamp(t_max, tz=timezone.utc).strftime("%Y-%m-%d")
    total_pts = sum(len(pts) for op in ops for pts in parsed_points[op].values())

    lines = _svg_header(
        width,
        height,
        title,
        f"All-time samples ({d_min} to {d_max}) · {len(pr_set)} runs · {total_pts:,} data points · Avg execution time (seconds)",
    )

    # Legend row
    lx = 28
    ly = 74
    lines.append(f'<text class="legend" x="{lx}" y="{ly}">Workers:</text>')
    lx += 62
    for w in workers_order:
        col = WORKER_COLORS[w]
        lines.append(
            f'<line x1="{lx}" y1="{ly - 4}" x2="{lx + 18}" y2="{ly - 4}" '
            f'stroke="{col}" stroke-width="2.5"/>'
        )
        lines.append(f'<circle cx="{lx + 9}" cy="{ly - 4}" r="3" fill="{col}"/>')
        lines.append(f'<text class="legend" x="{lx + 24}" y="{ly}">{w}</text>')
        lx += 58

    plot_x = 76
    plot_w = width - plot_x - 28
    dticks = _date_ticks(t_min, t_max, 6)

    for idx, op in enumerate(ops):
        py = top_y + idx * (panel_h + gap)
        lines.append(
            f'<rect class="panel" x="{plot_x}" y="{py}" width="{plot_w}" height="{panel_h}"/>'
        )
        lines.append(
            f'<text class="panel-title" x="{plot_x + 10}" y="{py + 20}">'
            f"{escape(op)} ({sum(len(v) for v in parsed_points[op].values()):,} samples)</text>"
        )

        op_vals = [v for pts in parsed_points[op].values() for _, v, _ in pts]
        y_ticks = _nice_ticks(max(op_vals) if op_vals else 1.0, 4)
        y_max = y_ticks[-1] if y_ticks else 1.0
        inner_top = py + 30
        inner_bottom = py + panel_h - 10
        inner_h = inner_bottom - inner_top

        # Y grid & labels
        for yv in y_ticks:
            yy = inner_bottom - (yv / y_max) * inner_h
            lines.append(
                f'<line class="grid" x1="{plot_x}" y1="{yy:.1f}" '
                f'x2="{plot_x + plot_w}" y2="{yy:.1f}"/>'
            )
            lines.append(
                f'<text class="tick" x="{plot_x - 8}" y="{yy + 4:.1f}" '
                f'text-anchor="end">{_fmt_num(yv)}s</text>'
            )

        # X grid & date labels
        for ts, lbl in dticks:
            xx = plot_x + ((ts - t_min) / (t_max - t_min)) * plot_w
            lines.append(
                f'<line class="grid" x1="{xx:.1f}" y1="{py}" '
                f'x2="{xx:.1f}" y2="{py + panel_h}"/>'
            )
            lines.append(
                f'<text class="tick" x="{xx:.1f}" y="{py + panel_h + 15}" '
                f'text-anchor="middle">{lbl}</text>'
            )

        # Series polylines + points
        for w in workers_order:
            pts = sorted(parsed_points[op][w], key=lambda item: item[0])
            if not pts:
                continue
            col = WORKER_COLORS[w]
            coords = []
            for ts, val, _ in pts:
                xx = plot_x + ((ts - t_min) / (t_max - t_min)) * plot_w
                yy = inner_bottom - (val / y_max) * inner_h
                coords.append((xx, yy))
            poly = " ".join(f"{x:.1f},{y:.1f}" for x, y in coords)
            lines.append(
                f'<polyline fill="none" stroke="{col}" stroke-width="1.6" '
                f'stroke-opacity="0.82" points="{poly}"/>'
            )
            for xx, yy in coords:
                lines.append(
                    f'<circle cx="{xx:.1f}" cy="{yy:.1f}" r="2.2" '
                    f'fill="{col}" fill-opacity="0.78"/>'
                )

    lines.append("</svg>")
    out_path.write_text("\n".join(lines) + "\n", encoding="utf-8")


def _render_scaling_summary(
    mp_rows: list[dict[str, str]],
    mt_rows: list[dict[str, str]],
    out_path: Path,
) -> None:
    width = 1040
    height = 440
    panels = [
        ("Multi Process Tests", mp_rows, 76),
        ("Multi Thread Tests", mt_rows, 560),
    ]
    panel_w = 450
    panel_y = 96
    panel_h = 285
    workers_order = [2, 4, 8, 16, 32]
    ops = ["Get", "Walk", "Bulkwalk"]

    all_avgs: list[float] = []
    for _, rows, _ in panels:
        for r in rows:
            v = _safe_float(r.get("Avg (s)"))
            sd = _safe_float(r.get("StdDev (s)")) or 0.0
            if v is not None:
                all_avgs.append(v + sd)
    y_ticks = _nice_ticks(max(all_avgs) if all_avgs else 1.0, 5)
    y_max = y_ticks[-1] if y_ticks else 1.0

    total_runs = 0
    if mp_rows:
        try:
            total_runs = max(int(r.get("Runs", "0")) for r in mp_rows)
        except ValueError:
            total_runs = 0

    lines = _svg_header(
        width,
        height,
        "Integration Performance Scaling by Worker Count (All-Time Aggregate)",
        f"Mean execution time ± 1 StdDev across up to {total_runs} historical PR runs per configuration",
    )

    lx = 28
    ly = 76
    lines.append(f'<text class="legend" x="{lx}" y="{ly}">Operation:</text>')
    lx += 74
    for op in ops:
        col = OP_COLORS[op]
        lines.append(
            f'<line x1="{lx}" y1="{ly - 4}" x2="{lx + 20}" y2="{ly - 4}" '
            f'stroke="{col}" stroke-width="2.5"/>'
        )
        lines.append(f'<circle cx="{lx + 10}" cy="{ly - 4}" r="3.5" fill="{col}"/>')
        lines.append(f'<text class="legend" x="{lx + 26}" y="{ly}">{op}</text>')
        lx += 95

    inner_top = panel_y + 30
    inner_bottom = panel_y + panel_h - 14
    inner_h = inner_bottom - inner_top

    for title, rows, px in panels:
        lines.append(
            f'<rect class="panel" x="{px}" y="{panel_y}" width="{panel_w}" height="{panel_h}"/>'
        )
        lines.append(
            f'<text class="panel-title" x="{px + 12}" y="{panel_y + 20}">{escape(title)}</text>'
        )

        for yv in y_ticks:
            yy = inner_bottom - (yv / y_max) * inner_h
            lines.append(
                f'<line class="grid" x1="{px}" y1="{yy:.1f}" x2="{px + panel_w}" y2="{yy:.1f}"/>'
            )
            lines.append(
                f'<text class="tick" x="{px - 8}" y="{yy + 4:.1f}" '
                f'text-anchor="end">{_fmt_num(yv)}s</text>'
            )

        x_positions = {
            w: px + 36 + (i / (len(workers_order) - 1)) * (panel_w - 72)
            for i, w in enumerate(workers_order)
        }
        for w, xx in x_positions.items():
            lines.append(
                f'<line class="grid" x1="{xx:.1f}" y1="{panel_y}" '
                f'x2="{xx:.1f}" y2="{panel_y + panel_h}"/>'
            )
            lines.append(
                f'<text class="tick" x="{xx:.1f}" y="{panel_y + panel_h + 16}" '
                f'text-anchor="middle">{w}</text>'
            )
        lines.append(
            f'<text class="axis-label" x="{px + panel_w / 2:.1f}" '
            f'y="{panel_y + panel_h + 36}" text-anchor="middle">Workers</text>'
        )

        by_op: dict[str, list[tuple[int, float, float]]] = defaultdict(list)
        for r in rows:
            op = (r.get("Operation") or "").strip()
            avg_s = _safe_float(r.get("Avg (s)"))
            sd_s = _safe_float(r.get("StdDev (s)")) or 0.0
            try:
                w = int(r.get("Workers", ""))
            except ValueError:
                continue
            if op in OP_COLORS and avg_s is not None and w in x_positions:
                by_op[op].append((w, avg_s, sd_s))

        for op in ops:
            pts = sorted(by_op[op], key=lambda item: item[0])
            if not pts:
                continue
            col = OP_COLORS[op]
            coords = []
            for w, avg_s, sd_s in pts:
                xx = x_positions[w]
                yy = inner_bottom - (avg_s / y_max) * inner_h
                y_hi = inner_bottom - (min(y_max, avg_s + sd_s) / y_max) * inner_h
                y_lo = inner_bottom - (max(0.0, avg_s - sd_s) / y_max) * inner_h
                lines.append(
                    f'<line x1="{xx:.1f}" y1="{y_hi:.1f}" x2="{xx:.1f}" y2="{y_lo:.1f}" '
                    f'stroke="{col}" stroke-width="1.3" stroke-opacity="0.45"/>'
                )
                coords.append((xx, yy))
            poly = " ".join(f"{x:.1f},{y:.1f}" for x, y in coords)
            lines.append(
                f'<polyline fill="none" stroke="{col}" stroke-width="2.4" points="{poly}"/>'
            )
            for xx, yy in coords:
                lines.append(
                    f'<circle cx="{xx:.1f}" cy="{yy:.1f}" r="4" fill="{col}"/>'
                )

    lines.append("</svg>")
    out_path.write_text("\n".join(lines) + "\n", encoding="utf-8")


def _render_fd_over_time(
    overview_rows: list[dict[str, str]],
    fd_rows: list[dict[str, str]],
    out_path: Path,
) -> None:
    width = 1040
    height = 560

    # Panel 1: Avg/Call latency (ms) per session over all time (every PR run)
    by_session_run: dict[str, dict[float, list[float]]] = defaultdict(
        lambda: defaultdict(list)
    )
    all_ts: list[float] = []
    for r in fd_rows:
        dt = _parse_iso(r.get("updated_at", ""))
        avg_call = _safe_float(r.get("avg_per_call_seconds"))
        sess = (r.get("session") or "").strip()
        if dt is None or avg_call is None or not sess:
            continue
        ts = dt.timestamp()
        all_ts.append(ts)
        by_session_run[sess][ts].append(avg_call * 1000.0)  # ms

    # Panel 2: Max numeric FD leak per run over all time + status summary
    leak_by_run: dict[float, float] = {}
    for r in fd_rows:
        dt = _parse_iso(r.get("updated_at", ""))
        lk = _safe_float(r.get("fd_leak_numeric"))
        if dt is None or lk is None:
            continue
        ts = dt.timestamp()
        all_ts.append(ts)
        prev = leak_by_run.get(ts)
        leak_by_run[ts] = lk if prev is None else max(prev, lk)

    if not all_ts:
        lines = _svg_header(
            width, 200, "File Descriptor Tests Over Time", "No FD data."
        )
        lines.append("</svg>")
        out_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
        return

    t_min, t_max = min(all_ts), max(all_ts)
    if t_max == t_min:
        t_max = t_min + 86400.0
    d_min = datetime.fromtimestamp(t_min, tz=timezone.utc).strftime("%Y-%m-%d")
    d_max = datetime.fromtimestamp(t_max, tz=timezone.utc).strftime("%Y-%m-%d")

    lines = _svg_header(
        width,
        height,
        "File Descriptor / Handle Leak & Latency History (All-Time)",
        f"{d_min} to {d_max} · {len(overview_rows)} overview comments · {len(fd_rows):,} FD test rows",
    )

    # Legend for sessions
    sessions_present = [s for s in SESSION_COLORS if s in by_session_run]
    lx = 28
    ly = 74
    for s in sessions_present:
        col = SESSION_COLORS[s]
        lines.append(
            f'<line x1="{lx}" y1="{ly - 4}" x2="{lx + 14}" y2="{ly - 4}" '
            f'stroke="{col}" stroke-width="2.2"/>'
        )
        lines.append(f'<text class="legend" x="{lx + 19}" y="{ly}">{escape(s)}</text>')
        lx += max(66, len(s) * 7 + 28)

    plot_x = 76
    plot_w = width - plot_x - 28
    dticks = _date_ticks(t_min, t_max, 6)

    # Panel 1: Mean Avg/Call latency (ms) by session
    p1_y, p1_h = 90, 210
    lines.append(
        f'<rect class="panel" x="{plot_x}" y="{p1_y}" width="{plot_w}" height="{p1_h}"/>'
    )
    lines.append(
        f'<text class="panel-title" x="{plot_x + 10}" y="{p1_y + 20}">'
        "Mean SNMP Call Latency in FD Suite (ms/call, by Session)</text>"
    )

    p1_vals = [
        mean(vals)
        for sess in sessions_present
        for vals in by_session_run[sess].values()
        if vals
    ]
    y1_ticks = _nice_ticks(max(p1_vals) if p1_vals else 1.0, 4)
    y1_max = y1_ticks[-1] if y1_ticks else 1.0
    i1_top, i1_bot = p1_y + 30, p1_y + p1_h - 10
    i1_h = i1_bot - i1_top

    for yv in y1_ticks:
        yy = i1_bot - (yv / y1_max) * i1_h
        lines.append(
            f'<line class="grid" x1="{plot_x}" y1="{yy:.1f}" x2="{plot_x + plot_w}" y2="{yy:.1f}"/>'
        )
        lines.append(
            f'<text class="tick" x="{plot_x - 8}" y="{yy + 4:.1f}" '
            f'text-anchor="end">{_fmt_num(yv)}ms</text>'
        )
    for ts, lbl in dticks:
        xx = plot_x + ((ts - t_min) / (t_max - t_min)) * plot_w
        lines.append(
            f'<line class="grid" x1="{xx:.1f}" y1="{p1_y}" x2="{xx:.1f}" y2="{p1_y + p1_h}"/>'
        )
        lines.append(
            f'<text class="tick" x="{xx:.1f}" y="{p1_y + p1_h + 15}" text-anchor="middle">{lbl}</text>'
        )

    for s in sessions_present:
        col = SESSION_COLORS[s]
        pts = sorted(
            ((ts, mean(vals)) for ts, vals in by_session_run[s].items() if vals),
            key=lambda item: item[0],
        )
        coords = [
            (
                plot_x + ((ts - t_min) / (t_max - t_min)) * plot_w,
                i1_bot - (val / y1_max) * i1_h,
            )
            for ts, val in pts
        ]
        if coords:
            poly = " ".join(f"{x:.1f},{y:.1f}" for x, y in coords)
            lines.append(
                f'<polyline fill="none" stroke="{col}" stroke-width="1.6" '
                f'stroke-opacity="0.85" points="{poly}"/>'
            )
            for xx, yy in coords:
                lines.append(
                    f'<circle cx="{xx:.1f}" cy="{yy:.1f}" r="2.2" fill="{col}"/>'
                )

    # Panel 2: Max FD/handle leak delta per run
    p2_y, p2_h = 338, 175
    lines.append(
        f'<rect class="panel" x="{plot_x}" y="{p2_y}" width="{plot_w}" height="{p2_h}"/>'
    )
    lines.append(
        f'<text class="panel-title" x="{plot_x + 10}" y="{p2_y + 20}">'
        f"Max Reported FD / Handle Leak Delta per Run ({len(leak_by_run)} runs with numeric FD data)</text>"
    )

    leak_pts = sorted(leak_by_run.items(), key=lambda item: item[0])
    max_leak = max((v for _, v in leak_pts), default=1.0)
    y2_ticks = _nice_ticks(max(max_leak, 1.0), 4)
    y2_max = y2_ticks[-1] if y2_ticks else 1.0
    i2_top, i2_bot = p2_y + 30, p2_y + p2_h - 10
    i2_h = i2_bot - i2_top

    for yv in y2_ticks:
        yy = i2_bot - (yv / y2_max) * i2_h
        lines.append(
            f'<line class="grid" x1="{plot_x}" y1="{yy:.1f}" x2="{plot_x + plot_w}" y2="{yy:.1f}"/>'
        )
        lines.append(
            f'<text class="tick" x="{plot_x - 8}" y="{yy + 4:.1f}" '
            f'text-anchor="end">{_fmt_num(yv)}</text>'
        )
    for ts, lbl in dticks:
        xx = plot_x + ((ts - t_min) / (t_max - t_min)) * plot_w
        lines.append(
            f'<line class="grid" x1="{xx:.1f}" y1="{p2_y}" x2="{xx:.1f}" y2="{p2_y + p2_h}"/>'
        )
        lines.append(
            f'<text class="tick" x="{xx:.1f}" y="{p2_y + p2_h + 15}" text-anchor="middle">{lbl}</text>'
        )

    for ts, lk in leak_pts:
        xx = plot_x + ((ts - t_min) / (t_max - t_min)) * plot_w
        yy = i2_bot - (max(0.0, lk) / y2_max) * i2_h
        col = "#d1242f" if lk > 0 else "#1a7f37"
        lines.append(
            f'<line x1="{xx:.1f}" y1="{i2_bot:.1f}" x2="{xx:.1f}" y2="{yy:.1f}" '
            f'stroke="{col}" stroke-width="2" stroke-opacity="0.75"/>'
        )
        lines.append(f'<circle cx="{xx:.1f}" cy="{yy:.1f}" r="3" fill="{col}"/>')

    lines.append("</svg>")
    out_path.write_text("\n".join(lines) + "\n", encoding="utf-8")


def main(argv: Iterable[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description="Generate all-time SVG charts from analysis/data/*.csv."
    )
    parser.add_argument(
        "--out-dir",
        type=Path,
        default=CHARTS_DIR,
        help=f"Output directory for SVG charts (default: {CHARTS_DIR})",
    )
    args = parser.parse_args(list(argv) if argv is not None else None)
    args.out_dir.mkdir(parents=True, exist_ok=True)

    overview_rows = _read_csv(CSV_OVERVIEW)
    perf_rows = _read_csv(CSV_PERF_RAW)
    fd_rows = _read_csv(CSV_FD_RAW)
    mp_rows = _read_csv(CSV_MP_SUMMARY)
    mt_rows = _read_csv(CSV_MT_SUMMARY)

    charts = [
        (
            args.out_dir / "multi_process_performance_over_time.svg",
            lambda p: _render_time_series_perf(
                perf_rows,
                "Multi Process Tests",
                "Multi-Process Integration Performance Over Time (All Samples)",
                p,
            ),
        ),
        (
            args.out_dir / "multi_thread_performance_over_time.svg",
            lambda p: _render_time_series_perf(
                perf_rows,
                "Multi Thread Tests",
                "Multi-Thread Integration Performance Over Time (All Samples)",
                p,
            ),
        ),
        (
            args.out_dir / "performance_scaling_summary.svg",
            lambda p: _render_scaling_summary(mp_rows, mt_rows, p),
        ),
        (
            args.out_dir / "fd_history_over_time.svg",
            lambda p: _render_fd_over_time(overview_rows, fd_rows, p),
        ),
    ]

    for path, builder in charts:
        builder(path)
        print(f"Generated: {path}")

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
