# Dependencies

lumibake's own code is MIT. This page says what else a bake needs, where it comes from, and which version. Licence texts and source links for everything the Windows package redistributes are in [THIRD-PARTY-NOTICES.md](https://github.com/heavygee/lumibake/blob/main/THIRD-PARTY-NOTICES.md).

## Kept in this repository

| Item | Version | Use |
| --- | --- | --- |
| `packaging/freetype-freetype-VER-2-15-0.tar.gz` | FreeType 2.15.0 source | Fed to vcpkg by the Windows build so it does not depend on the FreeType download server. Checked by SHA-512 |
| `licenses/` | n/a | Licence texts |

No third-party source code is compiled from inside this tree.

## Windows package

The build downloads or compiles these and packs them into the MSI and Setup.exe.

| Component | Version or pin | Licence |
| --- | --- | --- |
| projectM, built from source | commit `569b46e305eeb7c4c23ba09cd24a471c1e940d90` | LGPL-2.1 |
| Cream of the Crop presets | commit `0180df21f5e0bd39b9060cc5de420ed2f1f9e509` | mostly unlicensed, see notices |
| ffmpeg and ffprobe, Gyan essentials build | 7.1.1, checked by SHA-256 | GPL-3.0 |
| FreeType with zlib, libpng, bzip2, brotli (vcpkg) | whatever the vcpkg on the build runner resolves | FTL and permissive |
| NSSM | 2.24-101-g897c7ad, checked by SHA-256 | public domain |
| Velopack | 1.2.161 | MIT |
| Python (tray app) | 3.12 | PSF |
| pystray, Pillow, PyInstaller | 0.19.5, 13.0.0, 6.22.3 | LGPL-3.0, MIT-CMU, GPL-2.0 with exception |

## Linux host

Nothing is bundled. You build on the host.

| Component | Version | How you get it |
| --- | --- | --- |
| NVIDIA driver with NVENC | a current driver | your distribution or NVIDIA |
| projectM | **`master`, not pinned** | `scripts/install-projectm42.sh`; set `PROJECTM4_REF` to pin a commit |
| nv-codec-headers | `n13.0.19.0` | `git clone`, see the README |
| CMake, C++ compiler | CMake 3.16 or later, C++17 | distribution packages |
| EGL, OpenGL, FreeType, ffmpeg | distribution versions | distribution packages |
| MilkDrop presets | the `projectm-data` package, or any tree | `LUMIBAKE_PRESET_DIR` |
| Python 3 | standard library only | runs `scripts/bake-server.py` |

projectM 4.2 is needed for `projectm_set_frame_time`. No 4.2.0 release had been tagged on 2026-12-31 (latest tag 4.1.8). To match the Windows build, install with `PROJECTM4_REF=569b46e305eeb7c4c23ba09cd24a471c1e940d90`.

## Separate service

The baker is itself the separate service: clients such as [Bloomroom](https://github.com/introVRt-Lounge/bloomroom) call it over HTTP and share no code with it. See [Baker service](baker-service.md).
