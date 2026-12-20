# Bake limits

| Limit | Value |
| --- | --- |
| Output | 1280x720 H.264 + AAC MP4 by default |
| Frame rate | 30 fps |
| Audio feed | 44100 Hz stereo, 1470 samples per frame |
| projectM | Linux distro 3.1.12 C++ API |
| Clock | Unofficial `LD_PRELOAD` fake clock |
| Preset change | One locked preset per playlist track |
| CI | Playlist and ffmpeg argv tests; GPU bake is a host burn |

projectM 4.2 documents `projectm_set_frame_time()` for faster-than-realtime encodes. That API is unreleased as of 2026-12-20. Until lumibake ports to it, treat the fake clock as a measured hack: run `scripts/metronome-run.sh` on the bake host.

ffmpeg is started with an argument vector. Audio and output paths are filenames, including quotes and shell metacharacters.
