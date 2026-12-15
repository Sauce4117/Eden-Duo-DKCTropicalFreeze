#!/usr/bin/env python3
"""Runtime Memory Scanner for Donkey Kong Country: Tropical Freeze.

Stages local/saves/base/200pct/save.bin into the active Eden NAND save folder,
boots local/eden/eden-cli.exe headlessly with EDEN_DSMOD_NO_GUEST_BRIDGE=1,
advances past the title screen, and scans guest HEAP for both Little-Endian and
Big-Endian representations of the GMST save-mirror (999 coins / 99 balloons)
and traces pointer chains back to main + offset.
"""

from __future__ import annotations

import argparse
import os
import shutil
import struct
import subprocess
import sys
import time
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent
EDEN_DIR = REPO_ROOT / "local" / "eden"
EDEN_CLI = EDEN_DIR / "eden-cli.exe"
PROD_KEYS = EDEN_DIR / "prod.keys"
USER_DIR = EDEN_DIR / "user"
EDEN_LOG = USER_DIR / "log" / "eden_log.txt"
PROFILES_DAT = USER_DIR / "nand" / "system" / "save" / "8000000000000010" / "su" / "avators" / "profiles.dat"
BASE_NSP = EDEN_DIR / "games" / "Donkey Kong Country™꞉ Tropical Freeze [0100C1F0051B6000][v0][Base].nsp"
SAVE_200PCT = REPO_ROOT / "local" / "saves" / "base" / "200pct" / "save.bin"
CAPTURES_DIR = REPO_ROOT / "local" / "captures" / "scan"
TITLE_ID = "0100C1F0051B6000"


def check_toolchain() -> bool:
    missing = [str(p) for p in (EDEN_CLI, PROD_KEYS) if not p.is_file()]
    if missing:
        print("[scan] Missing staged files:")
        for m in missing:
            print(f"  - {m}")
        return False
    return True


def resolve_user_uuid() -> str:
    save_root = USER_DIR / "nand" / "user" / "save" / "0000000000000000"
    if save_root.is_dir():
        for child in sorted(save_root.iterdir()):
            if child.is_dir() and len(child.name) == 32 and (child / TITLE_ID).is_dir():
                return child.name
    if PROFILES_DAT.is_file():
        data = PROFILES_DAT.read_bytes()
        if len(data) >= 0x20:
            u0, u1 = struct.unpack_from("<QQ", data, 0x10)
            if u0 != 0 or u1 != 0:
                return f"{u1:016X}{u0:016X}"
    raise RuntimeError(f"Could not resolve user UUID from {PROFILES_DAT}")


def stage_save() -> Path:
    if not SAVE_200PCT.is_file():
        raise FileNotFoundError(f"Missing 200% save: {SAVE_200PCT}")
    uuid_hex = resolve_user_uuid()
    dst_dir = USER_DIR / "nand" / "user" / "save" / "0000000000000000" / uuid_hex / TITLE_ID
    dst_dir.mkdir(parents=True, exist_ok=True)
    dst = dst_dir / "save.bin"
    shutil.copyfile(SAVE_200PCT, dst)
    print(f"[stage] Copied 200pct save.bin -> {dst}", flush=True)
    return dst


class EdenScanSession:
    def __init__(self, tag: str = "dktf_scan") -> None:
        CAPTURES_DIR.mkdir(parents=True, exist_ok=True)
        self.prefix = CAPTURES_DIR / tag
        self.cmd_file = CAPTURES_DIR / f"{tag}_cmd.in"
        self.cmd_out = Path(f"{self.cmd_file}.out")
        self.stdout_path = CAPTURES_DIR / f"{tag}_stdout.log"
        self.stderr_path = CAPTURES_DIR / f"{tag}_stderr.log"
        self.proc: subprocess.Popen[bytes] | None = None
        self._out_offset = 0
        self._log_offset = 0

    def __enter__(self) -> "EdenScanSession":
        for f in (self.cmd_file, self.cmd_out, Path(f"{self.prefix}.btn")):
            if f.exists():
                f.unlink()
        if EDEN_LOG.is_file():
            try:
                EDEN_LOG.unlink()
            except OSError:
                pass
        env = os.environ.copy()
        env["EDEN_DSMOD_NO_GUEST_BRIDGE"] = "1"
        env["EDEN_VSYNC"] = "0"
        env["SDL_VIDEODRIVER"] = "dummy"
        env["EDEN_DSMOD_CMD"] = str(self.cmd_file)
        args = [
            str(EDEN_CLI),
            "--aux-virtual",
            "--null-render",
            "--screenshot-prefix",
            str(self.prefix),
            "--filter",
            "*:Info",
            "-g",
            str(BASE_NSP),
        ]
        self._stdout_fh = open(self.stdout_path, "wb")
        self._stderr_fh = open(self.stderr_path, "wb")
        self.proc = subprocess.Popen(args, cwd=str(REPO_ROOT), env=env, stdout=self._stdout_fh, stderr=self._stderr_fh)
        deadline = time.monotonic() + 30.0
        while time.monotonic() < deadline:
            if self.proc.poll() is not None:
                raise RuntimeError(f"eden-cli exited early ({self.proc.returncode})")
            if EDEN_LOG.is_file() and "DSMod: runtime started" in EDEN_LOG.read_text(encoding="utf-8", errors="replace"):
                return self
            time.sleep(0.2)
        raise TimeoutError("Timed out waiting for DSMod runtime started")

    def __exit__(self, *args) -> None:
        if self.proc is not None and self.proc.poll() is None:
            self.proc.terminate()
            try:
                self.proc.wait(timeout=5.0)
            except subprocess.TimeoutExpired:
                self.proc.kill()
                self.proc.wait(timeout=5.0)
        for attr in ("_stdout_fh", "_stderr_fh"):
            fh = getattr(self, attr, None)
            if fh is not None:
                fh.close()

    def send_btn(self, steps: list[str]) -> None:
        btn_path = Path(f"{self.prefix}.btn")
        tmp = Path(f"{btn_path}.tmp")
        tmp.write_text("\n".join(steps) + "\n", encoding="utf-8")
        os.replace(tmp, btn_path)
        deadline = time.monotonic() + 10.0
        while btn_path.exists() and time.monotonic() < deadline:
            time.sleep(0.05)

    def send_cmd(self, command: str, expect_substr: str, timeout: float = 15.0) -> list[str]:
        if self.cmd_out.is_file():
            self._out_offset = self.cmd_out.stat().st_size
        tmp = Path(f"{self.cmd_file}.tmp")
        tmp.write_text(command + "\n", encoding="utf-8")
        os.replace(tmp, self.cmd_file)
        collected: list[str] = []
        deadline = time.monotonic() + timeout
        matched_at: float | None = None
        while time.monotonic() < deadline:
            if self.cmd_out.is_file():
                sz = self.cmd_out.stat().st_size
                if sz > self._out_offset:
                    with open(self.cmd_out, "rb") as fh:
                        fh.seek(self._out_offset)
                        chunk = fh.read()
                        self._out_offset = fh.tell()
                    collected.extend(chunk.decode("utf-8", errors="replace").splitlines())
            if any(expect_substr in ln for ln in collected):
                if matched_at is None:
                    matched_at = time.monotonic()
                elif time.monotonic() - matched_at >= 0.25:
                    break
            time.sleep(0.05)
        return collected


def run_heap_scan() -> int:
    if not check_toolchain():
        return 1
    stage_save()

    with EdenScanSession("dktf_scan") as sess:
        print("[scan] DSMod runtime started; advancing past title screen...", flush=True)
        time.sleep(8.0)
        for attempt in range(1, 10):
            sess.send_btn(["A 180", "wait 1200", "A 180"])
            time.sleep(2.5)

            # Dual-endian scan: LE (999, 99) and BE (0x000003E7, 0x00000063 -> LE 3875995648, 1660944384)
            le_res = sess.send_cmd("scancluster 999 99", "DSMod scancluster:")
            be_res = sess.send_cmd("scancluster 3875995648 1660944384", "DSMod scancluster:")
            gmst_res = sess.send_cmd("scanstr GMST", "DSMod scanstr ")
            print(f"[scan] attempt {attempt}:", flush=True)
            for ln in le_res + be_res + gmst_res:
                if "DSMod " in ln:
                    print("  ", ln, flush=True)

            has_gmst = any(": 0 hit(s)" not in ln for ln in gmst_res if "DSMod scanstr" in ln)
            has_le = any(" 0 match(es)" not in ln for ln in le_res if "DSMod scancluster" in ln)
            has_be = any(" 0 match(es)" not in ln for ln in be_res if "DSMod scancluster" in ln)
            if has_gmst or has_le or has_be:
                break
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description="DKTF Runtime Memory Scanner")
    parser.add_argument("--check-only", action="store_true")
    args = parser.parse_args()
    if args.check_only:
        return 0 if check_toolchain() else 1
    return run_heap_scan()


if __name__ == "__main__":
    raise SystemExit(main())
