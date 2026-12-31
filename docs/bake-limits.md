# Bake limits

| Limit | Value |
| --- | --- |
| Output | 1280x720 H.264 + AAC MP4 by default |
| Video encode | NVENC VBR 3.5 Mbps, maxrate 5 Mbps, preset P5, high-quality tune |
| Bitrate override | `LUMIBAKE_VIDEO_BITRATE` in kilobits per second, 500 to 6000 |
| Frame rate | 30 fps |
| Audio feed | 44100 Hz stereo, 1470 samples per frame |
| projectM | 4.2 C API, `projectm_set_frame_time` |
| Clock | Official frame time from the video frame index |
| Preset change | One locked preset per playlist track |
| Windows encode | WGL framebuffer readback into ffmpeg `h264_nvenc` with the same VBR budget |
| CI | Playlist, preset scan, HUD, encode settings, and ffmpeg argv tests; GPU bake is a host burn |

4.2.0 is unreleased as of 2026-12-31. `scripts/install-projectm42.sh` builds GitHub master until a tagged release ships the same API; the Windows build pins one commit. See [Dependencies](dependencies.md).

ffmpeg is started with an argument vector. Audio and output paths are filenames, including quotes and shell metacharacters.
