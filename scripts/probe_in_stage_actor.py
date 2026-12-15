#!/usr/bin/env python3
"""Targeted Live In-Stage Probe for DKTF 1-1 Mangrove Cove.

Uses the live EDEN_DSMOD_CMD bridge (started by launch_interactive-companion.ps1 -EnableCmd)
to locate:
  1. DK's live float X coordinate via unanchored `snap` + `diff` on HEAP actor segments.
  2. Live hearts / max_hearts / buddy_kong / equipped_item via selective `scancluster`.
  3. Backward pointer chains via `scanptr`.

Usage:
  python scripts/probe_in_stage_actor.py --step snap
  python scripts/probe_in_stage_actor.py --step diff
  python scripts/probe_in_stage_actor.py --step cluster <balloons> <coins> <hearts>
  python scripts/probe_in_stage_actor.py --step ptr <hex_addr>
"""

from __future__ import annotations

import argparse
import os
import re
import sys
import time
from pathlib import Path

CMD_FILE = Path(__file__).resolve().parent.parent / "local" / "captures" / "scan" / "live_1_1_cmd.in"
OUT_FILE = Path(f"{CMD_FILE}.out")


def send_cmd(command: str, timeout: float = 12.0) -> str:
    off = OUT_FILE.stat().st_size if OUT_FILE.is_file() else 0
    for attempt in range(5):
        try:
            tmp = Path(f"{CMD_FILE}.tmp")
            tmp.write_text(command + "\n", encoding="utf-8")
            os.replace(tmp, CMD_FILE)
            break
        except PermissionError:
            if attempt == 4:
                CMD_FILE.write_text(command + "\n", encoding="utf-8")
            time.sleep(0.05)

    deadline = time.monotonic() + timeout
    last_sz = off
    stable_at = None
    while time.monotonic() < deadline:
        if OUT_FILE.is_file():
            sz = OUT_FILE.stat().st_size
            if sz > last_sz:
                last_sz = sz
                stable_at = time.monotonic()
            elif stable_at is not None and time.monotonic() - stable_at >= 0.25:
                return OUT_FILE.read_bytes()[off:].decode("utf-8", errors="replace")
        time.sleep(0.04)
    return ""


def get_large_heap_seg() -> tuple[str, int]:
    mm = send_cmd("memmap")
    best_base = "0021CA395000"
    best_sz = 0
    for ln in mm.splitlines():
        m = re.search(r"seg (0021[0-9A-Fa-f]{8})\.\.[0-9A-Fa-f]{12} size=0X([0-9A-Fa-f]+)", ln)
        if m:
            base = m.group(1)
            sz = int(m.group(2), 16)
            if sz > best_sz:
                best_base = base
                best_sz = sz
    return best_base, min(best_sz // 4, 0x1000000)


def main() -> int:
    parser = argparse.ArgumentParser(description="DKTF Live In-Stage Actor Probe")
    parser.add_argument("--step", required=True, choices=["snap", "diff", "cluster", "ptr"])
    parser.add_argument("args", nargs="*")
    opts = parser.parse_args()

    if opts.step == "snap":
        base, nfloats = get_large_heap_seg()
        print(f"[probe] Snapping {nfloats} floats at HEAP {base}...")
        # snap logs to eden_log.txt; send and confirm
        out = send_cmd(f"snap {base} {nfloats}", timeout=4.0)
        print(out.strip() or "[probe] snap sent (run DK right, then run --step diff)")
    elif opts.step == "diff":
        print(send_cmd("diff").strip())
    elif opts.step == "cluster":
        if len(opts.args) < 3:
            print("Usage: --step cluster <balloons> <coins> <hearts>")
            return 1
        print(send_cmd(f"scancluster {opts.args[0]} {opts.args[1]} {opts.args[2]}").strip())
    elif opts.step == "ptr":
        if not opts.args:
            print("Usage: --step ptr <hex_addr>")
            return 1
        print(send_cmd(f"scanptr {opts.args[0]} 0x2000").strip())
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
