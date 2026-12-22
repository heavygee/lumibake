#!/usr/bin/env python3
"""Bake-server contract tests. No GPU required."""

from __future__ import annotations

import os
import socket
import subprocess
import sys
import tempfile
import time
import unittest
import urllib.error
import urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SERVER = ROOT / "scripts" / "bake-server.py"
TOKEN = "test-token-estate-baker"


def free_port() -> int:
    sock = socket.socket()
    sock.bind(("127.0.0.1", 0))
    port = sock.getsockname()[1]
    sock.close()
    return port


def wait_health(port: int, timeout: float = 5.0) -> None:
    deadline = time.time() + timeout
    last = None
    while time.time() < deadline:
        try:
            with urllib.request.urlopen(f"http://127.0.0.1:{port}/healthz", timeout=0.4) as resp:
                if resp.status == 200 and resp.read() == b"ok":
                    return
        except Exception as exc:  # noqa: BLE001
            last = exc
        time.sleep(0.05)
    raise AssertionError(f"baker never became healthy: {last}")


class BakeServerTests(unittest.TestCase):
    def setUp(self) -> None:
        self.tmp = tempfile.TemporaryDirectory()
        self.dir = Path(self.tmp.name)
        self.stub = self.dir / "fake-lumibake.py"
        self.stub.write_text(
            "\n".join(
                [
                    "import sys",
                    "from pathlib import Path",
                    "out = Path(sys.argv[2])",
                    "playlist = Path(sys.argv[5]) if len(sys.argv) > 5 else None",
                    "if playlist and playlist.is_file():",
                    "    text = playlist.read_text(encoding='utf-8')",
                    "    art = playlist.parent / 'cover.jpg'",
                    "    if 'cover.jpg' in text and not art.is_file():",
                    "        raise SystemExit('art missing')",
                    "out.write_bytes(b'remote-mp4-payload-xxxxxxxx-yyyyyyyy')",
                ]
            )
            + "\n",
            encoding="utf-8",
        )
        self.port = free_port()
        env = os.environ.copy()
        env.update(
            {
                "LUMIBAKE_BIN": str(self.stub),
                "LUMIBAKE_BAKE_TOKEN": TOKEN,
                "LUMIBAKE_BAKE_HOST": "127.0.0.1",
                "LUMIBAKE_BAKE_PORT": str(self.port),
                "LUMIBAKE_BAKE_WORKDIR": str(self.dir / "jobs"),
            }
        )
        self.proc = subprocess.Popen(
            [sys.executable, str(SERVER)],
            env=env,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
        )
        try:
            wait_health(self.port)
        except Exception:
            err = ""
            if self.proc.stderr:
                self.proc.kill()
                err = self.proc.stderr.read().decode("utf-8", "replace")
            raise AssertionError(err or "server failed to start")

    def tearDown(self) -> None:
        self.proc.terminate()
        try:
            self.proc.wait(timeout=3)
        except subprocess.TimeoutExpired:
            self.proc.kill()
        self.tmp.cleanup()

    def test_healthz_needs_no_token(self) -> None:
        with urllib.request.urlopen(f"http://127.0.0.1:{self.port}/healthz", timeout=2) as resp:
            self.assertEqual(resp.status, 200)
            self.assertEqual(resp.read(), b"ok")

    def test_bake_rejects_missing_token(self) -> None:
        req = urllib.request.Request(
            f"http://127.0.0.1:{self.port}/bake",
            data=b"x",
            method="POST",
        )
        with self.assertRaises(urllib.error.HTTPError) as ctx:
            urllib.request.urlopen(req, timeout=2)
        self.assertEqual(ctx.exception.code, 401)

    def test_bake_returns_mp4_and_keeps_cover_art(self) -> None:
        boundary = "----lumibakeboundary"
        body = (
            f"--{boundary}\r\n"
            'Content-Disposition: form-data; name="audio"; filename="mix.wav"\r\n'
            "Content-Type: audio/wav\r\n\r\n"
            "RIFFWAVDATA-not-empty-padding-bytes\r\n"
            f"--{boundary}\r\n"
            'Content-Disposition: form-data; name="playlist"; filename="playlist.txt"\r\n'
            "Content-Type: text/plain\r\n\r\n"
            "Artist|Title|Album|1.0|cover.jpg\r\n"
            f"--{boundary}\r\n"
            'Content-Disposition: form-data; name="art"; filename="cover.jpg"\r\n'
            "Content-Type: image/jpeg\r\n\r\n"
            "jpeg-bytes\r\n"
            f"--{boundary}--\r\n"
        ).encode("utf-8")
        req = urllib.request.Request(
            f"http://127.0.0.1:{self.port}/bake",
            data=body,
            method="POST",
            headers={
                "Authorization": f"Bearer {TOKEN}",
                "Content-Type": f"multipart/form-data; boundary={boundary}",
            },
        )
        with urllib.request.urlopen(req, timeout=5) as resp:
            self.assertEqual(resp.status, 200)
            self.assertEqual(resp.headers.get_content_type(), "video/mp4")
            self.assertEqual(resp.read(), b"remote-mp4-payload-xxxxxxxx-yyyyyyyy")


class BakeServerDefaults(unittest.TestCase):
    def test_default_port_avoids_screencue(self) -> None:
        text = SERVER.read_text(encoding="utf-8")
        self.assertIn('env("LUMIBAKE_BAKE_PORT", "8766")', text)
        self.assertNotIn('env("LUMIBAKE_BAKE_PORT", "8765")', text)

    def test_windows_installer_registers_scm_service(self) -> None:
        installer = (ROOT / "scripts" / "install-windows-baker.ps1").read_text(encoding="utf-8")
        updater = (ROOT / "scripts" / "update-baker-from-github.ps1").read_text(encoding="utf-8")
        runner = (ROOT / "scripts" / "run-bake-server.py").read_text(encoding="utf-8")
        self.assertIn("nssm", installer.lower())
        self.assertIn('LumibakeBaker', installer)
        self.assertIn("AppNoConsole", installer)
        self.assertNotIn("/SC ONLOGON", installer)
        self.assertIn("Restart-Service", updater)
        self.assertIn("WindowStyle Hidden", updater)
        self.assertIn("baker.env", runner)


if __name__ == "__main__":
    unittest.main()
