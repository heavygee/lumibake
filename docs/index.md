# lumibake

Bake MilkDrop visuals from audio, faster than realtime.

![MilkDrop presets baked by lumibake](media/demo.webp)

```bash
git clone https://github.com/heavygee/lumibake.git
cd lumibake
bash scripts/install-projectm42.sh
bash scripts/build.sh -DNVENC_INCLUDE_DIR=/tmp/nv-codec-headers-13.0/include -DPROJECTM4_ROOT=/home/heavygee/opt/projectm-4.2
./bin/lumibake mix.wav out.mp4 1280 720 playlist.txt
```

- **Repository:** [github.com/heavygee/lumibake](https://github.com/heavygee/lumibake)
- **Support:** [SUPPORT.md](https://github.com/heavygee/lumibake/blob/main/SUPPORT.md)

## Quick links

| Topic | Page |
| --- | --- |
| CLI, playlist, HUD, and settings | [Usage](usage.md) |
| Beat lock evidence | [Beat sync test](sync-test.md) |
| How the baker is structured | [Architecture](architecture.md) |
| Windows MSI wizard, Setup.exe, tray, self-update, and LAN baker rebuild | [Baker service](baker-service.md) |
| Third-party licenses and credits | [THIRD-PARTY-NOTICES.md](https://github.com/heavygee/lumibake/blob/main/THIRD-PARTY-NOTICES.md) |
| Host, codec, and clock limits | [Bake limits](bake-limits.md) |
| Report bugs | [Issues](https://github.com/heavygee/lumibake/issues) |
