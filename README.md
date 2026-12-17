# TropicalFreeze Dual-Screen Companion (`v0.5.0`)

A dual-screen companion mod (`0100C1F0051B6000-TropicalFreeze-0.5.0.dsmod.zip`) for **Donkey Kong Country: Tropical Freeze** designed for **Eden Duo**.

- **Title ID:** `0100C1F0051B6000` (Base `v0`) / `0100C1F0051B6800` (Update `v131072`)
- **Main Build IDs:** `F48BD40D89B529C114F17C7909FE6AA4` (`v131072` Update) / `0E7A480A50A0D3DDD935510E153D4D0C` (`v0` Base)
- **Version:** `0.5.0`
- **Native Module:** `android-arm64-v8a` (`0100C1F0051B6000.so`)

---

## Features

### 1. Title / Standby & Persistent Top Header
- **Title / Standby Splash:** Displays a clean-room DK barrel and K-O-N-G emblem with companion version (`v0.5.0 - Select a save file`) until an active save slot is loaded (and shows `"Select a level"` on non-playable World Map nodes such as Funky's Fly 'n' Buy).
- **Persistent Top Header:** Shows the active stage badge and name (or `--` when unloaded), live **Banana Coins**, and **Red Balloons** counters.

### 2. Level Tab (Stage Collectibles & Live Progress Tracker)
- **K-O-N-G Letters:** Tracks **K**, **O**, **N**, and **G** for both **Normal Mode** and **Hard Mode** with a unified DK Gold collected state.
- **Puzzle Pieces:** Displays `collected / total` counts with individual numbered puzzle slots in a clean, decluttered layout.
- **Exit & Time Attack:** Shows standard goal / secret exit info and optional **Bronze**, **Silver**, and **Gold** Time Attack target times (when *Show Time Attack Progress* is enabled).
- **Bonus Rooms:** Displays the stage's Bonus Room total and tracks live clears (`X / Y THIS RUN`) during active runs.
- **Live Progress (Experimental) Overlay:** Interactive stage timeline (`START` to `GOAL`) accessible both in-stage and from playable World Map nodes, featuring **`FIT`** (full-stage overview) and **`FOLLOW`** (`2.5x` scrolling zoom window with `12%` behind / `28%` ahead look-ahead) modes, live DK barrel cursor, and RomFS-verified positions for **K-O-N-G Letters**, **Puzzle Pieces**, **Bonus Rooms**, and **Secret Exits** (with optional numeric percentages toggled via *Show Tracker Percentages*).

### 3. World Tab (Campaign & Stage Breakdown)
- **Campaign Summary Strip:** Tracks overall **Completion %**, **K-O-N-G**, **Puzzle Pieces** (`343`), and optional **Time Attack** (`63`, when *Show Time Attack Progress* is enabled).
- **World Selector:** Vertical tabs for **W1 Lost Mangroves** through **W7 Secret Seclusion** with per-world cleared stage counts.
- **Scrollable Stage List:** Displays per-stage clear status, **K-O-N-G** letters, **Puzzle Pieces**, secret exit badges, and optional **Time Attack** medals/best times.

### 4. Settings, Cheats & Clean-Room Design
- **Companion Settings:**
  - *All Levels Visible on World List* (show or hide locked stages)
  - *Highlight Missing Puzzle Numbers* (`#1–#9` on missing piece slots)
  - *Show Time Attack Progress* (default Off — show times on WORLD tab and goal times in Level tab)
  - *Show Tracker Percentages* (default Off — display approximate `+/- 5%` position percentages on the Live Progress Tracker)
- **Cheats Tab** *(inside the Settings overlay; all toggles default to Off)*:
  - *Infinite Hearts* — Refill and lock DK & Buddy hearts at max
  - *Infinite Red Balloons* — Lock Red Balloon stockpile at 99
  - *Infinite Banana Coins* — Lock Banana Coin balance at 999
  - *Infinite Underwater Air* — Prevent oxygen depletion while swimming
  - *Infinite Vehicle Shield* — Keep Minecart & Rocket Barrel shields full
  - *Infinite Banana Juice* — Keep equipped Banana Juice charges full
- **Clean-Room "Tiki Timber & DK Gold" Design:** Rendered 100% procedurally in the native C++ module with zero extracted Nintendo or Retro Studios assets.

---

## Installation

1. Download `0100C1F0051B6000-TropicalFreeze-0.5.0.dsmod.zip` from the **Releases** page.
2. Import or install the `.dsmod.zip` package in **Eden Duo**.
3. Launch *Donkey Kong Country: Tropical Freeze* (`0100C1F0051B6000`).
