# Baker service

Listen and other clients talk to a GPU host over HTTP. The baker is a LAN service on the home network.

This page is the rebuild procedure after a disk wipe, OS reinstall, or lost GPU host.

## API

| Method | Path | Auth | Result |
| --- | --- | --- | --- |
| `GET` | `/healthz` | none | `ok` |
| `POST` | `/bake` | `Authorization: Bearer <token>` | `video/mp4` |

`POST /bake` is multipart: `audio` (WAV), optional `playlist`, optional `art` files. The playlist is the same five-column HUD contract as the CLI.

Default bind: `0.0.0.0:8766`. Pick another port when 8766 is already taken.

The process refuses to start when `LUMIBAKE_BAKE_TOKEN` is empty. Store the token in the host env file and in each client. Do not commit it.

## What a GPU host needs

| Item | Role |
| --- | --- |
| NVIDIA driver with NVENC | Encode |
| Git clone of this repo on `main` | Scripts and baker sources |
| `lumibake` binary | Windows: `build\Release\lumibake.exe`. Linux: `bin/lumibake` |
| ffmpeg whose NVENC API matches the driver | Windows encode path. Set `LUMIBAKE_FFMPEG` when PATH points at a newer build |
| projectM preset tree | `LUMIBAKE_PRESET_DIR` |
| Python 3 | Runs `scripts/bake-server.py`. The Windows installer skips the Microsoft Store `python` alias and prefers a real Python 3.12 install. |

The Windows baker is the `LumibakeBaker` service. It shows in the Services tab, starts with the machine, and runs with no console. WGL baking on the RTX 5090 host succeeded from Session 0 under LocalSystem. The service still needs the NVIDIA driver and the bake token.

A host that compiles keeps Visual Studio, CMake, projectM 4.2, and FreeType. A runtime-only host receives `lumibake.exe` plus DLLs from the compiler. Windows OpenSSH SFTP copies have truncated large files. Use `scp -O` for the binary, DLLs, ffmpeg, and presets.

Service state on Windows lives in `%ProgramData%\lumibake-baker\`: `baker.env`, `nssm.exe`, `baker.log`, `baker.err.log`, and `jobs\`. A leftover `%LOCALAPPDATA%\lumibake-baker\baker.env` is read once during migration. `LumibakeBakerUpdate` polls GitHub every 15 minutes with a hidden PowerShell window.

## Rebuild from GitHub

1. Install the NVIDIA driver, Git, Python 3, and OpenSSH.
2. Clone `https://github.com/heavygee/lumibake.git` and check out `main`.
3. Restore ffmpeg and the preset tree. Copy them from a surviving baker with `scp -O` when that host still exists.
4. Recover `LUMIBAKE_BAKE_TOKEN` from a remaining `baker.env` or from the client env. If every copy is gone, mint a new token and write it to every baker plus every client.
5. Build on a compiler host (`scripts\build-windows.ps1` on Windows, `scripts/build.sh` on Linux).
6. Install the service.

Windows, from the clone root:

```powershell
$env:LUMIBAKE_BAKE_TOKEN = "<token>"
powershell -File scripts/install-windows-baker.ps1 -FfmpegDir "<ffmpeg bin dir>" -PresetDir "<preset dir>"
```

Linux:

```bash
LUMIBAKE_BAKE_TOKEN=... bash scripts/install-linux-baker.sh
```

The Windows installer writes `baker.env`, registers the `LumibakeBaker` service, creates the hidden update task, opens the bake port on the firewall, and starts the baker. The Linux installer writes a systemd user service and a 15-minute update timer.

7. Copy the compiler runtime onto any host that cannot build, then restart that baker.

## Verify

```bash
curl -sS -m 5 http://<baker-host>:8766/healthz
```

The reply should be `ok`. Then POST a short WAV to `/bake` with the bearer token and confirm the reply is `video/mp4` with an H.264 stream. A host that answers health but fails the bake stays out of the client ring.

## GitHub updates

Each host polls `origin/main` every fifteen minutes. A moved HEAD fast-forwards, rebuilds when the host can compile, and restarts the baker. A runtime-only host keeps the existing binary when CMake is absent.

## Ring

Clients should try bakers in order and skip a host whose `/healthz` fails. Add a host to the ring only after a real NVENC bake succeeds.

## Rollback

Stop the baker, restore the previous binary and DLLs, start the baker, and re-check `/healthz` plus a short bake. To take a host out of a client ring, drop its URL from the client env and restart the client. Windows logs are `%ProgramData%\lumibake-baker\baker.log`.
