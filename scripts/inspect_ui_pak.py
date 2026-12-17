#!/usr/bin/env python3
"""Offline UIPak.pak & PreLoadPak.pak Texture Extractor + Contact Sheet Builder.

Parses Retro Studios RUDE .pak archives in local/romfs_dump/romfs/, decodes
zlib-compressed Tegra X1 block-linear TXTR assets (ASTC 5x4, 5x5, 8x5, RGBA8,
BC1, BC3), dumps transparent PNGs to local/extracted_ui/ (gitignored), and
generates labeled contact sheets:
  - local/extracted_ui/hud_candidates.png  (prioritized HUD/Pause/Shell/Logo icons)
  - local/extracted_ui/preload_logos.png   (PreLoadPak.pak textures, if any logos)
  - local/extracted_ui/sheet_01.png ...    (full paginated UIPak.pak contact sheets)
  - local/extracted_ui/manifest.json       (GUID -> name, size, format, pak source)

Also inspects gfxfontlib (GFX) SWF tags to report font storage format.
"""

from __future__ import annotations

import collections
import json
import math
import struct
import zlib
from pathlib import Path

import numpy as np
import texture2ddecoder
from PIL import Image, ImageDraw, ImageFont

REPO_ROOT = Path(__file__).resolve().parent.parent
ROMFS_ROOT = REPO_ROOT / "local" / "romfs_dump" / "romfs"
OUT_ROOT = REPO_ROOT / "local" / "extracted_ui"
TXTR_DIR = OUT_ROOT / "txtr"

# Retro RUDE Switch TXTR format table:
# fmt_id -> (kind, block_w, block_h, bytes_per_block)
TXTR_FORMATS: dict[int, tuple[str, int, int, int]] = {
    12: ("RGBA8", 1, 1, 4),
    20: ("BC1", 4, 4, 8),
    24: ("BC3", 4, 4, 16),
    54: ("ASTC", 5, 4, 16),
    55: ("ASTC", 5, 5, 16),
    58: ("ASTC", 8, 5, 16),
}

# Priority keywords for hud_candidates.png (ordered by visual grouping)
HUD_PRIORITY_KEYWORDS = [
    # Title / logos
    "game_logo", "dk_logo", "tfc_logo", "fk_logo", "splashtvtex_usa",
    # Collectibles: KONG, Puzzle, Balloon, Coin
    "kong", "letter", "puzzle", "balloon", "coin", "banana",
    # Hearts, Buddy icons, Barrels
    "heart", "barrel", "diddy", "dixie", "cranky", "funky", "buddy", "p1_board", "p2_board",
    # Time Attack medals & timers
    "medal", "trophy", "time_attack", "timer", "shiny",
    # Bonus / Secret exit / Checkmarks
    "bonus", "secret", "exit", "flag", "check", "star", "lock",
    # Wood / Parchment / UI frames & buttons
    "parchment", "board", "bracket", "scroll", "button_save", "tally",
]


def div_round_up(a: int, b: int) -> int:
    return (a + b - 1) // b


def tegra_block_height_gobs(height_blocks: int, max_gobs: int = 16) -> int:
    """Compute Tegra X1 / NVN mip0 block height in GOBs (exact 1.25x shrink threshold)."""
    bh = max_gobs
    while bh > 1 and height_blocks <= bh * 5:
        bh >>= 1
    return bh


def deswizzle_tegra_x1(
    swizzled: bytes, width_blocks: int, height_blocks: int, bpp: int
) -> bytes:
    """Vectorized Tegra X1 block-linear -> linear deswizzler for mip 0."""
    row_bytes = width_blocks * bpp
    width_gobs = div_round_up(row_bytes, 64)
    bh_gobs = tegra_block_height_gobs(height_blocks, 16)

    # Reduce bh_gobs if buffer is smaller than expected (rare small-mip/compact case)
    while bh_gobs > 1 and (
        width_gobs * div_round_up(height_blocks, 8 * bh_gobs) * bh_gobs * 512 > len(swizzled)
    ):
        bh_gobs >>= 1

    src = np.frombuffer(swizzled, dtype=np.uint8)
    # Coordinate grids for (y in [0..height_blocks), x_unit in [0..width_blocks))
    # Work in 4-byte or 16-byte units for speed (bpp is 4, 8, or 16; all divide 16!)
    unit = bpp  # 4, 8, or 16 bytes — all fit cleanly inside the low 16-byte GOB segment!
    y = np.arange(height_blocks, dtype=np.int32)[:, None]
    x_byte = (np.arange(width_blocks, dtype=np.int32) * unit)[None, :]

    block_y = y // (8 * bh_gobs)
    gob_in_block = (y // 8) % bh_gobs
    gob_x = x_byte // 64
    lx = x_byte & 63
    ly = y & 7

    gob_off = (
        ((lx >> 5) << 8)
        + ((ly >> 1) << 6)
        + (((lx & 31) >> 4) << 5)
        + ((ly & 1) << 4)
        + (lx & 15)
    )
    off = ((block_y * width_gobs + gob_x) * bh_gobs + gob_in_block) * 512 + gob_off

    if unit == 16:
        # Gather 16-byte blocks via view as structured/uint8
        idx = off[:, :, None] + np.arange(16, dtype=np.int32)[None, None, :]
        out = src[idx]
        return out.tobytes()
    elif unit == 8:
        idx = off[:, :, None] + np.arange(8, dtype=np.int32)[None, None, :]
        out = src[idx]
        return out.tobytes()
    else:
        idx = off[:, :, None] + np.arange(4, dtype=np.int32)[None, None, :]
        out = src[idx]
        return out.tobytes()


def decode_txtr(raw_txtr: bytes) -> tuple[Image.Image | None, dict]:
    """Parse a Retro RUDE Switch TXTR asset and return (PIL RGBA Image, metadata)."""
    if len(raw_txtr) < 80 or raw_txtr[:4] != b"RFRM" or raw_txtr[20:24] != b"TXTR":
        return None, {}
    head_len = struct.unpack_from(">Q", raw_txtr, 36)[0]
    hdata = raw_txtr[56 : 56 + head_len]
    if len(hdata) < 36:
        return None, {}
    ttype, fmt, w, h, depth, tiles, unk1, mips, mip0_sz = struct.unpack_from(">IIIIIIIII", hdata, 0)
    meta = {"fmt": fmt, "width": w, "height": h, "mips": mips, "mip0_sz": mip0_sz}
    if fmt not in TXTR_FORMATS or w == 0 or h == 0 or w > 4096 or h > 4096:
        return None, meta

    gpu_off = 56 + head_len
    if raw_txtr[gpu_off : gpu_off + 4] != b"GPU ":
        return None, meta
    gpu_len = struct.unpack_from(">Q", raw_txtr, gpu_off + 4)[0]
    payload = raw_txtr[gpu_off + 24 : gpu_off + 24 + gpu_len]

    # Decompress zlib if present (4-byte prefix + 0x78 zlib header)
    if len(payload) > 6 and payload[4] == 0x78:
        try:
            swizzled = zlib.decompress(payload[4:])
        except Exception:
            return None, meta
    else:
        swizzled = payload

    kind, bw, bh, bpp = TXTR_FORMATS[fmt]
    wb = div_round_up(w, bw)
    hb = div_round_up(h, bh)
    expected_linear = wb * hb * bpp
    if len(swizzled) < expected_linear:
        return None, meta

    try:
        linear = deswizzle_tegra_x1(swizzled, wb, hb, bpp)
    except Exception:
        return None, meta

    try:
        if kind == "RGBA8":
            img = Image.frombytes("RGBA", (w, h), linear[: w * h * 4])
        elif kind == "ASTC":
            bgra = texture2ddecoder.decode_astc(linear, w, h, bw, bh)
            img = Image.frombytes("RGBA", (w, h), bgra, "raw", "BGRA")
        elif kind == "BC1":
            bgra = texture2ddecoder.decode_bc1(linear, w, h)
            img = Image.frombytes("RGBA", (w, h), bgra, "raw", "BGRA")
        elif kind == "BC3":
            bgra = texture2ddecoder.decode_bc3(linear, w, h)
            img = Image.frombytes("RGBA", (w, h), bgra, "raw", "BGRA")
        else:
            return None, meta
        return img.transpose(Image.Transpose.FLIP_TOP_BOTTOM), meta
    except Exception:
        return None, meta


def parse_pak(pak_path: Path) -> tuple[dict[bytes, tuple[bytes, int, int]], dict[bytes, str], dict[bytes, list[str]]]:
    """Return (adir_map, strg_names, gfxl_names_by_txtr_guid)."""
    adir_map: dict[bytes, tuple[bytes, int, int]] = {}
    strg_names: dict[bytes, str] = {}
    gfxl_sources: dict[bytes, list[str]] = collections.defaultdict(list)
    gfxl_names: dict[bytes, str] = {}

    with open(pak_path, "rb") as f:
        hdr = f.read(0x400000)
        adir = hdr.find(b"ADIR")
        if adir < 0:
            return adir_map, strg_names, gfxl_sources
        cnt = struct.unpack_from(">I", hdr, adir + 24)[0]
        pos = adir + 28
        for _ in range(cnt):
            tag = hdr[pos : pos + 4]
            uid = hdr[pos + 4 : pos + 20]
            off, sz = struct.unpack_from(">QQ", hdr, pos + 20)
            adir_map[uid] = (tag, off, sz)
            pos += 36

        strg = hdr.find(b"STRG")
        if strg >= 0:
            scnt = struct.unpack_from(">I", hdr, strg + 24)[0]
            spos = strg + 28
            for _ in range(scnt):
                uid = hdr[spos + 4 : spos + 20]
                nlen = struct.unpack_from(">I", hdr, spos + 20)[0]
                name = hdr[spos + 24 : spos + 24 + nlen].decode("latin1", errors="replace")
                strg_names[uid] = name
                spos += 24 + nlen

        # Parse GFXL sprite tables: GUID -> sprite name + parent library name
        for uid, (tag, off, sz) in adir_map.items():
            if tag == b"GFXL":
                lib_name = strg_names.get(uid, uid.hex()[:8])
                f.seek(off)
                data = f.read(sz)
                if len(data) < 64:
                    continue
                ncnt = struct.unpack_from(">I", data, 56)[0]
                p0 = 60
                for _ in range(ncnt):
                    if p0 + 20 > len(data):
                        break
                    tuid = data[p0 : p0 + 16]
                    nlen = struct.unpack_from(">I", data, p0 + 16)[0]
                    nm = data[p0 + 20 : p0 + 20 + nlen].decode("latin1", errors="replace")
                    gfxl_names[tuid] = nm
                    gfxl_sources[tuid].append(f"{lib_name}:{nm}")
                    p0 += 20 + nlen

    # Merge STRG names for any TXTR not in GFXL
    for uid, nm in strg_names.items():
        if uid not in gfxl_names:
            gfxl_names[uid] = nm

    return adir_map, gfxl_names, gfxl_sources


def inspect_gfxfontlib(pak_path: Path, adir_map: dict[bytes, tuple[bytes, int, int]]) -> dict:
    """Inspect gfxfontlib SWF tags and return structured font summary."""
    info = {"found": False, "fonts": [], "tag_counts": {}, "storage_type": "unknown"}
    target_uid = None
    for uid in adir_map:
        if uid.hex().startswith("b3021fa4213e"):
            target_uid = uid
            break
    if not target_uid:
        return info

    _, off, sz = adir_map[target_uid]
    with open(pak_path, "rb") as f:
        f.seek(off)
        data = f.read(sz)
    cws = data.find(b"CWS", 48)
    if cws < 0:
        return info
    body = zlib.decompress(data[cws + 8 :])
    nbits = body[0] >> 3
    rect_bytes = (5 + 4 * nbits + 7) // 8
    tpos = rect_bytes + 4
    tag_counts: dict[int, int] = collections.Counter()
    fonts = []
    while tpos + 2 <= len(body):
        tc_len = struct.unpack_from("<H", body, tpos)[0]
        tpos += 2
        tcode = tc_len >> 6
        tlen = tc_len & 0x3F
        if tlen == 0x3F:
            tlen = struct.unpack_from("<I", body, tpos)[0]
            tpos += 4
        tbody = body[tpos : tpos + tlen]
        tag_counts[tcode] += 1
        if tcode in (48, 75) and len(tbody) > 6:
            fid = struct.unpack_from("<H", tbody, 0)[0]
            nlen = tbody[4]
            fname = tbody[5 : 5 + nlen].decode("utf-8", errors="replace").rstrip("\x00")
            nglyphs = struct.unpack_from("<H", tbody, 5 + nlen)[0] if 5 + nlen + 2 <= len(tbody) else 0
            fonts.append({"tag": tcode, "id": fid, "name": fname, "glyphs": nglyphs, "bytes": tlen})
        tpos += tlen
        if tcode == 0:
            break

    info["found"] = True
    info["fonts"] = fonts
    info["tag_counts"] = dict(tag_counts)
    info["storage_type"] = "Scaleform DefineFont3 (vector outlines)" if 75 in tag_counts else "other"
    return info


def build_contact_sheet(
    items: list[tuple[str, str, Image.Image, dict]],
    out_path: Path,
    title: str,
    cols: int = 8,
    cell_w: int = 210,
    cell_h: int = 220,
) -> None:
    if not items:
        return
    rows = div_round_up(len(items), cols)
    header_h = 44
    sheet_w = cols * cell_w + 16
    sheet_h = header_h + rows * cell_h + 16
    sheet = Image.new("RGBA", (sheet_w, sheet_h), (24, 28, 34, 255))
    draw = ImageDraw.Draw(sheet)

    try:
        font_hdr = ImageFont.truetype("arial.ttf", 20)
        font_lbl = ImageFont.truetype("consola.ttf", 12)
    except Exception:
        font_hdr = ImageFont.load_default()
        font_lbl = ImageFont.load_default()

    draw.text((12, 10), f"{title}  ({len(items)} items)", fill=(245, 184, 46, 255), font=font_hdr)

    # Checkerboard tile for transparency visibility
    thumb_max_w = cell_w - 16
    thumb_max_h = cell_h - 58

    for idx, (guid_hex, label, img, meta) in enumerate(items):
        r = idx // cols
        c = idx % cols
        x0 = 8 + c * cell_w
        y0 = header_h + r * cell_h

        # Cell background
        draw.rectangle([x0 + 2, y0 + 2, x0 + cell_w - 4, y0 + cell_h - 4], fill=(38, 43, 52, 255), outline=(72, 80, 94, 255))

        # Fit thumbnail preserving aspect ratio
        tw, th = img.size
        scale = min(thumb_max_w / max(1, tw), thumb_max_h / max(1, th), 2.0)
        nw = max(1, int(round(tw * scale)))
        nh = max(1, int(round(th * scale)))
        thumb = img.resize((nw, nh), Image.Resampling.LANCZOS)

        tx = x0 + (cell_w - nw) // 2
        ty = y0 + 8 + (thumb_max_h - nh) // 2
        sheet.alpha_composite(thumb, (tx, ty))

        # Two-line label: short name + GUID / dims
        short_lbl = label if len(label) <= 26 else (label[:23] + "...")
        dims = f"{guid_hex[:10]} {tw}x{th}"
        draw.text((x0 + 8, y0 + cell_h - 44), short_lbl, fill=(240, 236, 224, 255), font=font_lbl)
        draw.text((x0 + 8, y0 + cell_h - 26), dims, fill=(165, 175, 190, 255), font=font_lbl)

    out_path.parent.mkdir(parents=True, exist_ok=True)
    sheet.convert("RGB").save(out_path, "PNG", optimize=True)


def priority_score(name: str, sources: list[str]) -> int | None:
    """Return priority bucket index if texture is a HUD/Menu/Logo candidate, else None."""
    low = name.lower()
    src_low = " ".join(sources).lower()
    # Skip concept art / figurine gallery / loading background noise
    if any(skip in low for skip in ["concepticon", "figurine_", "loading", "wipe", "j_lvl", "credits", "splashload_frame"]):
        return None
    for i, kw in enumerate(HUD_PRIORITY_KEYWORDS):
        if kw in low:
            return i
    if "uiflashlib" in src_low or "pauselib" in src_low:
        return len(HUD_PRIORITY_KEYWORDS) + 1
    return None


def main() -> None:
    OUT_ROOT.mkdir(parents=True, exist_ok=True)
    TXTR_DIR.mkdir(parents=True, exist_ok=True)

    uipak = ROMFS_ROOT / "UI" / "UIPak.pak"
    preload_pak = ROMFS_ROOT / "PreLoadPak.pak"

    print(f"Parsing {uipak} ...")
    adir_map, name_map, src_map = parse_pak(uipak)
    font_info = inspect_gfxfontlib(uipak, adir_map)

    decoded_all: list[tuple[str, str, Image.Image, dict, list[str]]] = []
    manifest_entries: dict[str, dict] = {}
    failed = 0

    with open(uipak, "rb") as f:
        for uid, (tag, off, sz) in adir_map.items():
            if tag != b"TXTR":
                continue
            f.seek(off)
            raw = f.read(sz)
            img, meta = decode_txtr(raw)
            ghex = uid.hex()
            label = name_map.get(uid, ghex[:12])
            sources = src_map.get(uid, [])
            if img is None:
                failed += 1
                continue
            # Save individual transparent PNG
            safe_name = "".join(ch if ch.isalnum() or ch in "_-" else "_" for ch in label)[:48]
            out_png = TXTR_DIR / f"{ghex[:12]}_{safe_name}.png"
            img.save(out_png, "PNG")
            decoded_all.append((ghex, label, img, meta, sources))
            manifest_entries[ghex] = {
                "pak": "UI/UIPak.pak",
                "guid": ghex,
                "name": label,
                "sources": sources,
                "width": meta["width"],
                "height": meta["height"],
                "fmt": meta["fmt"],
                "png": str(out_png.relative_to(OUT_ROOT)),
            }

    print(f"UIPak.pak decoded: {len(decoded_all)} TXTRs ({failed} failed)")

    # 1. Build prioritized hud_candidates.png (top curated candidates first)
    hud_buckets: list[tuple[int, str, str, Image.Image, dict]] = []
    for ghex, label, img, meta, sources in decoded_all:
        sc = priority_score(label, sources)
        if sc is not None and sc < len(HUD_PRIORITY_KEYWORDS):
            # Skip huge 1024x1024+ full-screen backdrops except game_logo / SplashTvTex
            if max(img.size) >= 1024 and "logo" not in label.lower() and "splash" not in label.lower():
                continue
            hud_buckets.append((sc, label.lower(), ghex, label, img, meta))
    hud_buckets.sort(key=lambda x: (x[0], x[1]))

    # Cap per contact sheet at 80 items so each sheet stays super crisp and readable
    hud_items = [(g, l, im, m) for _, _, g, l, im, m in hud_buckets]
    page_sz = 64
    if len(hud_items) <= page_sz:
        build_contact_sheet(hud_items, OUT_ROOT / "hud_candidates.png", "DKTF HUD & Logo Candidates", cols=8)
    else:
        build_contact_sheet(
            hud_items[:page_sz],
            OUT_ROOT / "hud_candidates.png",
            f"DKTF HUD & Logo Candidates (Page 1/{div_round_up(len(hud_items), page_sz)})",
            cols=8,
        )
        for pi in range(1, div_round_up(len(hud_items), page_sz)):
            chunk = hud_items[pi * page_sz : (pi + 1) * page_sz]
            build_contact_sheet(
                chunk,
                OUT_ROOT / f"hud_candidates_p{pi + 1}.png",
                f"DKTF HUD & Logo Candidates (Page {pi + 1}/{div_round_up(len(hud_items), page_sz)})",
                cols=8,
            )
    print(f"Generated hud_candidates sheets: {len(hud_items)} prioritized icons")

    # 2. Build paginated full UIPak.pak sheets (sorted by name)
    decoded_sorted = sorted(decoded_all, key=lambda x: x[1].lower())
    full_page_sz = 96
    num_pages = div_round_up(len(decoded_sorted), full_page_sz)
    for pi in range(num_pages):
        chunk = [(g, l, im, m) for g, l, im, m, _ in decoded_sorted[pi * full_page_sz : (pi + 1) * full_page_sz]]
        build_contact_sheet(
            chunk,
            OUT_ROOT / f"uipak_sheet_{pi + 1:02d}.png",
            f"UI/UIPak.pak All TXTR (Page {pi + 1}/{num_pages})",
            cols=8,
            cell_w=190,
            cell_h=200,
        )
    print(f"Generated {num_pages} full UIPak.pak contact sheets")

    # 3. Scan PreLoadPak.pak for any title logos / HUD textures
    preload_items: list[tuple[str, str, Image.Image, dict]] = []
    if preload_pak.exists():
        print(f"Scanning {preload_pak} ...")
        p_adir, p_names, _ = parse_pak(preload_pak)
        with open(preload_pak, "rb") as f:
            for uid, (tag, off, sz) in p_adir.items():
                if tag != b"TXTR":
                    continue
                f.seek(off)
                raw = f.read(sz)
                img, meta = decode_txtr(raw)
                if img is None:
                    continue
                # Keep non-tiny textures (e.g. >= 64px) for inspection
                if max(img.size) < 64:
                    continue
                ghex = uid.hex()
                label = p_names.get(uid, ghex[:12])
                preload_items.append((ghex, label, img, meta))
                manifest_entries[f"preload:{ghex}"] = {
                    "pak": "PreLoadPak.pak",
                    "guid": ghex,
                    "name": label,
                    "width": meta["width"],
                    "height": meta["height"],
                    "fmt": meta["fmt"],
                }
        preload_items.sort(key=lambda x: (-max(x[2].size), x[1]))
        if preload_items:
            build_contact_sheet(
                preload_items[:64],
                OUT_ROOT / "preload_textures.png",
                "PreLoadPak.pak Largest TXTRs (Logo Check)",
                cols=8,
            )
            print(f"Generated preload_textures.png ({min(len(preload_items), 64)} of {len(preload_items)} TXTRs)")

    # Write manifest + font summary JSON
    summary = {
        "uipak_decoded": len(decoded_all),
        "uipak_failed": failed,
        "hud_candidates_count": len(hud_items),
        "preload_txtr_count": len(preload_items),
        "gfxfontlib": font_info,
        "assets": manifest_entries,
    }
    (OUT_ROOT / "manifest.json").write_text(json.dumps(summary, indent=2), encoding="utf-8")
    print("Font summary:", json.dumps(font_info, indent=2))


if __name__ == "__main__":
    main()
