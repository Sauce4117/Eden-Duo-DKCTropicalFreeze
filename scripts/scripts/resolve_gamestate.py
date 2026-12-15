#!/usr/bin/env python3
"""Live CGameState* Static Pointer Resolver for Donkey Kong Country: Tropical Freeze.

Queries the running Eden session via EDEN_DSMOD_CMD (launch_interactive-companion.ps1 -EnableCmd)
to locate Little-Endian GMST blocks in HEAP, distinguish SLOT_0 vs SLOT_2, and trace
interior pointers back to main + offset.
"""

from __future__ import annotations

import json
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from probe_in_stage_actor import send_cmd

REPO_ROOT = Path(__file__).resolve().parent.parent
OUT_JSON = REPO_ROOT / "local" / "gamestate_resolve.json"


def main() -> int:
    gmst_out = send_cmd("scanstr GMST")
    addrs = re.findall(r"\b(0021[0-9A-Fa-f]{8})\b", gmst_out)
    print(f"[gamestate] Found {len(addrs)} GMST candidate(s) in HEAP: {addrs[:8]}")

    slots = []
    for addr in addrs[:8]:
        base = int(addr, 16) - 4
        hx = send_cmd(f"hexdump {base:012X} 64")
        print(f"--- {addr} ---\n{hx.strip()}")
        sp = send_cmd(f"scanptr {addr} 0x2000")
        print(sp.strip())
        slots.append({"addr": addr, "hexdump": hx.strip(), "scanptr": sp.strip()})

    OUT_JSON.parent.mkdir(parents=True, exist_ok=True)
    OUT_JSON.write_text(json.dumps({"gmst": slots}, indent=2) + "\n", encoding="utf-8")
    print(f"[gamestate] Saved {OUT_JSON}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
