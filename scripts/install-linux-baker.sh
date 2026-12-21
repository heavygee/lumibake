#!/usr/bin/env bash
# Install the lumibake LAN baker as a systemd user or system service.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
PORT="${LUMIBAKE_BAKE_PORT:-8766}"
HOST="${LUMIBAKE_BAKE_HOST:-0.0.0.0}"
TOKEN="${LUMIBAKE_BAKE_TOKEN:-}"
BIN="${LUMIBAKE_BIN:-$ROOT/bin/lumibake}"
WORKDIR="${LUMIBAKE_BAKE_WORKDIR:-/tmp/lumibake-listen}"
UNIT_DIR="${XDG_CONFIG_HOME:-$HOME/.config}/systemd/user"
mkdir -p "$UNIT_DIR" "$WORKDIR"
if [[ -z "$TOKEN" ]]; then
  echo "LUMIBAKE_BAKE_TOKEN is required" >&2
  exit 1
fi
if [[ ! -x "$BIN" ]]; then
  echo "lumibake binary missing: $BIN" >&2
  exit 1
fi
ENV_FILE="$HOME/.config/lumibake-baker.env"
umask 077
cat > "$ENV_FILE" <<EOF
LUMIBAKE_BAKE_TOKEN=$TOKEN
LUMIBAKE_BAKE_HOST=$HOST
LUMIBAKE_BAKE_PORT=$PORT
LUMIBAKE_BIN=$BIN
LUMIBAKE_BAKE_WORKDIR=$WORKDIR
EOF
cat > "$UNIT_DIR/lumibake-baker.service" <<EOF
[Unit]
Description=lumibake LAN baker
After=network-online.target

[Service]
EnvironmentFile=$ENV_FILE
ExecStart=/usr/bin/python3 $ROOT/scripts/bake-server.py
Restart=on-failure
RestartSec=3

[Install]
WantedBy=default.target
EOF
cat > "$UNIT_DIR/lumibake-baker-update.service" <<EOF
[Unit]
Description=Update lumibake baker from GitHub

[Service]
Type=oneshot
WorkingDirectory=$ROOT
ExecStart=/bin/bash $ROOT/scripts/update-baker-from-github.sh
EOF
cat > "$UNIT_DIR/lumibake-baker-update.timer" <<EOF
[Unit]
Description=Poll GitHub for lumibake baker updates

[Timer]
OnBootSec=2min
OnUnitActiveSec=15min
Persistent=true

[Install]
WantedBy=timers.target
EOF
systemctl --user daemon-reload
systemctl --user enable --now lumibake-baker.service lumibake-baker-update.timer
echo "lumibake baker installed on port $PORT"
