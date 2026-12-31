"""Run the LAN bake server from the packaged app."""

from __future__ import annotations

import email.parser
import email.policy
import http.server
import os
import runpy
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

from .envfile import apply_env_file, default_env_path
from .layout import app_root
from .selfupdate import start_self_update

# bake-server.py is loaded later with runpy. Keep its stdlib imports visible to
# PyInstaller so the frozen tray can serve /healthz.
_BAKE_SERVER_STDLIB = (
    email.parser,
    email.policy,
    http.server,
    shutil,
    subprocess,
    tempfile,
)


def _server_script() -> Path:
    root = app_root()
    candidates = [
        root / "bake-server.py",
        root / "scripts" / "bake-server.py",
        Path(__file__).resolve().parents[2] / "scripts" / "bake-server.py",
    ]
    for path in candidates:
        if path.is_file():
            return path
    raise FileNotFoundError("bake-server.py missing from the lumibake install")


def run_baker() -> None:
    env_path = default_env_path()
    if env_path.is_file():
        apply_env_file(env_path)
    ffmpeg = (os.environ.get("LUMIBAKE_FFMPEG") or "").strip()
    if ffmpeg:
        folder = str(Path(ffmpeg).parent)
        os.environ["Path"] = folder + os.pathsep + os.environ.get("Path", "")
        os.environ["PATH"] = os.environ["Path"]
    server = _server_script()
    sys.argv = [str(server)]
    # The service has no tray to check for releases, so it does that itself.
    start_self_update()
    runpy.run_path(str(server), run_name="__main__")
