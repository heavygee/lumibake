"""Install, start, and stop the LumibakeBaker Windows service."""

from __future__ import annotations

import hashlib
import os
import shutil
import subprocess
import urllib.request
import zipfile
from pathlib import Path

from .envfile import state_dir
from .layout import app_root

SERVICE = "LumibakeBaker"
NSSM_URL = "https://nssm.cc/ci/nssm-2.24-101-g897c7ad.zip"
NSSM_SHA256 = "99F5045FFFBFFB745D67FE3A065A953C4A3D9C253B868892D9B685B0EE7D07B8"


def baker_service_commands(
    *,
    nssm: Path,
    app_exe: Path,
    app_dir: Path,
    env_file: Path,
    log: Path,
    err_log: Path,
) -> list[list[str]]:
    nssm_s = str(nssm)
    return [
        [nssm_s, "install", SERVICE, str(app_exe), "--baker"],
        [nssm_s, "set", SERVICE, "AppDirectory", str(app_dir)],
        [nssm_s, "set", SERVICE, "AppNoConsole", "1"],
        [nssm_s, "set", SERVICE, "AppExit", "Default", "Restart"],
        [nssm_s, "set", SERVICE, "AppRestartDelay", "5000"],
        [nssm_s, "set", SERVICE, "AppStdout", str(log)],
        [nssm_s, "set", SERVICE, "AppStderr", str(err_log)],
        [nssm_s, "set", SERVICE, "AppRotateFiles", "1"],
        [nssm_s, "set", SERVICE, "AppRotateBytes", "10485760"],
        [nssm_s, "set", SERVICE, "DisplayName", "lumibake baker"],
        [nssm_s, "set", SERVICE, "Description", "LAN MilkDrop baker for Listen. HTTP on the bake port, no console."],
        [nssm_s, "set", SERVICE, "Start", "SERVICE_AUTO_START"],
        [nssm_s, "set", SERVICE, "ObjectName", "LocalSystem"],
        [nssm_s, "set", SERVICE, "AppEnvironmentExtra", f"LUMIBAKE_BAKER_ENV={env_file}"],
        [nssm_s, "start", SERVICE],
    ]


def nssm_path() -> Path:
    return state_dir() / "nssm.exe"


def ensure_nssm() -> Path:
    dest = nssm_path()
    if dest.is_file():
        return dest
    dest.parent.mkdir(parents=True, exist_ok=True)
    bundled = [
        app_root() / "nssm.exe",
        Path(r"C:\ProgramData\dffmpeg\nssm.exe"),
        Path(__file__).resolve().parents[2] / "bin" / "nssm.exe",
    ]
    for candidate in bundled:
        if candidate.is_file():
            shutil.copy2(candidate, dest)
            return dest
    zip_path = Path(os.environ.get("TEMP") or ".") / "nssm-2.24-101-g897c7ad.zip"
    urllib.request.urlretrieve(NSSM_URL, zip_path)
    digest = hashlib.sha256(zip_path.read_bytes()).hexdigest().upper()
    if digest != NSSM_SHA256:
        raise RuntimeError("nssm zip hash mismatch")
    extract = zip_path.with_suffix("")
    if extract.exists():
        shutil.rmtree(extract)
    with zipfile.ZipFile(zip_path) as zf:
        zf.extractall(extract)
    found = next(extract.rglob("win64/nssm.exe"), None)
    if found is None:
        found = next((p for p in extract.rglob("nssm.exe") if "win64" in str(p).lower()), None)
    if found is None:
        raise RuntimeError("win64 nssm.exe missing from zip")
    shutil.copy2(found, dest)
    return dest


def _run(cmd: list[str], check: bool = True) -> subprocess.CompletedProcess[str]:
    return subprocess.run(cmd, check=check, capture_output=True, text=True)


def service_exists() -> bool:
    proc = subprocess.run(["sc", "query", SERVICE], capture_output=True, text=True)
    return proc.returncode == 0


def service_running() -> bool:
    proc = subprocess.run(["sc", "query", SERVICE], capture_output=True, text=True)
    return proc.returncode == 0 and "RUNNING" in (proc.stdout or "")


def stop_service() -> None:
    if not service_exists():
        return
    nssm = nssm_path()
    if nssm.is_file():
        _run([str(nssm), "stop", SERVICE], check=False)
    else:
        _run(["sc", "stop", SERVICE], check=False)


def start_service() -> None:
    if not service_exists():
        raise RuntimeError("LumibakeBaker is not installed")
    nssm = nssm_path()
    if nssm.is_file():
        _run([str(nssm), "start", SERVICE], check=False)
    else:
        _run(["sc", "start", SERVICE], check=False)


def remove_service() -> None:
    stop_service()
    nssm = nssm_path()
    if nssm.is_file() and service_exists():
        _run([str(nssm), "remove", SERVICE, "confirm"], check=False)
    elif service_exists():
        _run(["sc", "delete", SERVICE], check=False)


def install_service(app_exe: Path, app_dir: Path, env_file: Path) -> None:
    state = state_dir()
    state.mkdir(parents=True, exist_ok=True)
    nssm = ensure_nssm()
    remove_service()
    log = state / "baker.log"
    err_log = state / "baker.err.log"
    for cmd in baker_service_commands(
        nssm=nssm,
        app_exe=app_exe,
        app_dir=app_dir,
        env_file=env_file,
        log=log,
        err_log=err_log,
    ):
        proc = _run(cmd, check=False)
        if proc.returncode != 0:
            detail = (proc.stderr or proc.stdout or "nssm failed").strip()
            raise RuntimeError(f"{' '.join(cmd)}: {detail}")


def remove_legacy_update_task() -> None:
    subprocess.run(
        ["schtasks", "/Delete", "/TN", "LumibakeBakerUpdate", "/F"],
        capture_output=True,
        text=True,
    )
