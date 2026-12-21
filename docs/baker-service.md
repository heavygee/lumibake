# Baker service

Listen and other estate clients talk to a GPU host over HTTP. The baker is a LAN service, not a public proxy.

## API

| Method | Path | Auth | Result |
| --- | --- | --- | --- |
| `GET` | `/healthz` | none | `ok` |
| `POST` | `/bake` | `Authorization: Bearer <token>` | `video/mp4` |

`POST /bake` is multipart: `audio` (WAV), optional `playlist`, optional `art` files. The playlist is the same five-column HUD contract as the CLI.

Default bind: `0.0.0.0:8766`. Port 8765 stays free for Teemo ScreenCue.

## Install

Windows GPU host, from the repo root, with `LUMIBAKE_BAKE_TOKEN` set:

```powershell
powershell -File scripts/install-windows-baker.ps1
```

Linux GPU host:

```bash
LUMIBAKE_BAKE_TOKEN=... bash scripts/install-linux-baker.sh
```

## GitHub updates

Each host polls `origin/main` every fifteen minutes. A moved HEAD fast-forwards, rebuilds when the host can compile, and restarts the baker.

OOS-WIN10 is the Windows compiler. Teemo has no Visual Studio, so `scripts/sync-estate-bakers.sh` copies the Win10 `lumibake.exe` and DLLs onto Teemo after that rebuild. Studio joins the same poll when Janus is back in Linux.

## Ring

Clients should try bakers in order and skip a host whose `/healthz` fails. Studio uses the same contract when Janus is in Linux. A GTX 1080 host stays in the ring only after a real NVENC bake succeeds.
