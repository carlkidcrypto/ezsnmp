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
  - carlkidcrypto/shared-workflows/shared/docs-continuous-improvement-core.md@8547acd05c15c5727e663fb842576fc190030684
  - carlkidcrypto/shared-workflows/shared/pr-preflight-checklist.md@8547acd05c15c5727e663fb842576fc190030684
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