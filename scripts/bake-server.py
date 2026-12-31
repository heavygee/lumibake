#!/usr/bin/env python3
"""LAN baker for Listen visual bakes. Bind on the GPU host, not the public proxy."""

from __future__ import annotations

import hashlib
import json
import os
import shutil
import subprocess
import sys
import tempfile
import threading
import time
from email.parser import BytesParser
from email.policy import default
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path


def env(name: str, default: str = "") -> str:
    return (os.environ.get(name) or default).strip()


HOST = env("LUMIBAKE_BAKE_HOST", "0.0.0.0")
PORT = int(env("LUMIBAKE_BAKE_PORT", "8766") or "8766")
TOKEN = env("LUMIBAKE_BAKE_TOKEN")
BIN = env("LUMIBAKE_BIN")
WORKDIR = Path(env("LUMIBAKE_BAKE_WORKDIR", str(Path(tempfile.gettempdir()) / "lumibake-listen")))


# Jobs being rendered. A caller names its own with X-Bake-Id so it never sees another's frames.
# Unnamed requests get the newest job. Nothing is kept once it ends.
_lock = threading.Lock()
_jobs: list[tuple[str, Path]] = []
# Requests to bake that have not finished, counted from the first byte of the upload.
_active = 0
# While an updater is about to replace the server, no new work is taken. It
# expires, so a failed update cannot leave the baker refusing forever.
_drain_until = 0.0
DRAIN_SECONDS = 15 * 60


def draining() -> bool:
    return time.monotonic() < _drain_until
_frame: tuple[Path, float, bytes] | None = None
FRAME_EVERY_SECONDS = 2.0


def is_jpeg(data: bytes) -> bool:
    return data[:2] == b"\xff\xd8" and data[-2:] == b"\xff\xd9"


def newest_keyframe(stream: bytes) -> bytes:
    """H.264 Annex B from its last sequence header on, or nothing."""
    at = max(stream.rfind(b"\x00\x00\x01\x67"), stream.rfind(b"\x00\x00\x01\x27"))
    return b"\x00" + stream[at:] if at >= 0 else b""


def decode_tail(path: Path) -> bytes:
    """The Linux encoder writes raw H.264 with a keyframe every second; decode the last one."""
    with path.open("rb") as handle:
        handle.seek(0, os.SEEK_END)
        handle.seek(max(0, handle.tell() - 8_000_000))
        tail = newest_keyframe(handle.read())
    if not tail:
        return b""
    with tempfile.TemporaryDirectory() as folder:
        frame = Path(folder) / "frame.jpg"
        subprocess.run(
            [env("LUMIBAKE_FFMPEG", "ffmpeg"), "-y", "-loglevel", "quiet", "-f", "h264", "-i", "pipe:0",
             "-vf", "scale=480:-2", "-q:v", "5", "-update", "1", str(frame)],
            input=tail, timeout=10, check=False,
        )
        return frame.read_bytes() if frame.is_file() else b""


def current_frame(bake_id: str = "") -> bytes:
    """The newest frame of the bake in flight; empty when idle or none yet."""
    global _frame
    with _lock:
        job = next((path for name, path in reversed(_jobs) if not bake_id or name == bake_id), None)
        cached = _frame if _frame and _frame[0] == job else None
    if job is None:
        return b""
    if cached and time.monotonic() - cached[1] < FRAME_EVERY_SECONDS:
        return cached[2]
    data = b""
    try:
        written = job / "preview.jpg"
        raw = job / "out.mp4.h264"
        if written.is_file():
            data = written.read_bytes()
        elif raw.is_file():
            data = decode_tail(raw)
    except (OSError, subprocess.SubprocessError):
        data = b""
    # Half-written: keep showing the last whole one from this job.
    if not is_jpeg(data):
        return cached[2] if cached else b""
    with _lock:
        _frame = (job, time.monotonic(), data)
    return data


def current_progress(bake_id: str = "") -> bytes:
    """The tail of the bake's ffmpeg -progress file; empty when there is none."""
    with _lock:
        job = next((path for name, path in reversed(_jobs) if not bake_id or name == bake_id), None)
    if job is None:
        return b""
    try:
        with (job / "progress.txt").open("rb") as handle:
            handle.seek(0, os.SEEK_END)
            handle.seek(max(0, handle.tell() - 2000))
            return handle.read()
    except OSError:
        return b""


def version_info() -> dict:
    """What this host runs, so a rollout can be checked machine by machine."""
    here = Path(__file__).resolve().parent
    version = env("LUMIBAKE_VERSION")
    for candidate in (here / "VERSION", here.parent / "VERSION"):
        if not version and candidate.is_file():
            version = candidate.read_text(encoding="utf-8").strip()
    if not version:
        try:
            version = subprocess.run(
                ["git", "-c", f"safe.directory={here.parent.as_posix()}", "describe", "--tags", "--always"],
                cwd=here, capture_output=True, text=True, timeout=10, check=False,
            ).stdout.strip()
        except (OSError, subprocess.SubprocessError):
            version = ""
    binary = Path(BIN) if BIN else None
    digest = hashlib.sha256(binary.read_bytes()).hexdigest()[:12] if binary and binary.is_file() else ""
    return {"version": version or "unknown", "binary": digest, "preview": True, "progress": True}


def baker_cmd(wav: Path, out: Path, playlist: Path | None) -> list[str]:
    cmd: list[str] = []
    if BIN.lower().endswith(".py"):
        cmd.append(sys.executable)
    cmd.extend([BIN, str(wav), str(out), "1280", "720"])
    if playlist is not None:
        cmd.append(str(playlist))
    return cmd


class Handler(BaseHTTPRequestHandler):
    def log_message(self, fmt: str, *args) -> None:
        print("%s - %s" % (self.address_string(), fmt % args), flush=True)

    def _unauthorized(self) -> bool:
        got = self.headers.get("Authorization", "")
        if TOKEN and got == f"Bearer {TOKEN}":
            return False
        self.send_response(401)
        self.send_header("Content-Type", "text/plain")
        self.end_headers()
        self.wfile.write(b"unauthorized")
        return True

    def _send(self, content_type: str, body: bytes) -> None:
        self.send_response(200)
        self.send_header("Content-Type", content_type)
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self) -> None:
        path = self.path.split("?")[0].rstrip("/")
        if path == "/healthz":
            if draining():
                self.send_error(503, "updating")
            else:
                self._send("text/plain", b"ok")
        elif path == "/version":
            self._send("application/json", json.dumps(version_info()).encode("utf-8"))
        elif path == "/preview.jpg":
            if self._unauthorized():
                return
            frame = current_frame(self.headers.get("X-Bake-Id") or "")
            if frame:
                self._send("image/jpeg", frame)
            else:
                self.send_error(404)
        elif path == "/progress":
            if self._unauthorized():
                return
            progress = current_progress(self.headers.get("X-Bake-Id") or "")
            if progress:
                self._send("text/plain", progress)
            else:
                self.send_error(404)
        else:
            self.send_error(404)

    def _drain(self) -> None:
        global _drain_until
        # Only the updater on this machine may take the baker out of service.
        if self.client_address[0] not in ("127.0.0.1", "::1"):
            self.send_error(403)
            return
        with _lock:
            free = _active == 0
            if free:
                _drain_until = time.monotonic() + DRAIN_SECONDS
        if free:
            self._send("text/plain", b"draining")
        else:
            self.send_error(409, "baking")

    def do_POST(self) -> None:
        global _active
        if self.path.rstrip("/") == "/drain":
            self._drain()
            return
        if self.path.rstrip("/") != "/bake":
            self.send_error(404)
            return
        if self._unauthorized():
            return
        with _lock:
            refused = draining()
            if not refused:
                _active += 1
        if refused:
            self.send_error(503, "updating")
            return
        try:
            self._bake()
        finally:
            with _lock:
                _active -= 1

    def _bake(self) -> None:
        length = int(self.headers.get("Content-Length") or "0")
        if length <= 0 or length > 1_500_000_000:
            self.send_error(400, "bad content length")
            return
        body = self.rfile.read(length)
        ctype = self.headers.get("Content-Type", "")
        if "multipart/form-data" not in ctype:
            self.send_error(415, "multipart required")
            return
        WORKDIR.mkdir(parents=True, exist_ok=True)
        job = Path(tempfile.mkdtemp(prefix="bake-", dir=WORKDIR))
        try:
            audio, playlist, art_files = parse_multipart(ctype, body)
            if not audio:
                self.send_error(400, "audio required")
                return
            wav = job / "mix.wav"
            txt = job / "playlist.txt"
            out = job / "out.mp4"
            wav.write_bytes(audio)
            stored: set[str] = set()
            for name, payload in art_files:
                dest_name = Path(name.replace("\\", "/")).name
                if dest_name in {"", ".", "..", "mix.wav", "playlist.txt", "out.mp4"}:
                    continue
                dest = job / dest_name
                dest.write_bytes(payload)
                stored.add(dest_name)
            playlist_path = None
            if playlist:
                txt.write_text(
                    confine_playlist(playlist.decode("utf-8", "replace"), job, stored),
                    encoding="utf-8",
                )
                playlist_path = txt
            with _lock:
                entry = (self.headers.get("X-Bake-Id") or "", job)
                _jobs.append(entry)
            try:
                proc = subprocess.run(
                    baker_cmd(wav, out, playlist_path),
                    capture_output=True,
                    text=True,
                    env={
                        **os.environ,
                        "LUMIBAKE_PREVIEW_PATH": str(job / "preview.jpg"),
                        "LUMIBAKE_PROGRESS_PATH": str(job / "progress.txt"),
                    },
                )
            finally:
                with _lock:
                    _jobs.remove(entry)
            if proc.returncode != 0 or not out.is_file() or out.stat().st_size < 32:
                detail = (proc.stderr or proc.stdout or "lumibake failed")[-800:]
                payload = detail.encode("utf-8", "replace")
                self.send_response(500)
                self.send_header("Content-Type", "text/plain")
                self.send_header("Content-Length", str(len(payload)))
                self.end_headers()
                self.wfile.write(payload)
                return
            data = out.read_bytes()
            self.send_response(200)
            self.send_header("Content-Type", "video/mp4")
            self.send_header("Content-Length", str(len(data)))
            self.end_headers()
            self.wfile.write(data)
        finally:
            shutil.rmtree(job, ignore_errors=True)


def confine_playlist(text: str, job: Path, stored: set[str]) -> str:
    lines = []
    for raw in text.splitlines():
        parts = raw.split("|")
        if len(parts) >= 5:
            name = Path(parts[4].strip().replace("\\", "/")).name
            if name in stored and (job / name).is_file():
                parts = parts[:4] + [str(job / name)]
            else:
                parts = parts[:4]
        lines.append("|".join(parts))
    return ("\n".join(lines) + "\n") if lines else ""


def parse_multipart(content_type: str, body: bytes) -> tuple[bytes, bytes, list[tuple[str, bytes]]]:
    message = BytesParser(policy=default).parsebytes(
        b"Content-Type: " + content_type.encode("utf-8") + b"\r\n\r\n" + body
    )
    audio = b""
    playlist = b""
    art_files: list[tuple[str, bytes]] = []
    if not message.is_multipart():
        return audio, playlist, art_files
    for part in message.iter_parts():
        name = part.get_param("name", header="content-disposition")
        payload = part.get_payload(decode=True) or b""
        if name == "audio":
            audio = payload
        elif name == "playlist":
            playlist = payload
        elif name == "art":
            filename = part.get_filename() or ""
            if filename:
                art_files.append((filename, payload))
    return audio, playlist, art_files


def main() -> None:
    if not TOKEN:
        raise SystemExit("LUMIBAKE_BAKE_TOKEN is required")
    if not BIN or not Path(BIN).exists():
        raise SystemExit(f"lumibake binary missing: {BIN}")
    httpd = ThreadingHTTPServer((HOST, PORT), Handler)
    print(f"lumibake bake server on {HOST}:{PORT} bin={BIN}", flush=True)
    httpd.serve_forever()


if __name__ == "__main__":
    main()
