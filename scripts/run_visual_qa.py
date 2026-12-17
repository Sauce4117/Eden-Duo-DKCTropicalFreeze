#!/usr/bin/env python3
"""Visual QA runner for Donkey Kong Country: Tropical Freeze DSMod.

Builds the Windows x86_64 DLL + QA host, runs dktf_qa_host.exe against deterministic
mock profiles (title, save_a, save_b), converts PPM captures to PNG in qa_output/,
and verifies every expected screenshot exists at 1240x1080.
"""

from __future__ import annotations

import hashlib
import json
import shutil
import subprocess
import sys
from pathlib import Path

from PIL import Image

REPO_ROOT = Path(__file__).resolve().parent.parent
BUILD_WIN = REPO_ROOT / "build" / "windows-x86_64"
QA_HOST = BUILD_WIN / "dktf_qa_host.exe"
QA_DLL = BUILD_WIN / "0100C1F0051B6000.dll"
QA_OUTPUT = REPO_ROOT / "qa_output"
SAVE_200PCT = REPO_ROOT / "local" / "saves" / "base" / "200pct" / "save.bin"
TITLE_ID = "0100C1F0051B6000"
PACKAGE_SRC = REPO_ROOT / "package"
MOD_INSTALL_DIR = REPO_ROOT / "local" / "eden" / "user" / "load" / TITLE_ID / "TropicalFreeze-0.5.0"


def sync_package() -> Path:
    """Copy package/ into local/eden/user/load/0100C1F0051B6000/TropicalFreeze-0.5.0/ and stage QA DLL."""
    load_parent = MOD_INSTALL_DIR.parent
    if load_parent.is_dir():
        for old_dir in load_parent.glob("TropicalFreeze-*"):
            if old_dir != MOD_INSTALL_DIR and old_dir.is_dir():
                shutil.rmtree(old_dir, ignore_errors=True)
    MOD_INSTALL_DIR.mkdir(parents=True, exist_ok=True)
    shutil.copytree(PACKAGE_SRC, MOD_INSTALL_DIR, dirs_exist_ok=True)
    if QA_DLL.is_file():
        dst_dll = MOD_INSTALL_DIR / "dualscreen" / "modules" / "windows-x86_64" / f"{TITLE_ID}.dll"
        dst_dll.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(QA_DLL, dst_dll)
        dll_hash = hashlib.sha256(dst_dll.read_bytes()).hexdigest()
        man_path = MOD_INSTALL_DIR / "dualscreen" / "manifest.json"
        if man_path.is_file():
            man = json.loads(man_path.read_text(encoding="utf-8"))
            if isinstance(man.get("module"), dict):
                man["module"].setdefault("libraries", {})["windows-x86_64"] = {
                    "path": f"modules/windows-x86_64/{TITLE_ID}.dll",
                    "sha256": dll_hash,
                }
                man_path.write_text(json.dumps(man, indent=2) + "\n", encoding="utf-8")
        print(f"[sync] Staged Windows QA DLL -> {dst_dll}", flush=True)
    print(f"[sync] Installed companion package -> {MOD_INSTALL_DIR}", flush=True)
    return MOD_INSTALL_DIR

EXPECTED_CAPTURES = [
    "qa_title",
    "qa_save_a_stage",
    "qa_save_a_non_playable",
    "qa_save_a_tracker_overlay",
    "qa_save_a_tracker_follow",
    "qa_save_a_world_w1",
    "qa_save_a_world_w1_scrolled",
    "qa_save_a_world_w2",
    "qa_save_a_cheats",
    "qa_save_b_stage",
    "qa_save_b_tracker_overlay",
    "qa_save_b_world_w7",
    "qa_save_b_settings",
]


def build_windows_qa() -> None:
    ps_script = REPO_ROOT / "scripts" / "build_module.ps1"
    cmd = [
        "powershell",
        "-NoProfile",
        "-ExecutionPolicy",
        "Bypass",
        "-File",
        str(ps_script),
        "-WindowsOnly",
    ]
    print("[qa] Building Windows QA target...", flush=True)
    res = subprocess.run(cmd, cwd=str(REPO_ROOT))
    if res.returncode != 0:
        raise RuntimeError(f"Windows QA build failed with exit code {res.returncode}")


def main() -> int:
    build_windows_qa()
    if not QA_HOST.is_file() or not QA_DLL.is_file():
        raise FileNotFoundError(f"Missing QA host or DLL: {QA_HOST}, {QA_DLL}")

    QA_OUTPUT.mkdir(parents=True, exist_ok=True)
    for old in QA_OUTPUT.glob("qa_*.png"):
        old.unlink()
    for old in QA_OUTPUT.glob("qa_*.ppm"):
        old.unlink()

    print(f"[qa] Running {QA_HOST.name}...", flush=True)
    qa_cmd = [str(QA_HOST), str(QA_DLL), str(QA_OUTPUT)]
    captures = list(EXPECTED_CAPTURES)
    if SAVE_200PCT.is_file():
        qa_cmd += ["--save-file", str(SAVE_200PCT)]
        captures += [
            "qa_savefile_stage",
            "qa_savefile_stage_ta",
            "qa_savefile_tracker_overlay",
            "qa_savefile_tracker_follow",
            "qa_savefile_world_w1",
        ]
    res = subprocess.run(qa_cmd, cwd=str(REPO_ROOT))
    if res.returncode != 0:
        raise RuntimeError(f"dktf_qa_host.exe exited with {res.returncode}")

    for name in captures:
        ppm = QA_OUTPUT / f"{name}.ppm"
        png = QA_OUTPUT / f"{name}.png"
        if not ppm.is_file():
            raise FileNotFoundError(f"Missing expected capture: {ppm}")
        with Image.open(ppm) as im:
            if im.size != (1240, 1080):
                raise AssertionError(f"{name} has unexpected size {im.size}, expected (1240, 1080)")
            im.save(png, format="PNG")
        ppm.unlink()
        print(f"[qa] Verified {png.name} ({png.stat().st_size} bytes)", flush=True)

    print(f"\n=== Visual QA Complete: {len(captures)}/{len(captures)} PNGs in {QA_OUTPUT} ===", flush=True)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
