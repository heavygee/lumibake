# Architecture

lumibake is a command-line baker: one process turns one audio file and one track list into one MP4. An optional small HTTP server lets other machines ask for a bake.

## The parts

```mermaid
flowchart TD
    client["A client<br/>for example Bloomroom"]
    you["You at a shell"]
    subgraph host["GPU host"]
        server["bake-server.py<br/>HTTP, bearer token"]
        baker["lumibake<br/>C++ baker"]
        pm["projectM 4.2<br/>shared library"]
        presets[("MilkDrop presets")]
        ffmpeg["ffmpeg and ffprobe<br/>separate processes"]
        gpu["NVIDIA GPU<br/>OpenGL and NVENC"]
    end
    client -- "audio, playlist, cover art" --> server
    server -- "starts one process per bake" --> baker
    you --> baker
    baker --> pm
    presets --> baker
    baker --> ffmpeg
    pm --> gpu
    server -- "MP4" --> client
```

## One bake

```mermaid
flowchart TD
    a["Audio file"] -- "ffmpeg" --> pcm["44.1 kHz stereo float PCM"]
    list["playlist.txt and cover art"] --> hud["Plan the overlay<br/>one entry per track"]
    pcm --> pick["New track: pick a preset<br/>from the shuffled deck"]
    pick --> frame["For each video frame:<br/>set frame time, feed that slice of audio,<br/>projectM renders, overlay is drawn"]
    hud --> frame
    frame --> probe{"Early frames of a track<br/>washed out or colour noise?"}
    probe -- "yes, swap preset" --> pick
    probe -- "no" --> enc{"Operating system"}
    enc -- "Linux" --> linux["GL texture goes straight to NVENC"]
    enc -- "Windows" --> win["Frames are read back and piped<br/>to ffmpeg h264_nvenc"]
    linux --> mux["ffmpeg muxes AAC audio"]
    win --> mux
    mux --> mp4["1280x720 H.264 and AAC MP4"]
```

The audio clock is the video frame index, so the bake runs as fast as the GPU allows and still lands on the beat (see [Beat sync test](sync-test.md)).

The preset check samples a native-resolution crop of the first few seconds of each track. It gives up after four swaps and keeps what it has. NVIDIA documents OpenGL NVENC as Linux-only, which is why Windows reads frames back.

## Source map

| File | Job | Tested without a GPU |
| --- | --- | --- |
| `src/pm_nvenc_gl.cpp`, `src/pm_wgl.cpp` | Render loop for Linux (EGL) and Windows (WGL) | no |
| `src/pm_hud.cpp` | Draws the overlay | no |
| `src/hud_layout.cpp` | Overlay choreography | yes |
| `src/playlist.cpp` | Playlist parsing | yes |
| `src/hud_art.cpp` | Cover decode | yes |
| `src/preset_deck.cpp` | Preset scanning and order | yes |
| `src/frame_probe.cpp` | Rejects unusable presets | yes |
| `src/encode_settings.cpp` | Encode defaults | yes |
| `src/ffmpeg_exec.cpp` | Starts ffmpeg with an argument vector | yes |
| `scripts/bake-server.py` | HTTP service around the baker | yes |
| `windows/lumibake_app/` | Windows tray app, service and self-update | yes |

What each outside piece is, and which version, is on [Dependencies](dependencies.md).
