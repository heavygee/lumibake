#!/usr/bin/env bash
# Push the Windows runtime from the machine that compiles it onto a machine that
# cannot, after GitHub main moves.
#
# Which machines is local configuration, never committed. Put these in
# ~/.config/lumibake/sync-bakers.env (or point LUMIBAKE_SYNC_CONFIG elsewhere):
#   LUMIBAKE_BUILD_HOST=user@build-host     LUMIBAKE_BUILD_KEY=/path/to/ssh/key
#   LUMIBAKE_BUILD_REPO=C:/path/to/lumibake
#   LUMIBAKE_RUNTIME_HOST=user@runtime-host LUMIBAKE_RUNTIME_REPO=C:/path/to/lumibake
set -euo pipefail

CONFIG="${LUMIBAKE_SYNC_CONFIG:-${XDG_CONFIG_HOME:-$HOME/.config}/lumibake/sync-bakers.env}"
# shellcheck source=/dev/null
if [[ -f "$CONFIG" ]]; then . "$CONFIG"; fi

BUILD_HOST="${LUMIBAKE_BUILD_HOST:?set it in $CONFIG}"
BUILD_KEY="${LUMIBAKE_BUILD_KEY:?set it in $CONFIG}"
RUNTIME_HOST="${LUMIBAKE_RUNTIME_HOST:?set it in $CONFIG}"
BUILD_REPO="${LUMIBAKE_BUILD_REPO:?set it in $CONFIG}"
RUNTIME_REPO="${LUMIBAKE_RUNTIME_REPO:?set it in $CONFIG}"
STAGE="${LUMIBAKE_SYNC_STAGE:-/tmp/lumibake-baker-runtime}"

ssh_build() {
  ssh -o BatchMode=yes -o ConnectTimeout=12 -i "$BUILD_KEY" "$BUILD_HOST" "$@"
}
ssh_runtime() {
  ssh -o BatchMode=yes -o ConnectTimeout=12 "$RUNTIME_HOST" "$@"
}

echo "updating the build host from GitHub"
ssh_build "powershell.exe -NoProfile -ExecutionPolicy Bypass -File ${BUILD_REPO}/scripts/update-baker-from-github.ps1 -RepoRoot ${BUILD_REPO}"

rm -rf "$STAGE"
mkdir -p "$STAGE"
# Windows OpenSSH SFTP copies have truncated at 204800 bytes.
# Legacy SCP (-O) carried the full lumibake.exe, DLL, and ffmpeg payloads.
scp -O -o BatchMode=yes -o ConnectTimeout=12 -i "$BUILD_KEY" \
  "${BUILD_HOST}:${BUILD_REPO}/build/Release/lumibake.exe" \
  "$STAGE/lumibake.exe"
scp -O -o BatchMode=yes -o ConnectTimeout=12 -i "$BUILD_KEY" \
  "${BUILD_HOST}:${BUILD_REPO}/build/Release/*.dll" \
  "$STAGE/" || true

echo "updating runtime host scripts from GitHub"
ssh_runtime "powershell.exe -NoProfile -ExecutionPolicy Bypass -File ${RUNTIME_REPO}/scripts/update-baker-from-github.ps1 -RepoRoot ${RUNTIME_REPO}"

scp -O -o BatchMode=yes -o ConnectTimeout=12 \
  "$STAGE/lumibake.exe" \
  "${RUNTIME_HOST}:${RUNTIME_REPO}/build/Release/lumibake.exe"
if ls "$STAGE"/*.dll >/dev/null 2>&1; then
  scp -O -o BatchMode=yes -o ConnectTimeout=12 \
    "$STAGE"/*.dll \
    "${RUNTIME_HOST}:${RUNTIME_REPO}/build/Release/"
fi

ssh_runtime "powershell.exe -NoProfile -WindowStyle Hidden -Command \"Restart-Service -Name LumibakeBaker -Force\""
echo "bakers synced from the build host"
