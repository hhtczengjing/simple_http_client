#!/usr/bin/env bash
#
# Generate the first-party line-coverage report after running CTest.
#
# Usage:
#   scripts/coverage.sh [build-dir] [report-dir]
#
# Environment:
#   COVERAGE_MIN_LINES  Fail below this line percentage (default: 90).
#   GCOVR              gcovr executable (default: gcovr).
#   GCOV               Optional gcov-compatible executable.

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

BUILD_DIR="${1:-build-coverage}"
REPORT_DIR="${2:-coverage-report}"
MIN_LINES="${COVERAGE_MIN_LINES:-90}"
GCOVR_BIN="${GCOVR:-gcovr}"

if [[ ! -d "$BUILD_DIR" ]]; then
    echo "Coverage build directory not found: $BUILD_DIR" >&2
    exit 1
fi

mkdir -p "$REPORT_DIR"

GCOV_ARGS=()
if [[ -n "${GCOV:-}" ]]; then
    GCOV_ARGS=(--gcov-executable "$GCOV")
fi

"$GCOVR_BIN" \
    --root . \
    "${GCOV_ARGS[@]+"${GCOV_ARGS[@]}"}" \
    --filter '^src/' \
    --filter '^include/simple_http_client/' \
    --filter '^include_internal/' \
    --filter '^include/internal/' \
    --txt "$REPORT_DIR/coverage.txt" \
    --xml "$REPORT_DIR/coverage.xml" \
    --json-summary "$REPORT_DIR/summary.json" \
    --html-details --output "$REPORT_DIR/index.html" \
    --print-summary \
    --fail-under-line "$MIN_LINES"
