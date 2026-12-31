"""Tray entry, baker service mode, and Velopack hooks."""

from __future__ import annotations

import os
import sys
import threading
import time
import urllib.request
from pathlib import Path

from .baker import run_baker
from .envfile import default_env_path, load_env_map, write_baker_env
from .hooks import classify_startup
from .layout import app_root, packaged_layout
from .runtime import start_baker, stop_baker
from .selfupdate import drain
from .service import (
    install_service,
    remove_legacy_update_task,
    remove_service,
    service_exists,
    service_running,
)
from .token import ensure_bake_token
from .tray import run_tray
from .update import bootstrap_velopack, check_for_updates, download_and_apply


def _is_admin() -> bool:
    if os.name != "nt":
        return False
    try:
        import ctypes

        return bool(ctypes.windll.shell32.IsUserAnAdmin())
    except Exception:
        return False


def _message(text: str, title: str = "lumibake") -> None:
    if os.name != "nt":
        print(text, flush=True)
        return
    try:
        import ctypes

        ctypes.windll.user32.MessageBoxW(None, text, title, 0x40)
    except Exception:
        print(text, flush=True)


def _elevate_install() -> None:
    import ctypes

    exe = sys.executable
    ctypes.windll.shell32.ShellExecuteW(None, "runas", exe, "--install-service", None, 1)


def _prepare_install(*, allow_elevate: bool = True) -> str:
    root = app_root()
    layout = packaged_layout(root)
    env_path = default_env_path()
    token = ensure_bake_token(env_path)
    write_baker_env(env_path, token=token, layout=layout, workdir=env_path.parent / "jobs")
    remove_legacy_update_task()
    tray = layout.tray_exe if layout.tray_exe.is_file() else Path(sys.executable)
    if os.name == "nt" and not _is_admin():
        if allow_elevate:
            _elevate_install()
            return token
        raise PermissionError("LumibakeBaker service install needs elevation")
    install_service(tray, layout.root, env_path)
    _open_firewall(8766)
    return token


def _open_firewall(port: int) -> None:
    import subprocess

    subprocess.run(
        ["netsh", "advfirewall", "firewall", "delete", "rule", "name=lumibake-baker"],
        capture_output=True,
        text=True,
        check=False,
    )
    proc = subprocess.run(
        [
            "netsh",
            "advfirewall",
            "firewall",
            "add",
            "rule",
            "name=lumibake-baker",
            "dir=in",
            "action=allow",
            "protocol=TCP",
            f"localport={port}",
        ],
        capture_output=True,
        text=True,
        check=False,
    )
    if proc.returncode != 0:
        raise RuntimeError((proc.stderr or proc.stdout or "firewall rule failed").strip())


def _health_ok() -> bool:
    port = (load_env_map(default_env_path()).get("LUMIBAKE_BAKE_PORT") or "8766").strip()
    try:
        with urllib.request.urlopen(f"http://127.0.0.1:{port}/healthz", timeout=1.5) as resp:
            return resp.status == 200 and resp.read() == b"ok"
    except Exception:
        return False


def _start() -> None:
    try:
        if not service_exists():
            _prepare_install()
        start_baker()
    except Exception as exc:
        _message(f"Could not start the baker:\n{exc}")


def _stop() -> None:
    try:
        stop_baker()
    except Exception as exc:
        _message(f"Could not stop the baker:\n{exc}")


def _update() -> None:
    try:
        info = check_for_updates()
        if not info:
            _message("lumibake is already up to date.")
            return
        if not drain():
            _message("A bake is running. Update again when it has finished.")
            return
        stop_baker()
        download_and_apply(info)
    except Exception as exc:
        try:
            start_baker()
        except Exception:
            pass
        _message(f"Update failed:\n{exc}")


def _auto_update_loop() -> None:
    while True:
        time.sleep(15 * 60)
        try:
            info = check_for_updates()
            if info and drain():
                stop_baker()
                download_and_apply(info)
        except Exception:
            try:
                start_baker()
            except Exception:
                pass


def handle_hook(kind: str) -> int:
    if kind in {"install", "updated"}:
        _prepare_install(allow_elevate=False)
        return 0
    if kind == "obsolete":
        stop_baker()
        return 0
    if kind == "uninstall":
        stop_baker()
        remove_service()
        return 0
    return 0


def _hook_install(*_args: object) -> None:
    handle_hook("install")


def _hook_update(*_args: object) -> None:
    handle_hook("updated")


def _hook_obsolete(*_args: object) -> None:
    handle_hook("obsolete")


def _hook_uninstall(*_args: object) -> None:
    handle_hook("uninstall")


def main(argv: list[str] | None = None) -> int:
    bootstrap_velopack(
        on_install=_hook_install,
        on_update=_hook_update,
        on_obsolete=_hook_obsolete,
        on_uninstall=_hook_uninstall,
    )
    args = list(sys.argv if argv is None else argv)
    kind, _version = classify_startup(args)
    if kind == "baker":
        run_baker()
        return 0
    if "--install-service" in args[1:]:
        token = _prepare_install(allow_elevate=False)
        env_path = default_env_path()
        _message(
            "lumibake baker service is installed.\n\n"
            f"Bake token is in:\n{env_path}\n\n"
            "Copy LUMIBAKE_BAKE_TOKEN into the client env."
        )
        return 0 if token else 1
    if kind in {"install", "updated", "obsolete", "uninstall"}:
        return handle_hook(kind)
    minted = False
    env_path = default_env_path()
    before = load_env_map(env_path).get("LUMIBAKE_BAKE_TOKEN", "")
    try:
        if not env_path.is_file() or not service_running():
            token = _prepare_install()
            minted = bool(token) and token != before
    except Exception as exc:
        _message(f"lumibake installed, but the baker service is not running yet:\n{exc}")
    if minted:
        _message(
            "A bake token was written to:\n"
            f"{env_path}\n\n"
            "Copy LUMIBAKE_BAKE_TOKEN into the client env."
        )
    tooltip = "lumibake baker running" if _health_ok() else "lumibake baker stopped"
    threading.Thread(target=_auto_update_loop, daemon=True).start()
    run_tray(on_start=_start, on_stop=_stop, on_update=_update, tooltip=tooltip)
    return 0
