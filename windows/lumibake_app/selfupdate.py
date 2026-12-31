"""Let a baker update itself, and never in the middle of a bake."""

from __future__ import annotations

import os
import subprocess
import threading
import time
import urllib.error
import urllib.request
from pathlib import Path
from typing import Any, Callable

from .envfile import default_env_path, load_env_map
from .layout import app_root
from .update import check_for_updates, download

TASK = "LumibakeBakerApply"
FIRST_CHECK_SECONDS = 120
CHECK_SECONDS = 15 * 60


def drain() -> bool:
    """Ask the local baker to stop taking work. False while it is baking."""
    port = (load_env_map(default_env_path()).get("LUMIBAKE_BAKE_PORT") or "8766").strip()
    request = urllib.request.Request(f"http://127.0.0.1:{port}/drain", data=b"", method="POST")
    try:
        with urllib.request.urlopen(request, timeout=5):
            return True
    except urllib.error.HTTPError as err:
        # An older server has no /drain; anything else means it is not free.
        return err.code == 404
    except urllib.error.URLError as err:
        # Nothing listening means nothing baking. A slow answer means busy.
        return isinstance(err.reason, ConnectionRefusedError)
    except OSError:
        return False


def apply_commands(update_exe: Path) -> list[list[str]]:
    """A one-off SYSTEM task, so stopping the service does not take the updater with it."""
    action = f'"{update_exe}" --silent apply --norestart'
    return [
        ["schtasks", "/Create", "/TN", TASK, "/TR", action, "/SC", "ONCE", "/ST", "00:00", "/RU", "SYSTEM", "/F"],
        ["schtasks", "/Run", "/TN", TASK],
    ]


def launch_apply() -> None:
    update_exe = app_root().parent / "Update.exe"
    if not update_exe.is_file():
        raise FileNotFoundError(f"{update_exe} missing")
    for command in apply_commands(update_exe):
        subprocess.run(command, capture_output=True, text=True, check=True)


def update_once(
    check: Callable[[], Any] = check_for_updates,
    fetch: Callable[[Any], None] = download,
    gate: Callable[[], bool] = drain,
    apply: Callable[[], None] = launch_apply,
) -> str:
    info = check()
    if not info:
        return "current"
    # Download first: the baker keeps working until the new version is on disk.
    fetch(info)
    if not gate():
        return "busy"
    apply()
    return "applying"


def _loop() -> None:
    time.sleep(FIRST_CHECK_SECONDS)
    while True:
        try:
            outcome = update_once()
            if outcome != "current":
                print(f"self-update: {outcome}", flush=True)
        except Exception as exc:
            print(f"self-update failed: {exc}", flush=True)
        time.sleep(CHECK_SECONDS)


def start_self_update() -> None:
    """Only an installed Windows build can replace itself."""
    if os.name == "nt" and (app_root().parent / "Update.exe").is_file():
        threading.Thread(target=_loop, daemon=True).start()
