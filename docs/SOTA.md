# SOTA notes, 2026-12-19

Offline MilkDrop-to-video is a small field.

MilkRun is the quality reference: deterministic frames, song-locked duration, NVENC, H.265 Main10. It is Windows-only and ships no overlays.

gst-projectm is the maintained Linux conversion path. It is honest about cost: conversion can take hours.

projectffmpeg is the closest Linux CLI cousin. It pipes projectM frames into ffmpeg and can ask NVENC to encode, which is still a CPU readback path.

projectM 4.2.0 adds the supported answer: `projectm_set_frame_time(handle, seconds_since_first_frame)`. Its header says it "can be used to render visualizations at non-realtime frame rates, e.g. encoding a video as fast as projectM can render frames." Issue #740 asked for it because the system clock "makes it impossible to render presets at a different speed"; PR #817 landed it on master. As of 2026-12-21 4.2.0 is still unreleased (latest 4.1.8), so lumibake builds master. Butterchurn has the browser equivalent in `render({ elapsedTime })`.

lumibake exists because a mix bake needs 1280x720 frames, a track HUD, and a new preset per song, well above realtime on a modern NVIDIA GPU. The first Stereolab burn of Ping Pong, Brakhage, and The Flower Called Nowhere ran in 33.8 seconds for 760 seconds of audio.

## Comparison

| Tool | What it does | Gap versus lumibake |
| --- | --- | --- |
| [gst-projectm](https://github.com/projectM-visualizer/gst-projectm) | Official GStreamer plugin plus Docker `projectm-convert` | Realtime-class conversion; docs say a long file can take hours. x264 path, no mix HUD. |
| [projectffmpeg](https://gitlab.com/AntiSol/projectffmpeg) | Python projectM to ffmpeg, NVENC via encoder flags | CPU frame handoff. Overlay is a second ffmpeg drawtext pass. |
| [MilkRun](https://github.com/Locke-Werks/milkrun) | Offline deterministic MilkDrop on Windows, H.265 Main10 | Closest quality bar. Windows only, one preset per job, no overlays by design. |
| [tools-moviegen](https://github.com/projectM-visualizer/tools-moviegen) | QuickTime movie generator | Unmaintained. |
| projectM [#740](https://github.com/projectM-visualizer/projectm/issues/740) / [#817](https://github.com/projectM-visualizer/projectm/pull/817) | `projectm_set_frame_time()`, documented for "encoding a video as fast as projectM can render frames" | Supported offline clock, `@since 4.2.0`. Built from master until 4.2.0 is released. |
| [Butterchurn](https://github.com/jberg/butterchurn) | WebGL MilkDrop, `render({ elapsedTime, audioLevels })` | Supported time override in the browser. No GPU encode path. |

lumibake builds against projectM 4.2, GPU-encodes, draws the mix-ring HUD, and locks a new preset on every track. Each frame calls `projectm_set_frame_time`. The metronome test below is the evidence that beat lock holds.

The [beat sync test](sync-test.md) is the evidence that beat lock holds.
