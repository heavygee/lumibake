# lumibake

Audio in, baked MilkDrop visuals out. lumibake renders projectM presets on an NVIDIA GPU and writes a 720p H.264/AAC MP4 with optional MTV-style track HUD.

The name is the job: bake the light from the track, faster than realtime.

## Why this exists

Live MilkDrop follows the wall clock. Screen recording that clock drops frames and cannot lock a mix to an exact duration. lumibake drives projectM from a fake clock, feeds each video frame the matching PCM, and encodes from the OpenGL texture with NVENC.

## SOTA

| Tool | What it does | Gap versus lumibake |
| --- | --- | --- |
| [gst-projectm](https://github.com/projectM-visualizer/gst-projectm) | Official GStreamer plugin plus Docker `projectm-convert` | Realtime-class conversion; docs say a long file can take hours. x264 path, no mix HUD. |
| [projectffmpeg](https://gitlab.com/AntiSol/projectffmpeg) | Python projectM to ffmpeg, NVENC via encoder flags | CPU frame handoff. Overlay is a second ffmpeg drawtext pass. |
| [MilkRun](https://github.com/Locke-Werks/milkrun) | Offline deterministic MilkDrop on Windows, H.265 Main10 | Closest quality bar. Windows only, one preset per job, no overlays by design. |
| [tools-moviegen](https://github.com/projectM-visualizer/tools-moviegen) | QuickTime movie generator | Unmaintained. |
| projectM issues [#205](https://github.com/projectM-visualizer/projectm/issues/205) | Official export request | Core library still has no supported offline baker. |

lumibake keeps the Linux projectM 3 path, GPU encode, mix progress HUD, and a new random preset on every track.

## Install

On the bake host:

```bash
sudo apt-get install -y cmake g++ libprojectm-dev libegl1-mesa-dev libgl1-mesa-dev libfreetype-dev ffmpeg
git clone --branch n13.0.19.0 --depth 1 https://github.com/FFmpeg/nv-codec-headers.git /tmp/nv-codec-headers-13.0
bash /home/heavygee/coding/lumibake/scripts/build.sh -DNVENC_INCLUDE_DIR=/tmp/nv-codec-headers-13.0/include
```

No Docker. The baker needs the host NVIDIA driver, projectM presets, and NVENC. A container would still mount those, so the host build is the honest interface.

## Run

```bash
/home/heavygee/coding/lumibake/bin/lumibake mix.wav out.mp4 1280 720 playlist.txt
```

Playlist lines are `artist|title|album|duration`. `PM_SEED` pins the preset deck. `LUMIBAKE_PRESET_DIR` overrides `/usr/share/projectM/presets`.

PATH: `ln -sf /home/heavygee/coding/lumibake/bin/lumibake /home/heavygee/bin/lumibake`

The wrapper sets `LD_PRELOAD` to `build/libfakeclock.so`. No virtualenv.

## Tests

```bash
cmake -S /home/heavygee/coding/lumibake -B /tmp/lumibake-ci -DLUMIBAKE_BUILD_BAKER=OFF
cmake --build /tmp/lumibake-ci
ctest --test-dir /tmp/lumibake-ci --output-on-failure
```

GPU bake is a host burn, not a GitHub runner job. Distro projectM packages on common CI images are not the 3.1.12 API this baker links.

## Docs

- [CONTRIBUTING.md](CONTRIBUTING.md)
- [SECURITY.md](SECURITY.md)
- [CHANGELOG.md](CHANGELOG.md)

libprojectM is LGPL. This repo's own code is MIT.
