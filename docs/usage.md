# Usage

```bash
./bin/lumibake <audio> <out.mp4> [width height] [playlist.txt]
```

Audio is anything ffmpeg decodes. The size defaults to 1280x720. Give both `width` and `height` when you pass a playlist.

## Playlist

One track per line, in play order:

```text
artist|title|album|duration_seconds|cover.jpg
```

The fifth column is an optional JPEG or PNG. Relative art paths resolve against the playlist directory.

## What the HUD shows

With a playlist, lumibake draws:

- mix progress in a top-right ring with `n/N`
- a 2px bar for the current track
- the locked preset at the top left as `VIZ: …`
- a lower third with artist, title, and cover art that runs through changeover size, mid-song fade, and a 30s up-next handoff

## Environment variables

| Variable | Effect |
| --- | --- |
| `PM_SEED` | Pins the preset deck, so the same playlist gets the same presets |
| `LUMIBAKE_PRESET_DIR` | Preset tree. Default `/usr/share/projectM/presets` |
| `LUMIBAKE_TEXTURE_DIR` | Texture tree for presets that use images |
| `LUMIBAKE_PRESET_LOCK` | `0` lets projectM switch presets on its own. By default each track locks one |
| `LUMIBAKE_VIDEO_BITRATE` | NVENC target in kilobits per second, 500 to 6000. Default 3500 (see [Bake limits](bake-limits.md)) |
| `LUMIBAKE_PROBE_OFF` | Set to any value to keep every preset, skipping the washed-out and colour-noise check |
| `LUMIBAKE_PROBE_LUMA_MAX`, `LUMIBAKE_PROBE_CLIP_MAX`, `LUMIBAKE_PROBE_CHROMA_MAX` | Rejection thresholds, default `150`, `0.20`, `20` |
| `LUMIBAKE_FONT_BOLD`, `LUMIBAKE_FONT_REG` | Overlay fonts |
| `LUMIBAKE_FFMPEG`, `LUMIBAKE_FFPROBE` | Paths to ffmpeg and ffprobe. Default: the ones on `PATH` |
| `LUMIBAKE_ENCODER` | Windows only: `x264` encodes on the CPU with libx264 |
| `LUMIBAKE_PREVIEW_PATH`, `LUMIBAKE_PROGRESS_PATH` | Where to write the newest frame and the render position while baking. The baker service sets both |
| `LUMIBAKE_REALTIME` | `1` paces the bake to the wall clock, for comparing beat matching with the accelerated bake |

`LUMIBAKE_REALTIME=1` and the normal bake both set `projectm_set_frame_time` from the video frame index.

## PATH link

From the clone:

```bash
ln -sf "$PWD/bin/lumibake" "$HOME/.local/bin/lumibake"
```

The wrapper adds the projectM 4.2 library directory to `LD_LIBRARY_PATH`.
