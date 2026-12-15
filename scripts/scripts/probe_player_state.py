#!/usr/bin/env python3
"""Live CPlayerState* & Mid-Run Pickup Probe for DKTF 1-1 Mangrove Cove.

Inspects the struct at *(main + 0x5E079A0) (around +0xFCC dk_world_x / +0xFDC dk_world_y)
and runs uncapped pairfind across large HEAP segments (0021...) to locate hearts,
Buddy Kong, equipped item, and mid-run K-O-N-G / Puzzle Piece bitmasks.

Usage:
  python scripts/probe_player_state.py --inspect-xform
  python scripts/probe_player_state.py --pair <v1> <v2> [--delta 0x80]
  python scripts/probe_player_state.py --ptr <hex_addr>
"""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from probe_in_stage_actor import send_cmd


def inspect_xform() -> None:
    chain_out = send_cmd("chain 0x5E079A0 +0xFCC")
    print(chain_out.strip())
    m = re.search(r"\]=([0-9A-Fa-f]{12})", chain_out)
    if not m:
        print("[player] Could not resolve *(main+0x5E079A0); are you inside a stage?")
        return
    base = int(m.group(1), 16)
    print(f"[player] PlayerTransform base = 0x{base:012X}; dumping +0xF80..+0x1040:")
    print(send_cmd(f"hexdump {base + 0xF80:012X} 192").strip())


def pair_heap(v1: int, v2: int, delta: str) -> None:
    mm = send_cmd("memmap")
    segs = []
    for ln in mm.splitlines():
        m = re.search(r"seg (0021[0-9A-Fa-f]{8})\.\.[0-9A-Fa-f]{12} size=0X([0-9A-Fa-f]+)", ln)
        if m:
            sz = int(m.group(2), 16)
            if sz >= 0x400000:
                segs.append((m.group(1), sz))
    delta_dec = int(delta, 0)
    print(f"[player] Scanning {len(segs)} HEAP segs >= 4MB for pair ({v1}, {v2}) delta={delta_dec}...")
    for b, sz in segs:
        out = send_cmd(f"pairfind {b} {sz // 4} {v1} {v2} {delta_dec}")
        if "0 pair(s)" not in out and out.strip():
            print(f"  {b}: {out.strip()}")


def main() -> int:
    parser = argparse.ArgumentParser(description="DKTF Live CPlayerState Probe")
    parser.add_argument("--inspect-xform", action="store_true")
    parser.add_argument("--pair", nargs=2, type=int, metavar=("V1", "V2"))
    parser.add_argument("--delta", default="0x80")
    parser.add_argument("--ptr", help="Run scanptr <addr> 0x2000")
    parser.add_argument("--hscan", nargs="+", metavar=("KIND", "VAL"), help="hscan <u8|u16|u32|f32> <val> [step]")
    parser.add_argument("--hnext", nargs=2, metavar=("KIND", "VAL"), help="hnext <u8|u16|u32|f32> <val>")
    args = parser.parse_args()

    if args.inspect_xform:
        inspect_xform()
    if args.pair:
        pair_heap(args.pair[0], args.pair[1], args.delta)
    if args.ptr:
        print(send_cmd(f"scanptr {args.ptr} 0x2000").strip())
    if args.hscan:
        print(send_cmd("hscan " + " ".join(args.hscan)).strip())
    if args.hnext:
        print(send_cmd("hnext " + " ".join(args.hnext)).strip())
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
