#!/usr/bin/env bash
# Configure and build lumibake plus the playlist unit test.
set -euo pipefail
ROOT="$(cd "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/.." && pwd)"
cmake -S "${ROOT}" -B "${ROOT}/build" "$@"
cmake --build "${ROOT}/build" -j"$(nproc)"
ctest --test-dir "${ROOT}/build" --output-on-failure
