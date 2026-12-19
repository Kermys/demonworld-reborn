# Demonworld 1 (v1.31) — Full-REA Gesamt-Index & Architekturkarte

Diese Dokumentationsreihe bildet die vollständige **Reverse-Engineering-Architektur (Full-REA)** von *Demonworld* (Ikarion Software GmbH, 1997, v1.31 + Bonus-CD) ab — einschließlich `dw1.exe`, `Kampagne.exe`, `Isog.exe`, `Script\kampagne.scr` und der Sound-/Sprite-Archive.

Alle Runtime-Fixes sind in [`dw1_proxy/`](../../dw1_proxy/) (`dplayx.c`, `audio_engine.c`, `combat_fixes.c`) implementiert und im [BUGFIX_LOG.md](../BUGFIX_LOG.md) zusammengefasst.

---

## 1. Kapitelübersicht

| Kapitel | Datei | Abgedeckte Subsysteme & VA-Kernbereiche |
|---|---|---|
| **01** | [01_sound_engine.md](01_sound_engine.md) + [SOUND_CATALOG.md](../SOUND_CATALOG.md) | `WINMM.dll` (`waveOut*`), 20-Kanal-Stereo-Software-Mixer (`0x004BF84A..0x004C04B5`), Ikarion-4-Bit-IMA-ADPCM (`0x4FCF94`/`0x4FCFD4`), `play_sound_spatial` (`0x0047E083`), alle 1.365 Sound-IDs (`hex_lib`/`ISO_LIB`/`kam_lib`). |
| **02A** | [02a_melee_combat.md](02a_melee_combat.md) | Nahkampf-Kern (`0x00458B50..0x0045F7CB`: `melee_core`, `calc_melee_hit`, `validate_unit_elems`, `reform_unit_after_melee`, `exec_formation_moves`, `turn_elem_to_enemy`, `find_best_facing`) & alle 11 Stat-/Effekt-/Item-Getter (`0x0046375D..0x0046433F`). |
| **02B** | [02b_ranged_artillery_los.md](02b_ranged_artillery_los.md) | Abwehrfeuer/Overwatch (`0x00461089`), Sichtlinie/LOS (`0x0046243F` & `0x004B04B2`), Fernkampf-Trefferwurf (`0x00462B16`), Artillerie/Streuung/Kanone/Mörser (`0x0046508F..0x004673A1`), `apply_damage` (`0x00467882`) & `beschuss` (`0x0041DDB0`). |
| **02C** | [02c_magic_spells_items.md](02c_magic_spells_items.md) | Komplettes Magie-, Zauber- & Gegenstandssystem (`0x00414468..0x0041EA82`, `0x0046A2CB..0x0046BA7F`, `0x004A49D0`): alle 46 Zauber-IDs (`0x84C..0x897`), 7 Beschwörungen, 20 Effekt-VFX, 14 Items/Tränke & Rundenbeginn-AP-Update. |
| **03** | [03_morale_formation_terrain.md](03_morale_formation_terrain.md) | Moral (`0x004630C1`), Disziplin (`0x00463512`), Zusammenhalt (`0x00469FC9`), Flucht/Rally (`0x00408026`, `0x004A543F`), Formationswechsel (`0x004A5E31`, Tabellen `Horde`/`Keil`/`Karree`), Geländekosten `g_terrain_cost[15][26]` (`0x004F8360`), `calc_step_move_cost` (`0x0049F655`) & Brücken. |
| **04** | [04_campaign_saveload_exes.md](04_campaign_saveload_exes.md) | `dw1.exe` Save/Load & `0x1D4E`-B-`DW_STATE`-ABI (`0x0044B7F9..0x004509E7`), `Script\kampagne.scr` XOR-`0xFF`-Parser (29 Items, 94 Tags, 5 Passwörter), `Kampagne.exe` & `Isog.exe` (isometrische Kerkermissionen). |
| **05** | [05_ai_pathfinding.md](05_ai_pathfinding.md) | KI-Engine (`0x004020EF..0x00414467`: `copmi`, 19 Opcodes, `get_next_geg`, `was_soll_ich_tun`, `instans_2`, `microcode`) & 2-stufige Pfadfindung (`dijkstra_wave_path @ 0x00454A30` + rekursiver Multi-Element-DFS `0x0049E240`). |
| **06** | [06_rendering_sprites_ui.md](06_rendering_sprites_ui.md) | DirectDraw-16-Bit-Wrapper (`0x004C78A0..0x004CA86F`), RGB555/565-Masken, 16-Bit-Tag-RLE-Sprite-Blitter & 30.000-Slot-Cache (`0x0047DCE0`, `0x004C04E0`), Hex-Map-Renderer (`56×46`-Raster, `-28 px` Parität), `WndProc` (`0x00484FC5`) & Timer. |
| **07** | [07_multiplayer_scripts_scenarios.md](07_multiplayer_scripts_scenarios.md) | Szenario-Script-Interpreter (`0x004B1D39`, 67 Opcodes), Sieg-/Niederlagen-Logik (`0x004B6DD2..0x004B9C78`, 14 Bits), DirectPlay-Multiplayer (`0x00452B90`, `0x004BAE75..0x004BEC72`: 39 RX-/38 TX-Pakete, 29 Sub-Opcodes, Savegame-Transfer). |
| **08** | [08_kampagne_exe.md](08_kampagne_exe.md) | Full-REA `Kampagne.exe` (MSVC-4.20-Debug-Build): `WinMain`/`WndProc`/Zustandsmaschine (`0x0041357A..0x004149AD`), `smackw32.DLL`-Proxy (7 Ordinals), 3×3-Punkte-Pool & 17-Einheiten-Rekrutierungskatalog (`0x0045BFE8`, `"LOUDNESS"`-Cheat), `wabel.fad`/`TAGEBUCH.FAD`, 16 Smacker-Szenen, Prozess-Round-Trip & Bug-Audit (`[K1..K10]` verifiziert, **`[K5]`** widerlegt, **`[K7]`** präzisiert, **`[K11..K17]`** neu). |
| **09** | [09_lsdll_launcher_formats.md](09_lsdll_launcher_formats.md) | Full-REA `lsdll.dll` (9 Exporte, Chunk-Format `0..9`, `zlib.dll` `#2`/`#26`, Bugs `[L1..L10]`), Launcher `demonworld.exe` (== `dxyz.exe`) & `ddf.exe` (`640×480×8`-Smacker-Player, Bugs `[D1..D7]`), sowie alle Binärformate (`EIN.KEY`/`EIN.DAT`, `E12.KEY`/`E12.DAT` — 426/426 exakt geparst inkl. Sound-ID-Schema & Daten-Anomalien, `level.key`/`.lev`/`.dhx`, `.12j`, `.ADP`, `highscore.000..002`, `Kampa.cfg`/`kampa2.cfg`). |
| **10** | [10_isog_exe.md](10_isog_exe.md) | Full-REA `Isog.exe` (MSVC-4.20-Release, 206 Funktionen `0x00401000..0x0043451F`, kein ILT): `WinMain`/`WndProc`/5 Timer/Shutdown, `lsdll.dll`-Late-Load & `FreeLibrary`-Pinning-Regel, vollständiges `.12j`-Format (8/8 Karten exakt inkl. Korrektur `+0x08 = n_elems` & `150 B` Trailer), isometrische Projektion (`106×62 px`, `15` Sub-Tile-Einheiten), DFS-Pathfinding & 8-Oktanten-LOS, Gegner-KI (`0x420E20`), Kampf- & 20-Zauber-System (`0x40DD13`, `0x423785`), `ISO_LIB` & MASM-Blitter (`wubr*.asm`), `waveOut`-Audio & vollständiges Bug-Audit (`[I1..I5]` verifiziert + **`[I3]`** präzisiert auf 13 Sites + **`[I6..I15]`** neu). |

---

## 2. Zentrale globale Speicher- & Struct-Karte (`dw1.exe`, ImageBase `0x00400000`)

| VA | Typ / Größe | Bedeutung |
|---|---|---|
| `0x004F8090..0x004F835F` | Formationstabellen | `Horde` (`0x4F8090`), `Keil` (`0x4F8108`), `Karree T0..T3` (`0x4F8180..0x4F835F`) |
| `0x004F8360` | `uint8_t[15][26]` | `g_terrain_cost[move_type][terrain_id]` |
| `0x004F9764` | `uint32_t` | Globales Status-Bitfeld (Bit `0` Schneesturm, Bits `4..19` Rundenzähler, KI-/Zugflags) |
| `0x004F9768` | `int16_t[2][6][4]` | Hex-Nachbartabelle (gerade/ungerade Zeilen, 6 Richtungen) |
| `0x004F97E0..0x004F97F0` | `int16_t`/`int32_t` | Kamera-Viewport (`view_x`, `view_y`, `screen_w`, `screen_h`) |
| `0x004FCF94` / `0x004FCFD4` | `int32_t[]` | Ikarion-4-Bit-IMA-ADPCM Index- und Step-Multiplikationstabellen |
| `0x004FE038..0x004FE358` | SoA[20] + `int32_t[4096]` | Original 20-Kanal-Audio-Mixer & Stereo-Akkumulator |
| `0x0054BCF8` | `Element[...]` (Stride `0x41` = 65 B) | Alle Einheiten-Elemente (`+0x01` owner_uid, `+0x02` facing, `+0x17` HP: `>=0` lebt, `-1` tot) |
| `0x0056C61C` / `0x005EF860` | `uint8_t*` | `hazard_map` & `fog_map` (Heap-Puffer pro Karten-Hex) |
| `0x0056C628` | `StaticUnit[...]` (Stride `0x75` = 117 B) | Einheiten-Basisdaten (`+0x01` owner, `+0x05` max_elem, `+0x06` elem_count, `+0x0E..0x17` Stats, `+0x24` ranged_type, `+0x4D` `elem_ids[20]`) |
| `0x005A6628` | `UnitMod[...]` (Stride `0x168` = 360 B) | Dynamische Einheiten-Modifikatoren (Moral, Rüstung, Nahkampf, Fernkampf, Magie, AP) |
| `0x005B903C` | `GroundTile*` | Hex-Karten-Array (Terrain-ID, Höhe, `elem_id`, `obj_head`) |
| `0x005CAD40` | `DW_STATE` (`0x1D4E` B) | Gemeinsamer Save/Load-Deskriptor für `lsdll.dll` (identisch in `Kampagne.exe` & `Isog.exe`) |
| `0x005CBA44` | `uint8_t*[]` | Script-Slots (`< 0x100` Szenario-/Struktur-Scripts, `>= 0x100` KI-Einheiten-Scripts) |
| `0x005CD5D8` | `DynamicUnit[...]` (Stride `0x2D` = 45 B) | Laufzeit-Einheitenstatus (`+0x02` Haltung, `+0x03` AP, `+0x07` Mana, `+0x0B` Speed-Counter, `+0x0C[5]` Items, `+0x1B/1C` 5 Effekt-Slots) |
| `0x005D2178` | `uint16_t*` | `g_air_map` (Flugeinheiten-Ebene pro Karten-Hex) |
| `0x00604BC0` | `uint16_t[200]` | KI-Zugliste (`copmi`) |
| `0x00604D50` | `TargetCandidate[10]` | KI-Zielkandidaten (`get_next_geg`, 24 B/Slot) |

---

## 3. Würfel- & Basiskonventionen
- **`roll_1d20()` @ `0x004237B0`** und **`roll_1d6()` @ `0x00423755`** nutzen den rotierenden Seed `0x005F9648`.
- **Element-HP (`Element+0x17`):** `>= 0` = lebendig (`0` = letzter Lebenspunkt / angeschlagen), `-1` = tot.
- **Hex-Raster:** `56 × 46 px` mit `-28 px` horizontalem Paritäts-Versatz für ungerade Zeilen (`hex_y & 1`).
