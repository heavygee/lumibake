# lumibake

**Turn a mix into a music video.** Give lumibake an audio file and a track list. It gives you an MP4 of [MilkDrop](https://en.wikipedia.org/wiki/MilkDrop) visuals that move with the music, rendered on your NVIDIA GPU much faster than the music plays.

[![CI](https://github.com/heavygee/lumibake/actions/workflows/ci.yml/badge.svg)](https://github.com/heavygee/lumibake/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)
[![Docs](https://img.shields.io/badge/docs-github.io-blue)](https://heavygee.github.io/lumibake/)

![Four MilkDrop presets baked by lumibake, each with the preset name top left and a mix progress ring top right](docs/media/demo.webp)

<sub>Excerpts from real lumibake bakes, cropped above the track title bar.</sub>

![Four more presets: flowing light ribbons, a blue lattice, concentric rings, and a swirling orb](docs/media/presets.jpg)

## What you get

- **One video for the whole mix.** 720p H.264/AAC MP4, ready to play or upload anywhere.
- **A new look for every track.** Each song gets its own preset and keeps it.
- **A music-TV style overlay.** Artist, title, cover art, "up next", and a ring showing how far through the mix you are.
- **No screen recording.** Every frame is rendered from its own slice of audio, so nothing drops and the video runs as long as the mix.
- **Speed.** An early bake turned 12.7 minutes of audio into video in 34 seconds.

## Try it

You need an NVIDIA GPU with NVENC.

### Windows

Download **lumibake-win.msi** from [Releases](https://github.com/heavygee/lumibake/releases) and run the wizard. It bundles projectM, ffmpeg, and the Cream of the Crop presets, and adds a tray icon for a bake service that other apps on your network can call. See [Baker service](docs/baker-service.md).

If `lumibake.exe` fails to start, run **lumibake-win-Setup.exe** once. It installs the Visual C++ runtime, and is also the silent installer.

### Linux

Build from source on the GPU host. You also need the NVIDIA driver and projectM presets.

```bash
sudo apt-get install -y cmake g++ git libegl1-mesa-dev libgl1-mesa-dev libfreetype-dev ffmpeg projectm-data
git clone --branch n13.0.19.0 --depth 1 https://github.com/FFmpeg/nv-codec-headers.git /tmp/nv-codec-headers-13.0
git clone https://github.com/heavygee/lumibake.git
cd lumibake
export PROJECTM4_ROOT="$HOME/opt/projectm-4.2"
PROJECTM4_SRC="$HOME/src/projectm" bash scripts/install-projectm42.sh
bash scripts/build.sh -DNVENC_INCLUDE_DIR=/tmp/nv-codec-headers-13.0/include -DPROJECTM4_ROOT="$PROJECTM4_ROOT"
```

Then bake, from the same shell:

```bash
./bin/lumibake mix.wav out.mp4 1280 720 playlist.txt
```

`playlist.txt` has one line per track, with the length in seconds:

```text
Artist One|First Track|Album Name|312
Artist Two|Second Track|Album Name|287|covers/second.jpg
```

The playlist and size are optional: `./bin/lumibake mix.wav out.mp4` bakes visuals alone. Presets, bitrate, and other settings are in [Usage](docs/usage.md).

## How it works

Live MilkDrop follows the wall clock, so recording it drops frames and drifts from the mix. lumibake tells [projectM](https://github.com/projectM-visualizer/projectm) 4.2 what time each video frame is (`projectm_set_frame_time`), feeds it the matching audio, and encodes the result with NVENC. The GPU sets the pace.

```mermaid
flowchart LR
    mix["Mix audio<br/>and track list"] --> baker["lumibake"]
    presets[("MilkDrop presets")] --> baker
    baker -- "each frame" --> pm["projectM renders it<br/>on the NVIDIA GPU"]
    pm --> enc["NVENC encodes it"]
    enc --> mp4["MP4 music video"]
```

## Go deeper

| Question | Page |
| --- | --- |
| What can I configure? | [Usage](docs/usage.md) |
| Does it stay on the beat? | [Beat sync test](docs/sync-test.md) |
| What are the codec, clock, and host limits? | [Bake limits](docs/bake-limits.md) |
| How is it built? | [Architecture](docs/architecture.md) |
| What is it built from, and which versions? | [Dependencies](docs/dependencies.md) |
| How do I run it as a network service? | [Baker service](docs/baker-service.md) |
| How does it compare with other tools? | [SOTA notes](docs/SOTA.md) |

## Contributing

[Contributing](CONTRIBUTING.md) · [Code of conduct](CODE_OF_CONDUCT.md) · [Security](SECURITY.md) · [Support](SUPPORT.md) · [Changelog](CHANGELOG.md) · [Repo settings](REPO_SETTINGS.md)

Tests run without a GPU:

```bash
cmake -S . -B /tmp/lumibake-ci -DLUMIBAKE_BUILD_BAKER=OFF
cmake --build /tmp/lumibake-ci
ctest --test-dir /tmp/lumibake-ci --output-on-failure
```

A GPU bake is checked on a real host. CI compiles the Windows baker and packs the installers, but does not run NVENC.

## License and credits

lumibake's own code is MIT. See [LICENSE](LICENSE).

The Windows package redistributes projectM (LGPL-2.1), FreeType, Cream of the Crop presets, Gyan ffmpeg 7.1.1 (GPLv3), NSSM, Velopack, and the tray Python stack. Credits, corresponding source, and license texts are in [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md) and [licenses/](licenses/). The MSI wizard shows the MIT license, and the installed payload keeps those notice files.
