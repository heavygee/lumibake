#!/usr/bin/env python3
"""The service's own updater. No Windows or Velopack required."""

from __future__ import annotations

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "windows"))

from lumibake_app.selfupdate import apply_commands, update_once  # noqa: E402


class SelfUpdateTests(unittest.TestCase):
    def run_once(self, info, free: bool):
        steps: list[str] = []
        outcome = update_once(
            check=lambda: info,
            fetch=lambda _: steps.append("download"),
            gate=lambda: free,
            apply=lambda: steps.append("apply"),
        )
        return outcome, steps

    def test_nothing_newer_does_nothing(self) -> None:
        self.assertEqual(self.run_once(None, True), ("current", []))

    def test_never_applies_mid_bake(self) -> None:
        self.assertEqual(self.run_once("new", False), ("busy", ["download"]))

    def test_applies_when_free(self) -> None:
        self.assertEqual(self.run_once("new", True), ("applying", ["download", "apply"]))

    def test_applies_outside_the_service(self) -> None:
        create, run = apply_commands(Path("C:/x/Update.exe"))
        self.assertIn("SYSTEM", create)
        self.assertEqual(run[:2], ["schtasks", "/Run"])


if __name__ == "__main__":
    unittest.main()
