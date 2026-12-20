#!/usr/bin/env bash
# Local OWASP SAST gate. Mirrors the CI owasp-sast job.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

SEMGREP_IMAGE="${SEMGREP_IMAGE:-semgrep/semgrep:1.122.0}"
CONFIG=(
  --config p/owasp-top-ten
  --config p/python
  --config p/secrets
  --config security/semgrep/
)

run_semgrep() {
  if command -v docker >/dev/null 2>&1 && docker info >/dev/null 2>&1; then
    local gitdir
    gitdir="$(git rev-parse --path-format=absolute --git-common-dir)"
    docker run --rm \
      -v "$ROOT:/src" \
      -v "$gitdir:$gitdir:ro" \
      -w /src "$SEMGREP_IMAGE" \
      semgrep scan "$@"
  else
    semgrep scan "$@"
  fi
}

if [[ "${1:-}" == "--self-test" ]]; then
  scratch="$ROOT/.cache/owasp-self-test"
  rm -rf "$scratch"
  mkdir -p "$scratch/scripts" "$scratch/security/semgrep"
  cp security/semgrep/lumibake.yml "$scratch/security/semgrep/"
  # Restore the real suffix only in the scratch copy so CodeQL never sees a live fixture.
  printf '%s\n' '#!/bin/bash' 'eval $ARGS' > "$scratch/scripts/bad.sh"
  set +e
  if command -v docker >/dev/null 2>&1 && docker info >/dev/null 2>&1; then
    run_semgrep --config security/semgrep/ --error --metrics off --quiet /src/.cache/owasp-self-test/scripts/bad.sh
    rc=$?
  else
    run_semgrep --config security/semgrep/ --error --metrics off --quiet "$scratch/scripts/bad.sh"
    rc=$?
  fi
  set -e
  rm -rf "$scratch"
  if [[ "$rc" -eq 0 ]]; then
    echo "self-test: lumibake-no-eval matched nothing" >&2
    exit 1
  fi
  echo "OWASP self-test: OK"
  exit 0
fi

if command -v docker >/dev/null 2>&1 && docker info >/dev/null 2>&1; then
  run_semgrep "${CONFIG[@]}" --metrics=off --error /src
else
  run_semgrep "${CONFIG[@]}" --metrics=off --error .
fi
echo "OWASP SAST gate: OK"
