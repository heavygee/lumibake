# SOTA notes, 2026-12-19

Offline MilkDrop-to-video is a small field.

MilkRun is the quality reference: deterministic frames, song-locked duration, NVENC, H.265 Main10. It is Windows-only and ships no overlays.

gst-projectm is the maintained Linux conversion path. It is honest about cost: conversion can take hours.

projectffmpeg is the closest Linux CLI cousin. It pipes projectM frames into ffmpeg and can ask NVENC to encode, which is still a CPU readback path.

projectM 4.2.0 adds the supported answer: `projectm_set_frame_time(handle, seconds_since_first_frame)`. Its header says it "can be used to render visualizations at non-realtime frame rates, e.g. encoding a video as fast as projectM can render frames." Issue #740 asked for it because the system clock "makes it impossible to render presets at a different speed"; PR #817 landed it on master. As of 2026-12-20 4.2.0 is unreleased (latest 4.1.8). Butterchurn has the browser equivalent in `render({ elapsedTime })`. lumibake's projectM 3 fake clock is the unsupported version of the same idea; porting to 4.2 retires the LD_PRELOAD hack.

lumibake exists because Listen needs a 1280x720 mix bake with track HUD and a new preset per song, well above realtime on the studio 5090. The pre-extraction Stereolab burn of Ping Pong, Brakhage, and The Flower Called Nowhere ran in 33.8 seconds for 760 seconds of audio.
