#!/usr/bin/env bash
# Sync falsification: bake a 1 Hz click track and silence through the same locked preset.
# Analyze with scripts/metronome-analyze.py. GPU host only.
set -euo pipefail
ROOT="$(cd "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/.." && pwd)"
BIN="${ROOT}/bin/lumibake"
W="${METRONOME_DIR:-/tmp/lumibake-metronome}"
SRC="${METRONOME_PRESET_SRC:-/usr/share/projectM/presets/presets_milkdrop}"
COUNT="${METRONOME_PRESETS:-8}"
rm -rf "$W/presets" "$W/out"
mkdir -p "$W/audio" "$W/presets" "$W/out"
cd "$W"

# 80 ms decaying 80 Hz thump plus a 5 ms noise tick at every whole second from 1 s.
CH="if(gte(t,1)*lt(mod(t,1),0.08), 0.9*sin(2*PI*80*t)*exp(-40*mod(t,1)) + 0.5*(2*random(%d)-1)*lt(mod(t,1),0.005), 0)"
# shellcheck disable=SC2059
ffmpeg -y -hide_banner -loglevel error -f lavfi \
  -i "aevalsrc='$(printf "$CH" 0)|$(printf "$CH" 1)':s=44100:d=60" \
  -c:a pcm_s16le audio/click.wav
ffmpeg -y -hide_banner -loglevel error -f lavfi -i "anullsrc=r=44100:cl=stereo" -t 60 -c:a pcm_s16le audio/silence.wav

mapfile -t PICKS < <(find "$SRC" -maxdepth 1 -name '*.milk' -printf '%f\n' | sort |
  python3 -c 'import random,sys; l=[x.rstrip("\n") for x in sys.stdin]; random.Random(20261220).shuffle(l); print("\n".join(l[:int(sys.argv[1])]))' "$COUNT")
i=0
for p in "${PICKS[@]}"; do
  i=$((i + 1))
  d="presets/p$i"
  mkdir -p "$d"
  cp "$SRC/$p" "$d/"
  echo "p$i|$p" >> presets/index.txt
  for a in click silence; do
    LUMIBAKE_PRESET_DIR="$W/$d" PM_SEED=1 "$BIN" "audio/$a.wav" "out/p$i-$a.mp4" 1280 720 > "out/p$i-$a.log" 2>&1
  done
  LUMIBAKE_PRESET_DIR="$W/$d" PM_SEED=1 "$BIN" audio/click.wav "out/p$i-click-rerun.mp4" 1280 720 > "out/p$i-click-rerun.log" 2>&1
done

for lk in 0 1; do
  LUMIBAKE_PRESET_LOCK=$lk PM_SEED=1 "$BIN" audio/click.wav "out/pool-lock$lk.mp4" 1280 720 > "out/pool-lock$lk.log" 2>&1
done
echo "baked ${i} presets into ${W}/out"
