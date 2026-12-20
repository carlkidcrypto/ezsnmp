---
# Shared import: core configuration and prompt instructions for python_version_watcher.md workflows.
permissions:
  actions: read
  contents: read
  copilot-requests: write
safe-outputs:
  noop:
    report-as-issue: true
  create-pull-request:
    title-prefix: "[python-version] "
    labels: [automated-pr]
    draft: true
    preserve-branch-name: true
    if-no-changes: "ignore"
    protected-files: allowed
timeout-minutes: 15
max-ai-credits: 25
model: sonnet
engine:
  id: copilot
network:
  allowed:
    - defaults
    - devguide.python.org
tools:
  edit:
  bash: true
---

## Python Version Watcher Core Workflow

Monitor `https://devguide.python.org/versions/` for changes to actively supported Python versions (`bugfix`, `security`, or `prerelease`) versus `end-of-life`:

1. Fetch and parse the active/EOL Python versions table:
   ```bash
   mkdir -p /tmp/gh-aw/agent
   curl -fsSL https://devguide.python.org/versions/ -o /tmp/gh-aw/agent/pyversions.html
   ```
2. Compare active versions against the repository's package metadata (`setup.cfg` / `pyproject.toml` `python_requires`, `[tool.black]` / `[tool:black]` `target-version`, and PyPI classifiers) and CI workflow `python-version` matrices.
3. Update only the affected metadata and CI matrix files cleanly, keeping Sphinx workflows on Python 3.14+ where required.
4. Open a single draft PR (`create-pull-request`) summarizing the active/EOL version changes and validation results; if supported versions already match, call `noop` without modifying files.
