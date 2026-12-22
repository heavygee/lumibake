# Changelog

## Unreleased

- Bundle the FreeType runtime DLLs zlib, libpng, bzip2, and brotli so packaged `lumibake.exe` can start.
- Bundle the stdlib modules `bake-server.py` imports into the frozen Windows tray so `LumibakeTray.exe --baker` can serve `/healthz`.
- Bundle Windows installer licenses, third-party notices, and credits for projectM, FreeType, presets, ffmpeg, NSSM, Velopack, and the tray Python stack.
- Ship a Windows MSI wizard, `lumibake-win.msi`, with a license page, plus `lumibake-win-Setup.exe` for silent and Visual C++ bootstrap installs, tray Start/Stop, and GitHub Releases self-update.
- Skip the Microsoft Store python alias when installing the Windows baker service, and reuse a real saved `PYTHON` path.
- Run the Windows LAN baker as the `LumibakeBaker` service so it appears in the Services tab, with no desktop console. GitHub host updates restart that service.
- Expand the baker-service page into a catastrophe rebuild procedure for the LAN baker.
- Add a LAN baker service on port 8766 with GitHub-driven host updates. OOS-WIN10 compiles; Teemo receives that runtime.
- Add a Windows HUD baker that uses WGL and ffmpeg `h264_nvenc` with the same playlist contract, including optional track art.
- Keep the incoming artist above the title during the up-next handoff so the two lines do not cross.
- Draw playlist track art on the HUD with the same fade, scale, and move as the lower-third titles.
- Cap 720p NVENC at 3.5 Mbps VBR with a 5 Mbps maxrate so VRChat pastes stay small.
- Ignore proof-asset tags when the release workflow picks the previous version.
- Drive the baker with projectM 4.2 `projectm_set_frame_time` and drop the fake-clock preload.
- Ease the up-next slide across the cut, and show the current preset as `VIZ: …` at the top left.
- Ease up-next in, fade the track clock out as it arrives, and fade the UP NEXT label across the cut.
- Draw mix progress as a top-right ring with `n/N`, keep a 2px track bar, and choreograph the lower third with up-next handoff and opacity fades.
- Upload HUD glyphs as RGBA and unbind the projectM VAO so NVIDIA keeps readable lower thirds.
- Add `LUMIBAKE_REALTIME=1` so a wall-clock twin of an accelerated bake can be compared.
- Start projectM immediately before the render loop so a realtime twin shares the same clock origin as the accelerated bake.
- Let the labels workflow check out the repository (`contents: read`).
- Spawn ffmpeg with argv for decode and mux. User paths no longer go through a shell.
- Record that the CodeQL command-line-injection alerts closed.

## 0.2.0 - 2026-12-20

- Lock each track's preset; `LUMIBAKE_PRESET_LOCK=0` opts out. Log `preset_drift_frames`.
- Add the metronome sync test (`scripts/metronome-run.sh`, `scripts/metronome-analyze.py`).
- Cite projectM 4.2 `projectm_set_frame_time` as the supported offline clock.
- Add the public OSS governance, docs, Dependabot, and CI baseline.

## 0.1.0 - 2026-12-19

- Extract the GPU MilkDrop baker from the Listen spike.
- Add playlist unit tests, HUD, random preset per track, and a PATH wrapper.
