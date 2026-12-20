#!/usr/bin/env bash
#
# Fetch the exact curl/libuv sources expected by this project. The dependency
# directories are intentionally ignored by git and are not stored as gitlinks.

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(cd "${SCRIPT_DIR}/.." && pwd)"
cd "${PROJECT_ROOT}"

CURL_REF="${CURL_REF:-curl-8_21_0}"
LIBUV_REF="${LIBUV_REF:-v1.52.1}"

mkdir -p deps

fetch_if_missing() {
    local directory="$1"
    local repository="$2"
    local ref="$3"

    if [[ -f "${directory}/CMakeLists.txt" ]]; then
        local current_ref="unknown"
        if [[ -d "${directory}/.git" ]]; then
            current_ref="$(git -C "${directory}" describe --tags --always --dirty 2>/dev/null || echo unknown)"
        fi
        echo "Using existing ${directory} (${current_ref})"
        echo "  Expected ref: ${ref}; existing checkouts are not modified automatically."
        return
    fi

    if [[ -e "${directory}" ]]; then
        echo "Error: ${directory} exists but is not a curl/libuv source tree." >&2
        echo "Inspect it and remove or rename it manually, then rerun this script." >&2
        exit 1
    fi

    echo "Fetching ${repository} @ ${ref} into ${directory}"
    git clone --depth 1 --branch "${ref}" "${repository}" "${directory}"
    git -C "${directory}" rev-parse HEAD
}

fetch_if_missing \
    "deps/curl" \
    "https://github.com/curl/curl.git" \
    "${CURL_REF}"

fetch_if_missing \
    "deps/libuv" \
    "https://github.com/libuv/libuv.git" \
    "${LIBUV_REF}"
