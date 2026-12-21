# Architecture

lumibake is a host CLI. One process owns the bake.

1. Decode the input audio to 44.1 kHz stereo float PCM.
2. Open an EGL OpenGL 3.3 context on the NVIDIA GPU.
3. Scan a MilkDrop preset deck. Each track picks one preset and locks it.
4. For every video frame, call `projectm_set_frame_time`, feed the matching PCM window, render, optionally draw the track HUD, blit, and NVENC-encode at 3.5 Mbps VBR with a 5 Mbps maxrate.
5. Mux the H.264 elementary stream with AAC audio through ffmpeg.

Playlist parsing lives in `src/playlist.cpp`. Cover decode lives in `src/hud_art.cpp` and is tested without a GPU. Preset scanning lives in `src/preset_deck.cpp`. HUD choreography lives in `src/hud_layout.cpp` and is tested without a GPU. Drawing lives in `src/pm_hud.cpp`. ffmpeg decode and mux go through `src/ffmpeg_exec.cpp`, which starts the process with argv. Encode defaults live in `src/encode_settings.cpp` and are tested without a GPU. CI tests playlist, cover decode, preset scan, HUD layout, encode settings, and ffmpeg spawn without a GPU.
