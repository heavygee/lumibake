# SOTA notes, 2026-12-19

Offline MilkDrop-to-video is a small field.

MilkRun is the quality reference: deterministic frames, song-locked duration, NVENC, H.265 Main10. It is Windows-only and ships no overlays.

gst-projectm is the maintained Linux conversion path. It is honest about cost: conversion can take hours.

projectffmpeg is the closest Linux CLI cousin. It pipes projectM frames into ffmpeg and can ask NVENC to encode, which is still a CPU readback path.

projectM 4.2.0 adds the supported answer: `projectm_set_frame_time(handle, seconds_since_first_frame)`. Its header says it "can be used to render visualizations at non-realtime frame rates, e.g. encoding a video as fast as projectM can render frames." Issue #740 asked for it because the system clock "makes it impossible to render presets at a different speed"; PR #817 landed it on master. As of 2026-12-21 4.2.0 is still unreleased (latest 4.1.8), so lumibake builds master. Butterchurn has the browser equivalent in `render({ elapsedTime })`.

lumibake exists because a mix bake needs 1280x720 frames, a track HUD, and a new preset per song, well above realtime on a modern NVIDIA GPU. The first Stereolab burn of Ping Pong, Brakhage, and The Flower Called Nowhere ran in 33.8 seconds for 760 seconds of audio.
