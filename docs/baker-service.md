# Baker service

Listen and other clients talk to a GPU host over HTTP. The baker is a LAN service on the home network.

This page is the rebuild procedure after a disk wipe, OS reinstall, or lost GPU host.

## A bake over HTTP

```mermaid
sequenceDiagram
    participant C as Client
    participant B as Baker
    participant L as lumibake
    C->>B: GET /healthz
    B-->>C: ok
    C->>B: POST /bake with WAV, playlist, art
    B->>L: start a bake
    loop while the bake runs
        C->>B: GET /progress and GET /preview.jpg
        B-->>C: render position and newest frame
    end
    L-->>B: out.mp4
    B-->>C: video/mp4
```

## API

| Method | Path | Auth | Result |
| --- | --- | --- | --- |
| `GET` | `/healthz` | none | `ok` |
| `POST` | `/drain` | loopback only | stop taking bakes before an update; 409 while baking |
| `GET` | `/version` | none | JSON: server version, baker binary hash, `preview: true`, `progress: true` |
| `GET` | `/preview.jpg` | `Authorization: Bearer <token>` | newest frame of the bake in flight; 404 when idle. Send `X-Bake-Id` on `POST /bake` and here to see only your own render |
| `GET` | `/progress` | `Authorization: Bearer <token>` | tail of the render progress (`out_time_us=…`); empty when idle. Takes `X-Bake-Id` like `/preview.jpg` |
| `POST` | `/bake` | `Authorization: Bearer <token>` | `video/mp4` |

`POST /bake` is multipart: `audio` (WAV), optional `playlist`, optional `art` files. The playlist is the same five-column HUD contract as the CLI.

Default bind: `0.0.0.0:8766`. Pick another port when 8766 is already taken.

The process refuses to start when `LUMIBAKE_BAKE_TOKEN` is empty. Store the token in the host env file and in each client. Do not commit it.

## Windows install

Download **lumibake-win.msi** from [GitHub Releases](https://github.com/heavygee/lumibake/releases) and run the wizard. The wizard shows the MIT license. Velopack's MSI path does not bootstrap the Visual C++ runtime. If `lumibake.exe` fails to start after the wizard, run Setup.exe once. Silent and Visual C++ bootstrap install:

```powershell
.\lumibake-win-Setup.exe --silent
```

The installer writes the baker, DLLs, ffmpeg, presets, NSSM, `LICENSE`, `THIRD-PARTY-NOTICES.md`, and `licenses\` under the Velopack install dir and starts the tray app. Windows asks for elevation once so lumibake can register the `LumibakeBaker` service and open TCP 8766. Right-click the tray icon to start or stop the baker, or to check for updates. The tray also checks GitHub Releases every 15 minutes.

A fresh install reuses `%ProgramData%\lumibake-baker\baker.env` when that file already holds `LUMIBAKE_BAKE_TOKEN`. Otherwise it mints a token and writes it there. Copy that token into the client env.

The Windows host still needs an NVIDIA driver with NVENC. Visual Studio, a git clone, and a compiler box are for development builds.

## What a GPU host needs

| Item | Role |
| --- | --- |
| NVIDIA driver with NVENC | Encode |
| Windows: `lumibake-win.msi` wizard, or `lumibake-win-Setup.exe` for silent/bootstrap | Baker, tray, ffmpeg, presets, self-update |
| Linux: Git clone plus `scripts/install-linux-baker.sh` | systemd user baker |
| projectM preset tree | Bundled on Windows as `presets`. Linux uses `LUMIBAKE_PRESET_DIR` |

The Windows baker is the `LumibakeBaker` service. It shows in the Services tab, starts with the machine, and runs with no console. WGL baking on an RTX 5090 host succeeded from Session 0 under LocalSystem.

Service state on Windows lives in `%ProgramData%\lumibake-baker\`: `baker.env`, `nssm.exe`, `baker.log`, `baker.err.log`, and `jobs\`.

## Linux rebuild from GitHub

1. Install the NVIDIA driver, Git, Python 3, CMake, and the EGL/GL/FreeType headers.
2. Clone `https://github.com/heavygee/lumibake.git` and check out `main`.
3. Build with `scripts/build.sh`.
4. Recover `LUMIBAKE_BAKE_TOKEN` from a remaining `baker.env` or from the client env. If every copy is gone, mint a new token and write it to every baker plus every client.
5. Install the service:

```bash
LUMIBAKE_BAKE_TOKEN=... bash scripts/install-linux-baker.sh
```

## Verify

```bash
curl -sS -m 5 http://<baker-host>:8766/healthz
```

The reply should be `ok`. Then POST a short WAV to `/bake` with the bearer token and confirm the reply is `video/mp4` with an H.264 stream. A host that answers health but fails the bake stays out of the client ring.

## Updates

Windows installs check GitHub Releases through Velopack on tray startup, from Check for updates, and every 15 minutes while the tray is open. Linux hosts poll `origin/main` every fifteen minutes, rebuild, and restart the baker.

The `LumibakeBaker` service also checks Releases itself, two minutes after it starts and every 15 minutes, so a host with no tray stays current. It applies through a one-off SYSTEM scheduled task (`LumibakeBakerApply`).

No updater restarts a baker mid-bake: each first calls `POST /drain` (loopback only), which answers 409 while a bake is in progress. A drained baker answers `/healthz` and `/bake` with 503 for up to 15 minutes.

## Ring

Clients should try bakers in order and skip a host whose `/healthz` fails. Add a host to the ring only after a real NVENC bake succeeds.

## Rollback

On Windows, install the previous MSI or Setup.exe, or let Velopack apply the previous full package, then re-check `/healthz` plus a short bake. To take a host out of a client ring, drop its URL from the client env and restart the client. Windows logs are `%ProgramData%\lumibake-baker\baker.log`.
