#!/usr/bin/env python3
"""Windows installer, tray, and Velopack update contract. No GPU required."""

from __future__ import annotations

import hashlib
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "windows"))

from lumibake_app.envfile import load_env_map, write_baker_env  # noqa: E402
from lumibake_app.hooks import classify_startup  # noqa: E402
from lumibake_app.layout import packaged_layout  # noqa: E402
from lumibake_app.runtime import baker_command  # noqa: E402
from lumibake_app.service import baker_service_commands  # noqa: E402
from lumibake_app.token import ensure_bake_token  # noqa: E402
from lumibake_app.tray import tray_menu_labels  # noqa: E402
from lumibake_app.update import GITHUB_REPO, update_feed_url  # noqa: E402


class LayoutTests(unittest.TestCase):
    def test_packaged_layout_finds_bundled_runtime(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "lumibake.exe").write_bytes(b"baker")
            (root / "ffmpeg").mkdir()
            (root / "ffmpeg" / "ffmpeg.exe").write_bytes(b"ff")
            (root / "ffmpeg" / "ffprobe.exe").write_bytes(b"fp")
            (root / "presets").mkdir()
            (root / "presets" / "demo.milk").write_text("preset", encoding="utf-8")
            (root / "LumibakeTray.exe").write_bytes(b"tray")
            layout = packaged_layout(root)
            self.assertEqual(layout.baker, root / "lumibake.exe")
            self.assertEqual(layout.ffmpeg_dir, root / "ffmpeg")
            self.assertEqual(layout.preset_dir, root / "presets")
            self.assertEqual(layout.tray_exe, root / "LumibakeTray.exe")
            self.assertNotEqual(layout.baker.name.lower(), layout.tray_exe.name.lower())

    def test_packaged_layout_rejects_missing_baker(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            with self.assertRaises(FileNotFoundError):
                packaged_layout(Path(tmp))


class TokenTests(unittest.TestCase):
    def test_reuses_existing_programdata_token(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            env_path = Path(tmp) / "baker.env"
            env_path.write_text("LUMIBAKE_BAKE_TOKEN=keep-me\n", encoding="ascii")
            token = ensure_bake_token(env_path)
            self.assertEqual(token, "keep-me")
            self.assertEqual(load_env_map(env_path)["LUMIBAKE_BAKE_TOKEN"], "keep-me")

    def test_mints_token_when_missing(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            env_path = Path(tmp) / "baker.env"
            token = ensure_bake_token(env_path)
            self.assertGreaterEqual(len(token), 16)
            self.assertEqual(load_env_map(env_path)["LUMIBAKE_BAKE_TOKEN"], token)


class EnvFileTests(unittest.TestCase):
    def test_write_baker_env_points_at_bundled_runtime(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "lumibake.exe").write_bytes(b"baker")
            (root / "ffmpeg").mkdir()
            (root / "ffmpeg" / "ffmpeg.exe").write_bytes(b"ff")
            (root / "ffmpeg" / "ffprobe.exe").write_bytes(b"fp")
            (root / "presets").mkdir()
            (root / "presets" / "demo.milk").write_text("preset", encoding="utf-8")
            layout = packaged_layout(root)
            env_path = root / "state" / "baker.env"
            write_baker_env(
                env_path,
                token="abc",
                layout=layout,
                port=8766,
                bind_host="0.0.0.0",
                workdir=root / "jobs",
            )
            data = load_env_map(env_path)
            self.assertEqual(data["LUMIBAKE_BAKE_TOKEN"], "abc")
            self.assertEqual(data["LUMIBAKE_BIN"], str(layout.baker))
            self.assertEqual(data["LUMIBAKE_FFMPEG"], str(layout.ffmpeg_dir / "ffmpeg.exe"))
            self.assertEqual(data["LUMIBAKE_PRESET_DIR"], str(layout.preset_dir))
            self.assertEqual(data["LUMIBAKE_BAKE_PORT"], "8766")


class HookTests(unittest.TestCase):
    def test_velopack_install_hook(self) -> None:
        kind, version = classify_startup(["Lumibake.exe", "--veloapp-install", "0.8.0"])
        self.assertEqual(kind, "install")
        self.assertEqual(version, "0.8.0")

    def test_velopack_updated_hook(self) -> None:
        kind, version = classify_startup(["Lumibake.exe", "--veloapp-updated", "0.8.1"])
        self.assertEqual(kind, "updated")
        self.assertEqual(version, "0.8.1")

    def test_baker_mode(self) -> None:
        kind, version = classify_startup(["Lumibake.exe", "--baker"])
        self.assertEqual(kind, "baker")
        self.assertIsNone(version)

    def test_default_is_tray(self) -> None:
        kind, version = classify_startup(["Lumibake.exe"])
        self.assertEqual(kind, "tray")
        self.assertIsNone(version)


class ServiceTests(unittest.TestCase):
    def test_service_commands_use_packaged_baker_flag(self) -> None:
        cmds = baker_service_commands(
            nssm=Path(r"C:\ProgramData\lumibake-baker\nssm.exe"),
            app_exe=Path(r"C:\Users\me\AppData\Local\lumibake\current\LumibakeTray.exe"),
            app_dir=Path(r"C:\Users\me\AppData\Local\lumibake\current"),
            env_file=Path(r"C:\ProgramData\lumibake-baker\baker.env"),
            log=Path(r"C:\ProgramData\lumibake-baker\baker.log"),
            err_log=Path(r"C:\ProgramData\lumibake-baker\baker.err.log"),
        )
        joined = [" ".join(cmd) for cmd in cmds]
        self.assertTrue(any("install LumibakeBaker" in line and "--baker" in line for line in joined))
        self.assertTrue(any("DisplayName lumibake baker" in line for line in joined))
        self.assertTrue(any("Start SERVICE_AUTO_START" in line for line in joined))


class RuntimeTests(unittest.TestCase):
    def test_baker_command_uses_baker_flag(self) -> None:
        cmd = baker_command()
        self.assertIn("--baker", cmd)


class TrayTests(unittest.TestCase):
    def test_tray_menu_has_start_stop_update_quit(self) -> None:
        labels = tray_menu_labels()
        self.assertEqual(
            labels,
            ["Start baker", "Stop baker", "Check for updates", "Quit tray"],
        )


class UpdateTests(unittest.TestCase):
    def test_update_feed_is_public_github_releases(self) -> None:
        self.assertEqual(GITHUB_REPO, "https://github.com/heavygee/lumibake")
        self.assertEqual(
            update_feed_url(),
            "https://api.github.com/repos/heavygee/lumibake/releases/latest",
        )


class PackScriptTests(unittest.TestCase):
    def test_velopack_script_emits_setup_exe(self) -> None:
        script = (ROOT / "scripts" / "build-velopack.ps1").read_text(encoding="utf-8")
        self.assertIn("--packId", script)
        self.assertIn("lumibake", script)
        self.assertIn("--mainExe", script)
        self.assertIn("LumibakeTray.exe", script)
        self.assertIn("nssm.exe", script)
        self.assertIn("vcredist145-x64", script)
        self.assertIn("Setup.exe", script)
        self.assertIn("--msi", script)
        self.assertIn("lumibake-win.msi", script)
        self.assertNotIn('--name Lumibake "', script)
        self.assertIn("--name LumibakeTray", script)

    def test_release_workflow_publishes_windows_installer(self) -> None:
        workflow = (ROOT / ".github" / "workflows" / "release.yml").read_text(encoding="utf-8")
        self.assertIn("windows-latest", workflow)
        self.assertIn("lumibake-win-Setup.exe", workflow)
        self.assertIn("lumibake-win.msi", workflow)
        self.assertIn("vpk", workflow)

    def test_packaged_baker_bundles_stdlib_used_by_bake_server(self) -> None:
        baker = (ROOT / "windows" / "lumibake_app" / "baker.py").read_text(encoding="utf-8")
        script = (ROOT / "scripts" / "build-velopack.ps1").read_text(encoding="utf-8")
        for needle in ("http.server", "email.parser", "email.policy"):
            self.assertIn(needle, baker)
            self.assertIn(needle, script)

    def test_windows_pack_smokes_packaged_baker_healthz(self) -> None:
        smoke = ROOT / "scripts" / "smoke-windows-packaged-baker.ps1"
        self.assertTrue(smoke.is_file())
        body = smoke.read_text(encoding="utf-8")
        self.assertIn("LumibakeTray.exe", body)
        self.assertIn("--baker", body)
        self.assertIn("/healthz", body)
        ci = (ROOT / ".github" / "workflows" / "ci.yml").read_text(encoding="utf-8")
        release = (ROOT / ".github" / "workflows" / "release.yml").read_text(encoding="utf-8")
        self.assertIn("smoke-windows-packaged-baker.ps1", ci)
        self.assertIn("smoke-windows-packaged-baker.ps1", release)
        self.assertIn("libpng16.dll", ci)
        self.assertIn("brotlidec.dll", ci)

    def test_windows_build_copies_freetype_dependency_dlls(self) -> None:
        build = (ROOT / "scripts" / "build-windows-ci.ps1").read_text(encoding="utf-8")
        pack = (ROOT / "scripts" / "build-velopack.ps1").read_text(encoding="utf-8")
        smoke = (ROOT / "scripts" / "smoke-windows-packaged-baker.ps1").read_text(encoding="utf-8")
        for needle in ("libpng16.dll", "brotlidec.dll", "brotlicommon.dll", "bz2.dll"):
            self.assertIn(needle, build)
            self.assertIn(needle, pack)
        vendor = ROOT / "packaging" / "freetype-freetype-VER-2-15-0.tar.gz"
        self.assertTrue(vendor.is_file(), "vendored FreeType source missing")
        digest = hashlib.sha512(vendor.read_bytes()).hexdigest()
        self.assertEqual(
            digest,
            "ee8e234a8cf13b89698480e4805516ace966d94ffa8054825ba3bc3f28069fba51a7939b7ec3e99ec6cbb18519be5b74840f16faefcf58eff24911f777866905",
        )
        self.assertIn("packaging", build)
        self.assertIn("freetype-freetype-VER-2-15-0.tar.gz", build)
        self.assertIn(
            "ee8e234a8cf13b89698480e4805516ace966d94ffa8054825ba3bc3f28069fba51a7939b7ec3e99ec6cbb18519be5b74840f16faefcf58eff24911f777866905",
            build,
        )
        self.assertIn("lumibake.exe", smoke)
        self.assertIn("usage: lumibake", smoke)
        self.assertIn("exit 0", smoke)


if __name__ == "__main__":
    unittest.main()
