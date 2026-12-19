#!/usr/bin/env bash
# Local OWASP SAST gate. Mirrors the CI owasp-sast job.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

SEMGREP_IMAGE="${SEMGREP_IMAGE:-semgrep/semgrep:1.122.0}"
CONFIG=(
  --config p/owasp-top-ten
  --config p/secrets
  --config security/semgrep/
)

if [[ "${1:-}" == "--self-test" ]]; then
  if ! grep -q 'popen' src/pm_nvenc_gl.cpp; then
    echo "self-test: expected popen call site missing" >&2
    exit 1
  fi
  echo "OWASP self-test: OK"
  exit 0
fi

if command -v docker >/dev/null 2>&1 && docker info >/dev/null 2>&1; then
  docker run --rm -v "$ROOT:/src" -w /src "$SEMGREP_IMAGE" \
    semgrep scan "${CONFIG[@]}" --metrics=off --error /src
else
  semgrep scan "${CONFIG[@]}" --metrics=off --error .
fi
echo "OWASP SAST gate: OK"
