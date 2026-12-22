# Third-party notices

lumibake's own code is MIT. See [LICENSE](LICENSE).

The Windows package redistributes the runtimes below. Full license texts live in [`licenses/`](licenses/).

## projectM

lumibake links projectM 4.2 as `projectM-4.dll`.

- Project: https://github.com/projectM-visualizer/projectm
- License: GNU Lesser General Public License v2.1
- Text: [licenses/LGPL-2.1.txt](licenses/LGPL-2.1.txt)
- Source for the Windows build: https://github.com/projectM-visualizer/projectm/tree/569b46e305eeb7c4c23ba09cd24a471c1e940d90

The LGPL allows a modified projectM DLL to replace the bundled library.

The same projectM tree vendors these libraries into `projectM-4.dll`:

| Component | License | Credit |
| --- | --- | --- |
| projectM-eval `22fb0cfd8f2dfbcd2b68f2443e7f44e19b32c09a` | MIT | [licenses/PROJECTM-EVAL-LICENSE.txt](licenses/PROJECTM-EVAL-LICENSE.txt) |
| hlslparser | MIT | Unknown Worlds Entertainment. [licenses/HLSLPARSER-LICENSE.txt](licenses/HLSLPARSER-LICENSE.txt) |
| GLM | Happy Bunny or MIT | G-Truc Creation. [licenses/GLM-LICENSE.txt](licenses/GLM-LICENSE.txt) |
| stb_image | MIT or public domain | Sean Barrett. [licenses/STB-IMAGE-LICENSE.txt](licenses/STB-IMAGE-LICENSE.txt) |
| glad 2.0.8 | WTFPL or CC0-1.0, and Apache-2.0 | [licenses/APACHE-2.0.txt](licenses/APACHE-2.0.txt) |

## FreeType

Portions of this software are copyright (c) The FreeType Project (www.freetype.org). All rights reserved.

- License: FreeType License (FTL)
- Text: [licenses/FTL.TXT](licenses/FTL.TXT)
- The Windows baker also ships `freetype.dll`.

The vcpkg FreeType build also redistributes these runtime DLLs next to `lumibake.exe`:

| Component | License | Credit |
| --- | --- | --- |
| zlib | zlib License | Jean-loup Gailly and Mark Adler. [licenses/ZLIB-LICENSE.txt](licenses/ZLIB-LICENSE.txt) |
| libpng | PNG Reference Library License | [licenses/LIBPNG-LICENSE.txt](licenses/LIBPNG-LICENSE.txt) |
| bzip2 | BSD-style bzip2 license | Julian Seward. [licenses/BZIP2-LICENSE.txt](licenses/BZIP2-LICENSE.txt) |
| brotli | MIT | The Brotli Authors. [licenses/BROTLI-LICENSE.txt](licenses/BROTLI-LICENSE.txt) |

## Cream of the Crop presets

Jason Fletcher's curated MilkDrop preset pack, maintained with projectM.

- Project: https://github.com/projectM-visualizer/presets-cream-of-the-crop
- Pack notice: [licenses/CREAM-OF-THE-CROP.txt](licenses/CREAM-OF-THE-CROP.txt)
- Source pin: commit `0180df21f5e0bd39b9060cc5de420ed2f1f9e509`

The pack notice records that most presets were released without a named license and are treated as public domain, with a takedown path through the projectM team.

## ffmpeg

The Windows package ships Gyan Doshi's static `ffmpeg.exe` and `ffprobe.exe` 7.1.1 essentials builds. lumibake starts those programs as separate processes.

- Builds: https://www.gyan.dev/ffmpeg/builds/
- Mirror: https://github.com/GyanD/codexffmpeg/releases/tag/7.1.1
- License: GPLv3
- Text: [licenses/GPL-3.0.txt](licenses/GPL-3.0.txt)
- FFmpeg source tarball: https://ffmpeg.org/releases/ffmpeg-7.1.1.tar.xz
- FFmpeg commit used by the Gyan 7.1.1 build: https://github.com/FFmpeg/FFmpeg/commit/db69d06eeeab4f46da15030a80d539efb4503ca8
- Build notes and binaries: https://github.com/GyanD/codexffmpeg/releases/tag/7.1.1
- Gyan build scripts: https://github.com/GyanD/media-autobuild_suite
- The installed `ffmpeg` folder also keeps the Gyan zip `LICENSE` and `README.txt`, which name the FFmpeg revision and the statically linked libraries.

Those locations are the corresponding source pointers shipped with this package. Gyan's static essentials build links additional GPL libraries such as x264. The zip README is the library list for those binaries.

## NSSM

NSSM registers the `LumibakeBaker` Windows service.

- Project: https://nssm.cc/
- License: public domain
- Build: `nssm-2.24-101-g897c7ad`

## Velopack

The MSI wizard, Setup.exe bootstrap, and self-updater use Velopack.

- Project: https://velopack.io/
- License: MIT
- Copyright: Caelan Sayler and Velopack Ltd.
- Text: [licenses/VELOPACK-LICENSE.txt](licenses/VELOPACK-LICENSE.txt)

## Tray Python stack

`LumibakeTray.exe` is a PyInstaller bundle.

| Component | License | Credit |
| --- | --- | --- |
| Python 3.12 | PSF | [licenses/PYTHON-LICENSE.txt](licenses/PYTHON-LICENSE.txt) |
| Velopack Python bindings | MIT | [licenses/VELOPACK-LICENSE.txt](licenses/VELOPACK-LICENSE.txt) |
| pystray 0.19.5 | LGPLv3 | Moses Palmér. Source: https://github.com/moses-palmer/pystray/tree/v0.19.5 and https://files.pythonhosted.org/packages/5c/64/927a4b9024196a4799eba0180e0ca31568426f258a4a5c90f87a97f51d28/pystray-0.19.5-py2.py3-none-any.whl. Text: [licenses/LGPL-3.0.txt](licenses/LGPL-3.0.txt) and [licenses/GPL-3.0.txt](licenses/GPL-3.0.txt) |
| Pillow 13.0.0 | MIT-CMU | [licenses/PILLOW-LICENSE.txt](licenses/PILLOW-LICENSE.txt) |
| PyInstaller 6.22.3 | GPLv2-or-later with bootloader exception | [licenses/PYINSTALLER-COPYING.txt](licenses/PYINSTALLER-COPYING.txt) |
