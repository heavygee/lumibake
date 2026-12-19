# SOTA notes, 2026-12-19

Offline MilkDrop-to-video is a small field.

MilkRun is the quality reference: deterministic frames, song-locked duration, NVENC, H.265 Main10. It is Windows-only and ships no overlays.

gst-projectm is the maintained Linux conversion path. It is honest about cost: conversion can take hours.

projectffmpeg is the closest Linux CLI cousin. It pipes projectM frames into ffmpeg and can ask NVENC to encode, which is still a CPU readback path.

lumibake exists because Listen needs a 1280x720 mix bake with track HUD and a new preset per song, well above realtime on the studio 5090. The pre-extraction Stereolab burn of Ping Pong, Brakhage, and The Flower Called Nowhere ran in 33.8 seconds for 760 seconds of audio.
