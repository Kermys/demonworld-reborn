# Demonworld 1 (v1.31) — Full-REA 10: `Isog.exe` (Isometrische Kerker-/Helden-Engine)

> **Ziel-Binary:**
> - `Isog.exe` (`1.396.224 B`, SHA-256 `59ea46a16743c0d4b7ed7f8fad550d2f36d0c0a9c7fa7a0ac2cfbdf0696c464f`, PE32 i386, MSVC Linker 4.20, Timestamp `0x348D4BD9` = 1997-12-09 13:47:05 UTC, ImageBase `0x00400000`, EP `0x00436490`, SizeOfImage `0x001FE000`, **kein ILT**, Release-Link mit statischer MSVC-4.20-CRT ab `0x00434520`)
>
> **Querverweise:** Baut direkt auf der Übersicht & den Bugs `[I1..I5]` in [04_campaign_saveload_exes.md](04_campaign_saveload_exes.md), dem `lsdll.dll`-ABI in [09_lsdll_launcher_formats.md](09_lsdll_launcher_formats.md) sowie der Zauber-ID-Referenz in [02c_magic_spells_items.md](02c_magic_spells_items.md) auf.  
> **Calling Convention:** Durchgängig `__cdecl` für Spielcode; Ausnahme ist der benutzerdefinierte Register-Blitter `0x00430DA1` (`eax=x, edx=y, ebx=sprite`).

---

## 1. PE-Übersicht, Imports, Architektur & Hauptschleife

### 1.1 Sektionslayout

| Sektion | VA | VSize | Raw | RSize | Chars | Inhalt |
|---|---|---|---|---|---|---|
| `.text` | `0x00401000` | `0x0004A4D2` | `0x00000400` | `0x0004A600` | `0x60000020` | **206 Spielfunktionen** (`0x00401000..0x0043451F`, kein ILT), statische MSVC-4.20-CRT (`0x00434520..0x0044B4D2`) |
| `.rdata` | `0x0044C000` | `0x000012B1` | `0x0004AA00` | `0x00001400` | `0x40000040` | Read-only-Konstanten / SEH-Tabellen |
| `.data` | `0x0044E000` | `0x000F5E28` | `0x0004BE00` | `0x00050200` | `0xC0000040` | Strings, globale Arrays, `DW_STATE` (`0x004E6BA0`), plus versehentlich eingelinkte COFF-/Debug-Reste von 10 MASM-Blitter-Dateien (`wubr*.asm`, `0x00474354..0x00481BFF`) |
| `.idata` | `0x00544000` | `0x00001150` | `0x0009C000` | `0x00001200` | `0xC0000040` | 6 importierte DLLs |
| `.rsrc` | `0x00546000` | `0x000B0C70` | `0x0009D200` | `0x000B0E00` | `0x40000040` | Icons, Bitmaps, UI-Ressourcen |
| `.reloc` | `0x005F7000` | `0x00006BD0` | `0x0014E000` | `0x00006C00` | `0x42000040` | Basis-Relokationen |

### 1.2 Importierte DLLs (6 DLLs, 171 Imports)

| DLL | Anzahl | IAT-Start | Rolle |
|---|---|---|---|
| `KERNEL32.dll` | 86 | `0x005443D0` | Heap, Datei-/Mapping-I/O, Threads, `LoadLibraryA`/`GetProcAddress`/`FreeLibrary`, `ExitProcess` |
| `USER32.dll` | 42 | `0x0054452C` | Fenster (`DW_ISO`/`ISO_BATTLE`), Nachrichten, Timer, `EnumDisplaySettingsA` |
| `GDI32.dll` | 24 | `0x0054436C` | Text-/HUD-Overlay, Palette, DIB-Bitmaps |
| `ADVAPI32.dll` | 4 | `0x00544350` | `RegQueryValueExA`, `RegCreateKeyExA`, `RegSetValueExA`, `RegCloseKey` |
| `WINMM.dll` | 14 | `0x005445D8` | `waveOut*` (Audio-Ausgabe), `waveIn*` (ungenutzt/Debug), `mciSendCommandA` (CD-Audio) |
| `DDRAW.dll` | 1 | `0x00544364` | `DirectDrawCreate` |

### 1.3 Funktionsgruppen im Spielcode (`0x00401000..0x0043451F`)

| VA-Bereich | Subsystem | Schlüsselfunktionen |
|---|---|---|
| `0x00401000..0x004011DF` | CD-Audio (MCI) | `0x401000` Open/GetTrack (`"cdaudio"`), `0x40117E` Stop/Close |
| `0x004011EA..0x00402FB4` | Ressourcen & Sound-Mixer-Start | `0x4011EA`/`0x4012B5` KEY/DAT-Loader, `0x401671` `play_sound_channel` (20 Kanäle), `0x4021C4` Sprite-Cache |
| `0x00402FD8..0x00404050` | Logging & Hilfsroutinen | `0x402FD8` Error-Logger (`kampagne.err`), `0x4038DE` CDF-Tabellengenerator, `0x403C24` `sample_cdf_table` |
| `0x00404051..0x00404C6F` | Dead SDK-Code & DIB-Helper | `0x404051` ungenutzter `waveaudio`-Recorder (`tempfile.wav`), `0x404694`/`0x404830` Ressourcen-BMP/Palette |
| `0x00404C70..0x0040865B` | `.12j`- & `ISO_LIB`-Loader | `0x404C70` `.12j`-Lader & `dwiso.zuz`-Cache, `0x407990`/`0x40802D`/`0x40827C` `.nin`/`.def`-Lader, `0x408535` `path_join` |
| `0x0040865C..0x0040A97F` | Config, `lsdll.dll`, Exit-Save | `0x40865C` Registry + `isog.cfg` + Array-Alloc, `0x409762` Cleanup, `0x4097CD` Script-Slot-Loader, `0x409A45` `lsdll_dispatch`, `0x40A240` `save_campaign_army_on_exit` |
| `0x0040A980..0x0040E9E7` | Bewegung, Kampf & Tod | `0x40A980` `calc_reachable_tiles`, `0x40AAD3` rekursiver AP-DFS, `0x40B192` `calc_iso_step_cost`, `0x40B3F2` `clear_tile_highlights`, `0x40B47E` `move_unit_along_path`, `0x40D06D` `combat_attack_exec`, `0x40DD13` `calc_iso_attack_damage`, `0x40E120` `kill_element` |
| `0x0040E9E8..0x0041169A` | Sichtlinie, Licht & Kamera | `0x40E9E8` `update_fog_and_light` (8-Oktanten-LOS), `0x40FC29` `center_camera` |
| `0x0041169B..0x00414B2F` | Interaktion, Sieg & Registry | `0x41169B` Kisten/Objekte/Stufenaufstieg, `0x41338E` Ingame-Textfenster, `0x4137D8` `check_victory_defeat`, `0x413DAA` Item-Namenstabelle, `0x414009..0x414275` Registry-Wrapper |
| `0x00414B30..0x0041EDE5` | `WndProc`, `WinMain`, UI, TGA | `0x414B30` `WndProc` (`0x3886` B), `0x41828D` Shutdown, `0x41863C` Aktionsleiste/UI, `0x41A847` `init_window`, `0x41A9A0` `do_init`, `0x41ABD6` `WinMain`, `0x41AFAF` `render_frame`, `0x41BC91` Debug-/Minimap-Overlay, `0x41DD7E` `I%d.tga`, `0x41E4BB` `load_lev` |
| `0x0041F490..0x00420DC5` | CD-Prompts & Optionen | `0x41F490` CD-1-Dialog (`kampa.dat`), `0x41FA7E` CD-2-Dialog (`g12.dat`), `0x420AE7` Optionen-Dialog |
| `0x00420E20..0x00426A2F` | Gegner-KI & Magiesystem | `0x420E20` `ai_run_turn`, `0x42346A` `has_spell_effect`, `0x423785` `cast_spell_exec` (20 Zauber), `0x426881` `set_zauber` |
| `0x00426A30..0x0042C6BB` | Einheiten-Panel & GDI | `0x426A30` Runden-/Status-Panel |
| `0x0042C6BC..0x0042F011` | DirectDraw, Palette & Fehler | `0x42C6BC` DD-Init, `0x42DC9D` Mode-Check (`EnumDisplaySettingsA`), `0x42DDEE` *(gepatcht)*, `0x42E1CA` `c:\dw.pal`, `0x42E4A0` `DDERR_*`-Handler |
| `0x0042F012..0x00433725` | Software-Blitter & RLE | `0x430DA1` Haupt-Sprite-Blitter (46 Caller) & Geschwister (Schatten/Glas/16bpp) |
| `0x00433726..0x0043451F` | Audio-Thread & ADPCM | `0x433726` `waveOut`-Mixer-Thread (`THREAD_PRIORITY_TIME_CRITICAL`), `0x4338AA` `audio_open`, `0x433A10` Close, `0x433B60` Reset, `0x43418C` Software-Mixer |

### 1.4 Startup-Reihenfolge (`WinMain` @ `0x0041ABD6`), Timer & Shutdown

1. **`0x41AC09`/`0x41AC29`:** Kommandozeile auf `"Kampagne"` / `"Kampagne1"` prüfen (`0x450804`).
2. **`0x41AC78`:** `init_window` (`0x0041A847`) — registriert Fensterklasse `DW_ISO`, Titel `ISO_BATTLE`.
3. **`0x41ACB3`:** `load_config_and_registry` (`0x0040865C`) — liest `HKLM\SOFTWARE\IKARION Software GmbH\Demonworld` (bzw. `DemonworldDemo`), parst `isog.cfg` (`FULL`, `16BIT`, `8BIT`, `1024`, `1280`, `TEMP:`), allokiert die 4 Einheiten-/Element-Arrays auf `hHeap` (`0x541CA0`).
4. **`0x41ACBF`:** `0x0041DFCF` — registriert Custom-Messages `IK_SETMODE` / `IK_SETPAL`.
5. **`0x41ACEA`:** `0x0041FA7E` — CD-2-Prüfung (`iso_lib\g12.dat`).
6. **`0x41AD15`:** `0x00401000` — öffnet `cdaudio` falls Flag `0x4509A0 & 2`.
7. **`0x41AD1F`:** `0x00404C70` — lädt `.12j`-Karte, `ISO_LIB`-Archive (`G12`/`ADD`/`M12`/`O12`) und `dwiso.zuz`.
8. **`0x41AD32`:** `0x00409762` — gibt temporäre Lade-Handles frei.
9. **`0x41AD5B`:** `do_init` (`0x0041A9A0`) — öffnet `waveOut` (`22050 Hz` bei `0x4509A0 & 0x10`, sonst **`11025 Hz`**!), initialisiert DirectDraw und setzt **5 Timer**:
   - Timer `0x0B` (`11`): `1000 ms`
   - Timer `0x0C` (`12`): `1 ms`
   - Timer `0x32` (`50`): `1 ms`
   - Timer `0x0E` (`14`): `100 ms`
   - Timer `0x0F` (`15`): `2000 ms`
10. **`0x41ADE2`:** `0x00433C91` — startet Hintergrundaudio (`kerker.adp`).
11. **`0x41ADF7`:** `load_lev` (`0x0041E4BB`) — **ERSTER Aufruf von `lsdll.dll` (`0x00409A45`)!** Lädt `savegame.000` (bzw. `temp.iso`, wenn der Kartenname `"2.12"` enthält).
12. **`0x41AE13`:** setzt `WndProc` (`0x00414B30`), zentriert Kamera (`0x40FC29`) auf das erste Tile mit `flag_map[i] & 1`.
13. **`0x41AEF1..0x0041AF76`:** Busy-`PeekMessageA`-Hauptschleife; ruft `render_frame` (`0x0041AFAF`) solange `0x0049E1DC != 0` (aktiv), sonst `WaitMessage()`.
14. **Shutdown (`0x0041828D` → `0x0041AF7B`):** Gibt DirectDraw-Surfaces frei, stoppt/schließt `waveOut` & CD-Audio, ruft **`0x0040A240`** (`save_campaign_army_on_exit` → `save_ein` nach `savegame.000` / `temp.iso`), zerstört Heap (`0x409762`), fordert CD 1 (`0x41F490` / `kampa.dat`) an. Danach beendet `WinMain` hart über **`ExitProcess(2)`** bei Sieg (`*(int*)0x4507C4 == -1`), sonst **`ExitProcess(1)`** (Niederlage/Abbruch).

### 1.5 Optimale Runtime-Hooking-Strategie (`lsdll_proxy/lsdll.dll` vs. statischer Proxy)

> [!IMPORTANT]
> **`Isog.exe` lädt `lsdll.dll` erst in Schritt 11 (`0x0041ADF7 → 0x0041E4BB → 0x00409A45`) und ruft am Ende JEDES `lsdll_dispatch`-Aufrufs `FreeLibrary(hLib)` (`0x0040A235`) auf!**

| Kriterium | `lsdll_proxy/lsdll.dll` (dynamisch) | Statischer Proxy (`winmm.dll` / `ddraw.dll`) |
|---|---|---|
| Ladezeitpunkt | **Spät** (nach Registry, `isog.cfg`, `.12j`, DD-Init) | **Vor `WinMain`** (Prozessstart) |
| Abgedeckte Fixes | Alle Gameplay-, Kampf- (`[I6]`), Sicht- (`[I7]`), KI-, Pathfinding- (`[I10]`), Magie-, UI-, `temp.iso`- (`[I1]`), `LoadLibrary`- (`[I2]`) & Exit-Save-Fixes | Zusätzlich Start-Registry (`[I3]`, `[I4]`), `EnumDisplaySettingsA` (`[I5a]`), initiales `c:\dw.pal`, `11→22 kHz`-Audio |
| Pflicht-Schutz bei `lsdll_proxy` | **1. Idempotenz** (Patch-Once-Guard). **2. Modul-Pinning** via `GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_PIN, ...)` bei C-Detours/Trampolines — sonst entlädt `0x0040A235` die DLL mitten im Spiel! | Keine Entladung; aber `ddraw.dll` ist durch `cnc-ddraw` und `winmm.dll` durch den Ogg-Music-Wrapper bereits belegt |

**Empfehlung:** Gameplay- & Stabilitäts-Fixes (`[I1]`, `[I6]`, `[I7]`, `[I8]`, `[I10]`, `[I12]`) sauber über **`lsdll_proxy/lsdll.dll`** mit `Isog.exe`-Signaturerkennung + `PIN`-Flag einhängen; statische Start-Fixes (`[I3]`, `[I4]`, `[I5a]`) weiterhin binär bzw. über den bestehenden Loader/Wrapper pflegen.

---

## 2. Speicher- & Datenstrukturen

### 2.1 Globale Adresskarte (`Isog.exe`, ImageBase `0x00400000`)

| VA | Typ / Größe | Bedeutung |
|---|---|---|
| `0x0044E048` / `0x44E368` / `0x44E36C` | `uint32_t[20]` / `sum` / `n` | Gewichtete CDF-Zufallstabelle (u. a. Rüstungsabnutzung in `0x40DD13`) |
| `0x0044E668` / `0x44E66C` | `int32_t` | Kamera-Weltzentrum `(cam_px_x, cam_px_y)` |
| `0x0044E670` / `0x44E674` | `int32_t` | Viewport-Offset `(view_x, view_y)` |
| `0x004507C4` | `int32_t` | Missions-Status (`-1` Sieg, `-2` Niederlage; Bit `0x400` = Flucht-/Zielkachel-Mission) |
| `0x0045080C` / `0x450810` | `int16_t` | Aktuelle / ausgewählte isometrische Tile-Koordinaten `(tile_x, tile_y)` |
| `0x00450814` / `0x450870` | `void*` | Hilfspuffer für `lsdll.dll` (`g_elem_count * 14` B / `* 28` B; `DW_STATE+0x1508/+0x150E`) |
| `0x00450868` / `0x450874` / `0x450878` | `HANDLE` / `void*` | FileMapping-Handle & gemappte Views für `G12.DAT` / `ADD.DAT` |
| `0x00451524` / `0x451528` | `int32_t` | `g_unit_count` / `g_elem_count` (Allokation jeweils `+ 10` Reserve) |
| `0x004528C8` | `uint8_t[3][256][256]` | 3 Paletten-Blending-/Schattierungs-LUTs (192 KB, gecacht in `dwiso.zuz`) |
| `0x004828E8..0x4828F4` / `0x482908` | `int32_t` / `void*` | Blitter-Clip-Rechteck `(x0, y0, x1, y1)` & virtueller Framebuffer `vfb_ptr` |
| `0x0048291C` / `0x48491C` | `uint8_t[256][32]` | Zwei 32-stufige Lichtrampen-LUTs (je 8 KB) |
| `0x0048691C` / `0x486A1C` | `uint8_t[256]` / `uint8_t[256][256]` | Paletten-Hilfstabelle & 64-KB-Transparenz-/Schatten-LUT |
| `0x0049E0D8` | `Element*` (Stride **`0x41` = 65 B**) | Alle Einheiten-Elemente (`+0x01` unit_idx, `+0x04` Flags/Facing, `+0x0F/11` `dx/dy`, `+0x17` `int16_t hp`: `>=0` lebt) |
| `0x0049E1B8` | `StaticUnit*` (Stride **`0x75` = 117 B**) | Basisdaten (`+0x01` owner `1/2`, `+0x06` `elem_count`, `+0x09/+0x42` Waffe, `+0x0F` Rüstung, `+0x14` Geschick, `+0x1D/+0x3E` Kampfbasis, `+0x30` Sicht-Slot, `+0x3F` Wahrscheinlichkeit, `+0x49/4B` `x/y`, `+0x4D` `elem_ids[20]`) |
| `0x0049E210` | `IsoObj[]` (Stride **`0x08` = 8 B**) | Statische Kartenobjekte (Anzahl in `int16_t 0x00541CF0`) |
| `0x004D1760` | `UnitMod*` (Stride **`0x168` = 360 B**) | Dynamische Einheiten-Modifikatoren / Anzeigenamen |
| `0x004D1768` / `0x5415A0` | `RGBQUAD[256]` / `uint8_t[256][3]` | Aktive 8-Bit-Kartenpalette (BGR0 & RGB) |
| `0x004D1D34` | `GroundTile*` (Stride **`0x0A` = 10 B**) | Kartenraster (`+0x01` blocked, `+0x02` Flags, `+0x03` flood_ap_left, `+0x06` `int16_t elem_id`) |
| `0x004E6BA0` | `DW_STATE` (`0x1D4E` B) | Gemeinsamer Save/Load-Deskriptor für `lsdll.dll` (Layout s. Kap. 04) |
| `0x004E78A4` / `0x4E80DE` | `uint8_t*[512]` / `uint32_t[512]` | Geladene Event-/Trigger-Skript-Slots (`DW_STATE+0x0D04` / `+0x153E`) |
| `0x004E88F4` | `DynamicUnit*` (Stride **`0x2D` = 45 B**) | Laufzeitstatus (`+0x03` AP, `+0x0A` Exit-Bit `0x02`, `+0x11` Ausgeteilt, `+0x13` Angekommen, `+0x1B/1C` 5 Effekt-Slots) |
| `0x004E8904` / `0x50A330` / `0x50A334` | `int32_t` | `map_tiles` / `map_w` / `map_h` |
| `0x004E89E4` / `0x4E89E8` | `int16_t` | Isometrische Tile-Breite **`106 px`** / Höhe **`62 px`** |
| `0x00505ED4` | `uint8_t*` (`map_tiles` B) | Karten-Flag-/Start-/Ziel-/Licht-Map (Bit `0` Kamera-Start, Bits `0x0C` Zielzone) |
| `0x0050A3C8` | `uint8_t[13][0x4000]` *(max!)* | Per-Held `128×128`-Sichtbarkeits-/Nebelpuffer (indexiert durch `StaticUnit+0x30 << 14`, vgl. **`[I7]`**) |
| `0x00536410` | `uint32_t[]` | Rückwärtstabelle `owner_uid → unit_idx` |
| `0x00541CA0` | `HANDLE` | `hHeap` (`DW_STATE+0x1504`) |
| `0x00542310` | `MixerCh[20]` (Stride **`0x18` = 24 B**) | 20-Kanal-Audio-Mixer |

### 2.2 Vollständig verifiziertes `.12j` / `.12J`-Binärformat (8/8 Karten exakt!)

> **Korrektur zu [09_lsdll_launcher_formats.md](09_lsdll_launcher_formats.md) §3.3:** Das 5. `uint16_t` bei Offset `+0x08` ist **nicht** `npal = 19`, sondern **`n_elems`** — die exakte Gesamtanzahl aller `Element`-Records über alle `n_units` Einheiten (`11..60`, verifiziert für alle 8/8 Dateien).

| Reihenfolge | Größe | Ziel in `Isog.exe` | Inhalt |
|---|---|---|---|
| 1 | `10 B` | `0x50A330/34`, `0x541CF0`, lokal | `uint16_t map_w, map_h, n_obj, n_units, n_elems` |
| 2 | `0x400 B` | `0x4D1768` | `RGBQUAD[256]` (BGR0-Palette) |
| 3 | `0x100 B` | `0x48691C` | `uint8_t[256]` Paletten-Mapping |
| 4 | `0x2000 B` × 2 | `0x48491C`, `0x48291C` | Zwei 32-stufige Licht-/Schattierungs-LUTs (`256 × 32`) |
| 5 | `0x10000 B` × 2 | lokal + `0x486A1C` | Zwei `256 × 256` Transparenz-/Blending-LUTs |
| 6 | `map_w * map_h * 10 B` | `*(0x4D1D34)` | `GroundTile[map_tiles]` |
| 7 | `n_obj * 8 B` | `0x49E210` | `IsoObj[n_obj]` |
| 8 | `4.000 B` | lokal (`2 × uint16_t[1000]`) | Remapping-Tabellen (`tbl1`, `tbl2`) |
| 9 | `n_units × 0x75 + n_elems × 0x41` | `0x49E1B8` / `0x49E0D8` | `StaticUnit` gefolgt von jeweils `StaticUnit+0x06` `Element`-Records |
| 10 | `4 B` | `0x4E89E4`, `0x4E89E8` | `uint16_t tile_w` (`106`), `tile_h` (`62`) — **konstant in allen 8 Karten** |
| 11 | `4 B + 2.048 B + Σlen` | `0x4E80DE` / `0x4E78A4` | `uint32_t script_count`, `uint32_t lengths[512]`, danach alle Slots mit `0 < len < 0x400` (`0x4097CD`) |
| 12 | `150 B` | *ungelesen* | Konstanter 150-Byte-Trailer (in allen 8/8 Dateien exakt `150 B` Differenz!) |

**Cross-Check über alle 8 `.12j`/`.12J`-Dateien:**

| Datei | Größe | `w × h` | `n_obj` | `n_units` | `n_elems` (Hdr == Σ) | Scripts (`sc_hdr == geladen`) | Rest |
|---|---:|---:|---:|---:|---:|---:|---:|
| `Xeribodai.12J` | `333.615 B` | `127 × 126` | `1.127` | `45` | `60 == 60` | `17 == 17` | `150 B` |
| `berlak.12j` | `206.688 B` | `80 × 60` | `72` | `13` | `19 == 19` | `7 == 7` | `150 B` |
| `elkar.12j` | `219.600 B` | `75 × 75` | `344` | `16` | `16 == 16` | `129 == 129` | `150 B` |
| `elkar2.12j` | `203.621 B` | `62 × 65` | `228` | `11` | `11 == 11` | `151 == 151` | `150 B` |
| `harrane.12j` | `227.363 B` | `80 × 85` | `187` | `11` | `17 == 17` | `16 == 16` | `150 B` |
| `harrane2.12j` | `191.934 B` | `59 × 57` | `117` | `11` | `11 == 11` | `14 == 14` | `150 B` |
| `nordag.12J` | `227.345 B` | `80 × 80` | `439` | `15` | `42 == 42` | `10 == 10` | `150 B` |
| `sarrad.12J` | `233.149 B` | `100 × 72` | `276` | `18` | `24 == 24` | `6 == 6` | `150 B` |

---

## 3. Isometrische Bewegung, Kollision, Pathfinding, LOS & Gegner-KI

### 3.1 Isometrische Projektion (`center_camera` @ `0x0040FC29`)

Mit `tile_w = 106` (`0x4E89E4`), `tile_h = 62` (`0x4E89E8`) und **15 (`0x0F`) Sub-Tile-Einheiten pro Feld**:

- **Welt/Tile → Viewport (`0x0040FD35..0x0040FDB4`):**
  ```c
  view_x = (tile_w / 2) * tx + ((tile_w / 2) * sx) / 15 - (10 * tile_w) / 2;
  view_y = (tile_h / 2) * ty + ((tile_h / 2) * sy) / 15 - tile_h / 2;
  ```
- **Pixel → Isometrische Tile-Koordinaten (`0x0040FDD4..0x0040FE2B`):**
  ```c
  tile_x = cam_px_x / 2 - (tile_w * cam_px_y) / (2 * tile_h);
  tile_y = (tile_h * cam_px_x) / (2 * tile_w) + cam_px_y / 2;
  ```
- **Kamera-Sentinel:** `x == -1000` (`0xFFFFFC18`) fokussiert den Helden-Slot `0x541D10[(y % 6) * 3]`; `x < -1000` fokussiert Einheit `y` direkt.

### 3.2 Bewegung, Kollision & Pathfinding (`0x0040A980..0x0040C2FF`)

- **`clear_tile_highlights()` @ `0x0040B3F2`:** Setzt für alle `map_tiles` `GroundTile+0x03 = 0` und löscht Bit 7 von `GroundTile+0x02`.
- **`calc_iso_step_cost(x1, y1, x2, y2, unit_idx)` @ `0x0040B192`:**
  - Außerhalb `[0..map_w-1, 0..map_h-1]` → **`1000` (`0x3E8`)** (unpassierbar).
  - Belegt durch fremdes Element (`GroundTile+0x06 != 0 && owner != unit_idx`) → **`1000`**. Im KI-Suchmodus (`0x44E784 == -2`) wird bei feindlicher Fraktion `(x1, y1)` als Angriffs-Standfeld in `(0x541564, 0x541568)` vorgemerkt.
  - `GroundTile+0x01 != 0` (blockiertes Feld / Wand) → **`1000`**.
  - Sonst **pauschal `1` AP pro Schritt** (`0x0040B3DE`) — keine differenzierten Geländekosten wie in `dw1.exe`!
- **`recursive_ap_floodfill(x, y, ap_left)` @ `0x0040AAD3`:** Rekursive **8-Nachbar-DFS** mit AP-Pruning in `GroundTile+0x03`. Im Zielsuchmodus (`0x44E784 >= 0`) wird das erreichbare Feld mit minimaler quadrierter euklidischer Distanz (`dx² + dy² < 0x541BCC`, Start `10000`) nach `(0x541564, 0x541568)` geschrieben. (**Bugs `[I10]`!**)
- **`move_unit_along_path` @ `0x0040B47E`:** Führt Bewegung Schritt für Schritt aus, spielt Schritt-Sounds (`0x401671`), aktualisiert Fog/Licht (`0x40E9E8`), prüft Zielkachel (`"Diese Figur hat Ihr Ziel erreicht."`) und Sieg/Niederlage (`0x4137D8`).

### 3.3 Sichtlinie, Licht, Objekte & Gegner-KI

- **8-Oktanten-LOS & dynamisches Kerkerlicht:** `update_fog_and_light` (`0x0040E9E8`) delegiert an die Richtungs-Raycaster `0x40ED5F`, `0x40EEEF`, `0x40F083`, `0x40F214`, `0x40F3A4`, `0x40FF7C`, `0x4102EB`, `0x410B18`, `0x410E48` und schreibt pro Held in `0x0050A3C8 + (slot << 14)`.
- **Interaktion (Truhen, Objekte, Stufenaufstieg):** `0x0041169B` (`"%s \n gefunden"`, `"%s\nsteigt um eine Stufe."`), löst Item-Lookup (`0x413DAA`) und ggf. `kill_element` (`0x40E120`, Fallen/Tod) aus.
- **Rundenwechsel & Gegner-KI:**
  - `0x0041D352` resetted AP (`0x40FE40`), aktualisiert Licht/Fog (`0x40E9E8`) und ruft **`ai_run_turn()` @ `0x00420E20`**.
  - `ai_run_turn()` nutzt `0x421E7F` (Zielbewertung), `0x4225B5` (Reichweite/LOS), `0x40A980` (Flood-Fill), `0x40B47E` (Bewegung), `0x40D06D` (Angriff, 3×), `0x423785` (Zauber, 7×) und `0x42346A` (Effektprüfung, 6×).

---

## 4. Kampf-, Magie- & Schadenssystem sowie Kampagnen-Rückgabe

### 4.1 Nah-/Fernkampf-Formel (`calc_iso_attack_damage` @ `0x0040DD13`)

Aufgerufen von `combat_attack_exec` (`0x0040D06D`) an `0x0040D99C` mit `(atk_elem, def_elem, unused1, unused2)`. Der Rückgabewert wird an `0x0040D9C5..0x0040D9E1` von `Element[def_elem]+0x17` (`int16_t hp`) abgezogen; bei Tod erfolgt `kill_element` (`0x0040E120`).

```c
// Rekonstruierte Exaktlogik aus 0x0040DD13..0x0040DF20 (INKL. Bug [I6]!):
uint16_t atk_unit = Element[atk_elem].unit_idx;   // [ebp-0x14]
uint16_t def_unit = Element[def_elem].unit_idx;   // [ebp-0x18]

if ((rand() % 11) < 5) {                          // Fix 5/11 = 45,45 % Trefferchance!
    uint32_t power = (StaticUnit[def_unit].b1D << 8) | StaticUnit[def_unit].b3E; // BUG: def_unit!
    raw_dmg = (power * ((rand() % 5) + 1)) / 5;
    net_dmg = max(0, raw_dmg - StaticUnit[def_unit].armor_0F);
} else {
    raw_dmg = net_dmg = 0;
}
// Läuft IMMER — auch bei Fehlschlägen!
uint16_t wear = (StaticUnit[def_unit].armor_0F * sample_cdf_403C24()) / 99;
StaticUnit[def_unit].armor_0F = (armor > wear) ? (armor - wear) : 0;

DynamicUnit[atk_unit].dealt_11 = raw_dmg;
DynamicUnit[atk_unit].landed_13 = net_dmg;
return net_dmg;
```

- **Faktische Auswirkung auf `E12.DAT`:** `StaticUnit+0x14` (`Geschick`), `+0x3F` (`Wahrscheinlichkeit`) und `(+0x09<<8)|+0x42` (`Waffe`) werden im HUD (`0x41C29B`) angezeigt, aber in `0x0040DD13` **komplett ignoriert**. Schlimmer noch: Eintrag **`#0` (`"Dar Kilmor"`)** hat in `E12.DAT` `+0x1D = 0, +0x3E = 0` → `power == 0` (Basis-Schaden `0` gegen ihn, sofern nicht über `savegame.000` überschrieben!).

### 4.2 Magiesystem (`cast_spell_exec` @ `0x00423785`)

Beide Switch-Tabellen (`0x00424144` Zielwahl/Reichweite, `0x00425AE4` Effekt) decken **20 Zauber-IDs** (`0x84C..0x893`, Basis-Offset `0x84B` in `DynamicUnit+0x1B/1C`) identisch zu `dw1.exe` ab:

- **Dauerhafte Buffs/Debuffs (`set_zauber` @ `0x00426881`, `dur = -1`):** `0x84C` (*Annakors Schutz*), `0x84D` (*Lähmung*), `0x84F` (*Magische Parade*), `0x857` (*Heilige Stärke*), `0x888` (*Melghurs Rache* — **inkl. demselben `dur--`-Quirk wie in `dw1.exe`!**).
- **Temporäre Effekte (`dur = 4`):** `0x882` (*Purpurne Aura*), `0x883` (*Furienwut*), `0x893` (*Knochenschild*).
- **Heilung / Lebensraub:** `0x853` (*Heilende Hand*), `0x88E` (*Todesgriff*).
- **Schaden / Anti-Untote:** `0x855` (*Meridas Strafe*), `0x859` (*Knochenbann*), `0x85A` (*Sieg des Lichts*), `0x85B` (*Flammenschlag*), `0x85E` (*Feuerball*), `0x880` (*Shanfradas Hammer*), `0x881` (*Eisiger Hauch*).
- **Beschwörungen:** `0x85D` (*Feuriger Meister*), `0x884` (*Eisiger Meister*), `0x88C` (*Xeribulos Jäger*).

### 4.3 Sieg/Niederlage & Kampagnen-Rückgabe (`0x004137D8`, `0x0040A240`)

- **Sieg-/Niederlagen-Logik (`0x004137D8`):**
  - Bei Flucht-/Zielmission (`0x004507C5 & 0x04`): Jede lebende Imperium-Einheit (`owner == 1`) muss mindestens ein Element auf einem Ziel-Tile (`flag_map & 0x0C`) besitzen oder bereits entkommen sein (`DynamicUnit+0x0A & 2`).
  - Sonst: Auslöschung aller Isthak- (`owner == 2`) bzw. Imperium-Einheiten (`owner == 1`).
  - Ergebnis in `0x004507C4`: `-1` (Sieg → `ExitProcess(2)`), `-2` (Niederlage → `ExitProcess(1)`).
- **`lsdll_dispatch(mode, path)` (`0x00409A45`) — vollständige Modusliste:**
  `0` `save_ein`, `1` `load_ein`, `2` `load_add_ein` (Sonderfall `"Dar Kilmor"` @ `0x40A06B`), `3` `load_einheit`, `4` `fin_load`, `8` `save_kampa`, `9` `load_kampa`, `0x32CA` `save_gam`, `0x32CB` `load_gam`.
- **Rückgabe an `Kampagne.exe` (`0x0040A240`):** Bei `elkar.12j`/`harrane.12j` wird zusätzlich `savegame.000` → `temp.iso` kopiert (vgl. **`[I1]`**); für alle Missionen werden die überlebenden Einheiten per `save_ein` (`0x40A969`) in `savegame.000` zurückgeschrieben.

---

## 5. Grafik-, Audio- & `ISO_LIB`-Subsystem

### 5.1 `ISO_LIB`-Archive (Header & Struktur verifiziert)

| Datei(en) | Größe(n) | Format |
|---|---|---|
| `G12.KEY` / `G12.DAT` | `524.288 B` / `211.771.840 B` | `65.536 × (uint32_t off, uint32_t size)` Index; Sprites mit 8-B-Header (`w, h, hotspot_x, hotspot_y`, z. B. `107×63`) |
| `ADD.KEY` / `ADD.DAT` | `524.288 B` / `9.975.035 B` | Identisches 8-B-Indexformat (Zusatzgrafiken / Effekte) |
| `E12.KEY` / `E12.DAT` | `32.250 B` / `513.707 B` | `750 × 43 B` Einheiten-Datenbank (88/88 Einheiten geparst, s. Kap. 09 §3.1) |
| `M12.KEY` / `.DAT` / `.DEF` / `.NIN` | `79.120` / `123.280` / `377.200` / `128.000 B` | Map-Tile-Definitionen & `64.000 × uint16_t` Remapping-LUT |
| `O12.KEY` / `.DAT` / `.NIN` | `45.623` / `68.965` / `128.000 B` | Objekt-Definitionen & `64.000 × uint16_t` Remapping-LUT |
| `SND.KEY` / `SND.DAT` | `80.000 B` / `6.813.125 B` | `10.000 × 8 B` Index auf Headerlose 4-Bit-IMA-ADPCM-Samples |

### 5.2 Renderer, Blitter & Audio-Pipeline

- **DirectDraw 8bpp/16bpp (`0x0042C6BC..0x0042E4A0`):** Rendert in virtuellen Framebuffer (`0x482908`), nutzt bei 8bpp `c:\dw.pal` (76-B-Systempaletten-Backup) sowie die in `dwiso.zuz` gecachten Paletten-LUTs (`0x4528C8`, `0x48291C`, `0x48491C`, `0x486A1C`).
- **Haupt-Sprite-Blitter (`0x00430DA1`, 46 Caller):** Custom-Register-Aufruf (`eax=x, edx=y, ebx=sprite`), 8-Byte-Header (`w, h, hot_x, hot_y`), Clipping gegen `0x4828E8..0x4828F4`. In `.data` (`0x474354..0x481BFF`) erhaltene MASM-Objekt-Namen belegen die spezialisierten Blitter-Varianten: `_packobj_16vmmx_`, `_packobj_v_`, `_pack_shadow_`, `_packobj_shd_`, `_packobj_shdy_`, `_packobj_shdxy_`, `_packset_s_`, `_packset_`, `_packobj_sp_`, `_packobj_glas_`.
- **Audio (`0x00433726..0x0043451F`):** Dedizierter `waveOut`-Thread mit `THREAD_PRIORITY_TIME_CRITICAL` (`0x0F`), 20-Kanal-Mixer (`0x542310`, Stride `0x18`), `audio_open` (`0x4338AA`) unterstützt `44100`/`22050`/`11025`/`8000 Hz`. `do_init` (`0x41A9B9`/`0x41AA15`) wählt `22050 Hz` (`buf=0x400`) bei `0x4509A0 & 0x10`, sonst **`11025 Hz`** (`buf=0x200`).

---

## 6. Vollständiger Bug- & Sicherheits-Audit (`[I1..I5]` verifiziert + `[I6..I15]` neu)

### 6.1 Bestätigung & Präzisierung von `[I1..I5]` (aus Kapitel 04)

| ID | Status | Schwere | VA(s) | Präzisierte Ursache & Auswirkung | Hostbar in `lsdll_proxy`? |
|---|---|---|---|---|---|
| **`[I1]`** | **Bestätigt** | **Hoch** | `0x0040A563..0x0040A577` | `strrchr(path, '\\')` (`0x435BC0`) ohne NULL-Check vor `inc eax; strcpy(eax, "temp.iso")` → sofortiger Crash (`0xC0000005` @ `0x1`). | **Ja** (läuft erst beim Exit) |
| **`[I2]`** | **Bestätigt** | Mittel | `0x00409C1D`, `0x00409C3B` | Hartcodierte Dev-Pfade `d:\msdev\...` und `s:\msdev\...` vor `"lsdll.dll"`. | Teilweise (erst ab 1. Load) |
| **`[I3]`** | **Präzisiert** | Mittel | **13** Call-Sites (`0x40880C`, `0x40883B`, `0x408886`, `0x414041`, `0x41407D`, `0x414102`, `0x41413E`, `0x4141E8`, `0x414224`, `0x4142AD`, `0x4142E9`, `0x41F507`, `0x41FB1D`) | `RegCreateKeyExA(HKLM, ..., 0xF003F)` (`KEY_ALL_ACCESS`). *(Kap. 04 zählte den IAT-Thunk `0x42C2C8` fälschlich als 14. Stelle mit.)* | Nein (`0x40880C` läuft vor `lsdll.dll`) |
| **`[I4]`** | **Bestätigt** | Mittel | `0x00408C12..0x00408C8C` | Ignorierte `RegQueryValueExA`-Rückgabewerte + `lstrcatA` ohne Trailing-Backslash-Prüfung (obwohl `path_join` @ `0x408535` existiert). | Nein (läuft vor `lsdll.dll`) |
| **`[I5]`** | **Bestätigt** | Niedrig | `0x0042DDEE` *(gepatcht)*, `0x0042E26A/FD`, `0x0042EE48`, `0x00474354..0x00481BFF` | Win11-Mode-Check bereits auf `mov eax,1; ret` gepatcht; `c:\dw.pal`; Log heißt `kampagne.err`; eingelinkte COFF-Reste für `wubr*.asm`. | Teilweise (nur `c:\dw.pal`-Restore) |

### 6.2 Neu entdeckte Bugs (`[I6..I15]`)

| ID | Schwere | VA(s) | Ursache & Gameplay-/Stabilitäts-Auswirkung | Konkrete Fix-Strategie | Hostbar in `lsdll_proxy`? |
|---|---|---|---|---|---|
| **`[I6]`** | **Kritisch** | `0x0040DD13..0x0040DF20` | **Kaputte Kampf- & Schadensformel:** (a) Feste Trefferchance `rand() % 11 < 5` (45,45 %); `Geschick` (`+0x14`) und `Wahrscheinlichkeit` (`+0x3F`) werden ignoriert. (b) Basis-Schaden liest **`(StaticUnit[def_unit]+0x1D << 8) \| +0x3E` (Verteidiger statt Angreifer!)**, `Waffe` (`+0x09/+0x42`) ungenutzt — `Dar Kilmor` (`E12#0`) hat `0`. (c) Rüstungsabnutzung läuft auch bei **Fehlschlägen**. | `0x0040DD13` ersetzen/patchen: Angreifer-Waffe (`atk+0x09/+0x42`), echte Trefferwahrscheinlichkeit (`atk+0x3F`) und Rüstungsverschleiß nur bei Treffer. | **Ja** (mit `PIN`-Flag!) |
| **`[I7]`** | **Kritisch** | `0x0040E175..0x0040E1A6` | **Ungeprüfter `.data`-Buffer-Overflow in `kill_element`:** `memset(0x50A3C8 + (StaticUnit+0x30 << 14), 0, 0x4000)` prüft den Slot-Index nicht. Bis `0x541550` passen nur **13 Slots (`0..12`)** — ab Slot `14` werden `EXT_DESC`-Pointer und `hHeap` (`0x541CA0`) überschrieben! | Bounds-Check `if (slot < 13)` vor `memset` einfügen. | **Ja** |
| **`[I8]`** | **Hoch** | `0x00409AA6..0x00409B33`, `0x00409866..0x00409892` | **Ungeprüfte `HeapAlloc`-Pointer & Leak:** `0x450814`, `0x450870` und `g_script_ptrs[512]` (`0x4E78A4`) werden ohne NULL-Check an `memset`/`fread` übergeben; `0x450814`/`0x450870` werden in `0x409762` nie freigegeben. | NULL-Check nach `HeapAlloc` + `HeapFree` in Cleanup. | **Ja** |
| **`[I9]`** | **Hoch** | `0x00409BE4` | **1-Byte-Stack-Underread in `lsdll_dispatch`:** Liest `[ebp + strlen(path) - 0x111]` ohne Prüfung auf `strlen > 0` bei leerem `DW_BIN_PATH`. | `if (len > 0 && buf[len-1] != '\\')`. | **Ja** |
| **`[I10]`** | **Hoch** | `0x0040AAD3..0x0040AE70` | **Pathfinding-Grenzen & verschwendeter letzter AP:** (a) `idx = (uint16_t)(y * map_w + x)` ohne Bounds-Check vor `GroundTile[idx]+0x03`. (b) `cost >= ap_left` (`0x40ABEA`) verhindert das Betreten eines Feldes mit exakt restlichen `1` AP. (c) Globale Scratch-Variablen (`0x541D0E`/`0x541A54`) & unbegrenzte Rekursion bei großen Räumen. | Bounds-Check am Anfang; `>` statt `>=` (mit Visited-Flag getrennt von AP); optional BFS statt rekursivem DFS. | **Ja** |
| **`[I11]`** | **Hoch** | `0x00405297..0x004053B8` | **Fehlende Bounds-Checks im `.12j`-Lader:** `n_units`, `new_elem_idx` und `old_elem_id` werden ungeprüft gegen die allokierten Arrays & Stack-Remap-Tabellen indiziert. | Bei korrupten Custom-Maps vor `fread`/Store Grenzen validieren. | Nein (läuft vor `lsdll.dll`) |
| **`[I12]`** | **Mittel** | `0x00403C24..0x00403C90` | **Division-by-Zero in `sample_cdf_table`:** `idiv ecx` mit `ecx = *(0x44E368) - 1` stürzt ab, falls `sum <= 1`. | `if (sum <= 1) return 1;` vorschalten. | **Ja** |
| **`[I13]`** | **Mittel** | `0x0040A235`, `0x0041ADF7` | **Architektur-Falle bei `lsdll.dll`-Hooking:** `FreeLibrary(hLib)` nach jedem Call + später Erstaufruf (Schritt 11 in `WinMain`). | In `lsdll_proxy`: Patch-Once-Guard + `GET_MODULE_HANDLE_EX_FLAG_PIN`. | Design-Regel |
| **`[I14]`** | **Mittel** | `0x00401671..0x004016EB`, `0x0041AA15` | **Ungeprüfter Mixer-Kanal & 11-kHz-Fallback:** `play_sound_channel` indiziert `0x542310 + ch * 0x18` ohne `0 <= ch < 20`; ohne `0x4509A0 & 0x10` läuft Audio nur mit `11025 Hz`. | Kanal-Bounds-Check; `22050 Hz` (`0x5622`) erzwingen. | Teilweise (Kanal-Check ja; `waveOutOpen` läuft vor `lsdll.dll`) |
| **`[I15]`** | **Niedrig** | `0x0041836A`, `0x0041AF8A/97`, `0x00404051`, `0x00426881`, `0x00405429`, `0x00413DAA` | (a) CD-1-Prompt (`kampa.dat`) beim Beenden. (b) Hartes `ExitProcess(2/1)` umgeht CRT `atexit`. (c) Dead SDK-Code `waveaudio`/`tempfile.wav` (`0x404051`) & `0x403C91..0x403F31`. (d) `0x888`-`dur--`-Quirk aus `dw1.exe` übernommen (`0x426881`). (e) `dwiso.zuz`-Cache benötigt Schreibrechte in `DW_BIN_PATH`. (f) Tippfehler in Item-Strings (`"Blause Amulett"`, `"Mljgurs Amilett"`, `"Schiksalsgemme"`, `"Pergament des Schrekens"`, `"Stärkungs Trank"`). | Bei Bedarf in Reborn/Proxy bereinigen. | Teilweise (`a`/`d`/`f` ja) |

---

## 7. Priorisierung für künftige Runtime-Fixes (`Isog.exe`)

1. **Sofort-Stabilität:** `[I7]` (`kill_element` 13-Slot-Bounds-Check!), `[I1]` (`temp.iso` `strrchr` NULL-Check), `[I12]` (`sample_cdf_table` Div-by-Zero), `[I8]`/`[I9]` (`HeapAlloc`/leerer `DW_BIN_PATH`).
2. **Gameplay-Korrektheit:** `[I6]` (echte Angreifer-Waffe, Trefferchance & Rüstungsverschleiß nur bei Treffer in `0x0040DD13`!), `[I10]` (Pathfinding-Bounds & letzter AP).
3. **Win10/11-Portabilität & Komfort:** `[I3]`/`[I4]` (`KEY_READ` + `path_join`), `[I14]` (`22050 Hz`), `[I15a]` (CD-1-Prompt beim Verlassen unterdrücken), `[I15e]` (`dwiso.zuz` nach `%TEMP%`/App-Verzeichnis).
