# lumibake

[![CI](https://github.com/heavygee/lumibake/actions/workflows/ci.yml/badge.svg)](https://github.com/heavygee/lumibake/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)
[![Docs](https://img.shields.io/badge/docs-github.io-blue)](https://heavygee.github.io/lumibake/)

Audio in, baked MilkDrop visuals out. lumibake renders projectM presets on an NVIDIA GPU and writes a 720p H.264/AAC MP4 with optional MTV-style track HUD.

The name is the job: bake the light from the track, faster than realtime.

A GPU host can run the same baker as a LAN service. On Windows, download **lumibake-win.msi** from [Releases](https://github.com/heavygee/lumibake/releases) and run the wizard. If `lumibake.exe` then fails to start, run **lumibake-win-Setup.exe** once; that installer bootstraps the Visual C++ runtime. Setup.exe is also the silent installer. Rebuild notes live in [docs/baker-service.md](docs/baker-service.md).

Contributing · [Security](SECURITY.md) · [Support](SUPPORT.md) · [Docs](https://heavygee.github.io/lumibake/) · [Changelog](CHANGELOG.md)

## Why this exists

Live MilkDrop follows the wall clock. Screen recording that clock drops frames and cannot lock a mix to an exact duration. lumibake drives projectM 4.2 with `projectm_set_frame_time`, feeds each video frame the matching PCM, and encodes from the OpenGL texture with NVENC.

## SOTA

| Tool | What it does | Gap versus lumibake |
| --- | --- | --- |
| [gst-projectm](https://github.com/projectM-visualizer/gst-projectm) | Official GStreamer plugin plus Docker `projectm-convert` | Realtime-class conversion; docs say a long file can take hours. x264 path, no mix HUD. |
| [projectffmpeg](https://gitlab.com/AntiSol/projectffmpeg) | Python projectM to ffmpeg, NVENC via encoder flags | CPU frame handoff. Overlay is a second ffmpeg drawtext pass. |
| [MilkRun](https://github.com/Locke-Werks/milkrun) | Offline deterministic MilkDrop on Windows, H.265 Main10 | Closest quality bar. Windows only, one preset per job, no overlays by design. |
| [tools-moviegen](https://github.com/projectM-visualizer/tools-moviegen) | QuickTime movie generator | Unmaintained. |
| projectM [#740](https://github.com/projectM-visualizer/projectm/issues/740) / [#817](https://github.com/projectM-visualizer/projectm/pull/817) | `projectm_set_frame_time()`, documented for "encoding a video as fast as projectM can render frames" | Supported offline clock, `@since 4.2.0`. Built from master until 4.2.0 is released. |
| [Butterchurn](https://github.com/jberg/butterchurn) | WebGL MilkDrop, `render({ elapsedTime, audioLevels })` | Supported time override in the browser. No GPU encode path. |

lumibake builds against projectM 4.2, GPU-encodes, draws the mix-ring HUD, and locks a new preset on every track. Each frame calls `projectm_set_frame_time`. The metronome test below is the evidence that beat lock holds.

## Install

On the bake host:

```bash
sudo apt-get install -y cmake g++ git libegl1-mesa-dev libgl1-mesa-dev libfreetype-dev ffmpeg
git clone --branch n13.0.19.0 --depth 1 https://github.com/FFmpeg/nv-codec-headers.git /tmp/nv-codec-headers-13.0
git clone https://github.com/heavygee/lumibake.git
cd lumibake
bash scripts/install-projectm42.sh
bash scripts/build.sh -DNVENC_INCLUDE_DIR=/tmp/nv-codec-headers-13.0/include -DPROJECTM4_ROOT=/home/heavygee/opt/projectm-4.2
```

The baker needs the host NVIDIA driver, projectM presets, and NVENC.

On Windows, run **lumibake-win.msi** from [GitHub Releases](https://github.com/heavygee/lumibake/releases). The wizard shows the MIT license, then installs `lumibake.exe`, projectM, FreeType, ffmpeg 7.1.1, Cream of the Crop presets, and the license notices. After install, lumibake appears in the system tray with Start baker, Stop baker, and Check for updates. The `LumibakeBaker` service keeps baking after logoff. **lumibake-win-Setup.exe** is the silent installer and the path that bootstraps the Visual C++ runtime. The host still needs an NVIDIA driver with NVENC.

Developers can still build with Visual Studio 2026, projectM 4.2, and FreeType. NVIDIA documents OpenGL NVENC as Linux-only, so the Windows baker opens a WGL context and encodes through ffmpeg `h264_nvenc`.

```powershell
powershell -File scripts\build-windows.ps1
```

`PROJECTM4_ROOT`, `FREETYPE_ROOT`, `LUMIBAKE_PRESET_DIR`, and `LUMIBAKE_TEXTURE_DIR` point at the local installs.

## Run

```bash
./bin/lumibake mix.wav out.mp4 1280 720 playlist.txt
```

Playlist lines are `artist|title|album|duration` plus an optional fifth column with a JPEG or PNG path. Relative art paths resolve against the playlist directory. `PM_SEED` pins the preset deck. `LUMIBAKE_PRESET_DIR` overrides `/usr/share/projectM/presets`. Each track's preset is locked; `LUMIBAKE_PRESET_LOCK=0` lets projectM switch on its own.

The 720p H.264 track uses NVENC VBR at 3.5 Mbps, maxrate 5 Mbps, P5, and high-quality tune. That is the VRChat video budget. Override the target with `LUMIBAKE_VIDEO_BITRATE` in kilobits per second (500-6000).

When a playlist is present, the HUD puts mix progress in a top-right ring with `n/N`, draws a 2px bar for the current track, names the locked preset at the top left as `VIZ: …`, and runs the lower third through changeover size, mid-song fade, and a 30s up-next handoff. Track art, when the fifth playlist column names a cover, sits beside the names and uses the same opacity, scale, and x motion.

`LUMIBAKE_REALTIME=1` paces the same baker to the wall clock. Both paths set `projectm_set_frame_time` from the video frame index. Use the twin to compare beat matching against the accelerated bake.

Optional PATH link, from the clone:

```bash
ln -sf "$PWD/bin/lumibake" "$HOME/.local/bin/lumibake"
```

The wrapper adds the projectM 4.2 library directory to `LD_LIBRARY_PATH`.

## Tests

```bash
cmake -S . -B /tmp/lumibake-ci -DLUMIBAKE_BUILD_BAKER=OFF
cmake --build /tmp/lumibake-ci
ctest --test-dir /tmp/lumibake-ci --output-on-failure
```

GPU bake is a host burn. GitHub-hosted `windows-latest` compiles the baker and packs `lumibake-win.msi` plus `lumibake-win-Setup.exe`. The NVIDIA encode still runs on the installed GPU host.

### Metronome sync test

Does `projectm_set_frame_time` keep visuals on the beat at faster than realtime? Bake a 60 s 1 Hz click track and 60 s of silence through the same locked preset, then phase-fold frame motion (click minus silence) around each click:

```bash
./scripts/metronome-run.sh
python3 ./scripts/metronome-analyze.py
```

Output lands in `/tmp/lumibake-metronome` (`METRONOME_DIR` overrides; export it for both commands). On an RTX 5090 bake host with projectM 4.2, 2026-12-21, 8 random presets:

| Preset | Motion SNR | Peak lag |
| --- | --- | --- |
| nil - Tim Leary's Amazing Waterslide | 58.4 | 67 ms |
| Rovastar & Geiss - Approach (Vectrip Mix) | 57.5 | 0 ms |
| Unchained & Rovastar - Wormhole Pillars | 19.0 | 0 ms |
| Unchained - Goofy Beat Detection | 5.7 | 0 ms |
| Unchained - Beat Demo 2-1 | 5.2 | 0 ms |
| Geiss - Swirlie 2 | 2.6 | 67 ms |
| Unchained & Illusion - Spirit Morph | 1.7 | 67 ms |
| Geiss - Constant Velocity | 1.3 | 0 ms |

SNR is peak over median absolute deviation across the 30 phase bins; under about 4 the preset barely reacts to transients. Peak lag 0 ms means the response lands on the click's own 33 ms frame. Every 60 s bake logged `last_frame_time=59.9667`. The render loop ran 60 s of audio in about 1.0 to 1.5 s.

## Docs

- [CONTRIBUTING.md](CONTRIBUTING.md)
- [SECURITY.md](SECURITY.md)
- [SUPPORT.md](SUPPORT.md)
- [CODE_OF_CONDUCT.md](CODE_OF_CONDUCT.md)
- [CHANGELOG.md](CHANGELOG.md)
- [REPO_SETTINGS.md](REPO_SETTINGS.md)

## License and credits

lumibake's own code is MIT. See [LICENSE](LICENSE).

The Windows package redistributes projectM (LGPL-2.1), FreeType, Cream of the Crop presets, Gyan ffmpeg 7.1.1 (GPLv3), NSSM, Velopack, and the tray Python stack. Credits, corresponding source, and license texts are in [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md) and [licenses/](licenses/). The MSI wizard shows the MIT license, and the installed payload keeps those notice files.
