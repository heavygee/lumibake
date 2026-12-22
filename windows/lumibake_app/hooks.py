"""Classify Velopack hook arguments and the baker service flag."""

from __future__ import annotations


HOOKS = {
    "--veloapp-install": "install",
    "--veloapp-updated": "updated",
    "--veloapp-obsolete": "obsolete",
    "--veloapp-uninstall": "uninstall",
}


def classify_startup(argv: list[str]) -> tuple[str, str | None]:
    args = list(argv[1:] if argv else [])
    if "--baker" in args:
        return "baker", None
    for index, arg in enumerate(args):
        kind = HOOKS.get(arg)
        if kind:
            version = args[index + 1] if index + 1 < len(args) else None
            return kind, version
    return "tray", None
