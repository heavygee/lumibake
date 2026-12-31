#!/usr/bin/env python3
"""The live preview and version endpoints. No GPU required."""

from __future__ import annotations

import json
import re
import subprocess
import sys
import tempfile
import threading
import time
import unittest
import urllib.error
import urllib.request
from pathlib import Path

from test_bake_server import SERVER, TOKEN, free_port, wait_health

JPEG = b"\xff\xd8frame\xff\xd9"


class PackagingTests(unittest.TestCase):
    def test_frozen_tray_carries_every_server_import(self) -> None:
        # The tray runs bake-server.py from disk, so PyInstaller cannot see its imports.
        build = (SERVER.parent / "build-velopack.ps1").read_text(encoding="utf-8")
        wanted = re.findall(r"^(?:from|import) ([\w.]+)", SERVER.read_text(encoding="utf-8"), re.M)
        bundled = set(re.findall(r"--hidden-import ([\w.]+)", build))
        builtin = {"__future__", "os", "sys", "time", "pathlib"}
        self.assertEqual(sorted(set(wanted) - builtin - bundled), [])


class PreviewTests(unittest.TestCase):
    def setUp(self) -> None:
        self.tmp = tempfile.TemporaryDirectory()
        folder = Path(self.tmp.name)
        self.gate = folder / "finish"
        stub = folder / "fake-lumibake.py"
        stub.write_text(
            "import os, sys, time\n"
            "from pathlib import Path\n"
            f"Path(os.environ['LUMIBAKE_PREVIEW_PATH']).write_bytes({JPEG!r})\n"
            "Path(os.environ['LUMIBAKE_PROGRESS_PATH']).write_text('out_time_us=2000000\\n')\n"
            f"while not Path({str(self.gate)!r}).exists(): time.sleep(0.05)\n"
            "Path(sys.argv[2]).write_bytes(b'0' * 64)\n",
            encoding="utf-8",
        )
        self.port = free_port()
        self.server = subprocess.Popen(
            [sys.executable, str(SERVER)],
            env={
                "PATH": "/usr/bin:/bin",
                "LUMIBAKE_BAKE_HOST": "127.0.0.1",
                "LUMIBAKE_BAKE_PORT": str(self.port),
                "LUMIBAKE_BAKE_TOKEN": TOKEN,
                "LUMIBAKE_BIN": str(stub),
                "LUMIBAKE_BAKE_WORKDIR": str(folder / "jobs"),
            },
            stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL,
        )
        wait_health(self.port)

    def tearDown(self) -> None:
        self.server.kill()
        self.server.wait()
        self.tmp.cleanup()

    def get(self, path: str, token: str = TOKEN, bake_id: str = ""):
        request = urllib.request.Request(
            f"http://127.0.0.1:{self.port}{path}", headers={"Authorization": f"Bearer {token}", "X-Bake-Id": bake_id}
        )
        try:
            with urllib.request.urlopen(request, timeout=5) as response:
                return response.status, response.read()
        except urllib.error.HTTPError as err:
            return err.code, b""

    def test_frame_only_while_baking(self) -> None:
        self.assertEqual(self.get("/preview.jpg")[0], 404)
        body = (
            b"--x\r\nContent-Disposition: form-data; name=\"audio\"; filename=\"a.wav\"\r\n\r\nRIFF\r\n--x--\r\n"
        )
        request = urllib.request.Request(
            f"http://127.0.0.1:{self.port}/bake",
            data=body,
            headers={"Authorization": f"Bearer {TOKEN}", "X-Bake-Id": "mine", "Content-Type": "multipart/form-data; boundary=x"},
        )
        bake = threading.Thread(target=lambda: urllib.request.urlopen(request, timeout=20).read())
        bake.start()
        deadline = time.time() + 5
        while self.get("/preview.jpg")[0] != 200 and time.time() < deadline:
            time.sleep(0.05)
        self.assertEqual(self.get("/preview.jpg"), (200, JPEG))
        self.assertEqual(self.get("/preview.jpg", "wrong")[0], 401)
        self.assertEqual(self.get("/preview.jpg", bake_id="mine"), (200, JPEG))
        self.assertEqual(self.get("/preview.jpg", bake_id="someone-else")[0], 404)
        self.assertEqual(self.get("/progress", bake_id="mine"), (200, b"out_time_us=2000000\n"))
        self.assertEqual(self.get("/progress", bake_id="someone-else")[0], 404)
        # An updater is refused while this bake runs.
        self.assertEqual(self.drain(), 409)
        self.gate.write_text("go")
        bake.join(10)
        self.assertEqual(self.get("/preview.jpg")[0], 404)

    def drain(self) -> int:
        request = urllib.request.Request(f"http://127.0.0.1:{self.port}/drain", data=b"", method="POST")
        try:
            with urllib.request.urlopen(request, timeout=5) as response:
                return response.status
        except urllib.error.HTTPError as err:
            return err.code

    def test_drained_baker_takes_no_work(self) -> None:
        self.assertEqual(self.drain(), 200)
        self.assertEqual(self.get("/healthz")[0], 503)
        request = urllib.request.Request(
            f"http://127.0.0.1:{self.port}/bake", data=b"x", headers={"Authorization": f"Bearer {TOKEN}"}
        )
        with self.assertRaises(urllib.error.HTTPError) as refused:
            urllib.request.urlopen(request, timeout=5)
        self.assertEqual(refused.exception.code, 503)

    def test_version_names_the_binary(self) -> None:
        status, body = self.get("/version")
        info = json.loads(body)
        self.assertEqual(status, 200)
        self.assertTrue(info["preview"])
        self.assertEqual(len(info["binary"]), 12)


if __name__ == "__main__":
    unittest.main()
