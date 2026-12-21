# lumibake

[![CI](https://github.com/heavygee/lumibake/actions/workflows/ci.yml/badge.svg)](https://github.com/heavygee/lumibake/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)
[![Docs](https://img.shields.io/badge/docs-github.io-blue)](https://heavygee.github.io/lumibake/)

Audio in, baked MilkDrop visuals out. lumibake renders projectM presets on an NVIDIA GPU and writes a 720p H.264/AAC MP4 with optional MTV-style track HUD.

The name is the job: bake the light from the track, faster than realtime.

Contributing · [Security](SECURITY.md) · [Support](SUPPORT.md) · [Docs](https://heavygee.github.io/lumibake/) · [Changelog](CHANGELOG.md)

## Why this exists

Live MilkDrop follows the wall clock. Screen recording that clock drops frames and cannot lock a mix to an exact duration. lumibake drives projectM from a fake clock, feeds each video frame the matching PCM, and encodes from the OpenGL texture with NVENC.

## SOTA

| Tool | What it does | Gap versus lumibake |
| --- | --- | --- |
| [gst-projectm](https://github.com/projectM-visualizer/gst-projectm) | Official GStreamer plugin plus Docker `projectm-convert` | Realtime-class conversion; docs say a long file can take hours. x264 path, no mix HUD. |
| [projectffmpeg](https://gitlab.com/AntiSol/projectffmpeg) | Python projectM to ffmpeg, NVENC via encoder flags | CPU frame handoff. Overlay is a second ffmpeg drawtext pass. |
| [MilkRun](https://github.com/Locke-Werks/milkrun) | Offline deterministic MilkDrop on Windows, H.265 Main10 | Closest quality bar. Windows only, one preset per job, no overlays by design. |
| [tools-moviegen](https://github.com/projectM-visualizer/tools-moviegen) | QuickTime movie generator | Unmaintained. |
| projectM [#740](https://github.com/projectM-visualizer/projectm/issues/740) / [#817](https://github.com/projectM-visualizer/projectm/pull/817) | `projectm_set_frame_time()`, documented for "encoding a video as fast as projectM can render frames" | Supported offline clock, `@since 4.2.0`. Unreleased as of 2026-12-20; latest release is 4.1.8. |
| [Butterchurn](https://github.com/jberg/butterchurn) | WebGL MilkDrop, `render({ elapsedTime, audioLevels })` | Supported time override in the browser. No GPU encode path. |

lumibake keeps the Linux projectM 3 path, GPU encode, mix-ring HUD, and a new random preset on every track. projectM 3 has no frame-time API, so `libfakeclock.so` intercepts `gettimeofday` and `clock_gettime`. That hack is unofficial. The metronome test below is the evidence that it holds.

## Install

On the bake host:

```bash
sudo apt-get install -y cmake g++ libprojectm-dev libegl1-mesa-dev libgl1-mesa-dev libfreetype-dev ffmpeg
git clone --branch n13.0.19.0 --depth 1 https://github.com/FFmpeg/nv-codec-headers.git /tmp/nv-codec-headers-13.0
git clone https://github.com/heavygee/lumibake.git
cd lumibake
bash scripts/build.sh -DNVENC_INCLUDE_DIR=/tmp/nv-codec-headers-13.0/include
```

The baker needs the host NVIDIA driver, projectM presets, and NVENC.

## Run

```bash
./bin/lumibake mix.wav out.mp4 1280 720 playlist.txt
```

Playlist lines are `artist|title|album|duration`. `PM_SEED` pins the preset deck. `LUMIBAKE_PRESET_DIR` overrides `/usr/share/projectM/presets`. Each track's preset is locked; `LUMIBAKE_PRESET_LOCK=0` lets projectM switch on its own. The log line `preset_drift_frames=N` counts frames where projectM showed a preset lumibake did not pick.

When a playlist is present, the HUD puts mix progress in a top-right ring with `n/N`, draws a 2px bar for the current track, names the locked preset at the top left as `VIZ: …`, and runs the lower third through changeover size, mid-song fade, and a 30s up-next handoff.

`LUMIBAKE_REALTIME=1` paces the same baker to the wall clock and skips `libfakeclock.so`. Use that twin to compare beat matching against the accelerated bake.

Optional PATH link, from the clone:

```bash
ln -sf "$PWD/bin/lumibake" "$HOME/.local/bin/lumibake"
```

The wrapper sets `LD_PRELOAD` to `build/libfakeclock.so` unless `LUMIBAKE_REALTIME=1`.

## Tests

```bash
cmake -S . -B /tmp/lumibake-ci -DLUMIBAKE_BUILD_BAKER=OFF
cmake --build /tmp/lumibake-ci
ctest --test-dir /tmp/lumibake-ci --output-on-failure
```

GPU bake is a host burn, not a GitHub runner job. Distro projectM packages on common CI images are not the 3.1.12 API this baker links.

### Metronome sync test

Does the fake clock keep visuals on the beat at faster than realtime? Bake a 60 s 1 Hz click track and 60 s of silence through the same locked preset, then phase-fold frame motion (click minus silence) around each click:

```bash
./scripts/metronome-run.sh
python3 ./scripts/metronome-analyze.py
```

Output lands in `/tmp/lumibake-metronome` (`METRONOME_DIR` overrides). On an RTX 5090 bake host, 2026-12-20, 8 random presets:

| Preset | Motion SNR | Peak lag |
| --- | --- | --- |
| Rovastar & Geiss - Approach (Vectrip Mix) | 109.6 | 0 ms |
| Unchained & Rovastar - Wormhole Pillars | 26.0 | 0 ms |
| Unchained - Beat Demo 2-1 | 11.5 | 0 ms |
| nil - Tim Leary's Amazing Waterslide | 8.4 | 67 ms |
| Unchained - Goofy Beat Detection | 5.3 | 0 ms |
| Geiss - Swirlie 2 | 3.8 | 67 ms |
| Geiss - Constant Velocity | 2.2 | 0 ms |
| Unchained & Illusion - Spirit Morph | 1.5 | 67 ms |

SNR is peak over median absolute deviation across the 30 phase bins; under about 4 the preset barely reacts to transients. Peak lag 0 ms means the response lands on the click's own 33 ms frame. Muxed clicks sit at 0.999 s, 1.997 s, 2.999 s against video starting at 0. The render loop ran 60 s of audio in about 1.2 s. Approach and Goofy Beat Detection were not byte-identical on rerun; across three runs their SNR ranged 96 to 112 and 5.0 to 5.3, and the peak lag held.

## Docs

- [CONTRIBUTING.md](CONTRIBUTING.md)
- [SECURITY.md](SECURITY.md)
- [SUPPORT.md](SUPPORT.md)
- [CODE_OF_CONDUCT.md](CODE_OF_CONDUCT.md)
- [CHANGELOG.md](CHANGELOG.md)
- [REPO_SETTINGS.md](REPO_SETTINGS.md)

libprojectM is LGPL. This repo's own code is MIT.
