---
name: Auto Update Release Notes
concurrency:
  group: ${{ github.workflow }}-${{ github.ref }}
  job-discriminator: ${{ github.run_id }}
  cancel-in-progress: false
on:
  release:
    types: [published]
  workflow_dispatch:
    inputs:
      backfill_all:
        description: 'Backfill release notes for ALL existing releases'
        required: false
        default: 'false'
      additional_context:
        description: 'Optional extra context or instructions to incorporate when generating release notes (e.g. "PyPI link format was fixed in this push")'
        required: false
        default: ''
permissions:
  actions: read
  contents: read
  copilot-requests: write
timeout-minutes: 20
max-ai-credits: 40
model: sonnet
imports:
  - carlkidcrypto/shared-workflows/shared/auto-release-notes-core.md@8547acd05c15c5727e663fb842576fc190030684
---

# Auto Update Release Notes

When a new release is published, generate and update its release notes body on GitHub using commit history, PR references, and grouped themes following the shared auto-release-notes core rules.

## Repository-Specific Details

- If triggered by `workflow_dispatch` with `backfill_all: false` or unset:
  ```bash
  python3 .github/scripts/generate_release_notes.py --latest --publish
  ```
  (Append `--additional-context "<context>"` if `additional_context` input is provided).
- PyPI project URL: `https://pypi.org/project/ezsnmp/<pypi_version>/`
- Full Changelog URL: `https://github.com/carlkidcrypto/ezsnmp/compare/<base_tag>...<current_tag>`

## Goals

- Produce high-signal, human-readable release notes for every tagged release.
- Group commits into themes (Features / Enhancements, Bug Fixes, Runtime / Core Library, Tests, Containers / Packaging, CI / Workflows, Documentation, Dependencies, Chores / Misc), preferring changed-file paths (`ezsnmp/src/`, `ezsnmp/session.py`, `cpp_tests/`, `python_tests/`, `integration_tests/`, `.github/workflows/`) when classifying.
- Reference PR numbers and issue numbers where discoverable from commit messages.
- Include the PyPI install snippet (`pip install ezsnmp==<pypi_version>`) when a PyPI version can be derived from the tag.
- Fully overwrite the release body with the generated notes — no content from the previous body is preserved.
- Skip any release whose body contains the exact marker `<!-- PROTECTED -->` — these are manually curated and must never be touched.
- Do not push commits, open PRs, or modify any files in the repository.
