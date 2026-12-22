#!/usr/bin/env bash
# Push the Win10-built Windows runtime onto Teemo after GitHub main moves.
# Win10 compiles. Teemo has no Visual Studio, so it receives lumibake.exe plus DLLs.
set -euo pipefail

WIN10_HOST="${LUMIBAKE_WIN10_HOST:-heavygee@192.168.86.59}"
WIN10_KEY="${LUMIBAKE_WIN10_KEY:-$HOME/.ssh/id_ed25519_heavygee_desktop}"
TEEMO_HOST="${LUMIBAKE_TEEMO_HOST:-HeavyGee@192.168.86.101}"
WIN10_REPO="${LUMIBAKE_WIN10_REPO:-C:/Users/heavygee/Documents/lumibake-baker/src}"
TEEMO_REPO="${LUMIBAKE_TEEMO_REPO:-C:/Users/HeavyGee/Documents/lumibake-baker/src}"
STAGE="${LUMIBAKE_SYNC_STAGE:-/tmp/lumibake-estate-runtime}"

ssh_win10() {
  ssh -o BatchMode=yes -o ConnectTimeout=12 -i "$WIN10_KEY" "$WIN10_HOST" "$@"
}
ssh_teemo() {
  ssh -o BatchMode=yes -o ConnectTimeout=12 "$TEEMO_HOST" "$@"
}

echo "updating Win10 baker from GitHub"
ssh_win10 "powershell.exe -NoProfile -ExecutionPolicy Bypass -File ${WIN10_REPO}/scripts/update-baker-from-github.ps1 -RepoRoot ${WIN10_REPO}"

rm -rf "$STAGE"
mkdir -p "$STAGE"
# Windows OpenSSH SFTP copies have truncated at 204800 bytes on this estate.
# Legacy SCP (-O) carried the full lumibake.exe, DLL, and ffmpeg payloads.
scp -O -o BatchMode=yes -o ConnectTimeout=12 -i "$WIN10_KEY" \
  "${WIN10_HOST}:${WIN10_REPO}/build/Release/lumibake.exe" \
  "$STAGE/lumibake.exe"
scp -O -o BatchMode=yes -o ConnectTimeout=12 -i "$WIN10_KEY" \
  "${WIN10_HOST}:${WIN10_REPO}/build/Release/*.dll" \
  "$STAGE/" || true

echo "updating Teemo scripts from GitHub"
ssh_teemo "powershell.exe -NoProfile -ExecutionPolicy Bypass -File ${TEEMO_REPO}/scripts/update-baker-from-github.ps1 -RepoRoot ${TEEMO_REPO}"

scp -O -o BatchMode=yes -o ConnectTimeout=12 \
  "$STAGE/lumibake.exe" \
  "${TEEMO_HOST}:${TEEMO_REPO}/build/Release/lumibake.exe"
if ls "$STAGE"/*.dll >/dev/null 2>&1; then
  scp -O -o BatchMode=yes -o ConnectTimeout=12 \
    "$STAGE"/*.dll \
    "${TEEMO_HOST}:${TEEMO_REPO}/build/Release/"
fi

ssh_teemo "powershell.exe -NoProfile -WindowStyle Hidden -Command \"Restart-Service -Name LumibakeBaker -Force\""
echo "estate bakers synced from Win10 runtime"
