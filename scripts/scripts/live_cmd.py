#!/usr/bin/env python3
"""Send a single EDEN_DSMOD_CMD command to the live Eden session and print its output."""

from __future__ import annotations

import os
import sys
import time
from pathlib import Path

CMD_FILE = Path(__file__).resolve().parent.parent / "local" / "captures" / "scan" / "live_1_1_cmd.in"
OUT_FILE = Path(f"{CMD_FILE}.out")


def main() -> int:
    if len(sys.argv) < 2:
        print("Usage: python scripts/live_cmd.py <command...>")
        return 1
    command = " ".join(sys.argv[1:]).strip()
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

    deadline = time.monotonic() + 10.0
    last_sz = off
    stable_at = None
    while time.monotonic() < deadline:
        if OUT_FILE.is_file():
            sz = OUT_FILE.stat().st_size
            if sz > last_sz:
                last_sz = sz
                stable_at = time.monotonic()
            elif stable_at is not None and time.monotonic() - stable_at >= 0.2:
                print(OUT_FILE.read_bytes()[off:].decode("utf-8", errors="replace"), end="")
                return 0
        time.sleep(0.04)
    print("[live_cmd] Timed out waiting for output")
    return 1


if __name__ == "__main__":
    raise SystemExit(main())
