#!/usr/bin/env python3
"""Headless GMST & Stockpile Static Pointer Chain Resolver for DKTF.

Boots eden-cli.exe headlessly with EDEN_DSMOD_NO_GUEST_BRIDGE=1 and 200pct/save.bin
staged in NAND, locates the Little-Endian GMST mirror and 999/99 stockpile block in
guest HEAP, and probes interior-pointer offsets to trace back to main + offset.
"""

from __future__ import annotations

import json
import re
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from scan_runtime_state import EdenScanSession, stage_save, REPO_ROOT

OUT_JSON = REPO_ROOT / "local" / "resolved_pointers.json"


def parse_ptrto(lines: list[str]) -> list[str]:
    hits = []
    for ln in lines:
        if "DSMod ptrto" in ln and "0 holder(s)" not in ln:
            hits.append(ln.strip())
    return hits


def main() -> int:
    stage_save()
    results: dict = {"gmst_addrs": [], "cluster_999_99": [], "ptr_hits": []}

    with EdenScanSession("dktf_resolve") as sess:
        print("[resolve] Waiting for title screen -> save load...", flush=True)
        time.sleep(8.0)
        gmst_addrs: list[int] = []
        cl_addrs: list[int] = []

        for attempt in range(1, 8):
            sess.send_btn(["A 180", "wait 1200", "A 180"])
            time.sleep(2.5)
            gmst_res = sess.send_cmd("scanstr GMST", "DSMod scanstr ")
            for ln in gmst_res:
                if "hit(s)" in ln and "0 hit(s)" not in ln:
                    for tok in ln.split():
                        if len(tok) == 12 and all(c in "0123456789ABCDEFabcdef" for c in tok):
                            gmst_addrs.append(int(tok, 16))
            cl_res = sess.send_cmd("scancluster 999 99", "DSMod scancluster:")
            for ln in cl_res:
                for m in re.finditer(r"\[([0-9A-Fa-f]{8,16})([^\]]*)\]", ln):
                    cl_addrs.append(int(m.group(1), 16))
            if gmst_addrs:
                break

        results["gmst_addrs"] = [f"0x{a:012X}" for a in gmst_addrs]
        results["cluster_999_99"] = [f"0x{a:012X}" for a in cl_addrs]
        print(f"[resolve] GMST={results['gmst_addrs']}  CL={results['cluster_999_99'][:6]}", flush=True)

        # Probe interior-pointer offsets around GMST (including -0x860, -0x85C, -0x04..0x20)
        probe_offs = [0x0, 0x4, 0x8, 0xC, 0x10, 0x18, 0x20, 0x85C, 0x860, 0x864]
        for base in gmst_addrs[:2]:
            for off in probe_offs:
                target = base - off
                pl = sess.send_cmd(f"ptrto {target:012X}", "DSMod ptrto", timeout=6.0)
                hits = parse_ptrto(pl)
                if hits:
                    print(f"[resolve] HIT gmst-0x{off:X} ({target:012X}): {hits}", flush=True)
                    results["ptr_hits"].extend(hits)

        # Probe 999/99 stockpile cluster addresses (especially adjacent v1@-0x4)
        for addr in cl_addrs[:6]:
            for off in (0x0, 0x4, 0x8, 0x10):
                target = addr - off
                pl = sess.send_cmd(f"ptrto {target:012X}", "DSMod ptrto", timeout=6.0)
                hits = parse_ptrto(pl)
                if hits:
                    print(f"[resolve] HIT cl-0x{off:X} ({target:012X}): {hits}", flush=True)
                    results["ptr_hits"].extend(hits)

    OUT_JSON.write_text(json.dumps(results, indent=2) + "\n", encoding="utf-8")
    print(f"[resolve] Wrote {OUT_JSON}", flush=True)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
