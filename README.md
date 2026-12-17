# TropicalFreeze Dual-Screen Companion (`v0.6.4`)

A dual-screen companion mod (`0100C1F0051B6000-TropicalFreeze-0.6.4.dsmod.zip`) for **Donkey Kong Country: Tropical Freeze** designed for **Eden Duo**.

- **Title ID:** `0100C1F0051B6000` (Base `v0`) / `0100C1F0051B6800` (Update `v131072`)
- **Main Build IDs:** `F48BD40D89B529C114F17C7909FE6AA4` (`v131072` Update) / `0E7A480A50A0D3DDD935510E153D4D0C` (`v0` Base)
- **Version:** `0.6.4`
- **Native Module:** `android-arm64-v8a` (`0100C1F0051B6000.so`)

---

## Features

### 1. Live RomFS Game Art & In-Game Typography (Clean-Room)
- **Zero Bundled Assets:** Reads `UI/UIPak.pak` directly from your own mounted Switch RomFS at runtime via Eden Duo's `read_romfs` + `decode_astc` host APIs, rendering official HUD icons, parchment backdrop, title logo, and in-game vector fonts (`DKCTF_Indy_NWPB`, `DKCTF_BullyNarrow_NWPB`, `DKCTF_VogelBold_NWPB`) with zero Nintendo or Retro Studios assets packaged in the `.dsmod.zip`.
- **Title / Standby & Persistent Top Header:** Displays the Tropical Freeze title logo (`Dual Screen Companion v0.6.4` on standby, `Select a Level` on non-playable World Map nodes) and a clean borderless top HUD with the active stage badge & ALL-CAPS name, live **Bananas** (in-stage only), **Banana Coins**, and **Red Balloons**.

### 2. Level Tab (Stage Collectibles & Live Progress Tracker)
- **K-O-N-G Letters:** Large Normal Mode and Hard Mode (Blue) K-O-N-G letter tiles (dimmed/greyscale when uncollected, unified full-color when collected).
- **Puzzle Pieces:** Large `bonus_tally_puzzle` / `bonus_tally_puzzle_cutout` slots with `collected / total` counts.
- **Secret Exits & Bonus Rooms:** Compact single-line cards (`SECRET EXITS  NONE / X1 / X2` and `BONUS ROOMS  NONE / X1 / X2`) with optional **Bronze**, **Silver**, and **Gold** Time Attack medal targets when *Show Time Attack Progress* is enabled.
- **Live Progress Overlay:** Interactive full-width stage timeline accessible both in-stage and from playable World Map nodes, featuring **`FIT`** and **`FOLLOW`** (`2.5x` scrolling zoom) modes, live `DK` barrel cursor, RomFS-verified positions for **K-O-N-G Letters**, **Puzzle Pieces**, **Bonus Rooms** (`B1`/`B2`), and **Secret Exits**, plus optional position percentages (*Show Live Tracker Percentages*).

### 3. World Tab (Campaign & Stage Breakdown)
- **Campaign Summary Strip:** Single-row icon + count cards for **Completion %**, **K-O-N-G**, **Puzzle Pieces** (`343`), and optional **Time Attack** (`63`).
- **World Selector & Scrollable Stage List:** Vertical tabs for **W1 Lost Mangroves** through **W7 Secret Seclusion** with per-world clear counts, stage code pills, **K-O-N-G** icons, **Puzzle Pieces**, secret exit labels (white when unfound, gold when found), 100%-stage checkmarks, and optional **Time Attack** medals/best times.

### 4. Settings & Cheats
- **Companion Settings:**
  - *All Levels Visible on World List* (show or hide locked stages)
  - *Show Time Attack Progress* (default Off — shows completed times in World list and goal times in Level tab)
  - *Show Live Tracker Percentages* (default Off — display approximate `+/- 5%` position percentages on the Live Progress Tracker)
- **Cheats Tab** *(inside the Settings overlay; all toggles default to Off)*:
  - *Infinite Hearts* — Refill and lock DK & Buddy hearts at max
  - *Infinite Red Balloons* — Lock Red Balloon stockpile at 99
  - *Infinite Banana Coins* — Lock Banana Coin balance at 999
  - *Infinite Underwater Air* — Prevent oxygen depletion while swimming
  - *Infinite Vehicle Shield* — Keep Minecart & Rocket Barrel shields full
  - *Infinite Banana Juice* — Keep equipped Banana Juice charges full

---

## Installation

1. Download `0100C1F0051B6000-TropicalFreeze-0.6.4.dsmod.zip` from the **Releases** page.
2. Import or install the `.dsmod.zip` package in **Eden Duo**.
3. Launch *Donkey Kong Country: Tropical Freeze* (`0100C1F0051B6000`).
