#!/usr/bin/env python3
"""Hands-free continuous background memory probe for interactive DKTF 1-1 run.

Launches local/eden/eden-cli.exe with a visible SDL3 window (no --null-render,
SDL_VIDEODRIVER unset, EDEN_DSMOD_NO_GUEST_BRIDGE=1, EDEN_DSMOD_CMD=<cmd_file>)
so the player can use a Nintendo Switch Pro controller while this script polls
guest HEAP at ~300 ms intervals and logs narrowed live addresses + pointer chains
to local/probe_1_1_results.json.
"""

from __future__ import annotations

import argparse
import json
import os
import re
import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from scan_runtime_state import BASE_NSP, CAPTURES_DIR, EDEN_CLI, EDEN_LOG, REPO_ROOT, stage_save

OUT_JSON = REPO_ROOT / "local" / "probe_1_1_results.json"


def send_cmd(cmd_file: Path, cmd_out: Path, out_off: list[int], command: str, expect: str, timeout: float = 5.0) -> list[str]:
    if cmd_out.is_file():
        out_off[0] = cmd_out.stat().st_size
    tmp = Path(f"{cmd_file}.tmp")
    tmp.write_text(command + "\n", encoding="utf-8")
    os.replace(tmp, cmd_file)
    collected: list[str] = []
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        if cmd_out.is_file():
            sz = cmd_out.stat().st_size
            if sz > out_off[0]:
                with open(cmd_out, "rb") as fh:
                    fh.seek(out_off[0])
                    chunk = fh.read()
                    out_off[0] = fh.tell()
                collected.extend(chunk.decode("utf-8", errors="replace").splitlines())
        if any(expect in ln for ln in collected):
            time.sleep(0.05)
            break
        time.sleep(0.03)
    return collected


def main() -> int:
    parser = argparse.ArgumentParser(description="DKTF Live 1-1 HEAP Probe")
    parser.add_argument("--attach", action="store_true", help="Attach to EDEN_DSMOD_CMD started by launch_interactive.ps1")
    args = parser.parse_args()

    CAPTURES_DIR.mkdir(parents=True, exist_ok=True)
    prefix = CAPTURES_DIR / "live_1_1"
    cmd_file = CAPTURES_DIR / "live_1_1_cmd.in"
    cmd_out = Path(f"{cmd_file}.out")
    out_off = [0]
    proc = None

    if not args.attach:
        stage_save()
        for f in (cmd_file, cmd_out):
            if f.exists():
                f.unlink()
        if EDEN_LOG.is_file():
            try:
                EDEN_LOG.unlink()
            except OSError:
                pass

        env = os.environ.copy()
        env.pop("SDL_VIDEODRIVER", None)
        env["EDEN_DSMOD_NO_GUEST_BRIDGE"] = "1"
        env["EDEN_DSMOD_CMD"] = str(cmd_file)

        cli_args = [
            str(EDEN_CLI),
            "--aux-window",
            "--screenshot-prefix",
            str(prefix),
            "--filter",
            "*:Info",
            "-g",
            str(BASE_NSP),
        ]
        print("[probe] Launching visible eden-cli.exe (--aux-window)...", flush=True)
        proc = subprocess.Popen(cli_args, cwd=str(REPO_ROOT), env=env)
        deadline = time.monotonic() + 45.0
        while time.monotonic() < deadline:
            if proc.poll() is not None:
                print(f"[probe] eden-cli exited early ({proc.returncode})", flush=True)
                return 1
            if EDEN_LOG.is_file() and "DSMod: runtime started" in EDEN_LOG.read_text(encoding="utf-8", errors="replace"):
                break
            time.sleep(0.2)
    else:
        print("[probe] Attached to launch_interactive.ps1; waiting for DSMod runtime...", flush=True)
        time.sleep(4.0)

    print("[probe] READY! Pick up your controller. Polling HEAP every 300 ms...", flush=True)
    results: dict = {"phase_a_gmst": [], "snapshots": [], "ptr_hits": []}

    try:
        tick = 0
        while proc is None or proc.poll() is None:
            tick += 1
            if not results["phase_a_gmst"] or tick % 10 == 0:
                gmst = send_cmd(cmd_file, cmd_out, out_off, "scanstr GMST", "DSMod scanstr ")
                for ln in gmst:
                    if "hit(s)" in ln and "0 hit(s)" not in ln:
                        addrs = [t for t in ln.split() if len(t) == 12 and all(c in "0123456789ABCDEFabcdef" for c in t)]
                        if addrs and addrs != results["phase_a_gmst"]:
                            results["phase_a_gmst"] = addrs
                            print(f"[probe] Phase A GMST detected: {addrs}", flush=True)

            cl = send_cmd(cmd_file, cmd_out, out_off, "scancluster 999 99", "DSMod scancluster:", timeout=2.0)
            cl_hits = []
            for ln in cl:
                for m in re.finditer(r"\[([0-9A-Fa-f]{8,16})([^\]]*)\]", ln):
                    cl_hits.append(m.group(0))
            if cl_hits and (not results["snapshots"] or cl_hits != results["snapshots"][-1]["cl"]):
                results["snapshots"].append({"t": round(time.time(), 2), "cl": cl_hits})
                print(f"[probe] Snapshot #{len(results['snapshots'])}: {len(cl_hits)} cluster hits", flush=True)
                OUT_JSON.write_text(json.dumps(results, indent=2) + "\n", encoding="utf-8")

            time.sleep(0.30)
    except KeyboardInterrupt:
        pass
    finally:
        OUT_JSON.write_text(json.dumps(results, indent=2) + "\n", encoding="utf-8")
        print(f"[probe] Saved {OUT_JSON}", flush=True)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
