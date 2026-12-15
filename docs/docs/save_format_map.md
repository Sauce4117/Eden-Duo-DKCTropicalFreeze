# DKTF Binary Save Format Map (`save.bin`)

Analyzed from `local/saves/base/200pct/save.bin` (262,144 bytes).

## 1. File Header & Checksum

| Offset | Size | Endian | Field | Observed (`200pct`) |
|---|---|---|---|---|
| `0x0000` | 4 | Big | Inverted CRC32 (`~crc32(data[4:]) & 0xFFFFFFFF`) | `0x7C9C5FD3` (verified: `True`) |
| `0x0004` | 4 | — | Format Magic / Version | `USE\x06` (`55534506`) |
| `0x0008` | 4 | — | Mirrored Magic | `USE\x06` |
| `0x0013` | 12 | — | System Header Tags | `SAVH` / `SYST` / `GAST` |

## 2. Active Save Slot (`GMST` .. `GMND`)

- `GMST` chunk start: `0x0860`
- `OPTN` chunk start: `0x097F`
- `GMND` chunk end: `0x2A32` (`SLOT_0` serialized span: `0x0860..0x2A36`)

| Offset (abs) | Offset (`GMST+`) | Size | Endian | Field | Observed (`200pct`) |
|---|---|---|---|---|---|
| `0x086C` | `+0x0C` | 4 | Big | `banana_coins` (`u32`) | `999` |
| `0x0870` | `+0x10` | 4 | Big | `red_balloons` (`u32`) | `99` |
| `0x0874` | `+0x14` | 4 | Big | `completion_pct_base` (`u32`) | `100` |
| `0x0894` | `+0x34` | 36 | Big | Funky's Fly 'n' Buy Inventory (9 × `u32`) | `[99, 99, 99, 99, 99, 99, 99, 99, 99]` |
| `0x0924` | `+0xC4` | 16 | Big | Toy Capsule / Extras Bitfield A (`96` bits) | `00000060 00000003 3ff0f000 ff3ff3ff 007ffff3` |
| `0x0938` | `+0xD8` | 16 | Big | Toy Capsule / Extras Bitfield B (`96` bits) | mirrored |

## 3. Variable-Length Stage Records (`0x0B30` .. `0x2A32`)

Walked **63** stage records (total Puzzle Piece UUIDs: **343**).

Each stage record after `OPTN` uses a **30-byte header** (Big-Endian) followed by `puzzle_count × 16`-byte Puzzle Piece UUIDs:
- `+0x00` (`f32 BE`): `best_time_sec` (when `has_best_time == 1`)
- `+0x04` (`u8`): `has_best_time` (`1` = recorded Time Attack time, `0` = none)
- `+0x05` (`u8`): `record_tag` (`0x03`)
- `+0x0B` (`3 bytes`): Stage flags (`cleared`, `kong_bits`, `hard_kong_bits`, `secret_exit`, `medal_tier`)
- `+0x0E` (`16 bytes`): Stage UUID
- `+0x1E` (`u32 BE`): `sub_count`
- `+0x22` (`u32 BE`): `puzzle_piece_count` (`0`, `5`, `7`, or `9`)
- `+0x26` (`16 * puzzle_piece_count` bytes): Collected Puzzle Piece UUIDs

| # | Offset | Stage UUID (prefix) | Flags (3B) | Puz | Best Time |
|---:|---|---|---|---|---|
| 0 | `0x0B30` | `13759b11fa53...` | `9f0cfc` | 9 | -- |
| 1 | `0x0BE4` | `c0d236713dd0...` | `f25440` | 5 | 108.82s |
| 2 | `0x0C5A` | `370822758727...` | `f24c40` | 5 | -- |
| 3 | `0x0CD0` | `6a46c6b54e20...` | `924c40` | 7 | -- |
| 4 | `0x0D66` | `f03b8ade59bc...` | `f24c40` | 5 | -- |
| 5 | `0x0DDC` | `773204c6c1c3...` | `f24c40` | 5 | -- |
| 6 | `0x0E52` | `c4262903ce7e...` | `f24c40` | 5 | -- |
| 7 | `0x0EC8` | `e4cb3c452a19...` | `f25c40` | 7 | -- |
| 8 | `0x0F5E` | `fe5fd35f770c...` | `f25440` | 5 | 147.94s |
| 9 | `0x0FD4` | `cbdc70065e3f...` | `f25c40` | 5 | -- |
| 10 | `0x104A` | `4eeb52ffe870...` | `fb4c40` | 5 | -- |
| 11 | `0x10C0` | `adbe941500b5...` | `f24c40` | 5 | -- |
| 12 | `0x1136` | `13ae214c31e1...` | `f24c40` | 0 | -- |
| 13 | `0x115C` | `c484d676bbcb...` | `924c80` | 7 | -- |
| 14 | `0x11F2` | `a002d2950f6b...` | `f24c40` | 5 | -- |
| 15 | `0x1268` | `6dbe41c29389...` | `f25440` | 7 | 142.91s |
| 16 | `0x12FE` | `431b4770f348...` | `f24c40` | 5 | -- |
| 17 | `0x1374` | `4beaf6f6e588...` | `f24c40` | 5 | -- |
| 18 | `0x13EA` | `5cc03a6fd96e...` | `924c40` | 5 | -- |
| 19 | `0x1460` | `12c3f59539c4...` | `f25c40` | 0 | -- |
| 20 | `0x1486` | `8a33a8a951ea...` | `924c40` | 9 | -- |
| 21 | `0x153C` | `ecc83b64a9e6...` | `fb4c40` | 5 | -- |
| 22 | `0x15B2` | `f0e2800e826b...` | `fb4c40` | 7 | -- |
| 23 | `0x1648` | `3603775f005d...` | `f25c40` | 5 | -- |
| 24 | `0x16BE` | `cbb12d65d4c9...` | `924c40` | 5 | -- |
| 25 | `0x1734` | `954abe275c5c...` | `924c40` | 5 | -- |
| 26 | `0x17AA` | `9a479bc22086...` | `924c40` | 0 | -- |
| 27 | `0x17D0` | `c3701f2ca304...` | `924c80` | 7 | -- |
| 28 | `0x1866` | `5a8c9203b453...` | `f24c40` | 9 | -- |
| 29 | `0x191C` | `c44fe9b21b55...` | `f24c40` | 5 | -- |
| 30 | `0x1992` | `b1c43f16806e...` | `ffd440` | 5 | 118.76s |
| 31 | `0x1A08` | `169bcb49cfe9...` | `924c40` | 5 | -- |
| 32 | `0x1A7E` | `893eb726dc89...` | `f25c40` | 5 | -- |
| 33 | `0x1AF4` | `27e351ec073c...` | `f24c40` | 7 | -- |
| 34 | `0x1B8A` | `b2f3030188e1...` | `f24c40` | 5 | -- |
| 35 | `0x1C00` | `1d46c990f7b6...` | `f24c40` | 7 | -- |
| 36 | `0x1C96` | `229d4b34f981...` | `f24c40` | 5 | -- |
| 37 | `0x1D0C` | `ad56af59027f...` | `f24c40` | 5 | -- |
| 38 | `0x1D82` | `980638cd3557...` | `f25440` | 7 | 103.24s |
| 39 | `0x1E18` | `9a9e4578bbdb...` | `f24c40` | 5 | -- |
| 40 | `0x1E8E` | `428e1f5bd9d2...` | `f24c40` | 0 | -- |
| 41 | `0x1EB4` | `deb252663644...` | `924c40` | 5 | -- |
| 42 | `0x1F2A` | `bc0cd1648edd...` | `f25c40` | 5 | -- |
| 43 | `0x1FA0` | `529f713c6ce6...` | `925440` | 5 | 81.46s |
| 44 | `0x2016` | `9f20606620c7...` | `fb4c40` | 7 | -- |
| 45 | `0x20AC` | `421f85de19e7...` | `f24c40` | 9 | -- |
| 46 | `0x2162` | `de28ed26cb96...` | `f24c40` | 5 | -- |
| 47 | `0x21D8` | `5b41dcd6b2f0...` | `924c40` | 5 | -- |
| 48 | `0x224E` | `9e391e6d2489...` | `f24c40` | 5 | -- |
| 49 | `0x22C4` | `5dd7e21446ea...` | `f25440` | 0 | 107.72s |
| 50 | `0x22EA` | `912df2059e4f...` | `924c40` | 7 | -- |
| 51 | `0x2380` | `403cf15e73b2...` | `fb4c40` | 9 | -- |
| 52 | `0x2436` | `e3123fd045a6...` | `f24c40` | 9 | -- |
| 53 | `0x24EC` | `c5be4809dbe7...` | `fb4c40` | 5 | -- |
| 54 | `0x2562` | `fe7e5473cfd6...` | `f25440` | 9 | 127.66s |
| 55 | `0x2618` | `dc9c0eed8cae...` | `f24c40` | 9 | -- |
| 56 | `0x26CE` | `997fb4a2ea84...` | `fb4c40` | 5 | -- |
| 57 | `0x2744` | `d94fd2f6b551...` | `f24c40` | 5 | -- |
| 58 | `0x27BA` | `d26d5aaac838...` | `924c40` | 5 | -- |
| 59 | `0x2830` | `a1137287699f...` | `f24c40` | 7 | -- |
| 60 | `0x28C6` | `80469829d08f...` | `fb6c40` | 7 | -- |
| 61 | `0x295C` | `7fe2a8dce9e6...` | `f24c40` | 5 | -- |
| 62 | `0x29D2` | `dadeb14ae5e2...` | `f26c40` | 0 | -- |
