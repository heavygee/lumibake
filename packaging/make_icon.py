#!/usr/bin/env python3
"""Write packaging/lumibake.ico for the tray app and Velopack Setup.exe."""

from pathlib import Path

from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "packaging" / "lumibake.ico"


def main() -> None:
    image = Image.new("RGBA", (256, 256), (17, 17, 17, 255))
    draw = ImageDraw.Draw(image)
    draw.ellipse((24, 24, 232, 232), fill=(244, 196, 48, 255))
    draw.rectangle((112, 64, 144, 192), fill=(17, 17, 17, 255))
    image.save(OUT, sizes=[(16, 16), (32, 32), (48, 48), (256, 256)])
    print(OUT)


if __name__ == "__main__":
    main()
