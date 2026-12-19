#!/usr/bin/env bash
#
# Fetch the exact curl/libuv sources expected by this project. The dependency
# directories are intentionally ignored by git and are not stored as gitlinks.

set -euo pipefail

CURL_REF="${CURL_REF:-curl-8_21_0}"
LIBUV_REF="${LIBUV_REF:-v1.52.1}"

mkdir -p deps

fetch_if_missing() {
    local directory="$1"
    local repository="$2"
    local ref="$3"

    if [[ -f "${directory}/CMakeLists.txt" ]]; then
        echo "Using existing ${directory}"
        return
    fi

    echo "Fetching ${repository} @ ${ref} into ${directory}"
    rm -rf "${directory}"
    git clone --depth 1 --branch "${ref}" "${repository}" "${directory}"
}

fetch_if_missing \
    "deps/curl" \
    "https://github.com/curl/curl.git" \
    "${CURL_REF}"

fetch_if_missing \
    "deps/libuv" \
    "https://github.com/libuv/libuv.git" \
    "${LIBUV_REF}"
