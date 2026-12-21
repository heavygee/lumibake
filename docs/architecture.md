# Architecture

lumibake is a host CLI. One process owns the bake.

1. Decode the input audio to 44.1 kHz stereo float PCM.
2. Open an OpenGL 3.3 compatibility context on the NVIDIA GPU. Linux uses EGL. Windows uses a hidden WGL window.
3. Scan a MilkDrop preset deck. Each track picks one preset and locks it.
4. For every video frame, call `projectm_set_frame_time`, feed the matching PCM window, render, and optionally draw the track HUD.
5. Encode 1280x720 H.264 at 3.5 Mbps VBR with a 5 Mbps maxrate, then mux AAC. Linux registers the GL texture with NVENC and muxes through ffmpeg. Windows reads the framebuffer and pipes RGBA frames into ffmpeg `h264_nvenc`, because NVIDIA documents OpenGL NVENC as Linux-only.

Playlist parsing lives in `src/playlist.cpp`. Cover decode lives in `src/hud_art.cpp` and is tested without a GPU. Preset scanning lives in `src/preset_deck.cpp`. HUD choreography lives in `src/hud_layout.cpp` and is tested without a GPU. Drawing lives in `src/pm_hud.cpp`. ffmpeg decode, mux, and the Windows encode pipe go through `src/ffmpeg_exec.cpp`, which starts the process with argv. Encode defaults live in `src/encode_settings.cpp` and are tested without a GPU. CI tests playlist, cover decode, preset scan, HUD layout, encode settings, and ffmpeg spawn without a GPU.
