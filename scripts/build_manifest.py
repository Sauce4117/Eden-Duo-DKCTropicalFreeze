#!/usr/bin/env python3
"""Generate package/package.json, package/dualscreen/manifest.json, and <BUILD_ID>.json
for Donkey Kong Country: Tropical Freeze (0100C1F0051B6000) v0.5.0.
"""

from __future__ import annotations

import json
from pathlib import Path
from typing import Any

REPO_ROOT = Path(__file__).resolve().parent.parent
PACKAGE_DIR = REPO_ROOT / "package"
DUALSCREEN_DIR = PACKAGE_DIR / "dualscreen"
PACKAGE_JSON_PATH = PACKAGE_DIR / "package.json"
MANIFEST_PATH = DUALSCREEN_DIR / "manifest.json"

TITLE_ID = "0100C1F0051B6000"
PKG_NAME = "TropicalFreeze"
VERSION = "0.5.0"
MIN_RUNTIME = 18
BUILD_ID_UPDATE_64 = "F48BD40D89B529C114F17C7909FE6AA400000000000000000000000000000000"
BUILD_ID_BASE_64   = "0E7A480A50A0D3DDD935510E153D4D0C00000000000000000000000000000000"
BUILD_ID_32 = "F48BD40D89B529C114F17C7909FE6AA4"
BUILD_ID_16 = BUILD_ID_32[:16]


def ensure_package_json() -> dict[str, Any]:
    if PACKAGE_JSON_PATH.is_file():
        data = json.loads(PACKAGE_JSON_PATH.read_text(encoding="utf-8"))
    else:
        data = {}
    data.update(
        {
            "format": 1,
            "type": "dual-screen-mod",
            "title_id": TITLE_ID,
            "name": PKG_NAME,
            "version": VERSION,
            "requires_module": True,
            "min_runtime": MIN_RUNTIME,
        }
    )
    PACKAGE_JSON_PATH.parent.mkdir(parents=True, exist_ok=True)
    PACKAGE_JSON_PATH.write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8")
    return data


def build_manifest(pkg_meta: dict[str, Any]) -> dict[str, Any]:
    actions = {
        "noop": {"kind": "module", "action": "noop", "argument": 0},
        "tab_stage": {"kind": "module", "action": "tab_stage", "argument": 0},
        "tab_world_map": {"kind": "module", "action": "tab_world_map", "argument": 0},
        "open_modal": {"kind": "module", "action": "open_modal", "argument": 0},
        "close_modal": {"kind": "module", "action": "close_modal", "argument": 0},
        "open_live_tracker": {"kind": "module", "action": "open_live_tracker", "argument": 0},
        "close_live_tracker": {"kind": "module", "action": "close_live_tracker", "argument": 0},
        "tracker_mode_fit": {"kind": "module", "action": "tracker_mode_fit", "argument": 0},
        "tracker_mode_follow": {"kind": "module", "action": "tracker_mode_follow", "argument": 0},
        "world_map_scroll_up": {"kind": "module", "action": "world_map_scroll_up", "argument": 0},
        "world_map_scroll_down": {"kind": "module", "action": "world_map_scroll_down", "argument": 0},
        "modal_tab_settings": {"kind": "module", "action": "modal_tab_settings", "argument": 0},
        "modal_tab_cheats": {"kind": "module", "action": "modal_tab_cheats", "argument": 0},
        "modal_row_0": {"kind": "module", "action": "modal_row_0", "argument": 0},
        "modal_row_1": {"kind": "module", "action": "modal_row_1", "argument": 0},
        "modal_row_2": {"kind": "module", "action": "modal_row_2", "argument": 0},
        "modal_row_3": {"kind": "module", "action": "modal_row_3", "argument": 0},
        "modal_row_4": {"kind": "module", "action": "modal_row_4", "argument": 0},
        "modal_row_5": {"kind": "module", "action": "modal_row_5", "argument": 0},
        "toggle_puzzle_numbers": {"kind": "module", "action": "toggle_puzzle_numbers", "argument": 0},
        "toggle_ta_targets": {"kind": "module", "action": "toggle_ta_targets", "argument": 0},
        "toggle_tracker_percentages": {"kind": "module", "action": "toggle_tracker_percentages", "argument": 0},
        "toggle_show_all_levels": {"kind": "module", "action": "toggle_show_all_levels", "argument": 0},
        "cheat_inf_hearts": {"kind": "module", "action": "cheat_inf_hearts", "argument": 0},
        "cheat_inf_balloons": {"kind": "module", "action": "cheat_inf_balloons", "argument": 0},
        "cheat_inf_coins": {"kind": "module", "action": "cheat_inf_coins", "argument": 0},
        "cheat_inf_juice": {"kind": "module", "action": "cheat_inf_juice", "argument": 0},
        "cheat_inf_air": {"kind": "module", "action": "cheat_inf_air", "argument": 0},
        "cheat_inf_shield": {"kind": "module", "action": "cheat_inf_shield", "argument": 0},
    }
    for w in range(1, 8):
        actions[f"select_world_{w}"] = {"kind": "module", "action": "select_world", "argument": w}

    manifest: dict[str, Any] = {
        "format": 1,
        "title_id": TITLE_ID,
        "name": PKG_NAME,
        "min_runtime": MIN_RUNTIME,
        "canvas_w": 1240,
        "canvas_h": 1080,
        "background": "#FF12171A",
        "anim_hz": 60,
        "requires_module": True,
        "actions": actions,
        "pages": [
            {
                "id": "main",
                "widgets": [
                    {
                        "type": "image",
                        "id": "canvas",
                        "rect": [0, 0, 1240, 1080],
                        "src": "module:dktf:ui/canvas",
                        "src_bind": "mod.canvas_src",
                        "src_hold": True,
                    },
                    {"type": "button", "id": "btn_open_modal", "rect": [1108, 1002, 104, 64], "on_tap": "open_modal", "hide_bind": "mod.modal_open", "hide_eq": 1, "text": "", "frame": 0, "bg": "#00000000", "color": "#00000000"},
                    {"type": "button", "id": "btn_open_live_tracker", "rect": [28, 874, 1184, 102], "on_tap": "open_live_tracker", "hide_bind": "mod.active_tab", "hide_eq": 1, "text": "", "frame": 0, "bg": "#00000000", "color": "#00000000"},
                    {"type": "button", "id": "btn_close_live_tracker_x", "rect": [1144, 90, 56, 56], "on_tap": "close_live_tracker", "hide_bind": "mod.show_live_tracker", "hide_eq": 0, "text": "", "frame": 0, "bg": "#00000000", "color": "#00000000"},
                    {"type": "button", "id": "btn_tracker_mode_fit", "rect": [956, 166, 122, 52], "on_tap": "tracker_mode_fit", "hide_bind": "mod.show_live_tracker", "hide_eq": 0, "text": "", "frame": 0, "bg": "#00000000", "color": "#00000000"},
                    {"type": "button", "id": "btn_tracker_mode_follow", "rect": [1078, 166, 122, 52], "on_tap": "tracker_mode_follow", "hide_bind": "mod.show_live_tracker", "hide_eq": 0, "text": "", "frame": 0, "bg": "#00000000", "color": "#00000000"},
                    {"type": "button", "id": "btn_world_stage_swipe", "rect": [332, 306, 796, 654], "on_tap": "noop", "on_swipe_up": "world_map_scroll_down", "on_swipe_down": "world_map_scroll_up", "swipe_px": 36, "hide_bind": "mod.active_tab", "hide_eq": 0, "text": "", "frame": 0, "bg": "#00000000", "color": "#00000000"},
                    {"type": "button", "id": "btn_select_world_1", "rect": [28, 212, 276, 102], "on_tap": "select_world_1", "hide_bind": "mod.active_tab", "hide_eq": 0, "text": "", "frame": 0, "bg": "#00000000", "color": "#00000000"},
                    {"type": "button", "id": "btn_select_world_2", "rect": [28, 322, 276, 102], "on_tap": "select_world_2", "hide_bind": "mod.active_tab", "hide_eq": 0, "text": "", "frame": 0, "bg": "#00000000", "color": "#00000000"},
                    {"type": "button", "id": "btn_select_world_3", "rect": [28, 432, 276, 102], "on_tap": "select_world_3", "hide_bind": "mod.active_tab", "hide_eq": 0, "text": "", "frame": 0, "bg": "#00000000", "color": "#00000000"},
                    {"type": "button", "id": "btn_select_world_4", "rect": [28, 542, 276, 102], "on_tap": "select_world_4", "hide_bind": "mod.active_tab", "hide_eq": 0, "text": "", "frame": 0, "bg": "#00000000", "color": "#00000000"},
                    {"type": "button", "id": "btn_select_world_5", "rect": [28, 652, 276, 102], "on_tap": "select_world_5", "hide_bind": "mod.active_tab", "hide_eq": 0, "text": "", "frame": 0, "bg": "#00000000", "color": "#00000000"},
                    {"type": "button", "id": "btn_select_world_6", "rect": [28, 762, 276, 102], "on_tap": "select_world_6", "hide_bind": "mod.active_tab", "hide_eq": 0, "text": "", "frame": 0, "bg": "#00000000", "color": "#00000000"},
                    {"type": "button", "id": "btn_select_world_7", "rect": [28, 872, 276, 102], "on_tap": "select_world_7", "hide_bind": "mod.active_tab", "hide_eq": 0, "text": "", "frame": 0, "bg": "#00000000", "color": "#00000000"},
                    {"type": "button", "id": "btn_world_map_scroll_up", "rect": [1136, 308, 68, 136], "on_tap": "world_map_scroll_up", "hide_bind": "mod.active_tab", "hide_eq": 0, "text": "", "frame": 0, "bg": "#00000000", "color": "#00000000"},
                    {"type": "button", "id": "btn_world_map_scroll_down", "rect": [1136, 822, 68, 136], "on_tap": "world_map_scroll_down", "hide_bind": "mod.active_tab", "hide_eq": 0, "text": "", "frame": 0, "bg": "#00000000", "color": "#00000000"},
                    {"type": "button", "id": "btn_tab_stage", "rect": [28, 1002, 524, 64], "on_tap": "tab_stage", "hide_bind": "mod.modal_open", "hide_eq": 1, "text": "", "frame": 0, "bg": "#00000000", "color": "#00000000"},
                    {"type": "button", "id": "btn_tab_world_map", "rect": [568, 1002, 524, 64], "on_tap": "tab_world_map", "hide_bind": "mod.modal_open", "hide_eq": 1, "text": "", "frame": 0, "bg": "#00000000", "color": "#00000000"},
                    {"type": "button", "id": "btn_modal_tab_settings", "rect": [48, 40, 320, 72], "on_tap": "modal_tab_settings", "hide_bind": "mod.modal_open", "hide_eq": 0, "text": "", "frame": 0, "bg": "#00000000", "color": "#00000000"},
                    {"type": "button", "id": "btn_modal_tab_cheats", "rect": [388, 40, 320, 72], "on_tap": "modal_tab_cheats", "hide_bind": "mod.modal_open", "hide_eq": 0, "text": "", "frame": 0, "bg": "#00000000", "color": "#00000000"},
                    {"type": "button", "id": "btn_close_modal", "rect": [1120, 40, 72, 72], "on_tap": "close_modal", "hide_bind": "mod.modal_open", "hide_eq": 0, "text": "", "frame": 0, "bg": "#00000000", "color": "#00000000"},
                    {"type": "button", "id": "btn_modal_row_0", "rect": [48, 148, 1144, 132], "on_tap": "modal_row_0", "hide_bind": "mod.modal_open", "hide_eq": 0, "text": "", "frame": 0, "bg": "#00000000", "color": "#00000000"},
                    {"type": "button", "id": "btn_modal_row_1", "rect": [48, 296, 1144, 132], "on_tap": "modal_row_1", "hide_bind": "mod.modal_open", "hide_eq": 0, "text": "", "frame": 0, "bg": "#00000000", "color": "#00000000"},
                    {"type": "button", "id": "btn_modal_row_2", "rect": [48, 444, 1144, 132], "on_tap": "modal_row_2", "hide_bind": "mod.modal_open", "hide_eq": 0, "text": "", "frame": 0, "bg": "#00000000", "color": "#00000000"},
                    {"type": "button", "id": "btn_modal_row_3", "rect": [48, 592, 1144, 132], "on_tap": "modal_row_3", "hide_bind": "mod.modal_open", "hide_eq": 0, "text": "", "frame": 0, "bg": "#00000000", "color": "#00000000"},
                    {"type": "button", "id": "btn_modal_row_4", "rect": [48, 740, 1144, 132], "on_tap": "modal_row_4", "hide_bind": "mod.modal_open", "hide_eq": 0, "text": "", "frame": 0, "bg": "#00000000", "color": "#00000000"},
                    {"type": "button", "id": "btn_modal_row_5", "rect": [48, 888, 1144, 132], "on_tap": "modal_row_5", "hide_bind": "mod.modal_open", "hide_eq": 0, "text": "", "frame": 0, "bg": "#00000000", "color": "#00000000"},
                ],
            }
        ],
    }
    if "module" in pkg_meta:
        manifest["module"] = pkg_meta["module"]
    return manifest


def validate_manifest_widgets(manifest: dict[str, Any]) -> None:
    """Guardrail: ensure canvas image uses rect=[0,0,1240,1080] and hitboxes use type=button."""
    pages = manifest.get("pages") or []
    assert pages, "manifest.pages must not be empty"
    widgets = pages[0].get("widgets") or []
    canvas_widgets = [w for w in widgets if w.get("src") == "module:dktf:ui/canvas"]
    assert len(canvas_widgets) == 1, "Expected exactly one module:dktf:ui/canvas widget"
    assert canvas_widgets[0].get("rect") == [0, 0, 1240, 1080], "Canvas widget must specify rect=[0,0,1240,1080]"
    assert canvas_widgets[0].get("src_bind") == "mod.canvas_src", "Canvas widget must bind src_bind='mod.canvas_src' for live redraws"
    for w in widgets:
        assert w.get("type") != "hotspot", "Forbidden legacy type='hotspot'; use type='button' with rect"
        assert "rect" in w and isinstance(w["rect"], list) and len(w["rect"]) == 4, f"Widget missing rect: {w}"
        if w.get("type") == "button":
            assert w.get("bg") == "#00000000" and w.get("color") == "#00000000", (
                f"Invisible button {w.get('id')} must use #00000000 bg/color"
            )
            assert "on_tap" in w, f"Button {w.get('id')} missing on_tap"


def main() -> int:
    DUALSCREEN_DIR.mkdir(parents=True, exist_ok=True)
    pkg_meta = ensure_package_json()
    manifest = build_manifest(pkg_meta)
    validate_manifest_widgets(manifest)
    MANIFEST_PATH.write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")

    # Write per-build data JSON (<BUILD16>.json + <BUILD32>.json) with live-verified v131072 RUDE chains
    gs_chain = ["main+0x5E1AEF8", "+0x20", "+0x08"]
    ps_chain = gs_chain + ["+0xB8"]
    build_stub = {
        "title_id": TITLE_ID,
        "update_title_id": "0100C1F0051B6800",
        "build_id": BUILD_ID_UPDATE_64,
        "base_build_id": BUILD_ID_BASE_64,
        "game_mode_vtables": {
            "range": ["0x0193C700", "0x0193CD00"],
            "tolerance": "0x40",
            "front_end": "0x0193C788",
            "world_map": "0x0193CA80",
            "primary_stage": "0x0193CB18",
            "hard_mode_bonus": "0x0193C728",
            "time_attack": "0x0193CC80",
        },
        "points": {
            "cgame_state": {"chain": gs_chain, "type": "u64"},
            "cplayer_state": {"chain": ps_chain, "type": "u64"},
            "active_stage_guid": {"chain": gs_chain + ["+0x0004"], "type": "bytes16"},
            "area_state_vec": {"chain": gs_chain + ["+0x0078"], "type": "u64"},
            "active_area_state": {"chain": gs_chain + ["+0x0090"], "type": "u64"},
            "game_progress": {"chain": gs_chain + ["+0x00A0"], "type": "u32"},
            "active_slot": {"chain": gs_chain + ["+0x10A4"], "type": "i32"},
            "game_mode_ptr": {"chain": gs_chain + ["+0x25F0"], "type": "u64"},
            "p1_kong": {"chain": gs_chain + ["+0x2698"], "type": "i32"},
            "buddy_kong": {"chain": gs_chain + ["+0x269C"], "type": "i32"},
            "player_present_mask": {"chain": gs_chain + ["+0x26A0"], "type": "u8"},
            "is_funky_mode": {"chain": gs_chain + ["+0x26BC"], "type": "u8"},
            "bananas": {"chain": ps_chain + ["+0x004"], "type": "i32"},
            "banana_coins": {"chain": ps_chain + ["+0x008"], "type": "i32"},
            "hitpoint_p1": {"chain": ps_chain + ["+0x00C"], "type": "i32"},
            "hitpoint_p2": {"chain": ps_chain + ["+0x010"], "type": "i32"},
            "cap_hitpoint_p1": {"chain": ps_chain + ["+0x174"], "type": "i32"},
            "cap_hitpoint_p2": {"chain": ps_chain + ["+0x178"], "type": "i32"},
            "red_balloons": {"chain": ps_chain + ["+0x024"], "type": "i32"},
            "live_puzzle_pieces": {"chain": ps_chain + ["+0x028"], "type": "i32"},
            "stage_puzzle_total": {"chain": ps_chain + ["+0x190"], "type": "i32"},
            "live_kong_k": {"chain": ps_chain + ["+0x02C"], "type": "i32"},
            "live_kong_o": {"chain": ps_chain + ["+0x030"], "type": "i32"},
            "live_kong_n": {"chain": ps_chain + ["+0x034"], "type": "i32"},
            "live_kong_g": {"chain": ps_chain + ["+0x038"], "type": "i32"},
            "sca_meter": {"chain": ps_chain + ["+0x040"], "type": "i32"},
            "p1_selected_inventory": {"chain": ps_chain + ["+0x328"], "type": "i32"},
            "audio_listener_x": {"chain": ["main+0x5E10418"], "type": "f32"},
            "audio_listener_y": {"chain": ["main+0x5E1041C"], "type": "f32"},
            "dk_world_x": {"chain": ["main+0x5E079A0", "+0xFCC"], "type": "f32"},
            "dk_world_y": {"chain": ["main+0x5E079A0", "+0xFDC"], "type": "f32"},
        },
    }
    (DUALSCREEN_DIR / f"{BUILD_ID_16}.json").write_text(json.dumps(build_stub, indent=2) + "\n", encoding="utf-8")
    (DUALSCREEN_DIR / f"{BUILD_ID_32}.json").write_text(json.dumps(build_stub, indent=2) + "\n", encoding="utf-8")

    # Also emit Base v0 build JSONs (0E7A480A...) with v0 RUDE chains
    base_id_32 = BUILD_ID_BASE_64[:32]
    base_id_16 = base_id_32[:16]
    v0_gs_chain = ["main+0x5E52F08", "+0x20", "+0x08"]
    v0_ps_chain = v0_gs_chain + ["+0xB8"]
    base_stub = dict(build_stub)
    base_stub["build_id"] = BUILD_ID_BASE_64
    base_stub["game_mode_vtables"] = {
        "range": ["0x019746C0", "0x01974D00"],
        "tolerance": "0x40",
        "front_end": "0x019747A8",
        "world_map": "0x01974A60",
        "primary_stage": "0x01974AF8",
        "hard_mode_bonus": "0x01974708",
        "time_attack": "0x01974C60",
    }
    base_stub["points"] = {
        k: {
            "chain": (
                v0_ps_chain + v["chain"][4:]
                if v["chain"][:4] == ps_chain
                else v0_gs_chain + v["chain"][3:]
                if v["chain"][:3] == gs_chain
                else ["main+0x5E3F9A0"] + v["chain"][1:]
                if v["chain"][:1] == ["main+0x5E079A0"]
                else v["chain"]
            ),
            "type": v["type"],
        }
        for k, v in build_stub["points"].items()
    }
    (DUALSCREEN_DIR / f"{base_id_16}.json").write_text(json.dumps(base_stub, indent=2) + "\n", encoding="utf-8")
    (DUALSCREEN_DIR / f"{base_id_32}.json").write_text(json.dumps(base_stub, indent=2) + "\n", encoding="utf-8")
    old_stub = DUALSCREEN_DIR / "0000000000000000.json"
    if old_stub.is_file():
        old_stub.unlink()
    print(f"[manifest] Wrote {MANIFEST_PATH}, {BUILD_ID_32}.json, and {base_id_32}.json")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
