#!/usr/bin/env bash
# Fast-forward lumibake from GitHub and restart the Linux baker if HEAD moved.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"
git fetch origin main
local_sha="$(git rev-parse HEAD)"
remote_sha="$(git rev-parse origin/main)"
if [[ "$local_sha" == "$remote_sha" ]]; then
  echo "baker already at $local_sha"
  exit 0
fi
git checkout main
git pull --ff-only origin main
if [[ -x "$ROOT/scripts/build.sh" ]]; then
  bash "$ROOT/scripts/build.sh" || true
fi
systemctl --user restart lumibake-baker.service
echo "baker updated to $(git rev-parse --short HEAD)"
