"""System tray labels and the tray loop."""

from __future__ import annotations

from collections.abc import Callable


def tray_menu_labels() -> list[str]:
    return ["Start baker", "Stop baker", "Check for updates", "Quit tray"]


def run_tray(
    *,
    on_start: Callable[[], None],
    on_stop: Callable[[], None],
    on_update: Callable[[], None],
    tooltip: str = "lumibake baker",
) -> None:
    import pystray
    from PIL import Image, ImageDraw

    image = Image.new("RGB", (64, 64), "#111111")
    draw = ImageDraw.Draw(image)
    draw.ellipse((8, 8, 56, 56), fill="#f4c430")
    draw.rectangle((28, 18, 36, 46), fill="#111111")

    def quit_tray(icon: pystray.Icon, _item: object) -> None:
        icon.stop()

    menu = pystray.Menu(
        pystray.MenuItem("Start baker", lambda _icon, _item: on_start()),
        pystray.MenuItem("Stop baker", lambda _icon, _item: on_stop()),
        pystray.MenuItem("Check for updates", lambda _icon, _item: on_update()),
        pystray.MenuItem("Quit tray", quit_tray),
    )
    icon = pystray.Icon("lumibake", image, tooltip, menu)
    icon.run()
