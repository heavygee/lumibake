#!/usr/bin/env python3
"""Windows installer license, credit, and notice contract. No GPU required."""

from __future__ import annotations

import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
PACK = (ROOT / "scripts" / "build-velopack.ps1").read_text(encoding="utf-8")
NOTICES = ROOT / "THIRD-PARTY-NOTICES.md"
LICENSE_DIR = ROOT / "licenses"

REQUIRED_LICENSE_FILES = (
    "LGPL-2.1.txt",
    "LGPL-3.0.txt",
    "GPL-3.0.txt",
    "FTL.TXT",
    "CREAM-OF-THE-CROP.txt",
    "PYINSTALLER-COPYING.txt",
    "PILLOW-LICENSE.txt",
    "PYTHON-LICENSE.txt",
    "VELOPACK-LICENSE.txt",
    "HLSLPARSER-LICENSE.txt",
    "PROJECTM-EVAL-LICENSE.txt",
    "GLM-LICENSE.txt",
    "STB-IMAGE-LICENSE.txt",
    "APACHE-2.0.txt",
    "ZLIB-LICENSE.txt",
    "LIBPNG-LICENSE.txt",
    "BZIP2-LICENSE.txt",
    "BROTLI-LICENSE.txt",
)

NOTICE_NEEDLES = (
    "projectM",
    "LGPL",
    "FreeType",
    "FreeType Project",
    "Cream of the Crop",
    "ffmpeg",
    "GPLv3",
    "NSSM",
    "public domain",
    "Velopack",
    "pystray",
    "PyInstaller",
    "Pillow",
    "corresponding source",
    "zlib",
    "libpng",
    "bzip2",
    "brotli",
)


class WindowsLicenseTests(unittest.TestCase):
    def test_third_party_notices_exist_and_credit_bundled_runtimes(self) -> None:
        self.assertTrue(NOTICES.is_file(), "THIRD-PARTY-NOTICES.md missing")
        text = NOTICES.read_text(encoding="utf-8")
        for needle in NOTICE_NEEDLES:
            self.assertIn(needle, text)

    def test_upstream_license_texts_are_vendored(self) -> None:
        self.assertTrue((ROOT / "LICENSE").is_file())
        for name in REQUIRED_LICENSE_FILES:
            path = LICENSE_DIR / name
            self.assertTrue(path.is_file(), f"missing licenses/{name}")
            self.assertGreater(path.stat().st_size, 80, f"licenses/{name} is too small")

    def test_pack_script_ships_notices_and_wizard_license(self) -> None:
        self.assertIn("THIRD-PARTY-NOTICES.md", PACK)
        self.assertIn("licenses", PACK)
        self.assertIn("--instLicense", PACK)
        self.assertIn("--msi", PACK)
        self.assertIn("LICENSE", PACK)


if __name__ == "__main__":
    unittest.main()
