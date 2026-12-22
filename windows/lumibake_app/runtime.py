"""Start or stop the baker through the Windows service, or as a user process."""

from __future__ import annotations

import os
import subprocess
import sys
from pathlib import Path

from .layout import app_root
from .service import service_exists, service_running, start_service, stop_service

_CHILD: subprocess.Popen[bytes] | None = None


def baker_command() -> list[str]:
    exe = Path(sys.executable)
    if getattr(sys, "frozen", False) or exe.name.lower() == "lumibaketray.exe":
        return [str(exe), "--baker"]
    tray = app_root() / "LumibakeTray.exe"
    if tray.is_file():
        return [str(tray), "--baker"]
    return [sys.executable, "-m", "lumibake_app", "--baker"]


def process_running() -> bool:
    return _CHILD is not None and _CHILD.poll() is None


def start_baker() -> None:
    global _CHILD
    if service_exists():
        if not service_running():
            start_service()
        return
    if process_running():
        return
    creationflags = 0
    if os.name == "nt":
        creationflags = getattr(subprocess, "CREATE_NO_WINDOW", 0)
    _CHILD = subprocess.Popen(baker_command(), cwd=str(app_root()), creationflags=creationflags)


def stop_baker() -> None:
    global _CHILD
    if service_exists():
        stop_service()
    if _CHILD is not None and _CHILD.poll() is None:
        _CHILD.terminate()
        try:
            _CHILD.wait(timeout=8)
        except Exception:
            _CHILD.kill()
    _CHILD = None
