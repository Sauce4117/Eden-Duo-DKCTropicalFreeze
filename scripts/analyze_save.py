#!/usr/bin/env python3
"""Save File Analyzer & Differential Inspector for Donkey Kong Country: Tropical Freeze.

Inspects binary save.bin (262,144 bytes, Big-Endian RUDE engine format), verifies the
inverted CRC32 header, decodes GMST/OPTN/GMND chunks, walks all 63 variable-length
stage records, optionally diffs against baseline saves, and writes docs/save_format_map.md.
"""

from __future__ import annotations

import argparse
import struct
import zlib
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent
DEFAULT_SAVE = REPO_ROOT / "local" / "saves" / "base" / "200pct" / "save.bin"
ZERO_SAVE = REPO_ROOT / "local" / "saves" / "base" / "0pct" / "save.bin"
K_ONLY_SAVE = REPO_ROOT / "local" / "saves" / "base" / "1-1_k_only" / "save.bin"
REPORT_PATH = REPO_ROOT / "docs" / "save_format_map.md"


def verify_crc32(data: bytes) -> tuple[int, int, bool]:
    stored_be = struct.unpack_from(">I", data, 0)[0]
    computed = (~zlib.crc32(data[4:])) & 0xFFFFFFFF
    return stored_be, computed, stored_be == computed


def walk_stage_records(data: bytes, start: int = 0x0B30, end: int = 0x2A32) -> list[dict]:
    """Walk the 63 variable-length stage records between OPTN and GMND."""
    records: list[dict] = []
    # First record starts at 0x0B30 with a 28-byte header before (v1, v2) at 0x0B4C
    # Subsequent records have a 30-byte header before (v1, v2):
    #   [0..3]  f32 BE best_time_sec
    #   [4]     u8     has_best_time (0 or 1)
    #   [5]     u8     tag (0x03)
    #   [6..9]  u32 BE reserved / hard_time
    #   [10]    u8     stage_aux
    #   [11..13] 3B    flags (KONG / Hard KONG / Clear / Secret / Medal bits)
    #   [14..29] 16B   stage_uuid
    #   [30..33] u32 BE sub_count
    #   [34..37] u32 BE puzzle_piece_count
    #   [38..]   16B * puzzle_piece_count UUIDs
    pos = 0x0B4C
    idx = 0
    while pos + 8 <= end:
        v1, v2 = struct.unpack_from(">II", data, pos)
        if v2 > 9:
            break
        hdr_off = pos - (28 if idx == 0 else 30)
        if idx == 0:
            best_time = 0.0
            has_time = False
            flags_3b = data[pos - 19 : pos - 16]
        else:
            best_time = struct.unpack_from(">f", data, hdr_off)[0]
            has_time = data[hdr_off + 4] == 1
            flags_3b = data[hdr_off + 11 : hdr_off + 14]
        stage_uuid = data[pos - 16 : pos]
        records.append(
            {
                "index": idx,
                "offset": hdr_off,
                "v1": v1,
                "puzzle_count": v2,
                "has_time": has_time,
                "best_time_sec": best_time if has_time else 0.0,
                "flags_hex": flags_3b.hex(),
                "uuid_hex": stage_uuid.hex(),
            }
        )
        next_end = pos + 8 + v2 * 16
        pos = next_end + 30
        idx += 1
    return records


def diff_saves(base_data: bytes, other_path: Path) -> list[tuple[int, int, int]]:
    other = other_path.read_bytes()
    n = min(len(base_data), len(other))
    return [(i, base_data[i], other[i]) for i in range(n) if base_data[i] != other[i]]


def main() -> int:
    parser = argparse.ArgumentParser(description="Analyze DKTF save.bin format")
    parser.add_argument("--save", type=Path, default=DEFAULT_SAVE)
    parser.add_argument("--out", type=Path, default=REPORT_PATH)
    args = parser.parse_args()

    data = args.save.read_bytes()
    stored_crc, calc_crc, crc_ok = verify_crc32(data)
    magic = data[0x0004:0x0008]

    gmst_off = data.find(b"GMST")
    optn_off = data.find(b"OPTN")
    gmnd_off = data.find(b"GMND")

    banana_coins = struct.unpack_from(">I", data, gmst_off + 0x0C)[0]
    red_balloons = struct.unpack_from(">I", data, gmst_off + 0x10)[0]
    comp_val = struct.unpack_from(">I", data, gmst_off + 0x14)[0]
    shop_counts = [struct.unpack_from(">I", data, gmst_off + 0x34 + i * 4)[0] for i in range(9)]

    records = walk_stage_records(data)

    print(f"[save] File: {args.save} ({len(data)} bytes)")
    print(f"[save] CRC32: stored=0x{stored_crc:08X} computed=0x{calc_crc:08X} match={crc_ok}")
    print(f"[save] Magic: {magic!r}  GMST=0x{gmst_off:04X}  OPTN=0x{optn_off:04X}  GMND=0x{gmnd_off:04X}")
    print(f"[save] Coins={banana_coins}  Balloons={red_balloons}  CompletionRaw={comp_val}")
    print(f"[save] ShopItemCounts={shop_counts}")
    print(f"[save] Walked {len(records)} stage records (total puzzle pieces={sum(r['puzzle_count'] for r in records)})")

    diffs_summary = []
    for label, p in (("0pct", ZERO_SAVE), ("1-1_k_only", K_ONLY_SAVE)):
        if p.is_file():
            d = diff_saves(data, p)
            diffs_summary.append((label, len(d), d[:16]))
            print(f"[diff] vs {label}: {len(d)} differing bytes")
        else:
            diffs_summary.append((label, -1, []))

    lines = [
        "# DKTF Binary Save Format Map (`save.bin`)",
        "",
        f"Analyzed from `{args.save.relative_to(REPO_ROOT).as_posix()}` ({len(data):,} bytes).",
        "",
        "## 1. File Header & Checksum",
        "",
        "| Offset | Size | Endian | Field | Observed (`200pct`) |",
        "|---|---|---|---|---|",
        f"| `0x0000` | 4 | Big | Inverted CRC32 (`~crc32(data[4:]) & 0xFFFFFFFF`) | `0x{stored_crc:08X}` (verified: `{crc_ok}`) |",
        f"| `0x0004` | 4 | — | Format Magic / Version | `USE\\x06` (`{magic.hex()}`) |",
        "| `0x0008` | 4 | — | Mirrored Magic | `USE\\x06` |",
        "| `0x0013` | 12 | — | System Header Tags | `SAVH` / `SYST` / `GAST` |",
        "",
        "## 2. Active Save Slot (`GMST` .. `GMND`)",
        "",
        f"- `GMST` chunk start: `0x{gmst_off:04X}`",
        f"- `OPTN` chunk start: `0x{optn_off:04X}`",
        f"- `GMND` chunk end: `0x{gmnd_off:04X}` (`SLOT_0` serialized span: `0x{gmst_off:04X}..0x{gmnd_off + 4:04X}`)",
        "",
        "| Offset (abs) | Offset (`GMST+`) | Size | Endian | Field | Observed (`200pct`) |",
        "|---|---|---|---|---|---|",
        f"| `0x{gmst_off + 0x0C:04X}` | `+0x0C` | 4 | Big | `banana_coins` (`u32`) | `{banana_coins}` |",
        f"| `0x{gmst_off + 0x10:04X}` | `+0x10` | 4 | Big | `red_balloons` (`u32`) | `{red_balloons}` |",
        f"| `0x{gmst_off + 0x14:04X}` | `+0x14` | 4 | Big | `completion_pct_base` (`u32`) | `{comp_val}` |",
        f"| `0x{gmst_off + 0x34:04X}` | `+0x34` | 36 | Big | Funky's Fly 'n' Buy Inventory (9 × `u32`) | `{shop_counts}` |",
        "| `0x0924` | `+0xC4` | 16 | Big | Toy Capsule / Extras Bitfield A (`96` bits) | `00000060 00000003 3ff0f000 ff3ff3ff 007ffff3` |",
        "| `0x0938` | `+0xD8` | 16 | Big | Toy Capsule / Extras Bitfield B (`96` bits) | mirrored |",
        "",
        "## 3. Variable-Length Stage Records (`0x0B30` .. `0x2A32`)",
        "",
        f"Walked **{len(records)}** stage records (total Puzzle Piece UUIDs: **{sum(r['puzzle_count'] for r in records)}**).",
        "",
        "Each stage record after `OPTN` uses a **30-byte header** (Big-Endian) followed by `puzzle_count × 16`-byte Puzzle Piece UUIDs:",
        "- `+0x00` (`f32 BE`): `best_time_sec` (when `has_best_time == 1`)",
        "- `+0x04` (`u8`): `has_best_time` (`1` = recorded Time Attack time, `0` = none)",
        "- `+0x05` (`u8`): `record_tag` (`0x03`)",
        "- `+0x0B` (`3 bytes`): Stage flags (`cleared`, `kong_bits`, `hard_kong_bits`, `secret_exit`, `medal_tier`)",
        "- `+0x0E` (`16 bytes`): Stage UUID",
        "- `+0x1E` (`u32 BE`): `sub_count`",
        "- `+0x22` (`u32 BE`): `puzzle_piece_count` (`0`, `5`, `7`, or `9`)",
        "- `+0x26` (`16 * puzzle_piece_count` bytes): Collected Puzzle Piece UUIDs",
        "",
        "| # | Offset | Stage UUID (prefix) | Flags (3B) | Puz | Best Time |",
        "|---:|---|---|---|---|---|",
    ]
    for r in records:
        tstr = f"{r['best_time_sec']:.2f}s" if r["has_time"] else "--"
        lines.append(
            f"| {r['index']} | `0x{r['offset']:04X}` | `{r['uuid_hex'][:12]}...` | `{r['flags_hex']}` | {r['puzzle_count']} | {tstr} |"
        )

    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(f"[save] Wrote {args.out}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
