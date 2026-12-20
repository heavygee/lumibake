#!/usr/bin/env python3
"""Phase-fold frame motion of click bakes minus silence bakes around 1 Hz clicks."""
import hashlib
import json
import os
import re
import statistics
import subprocess
import sys
from pathlib import Path

W = Path(os.environ.get("METRONOME_DIR", "/tmp/lumibake-metronome"))
FPS = 30
GW, GH = 64, 36


def frames(path):
    raw = subprocess.run(
        ["ffmpeg", "-v", "error", "-i", str(path), "-vf", f"scale={GW}:{GH}:flags=area,format=gray",
         "-f", "rawvideo", "-"], check=True, capture_output=True).stdout
    n = GW * GH
    return [raw[i:i + n] for i in range(0, len(raw) - n + 1, n)]


def motion(fr):
    out = [0.0]
    for a, b in zip(fr, fr[1:]):
        out.append(sum(abs(x - y) for x, y in zip(a, b)) / len(a))
    return out


def luma(fr):
    return [sum(f) / len(f) for f in fr]


def fold(series):
    """Mean over clicks n=1..58 of series[30n + k] for k in 0..29."""
    res = []
    for k in range(FPS):
        vals = [series[FPS * n + k] for n in range(1, 59) if FPS * n + k < len(series)]
        res.append(sum(vals) / len(vals))
    return res


def score(folded):
    med = statistics.median(folded)
    mad = statistics.median(abs(v - med) for v in folded) or 1e-9
    peak = max(range(FPS), key=lambda k: folded[k])
    onset = next((k for k in range(FPS) if folded[k] > med + 4 * mad), None)
    return {"peak_lag_ms": round(peak * 1000 / FPS), "onset_lag_ms": None if onset is None else round(onset * 1000 / FPS),
            "snr_mad": round((folded[peak] - med) / mad, 1), "peak": round(folded[peak], 3), "median": round(med, 3)}


def vhash(path):
    raw = subprocess.run(["ffmpeg", "-v", "error", "-i", str(path), "-map", "0:v", "-f", "rawvideo", "-"],
                         check=True, capture_output=True).stdout
    return hashlib.sha256(raw).hexdigest()


def logval(path, key):
    m = re.search(rf"{key}=(\S+)", path.read_text())
    return m.group(1) if m else None


names = dict(l.split("|", 1) for l in (W / "presets/index.txt").read_text().splitlines())
report = {"presets": [], "lock_control": {}}
for pid, name in names.items():
    click, sil = W / f"out/{pid}-click.mp4", W / f"out/{pid}-silence.mp4"
    fc, fs = frames(click), frames(sil)
    n = min(len(fc), len(fs))
    mc, ms = motion(fc[:n]), motion(fs[:n])
    lc, ls = luma(fc[:n]), luma(fs[:n])
    diff_m = [a - b for a, b in zip(mc, ms)]
    diff_l = [a - b for a, b in zip(lc, ls)]
    fm = fold(diff_m)
    report["presets"].append({
        "id": pid, "name": name, "frames": n,
        "motion": score(fm), "luma": score(fold(diff_l)),
        "motion_fold": [round(v, 3) for v in fm],
        "silence_identical_to_click": vhash(click) == vhash(sil),
        "deterministic_rerun": vhash(click) == vhash(W / f"out/{pid}-click-rerun.mp4"),
        "drift_frames": logval(W / f"out/{pid}-click.log", "preset_drift_frames"),
    })
    print(pid, name, report["presets"][-1]["motion"], file=sys.stderr)
for lk in ("0", "1"):
    log = W / f"out/pool-lock{lk}.log"
    report["lock_control"][f"lock{lk}"] = {
        "drift_frames": logval(log, "preset_drift_frames"),
        "loop_s": logval(log, "loop"),
    }
(W / "report.json").write_text(json.dumps(report, indent=1))
for p in report["presets"]:
    m = p["motion"]
    print(f'{p["id"]} snr={m["snr_mad"]:>6} peak_ms={m["peak_lag_ms"]:>4} onset_ms={m["onset_lag_ms"]} '
          f'rerun_identical={p["deterministic_rerun"]} drift={p["drift_frames"]} {p["name"]}')
print("lock_control", report["lock_control"])
