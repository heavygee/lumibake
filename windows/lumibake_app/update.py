"""Velopack GitHub Releases self-update."""

from __future__ import annotations

from typing import Any, Callable

GITHUB_REPO = "https://github.com/heavygee/lumibake"


def update_feed_url() -> str:
    return "https://api.github.com/repos/heavygee/lumibake/releases/latest"


def bootstrap_velopack(
    *,
    on_install: Callable[..., None] | None = None,
    on_update: Callable[..., None] | None = None,
    on_obsolete: Callable[..., None] | None = None,
    on_uninstall: Callable[..., None] | None = None,
) -> None:
    try:
        import velopack
    except Exception:
        return
    app = velopack.App()
    if on_install is not None:
        app = app.on_after_install_fast_callback(on_install)
    if on_update is not None:
        app = app.on_after_update_fast_callback(on_update)
    if on_obsolete is not None:
        app = app.on_before_update_fast_callback(on_obsolete)
    if on_uninstall is not None:
        app = app.on_before_uninstall_fast_callback(on_uninstall)
    # Never apply a pending download at startup: it skips the drain check, and
    # in the service the process exits and takes the updater down with it, over
    # and over. selfupdate (and the tray) apply once the baker is free.
    app = app.set_auto_apply_on_startup(False)
    try:
        app.run()
    except Exception:
        pass


def _manager() -> Any:
    try:
        import velopack
    except Exception:
        return None
    try:
        source = velopack.GithubSource(GITHUB_REPO, None, False)
        return velopack.UpdateManager(source)
    except Exception:
        return None


def check_for_updates() -> Any:
    manager = _manager()
    if manager is None:
        return None
    return manager.check_for_updates()


def download(update_info: Any) -> None:
    manager = _manager()
    if manager is None:
        raise RuntimeError("lumibake is not installed via Setup.exe")
    manager.download_updates(update_info)


def download_and_apply(update_info: Any) -> None:
    manager = _manager()
    if manager is None:
        raise RuntimeError("lumibake is not installed via Setup.exe")
    manager.download_updates(update_info)
    manager.apply_updates_and_restart(update_info)
