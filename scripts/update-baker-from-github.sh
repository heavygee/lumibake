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
# Never restart mid-bake: try again at the next poll.
PORT="$(sed -n 's/^LUMIBAKE_BAKE_PORT=//p' "$HOME/.config/lumibake-baker.env" 2>/dev/null || true)"
code="$(curl -s -o /dev/null -w '%{http_code}' -X POST -m 5 "http://127.0.0.1:${PORT:-8766}/drain" || true)"
if [[ "$code" == "409" ]]; then
  echo "baker busy; updating later"
  exit 0
fi
git checkout main
git pull --ff-only origin main
if [[ -x "$ROOT/scripts/build.sh" ]]; then
  bash "$ROOT/scripts/build.sh" || true
fi
systemctl --user restart lumibake-baker.service
echo "baker updated to $(git rev-parse --short HEAD)"
