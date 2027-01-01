---
name: Docs Continuous Improvement
on:
  workflow_dispatch:
  schedule: every 3 days
  skip-if-match:
    query: 'is:pr is:open head:automation/docs-continuous-improvement label:documentation label:automated-pr'
permissions:
  copilot-requests: write
  actions: read
  contents: read
timeout-minutes: 15
max-ai-credits: 25
model: sonnet
imports:
  - carlkidcrypto/shared-workflows/shared/docs-continuous-improvement-core.md@f28e00b87100cb559f0d890f66eeca8c5e347b1c
  - carlkidcrypto/shared-workflows/shared/pr-preflight-checklist.md@f28e00b87100cb559f0d890f66eeca8c5e347b1c
tools:
  github: false
  edit:
  bash: true
steps:
  - name: Pre-fetch and run docs audit
    run: |
      mkdir -p /tmp/gh-aw/agent
      if [ -f ".github/scripts/audit_docs.py" ]; then
        cp .github/scripts/audit_docs.py /tmp/gh-aw/agent/audit_docs.py
      else
        curl -fsSL --retry 5 --retry-delay 2 --retry-all-errors \
          "https://raw.githubusercontent.com/carlkidcrypto/shared-workflows/main/scripts/audit_docs.py" \
          -o /tmp/gh-aw/agent/audit_docs.py
      fi
      python3 /tmp/gh-aw/agent/audit_docs.py > /tmp/gh-aw/agent/docs_audit.txt 2>&1 || true
---

# Documentation Continuous Improvement

Review and improve repository documentation gradually over time following the shared documentation continuous improvement core rules.

## Scope

Audit and improve:

- `README.rst`
- `docs/**`
- `HOWTOAI.rst`
- inline docstrings in Python files under `ezsnmp/**`
- comments/doc text in interface/docs-related files where clearly incorrect or missing

## Goals

- Fix typos, grammar, and broken wording
- Fix inaccurate or misleading statements
- Improve clarity where current text could cause user confusion
- Add or correct missing/incorrect Python docstrings for public functions/classes
- Keep edits small and focused each run (no massive rewrites)

## Pre-Computed Audit

- Read `/tmp/gh-aw/agent/docs_audit.txt` first (generated before the agent started) instead of curling external scripts.
- Re-run `python3 /tmp/gh-aw/agent/audit_docs.py` locally after edits to verify zero regressions.
