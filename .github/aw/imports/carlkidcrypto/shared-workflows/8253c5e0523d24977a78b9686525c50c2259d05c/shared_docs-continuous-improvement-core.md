---
# Shared import: core configuration and prompt instructions for docs_continuous_improvement.md workflows.
permissions:
  copilot-requests: write
  actions: read
  contents: read
safe-outputs:
  noop:
    report-as-issue: true
  create-pull-request:
    title-prefix: "[docs-improvement] "
    labels: [documentation, automated-pr]
    draft: true
    preserve-branch-name: true
    if-no-changes: "ignore"
timeout-minutes: 15
max-ai-credits: 25
model: sonnet
engine:
  id: copilot
---

## Documentation Continuous Improvement Core Rules

- **Single-Target Scope**: Limit each run to at most 1–2 documentation files or 1 module's docstrings (1–3 focused improvements maximum). Never attempt a repository-wide rewrite in a single run.
- **Objective Stopping Rubric (`P0`/`P1` Only)**: Only open a PR for objective defects (`P0`: broken links/commands, factual contradictions, RST/Sphinx `-W`/`audit_docs.py` errors, SRS lines `> 80` chars) or concrete coverage/drift gaps (`P1`: stale versions/flags vs. manifests, undocumented public APIs/CLI options/env vars). Do **not** open PRs solely for subjective prose rewording or cosmetic tweaks (`P2`/`P3`); if no `P0`/`P1` items exist, emit `noop`.
- **Bounded File Reads**: Files larger than 20 KB must **not** be read in full; use targeted `grep`, `head`, `tail`, or line-range reads.
- **Turn Budget**: Complete inspection and edits within 10–12 turns. If no clear improvements are found, emit `noop` without modifying files.
- **Constraints**:
  - Do not change runtime logic or public API signatures; documentation and docstring edits only.
  - Do not modify generated build artifacts.
  - Run `audit_docs.py` (from `.github/scripts/audit_docs.py` if present, or fetched from `https://raw.githubusercontent.com/carlkidcrypto/shared-workflows/main/scripts/audit_docs.py`) before finalizing edits.
