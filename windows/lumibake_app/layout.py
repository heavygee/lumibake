"""Resolve the bundled baker, ffmpeg, and preset tree next to the app."""

from __future__ import annotations

from dataclasses import dataclass
from pathlib import Path


@dataclass(frozen=True)
class PackagedLayout:
    root: Path
    baker: Path
    ffmpeg_dir: Path
    preset_dir: Path
    tray_exe: Path


def packaged_layout(root: Path) -> PackagedLayout:
    root = Path(root)
    baker = root / "lumibake.exe"
    if not baker.is_file():
        raise FileNotFoundError(f"lumibake.exe missing under {root}")
    ffmpeg_dir = root / "ffmpeg"
    preset_dir = root / "presets"
    if not (ffmpeg_dir / "ffmpeg.exe").is_file():
        raise FileNotFoundError(f"ffmpeg.exe missing under {ffmpeg_dir}")
    if not preset_dir.is_dir():
        raise FileNotFoundError(f"presets missing under {root}")
    tray = root / "LumibakeTray.exe"
    return PackagedLayout(
        root=root,
        baker=baker,
        ffmpeg_dir=ffmpeg_dir,
        preset_dir=preset_dir,
        tray_exe=tray,
    )


def app_root() -> Path:
    if getattr(__import__("sys"), "frozen", False):
        return Path(__import__("sys").executable).resolve().parent
    return Path(__file__).resolve().parents[2]
