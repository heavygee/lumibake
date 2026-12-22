"""Reuse a saved bake token, or mint one for a fresh Windows install."""

from __future__ import annotations

import secrets
from pathlib import Path

from .envfile import existing_env_maps, load_env_map


def ensure_bake_token(env_path: Path) -> str:
    existing = load_env_map(env_path).get("LUMIBAKE_BAKE_TOKEN", "").strip()
    if existing:
        return existing
    for data in existing_env_maps():
        reused = (data.get("LUMIBAKE_BAKE_TOKEN") or "").strip()
        if reused:
            return reused
    token = secrets.token_urlsafe(24)
    env_path.parent.mkdir(parents=True, exist_ok=True)
    current = load_env_map(env_path)
    current["LUMIBAKE_BAKE_TOKEN"] = token
    lines = [f"{key}={value}" for key, value in current.items()]
    env_path.write_text("\n".join(lines) + "\n", encoding="ascii")
    return token
