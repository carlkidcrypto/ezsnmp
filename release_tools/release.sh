#!/usr/bin/env bash
# Thin consumer shim delegating version bumps to carlkidcrypto/shared-workflows/scripts/bump_version.py.
# Configured per repository via release_tools/release_config.json.
set -euo pipefail

SHARED_WORKFLOWS_SHA="${SHARED_WORKFLOWS_SHA:-a4fd4c862d701ebca58944ad31ec99267c5dcda1}"
REPO_ROOT=$(git rev-parse --show-toplevel)
PARENT_DIR=$(dirname "$REPO_ROOT")

find_engine() {
    if [[ -n "${SHARED_WORKFLOWS_DIR:-}" && -f "${SHARED_WORKFLOWS_DIR}/scripts/bump_version.py" ]]; then
        printf '%s\n' "${SHARED_WORKFLOWS_DIR}/scripts/bump_version.py"
        return 0
    fi
    if [[ -f "${PARENT_DIR}/shared-workflows/scripts/bump_version.py" ]]; then
        printf '%s\n' "${PARENT_DIR}/shared-workflows/scripts/bump_version.py"
        return 0
    fi
    return 1
}

run_post_verify() {
    local has_verify=false
    for arg in "$@"; do
        if [[ "$arg" == "--verify" ]]; then
            has_verify=true
            break
        fi
    done
    if [[ "$has_verify" != "true" ]]; then
        return 0
    fi
    if [[ -x "${REPO_ROOT}/release_tools/post_verify.sh" ]]; then
        for venv in python3.14.venv python3.13.venv python3.12.venv .venv; do
            if [[ -d "${REPO_ROOT}/${venv}/bin" ]]; then
                export PATH="${REPO_ROOT}/${venv}/bin:${PATH}"
                break
            fi
        done
        "${REPO_ROOT}/release_tools/post_verify.sh"
    fi
}

if ENGINE=$(find_engine); then
    python3 "$ENGINE" --repo-root "$REPO_ROOT" "$@"
    run_post_verify "$@"
    exit 0
fi

TMP_ENGINE=$(mktemp "${TMPDIR:-/tmp}/bump_version.XXXXXX.py")
trap 'rm -f "$TMP_ENGINE"' EXIT
curl --proto '=https' --tlsv1.2 -fsSL \
    "https://raw.githubusercontent.com/carlkidcrypto/shared-workflows/${SHARED_WORKFLOWS_SHA}/scripts/bump_version.py" \
    -o "$TMP_ENGINE"
python3 "$TMP_ENGINE" --repo-root "$REPO_ROOT" "$@"
run_post_verify "$@"
