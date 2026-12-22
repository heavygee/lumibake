#!/usr/bin/env python3
"""Load baker.env, then run the LAN bake server with no console."""

from __future__ import annotations

import os
import runpy
from pathlib import Path


def candidate_env_files() -> list[Path]:
    paths: list[Path] = []
    override = (os.environ.get("LUMIBAKE_BAKER_ENV") or "").strip()
    if override:
        paths.append(Path(override))
    program_data = os.environ.get("ProgramData") or r"C:\ProgramData"
    paths.append(Path(program_data) / "lumibake-baker" / "baker.env")
    local = os.environ.get("LOCALAPPDATA") or ""
    if local:
        paths.append(Path(local) / "lumibake-baker" / "baker.env")
    return paths


def load_env_file(path: Path) -> None:
    for raw in path.read_text(encoding="utf-8").splitlines():
        line = raw.strip()
        if not line or line.startswith("#") or "=" not in line:
            continue
        key, value = line.split("=", 1)
        os.environ[key.strip()] = value.strip()


def prepend_ffmpeg_dir() -> None:
    ffmpeg = (os.environ.get("LUMIBAKE_FFMPEG") or "").strip()
    if not ffmpeg:
        return
    folder = str(Path(ffmpeg).parent)
    os.environ["Path"] = folder + os.pathsep + os.environ.get("Path", "")


def main() -> None:
    loaded = False
    for path in candidate_env_files():
        if path.is_file():
            load_env_file(path)
            loaded = True
            break
    if not loaded and not (os.environ.get("LUMIBAKE_BAKE_TOKEN") or "").strip():
        raise SystemExit("baker.env is missing")
    prepend_ffmpeg_dir()
    server = Path(__file__).resolve().parent / "bake-server.py"
    runpy.run_path(str(server), run_name="__main__")


if __name__ == "__main__":
    main()
