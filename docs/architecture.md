# Architecture

lumibake is a host CLI. One process owns the bake.

1. Decode the input audio to 44.1 kHz stereo float PCM.
2. Open an EGL OpenGL context on the NVIDIA GPU.
3. Load a projectM 3 preset deck. Each track picks one preset and locks it.
4. For every video frame, advance a fake clock, feed the matching PCM window, render, optionally draw the track HUD, blit, and NVENC-encode.
5. Mux the H.264 elementary stream with AAC audio through ffmpeg.

`libfakeclock.so` is loaded with `LD_PRELOAD`. It intercepts `gettimeofday` and `clock_gettime` so projectM 3 follows bake time instead of the wall clock.

Playlist parsing lives in `src/playlist.cpp`. HUD choreography lives in `src/hud_layout.cpp` and is tested without a GPU. Drawing lives in `src/pm_hud.cpp`. ffmpeg decode and mux go through `src/ffmpeg_exec.cpp`, which starts the process with argv. CI tests playlist, HUD layout, and ffmpeg spawn without a GPU.
