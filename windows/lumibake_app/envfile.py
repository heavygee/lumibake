"""Read and write %ProgramData%\\lumibake-baker\\baker.env."""

from __future__ import annotations

import os
from pathlib import Path

from .layout import PackagedLayout


def state_dir() -> Path:
    program_data = os.environ.get("ProgramData") or r"C:\ProgramData"
    return Path(program_data) / "lumibake-baker"


def legacy_env_path() -> Path:
    local = os.environ.get("LOCALAPPDATA") or ""
    if local:
        return Path(local) / "lumibake-baker" / "baker.env"
    return Path()


def default_env_path() -> Path:
    override = (os.environ.get("LUMIBAKE_BAKER_ENV") or "").strip()
    if override:
        return Path(override)
    return state_dir() / "baker.env"


def existing_env_maps() -> list[dict[str, str]]:
    maps = [load_env_map(default_env_path())]
    legacy = legacy_env_path()
    if legacy and legacy.is_file():
        maps.append(load_env_map(legacy))
    return maps


def load_env_map(path: Path) -> dict[str, str]:
    data: dict[str, str] = {}
    if not path.is_file():
        return data
    for raw in path.read_text(encoding="utf-8").splitlines():
        line = raw.strip()
        if not line or line.startswith("#") or "=" not in line:
            continue
        key, value = line.split("=", 1)
        data[key.strip()] = value.strip()
    return data


def apply_env_file(path: Path) -> dict[str, str]:
    data = load_env_map(path)
    for key, value in data.items():
        os.environ[key] = value
    return data


def write_baker_env(
    path: Path,
    *,
    token: str,
    layout: PackagedLayout,
    port: int = 8766,
    bind_host: str = "0.0.0.0",
    workdir: Path | None = None,
) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    jobs = workdir or (path.parent / "jobs")
    lines = [
        f"LUMIBAKE_BAKE_TOKEN={token}",
        f"LUMIBAKE_BAKE_HOST={bind_host}",
        f"LUMIBAKE_BAKE_PORT={port}",
        f"LUMIBAKE_BIN={layout.baker}",
        f"LUMIBAKE_BAKE_WORKDIR={jobs}",
        f"LUMIBAKE_FFMPEG={layout.ffmpeg_dir / 'ffmpeg.exe'}",
        f"LUMIBAKE_FFPROBE={layout.ffmpeg_dir / 'ffprobe.exe'}",
        f"LUMIBAKE_PRESET_DIR={layout.preset_dir}",
        f"LUMIBAKE_BAKER_ENV={path}",
        f"REPO={layout.root}",
    ]
    path.write_text("\n".join(lines) + "\n", encoding="ascii")
