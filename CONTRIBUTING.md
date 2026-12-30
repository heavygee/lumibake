# Contributing

Features and bugs need a GitHub Issue before implementation work.

## Setup

Install the packages in the README, then from the repo root:

```bash
git clone --branch n13.0.19.0 --depth 1 https://github.com/FFmpeg/nv-codec-headers.git /tmp/nv-codec-headers-13.0
bash scripts/build.sh -DNVENC_INCLUDE_DIR=/tmp/nv-codec-headers-13.0/include
```

## Tests

```bash
cmake -S . -B build -DLUMIBAKE_BUILD_BAKER=OFF
cmake --build build
ctest --test-dir build --output-on-failure
bash scripts/owasp-gate.sh --self-test
bash scripts/owasp-gate.sh
```

GPU bake is a host burn. CI runs the playlist unit tests, the Windows installer and license contract tests, and a GitHub-hosted Windows pack of `lumibake-win.msi` plus `lumibake-win-Setup.exe`.

On Windows:

```powershell
powershell -File scripts\build-windows.ps1 -TestsOnly
powershell -File scripts\build-windows.ps1
```

The Windows build needs Visual Studio 2026, projectM 4.2, and FreeType. `PROJECTM4_ROOT`, `FREETYPE_ROOT`, `LUMIBAKE_PRESET_DIR`, and `LUMIBAKE_TEXTURE_DIR` point at the local installs.

## Commits

Use Conventional Commits: `feat`, `fix`, `docs`, `chore`, `ci`, `test`, `refactor`. Breaking changes use `feat!:` or a `BREAKING CHANGE:` footer.

## Pull requests

Default path is a branch and pull request. `main` requires a pull request and a green aggregate `ci` check.

Dependabot pull requests auto-merge when aggregate `ci` is green. Human pull requests stay manual unless labeled `automerge`.

Never bypass branch protection as routine. If protection blocks a merge, stop and ask the maintainer.

Do not commit secrets, media burns, or `.env` files.
