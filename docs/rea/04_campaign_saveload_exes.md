# Demonworld 1 (v1.31) — Full-REA 04: Save/Load, Kampagnen-Übergabe, `Kampagne.exe`, `Isog.exe` & `Script\kampagne.scr`

> **Ziel-Binaries (alle PE32 i386, MSVC Linker 4.20, ImageBase `0x00400000`):**
> - `dw1.exe` (1.777.152 B, Timestamp `0x34EAC740` = 1998-02-18 11:34:24 UTC, EP `0x004CFBE0`, `.text` `0xE7A3C` B)
> - `Kampagne.exe` (1.753.600 B, Timestamp `0x348D683D` = 1997-12-09 15:48:13 UTC, EP `0x0043DBA0`, `.text` `0x54636` B, `.data` VSize `0xBAAA98` ≈ 12,2 MB BSS)
> - `Isog.exe` (1.396.224 B, Timestamp `0x348D4BD9` = 1997-12-09 13:47:05 UTC, EP `0x00436490`, `.text` `0x4A4D2` B)
> - `Script\kampagne.scr` (40.440 B, 1.979 Zeilen, XOR-`0xFF`-verschleiertes CP1252-Klartextskript)
>
> **Calling Convention:** Durchgängig `__cdecl` (Standard-MSVC-4.20-Prolog).  
> **Gemeinsame Save/Load-Schicht:** Alle drei Executables binden **`lsdll.dll`** dynamisch zur Laufzeit ein und teilen denselben **`0x1D4E`-Byte-großen (7.502 B) `DW_STATE`-Deskriptor**.  
> **Namenskonvention:** Einheitlich mit `02a_melee_combat.md`, `02b_ranged_artillery_los.md`, `02c_magic_spells_items.md` und `03_morale_formation_terrain.md`.

---

## 1. Gesamtarchitektur der drei Executables & PE-Übersicht

| Eigenschaft | `dw1.exe` | `Kampagne.exe` | `Isog.exe` |
|---|---|---|---|
| **Rolle** | Hex-Schlacht-Engine (Außenfeld, MP, Hotseat) | Kampagnen-Manager, Weltkarte, Skript-Engine, Smacker-Videos | Isometrische Innenraum-/Kerker-Schlacht-Engine |
| **Window-Class / Titel** | `DW_HEX` / `HEX_BATTLE` | `DW_KAMP` / `KAMP_BATTLE` | `DW_ISO` / `ISO_BATTLE` |
| **SizeOfImage** | `0x272000` | `0xCE9000` | `0x1FE000` |
| **`.text` (VA / Raw / RSize)** | `0x00401000` / `0x000400` / `0x0E7C00` | `0x00401000` / `0x000400` / `0x054800` | `0x00401000` / `0x000400` / `0x04A600` |
| **`.rdata` (VA / Raw / RSize)** | `0x004E9000` / `0x0E8000` / `0x002000` | `0x00456000` / `0x054C00` / `0x001800` | `0x0044C000` / `0x04AA00` / `0x001400` |
| **`.data` (VA / VSize / RSize)** | `0x004EB000` / `0x11CF0C` / `0x05EC00` | `0x00458000` / `0xBAAA98` / `0x070E00` | `0x0044E000` / `0x0F5E28` / `0x050200` |
| **`.idata` (VA / RSize)** | `0x00608000` / `0x001A00` | `0x01003000` / `0x001800` | `0x00544000` / `0x001200` |
| **`.rsrc` (VA / RSize)** | `0x0060A000` / `0x053800` | `0x01005000` / `0x0D3C00` | `0x00546000` / `0x0B0E00` |
| **`.reloc` (VA / RSize)** | `0x0065E000` / `0x013E00` | `0x010D9000` / `0x00F800` | `0x005F7000` / `0x006C00` |
| **Spezielle DLL-Imports** | `DPLAYX.dll` (3), `COMCTL32.dll` (3), `zlib.dll` (`#26`), `DDRAW.dll` (2), `WINMM.dll` (18) | `smackw32.DLL` (7), `DDRAW.dll` (1), `WINMM.dll` (12) | `DDRAW.dll` (1), `WINMM.dll` (14) |
| **`DW_STATE`-Adresse** | `0x005CAD40` | `0x004C8D00` | `0x004E6BA0` |
| **Bereits bekannte Win11-Patches** | `EnumDisplaySettingsA` @ `0x004C93F7` (`b8 01 00 00 00 c3 90 90`), 96-DPI, WASD, 22-kHz-Audio | `tmpnam()` @ `0x0040D733` (`c6 00 5f 90 90`), `EnumDisplaySettingsA` @ `0x00438F62` (`b8 01 00 00 00 c3 90 90`) | `EnumDisplaySettingsA` @ `0x0042DDEE` (`b8 01 00 00 00 c3 90 90`) |

### 1.1 Zusammenspiel der Prozesse (Übersicht)

```text
Kampagne.exe  ──(CreateProcessA)──►  dw1.exe Kampagne          (Hex-Schlacht, ExitCode 0/1/2)
              ──(CreateProcessA)──►  isog.exe Kampagne         (Iso-Kerker,   ExitCode 1/2)
              ──(CreateProcessA)──►  dw1.exe loadgame:<datei>  (Direktladen)
```

- **Kein Shared Memory** für die Armee-Übergabe zwischen den EXEs! (`CreateFileMappingA` wird in `Kampagne.exe` @ `0x0040D746` nur für einen internen 1.000-Byte-Puffer `0xAD12A4` verwendet; `dw1.exe` und `Isog.exe` nutzen es für `.DAT/.KEY`-Ressourcen-Mapping.)
- **Die tatsächliche Kampagnen-Übergabe** läuft über **drei Kanäle**:
  1. **Datei:** `<DW_SAVEGAME_PATH>savegame.000` (über `lsdll.dll` `save_ein` / `load_ein`), sowie `isog.cfg` (4 Zeilen für `Isog.exe`) und `kampa.cfg` (nach Rückkehr neu geladen).
  2. **Registry (`HKLM\SOFTWARE\IKARION Software GmbH\Demonworld`):** `DW_KAMPA` (kumulativer Kampagnen-Score, DWORD), `DW_HEX_LEVEL` (Level-Dateiname, SZ), `DW_THIS` (Level-Score, DWORD), sowie alle Pfade und Grafik-/Audio-Flags.
  3. **Prozess-ExitCode (`GetExitCodeProcess`):** Rückgabewert `0`, `1` oder `2` steuert direkt die `CASE 0:/1:/2:`-Verzweigung in `Script\kampagne.scr`.

---

## 2. `dw1.exe` — Save/Load-System, Temp-Dateien & Kampagnen-Übergabe

### 2.1 Funktionskarte (`dw1.exe`)

| VA-Bereich | Rekonstruierter Name | Signatur / Aufgabe |
|---|---|---|
| `0x0044B7F9..0x0044CB4D` | `save_load_dispatch` | `int save_load_dispatch(int mode, const char *path)` — lädt `lsdll.dll` und führt alle Save/Load-Modi aus |
| `0x0044CB4E..0x0044CE03` | `pack_state_descriptor` | `void pack_state_descriptor(int full_map_mode)` — füllt `DW_STATE` (`0x5CAD40`) + `EXT_DESC` (`0x5FBD40`) |
| `0x0044CE04..0x0044CF8B` | `unpack_state_descriptor` | `void unpack_state_descriptor(int full_map_mode)` — liest Globals & Pointer aus `DW_STATE` / `EXT_DESC` zurück |
| `0x0044F281..0x0045061C` | `compact_player_army_for_campaign` | `void compact_player_army_for_campaign(int owner)` — bereinigt beschworene/doppelte Einheiten & benutzt-Items vor `save_ein` |
| `0x0045084E..0x004509F0` | `load_zlib_packed_chunk` | Liest zlib-komprimierten Level-Chunk via `uncompress` @ `0x004C04DA` |
| `0x004511F8..0x00451528` | `reg_set_dword` / `reg_set_str` / `reg_get_dword` / `reg_get_str` | 4 Registry-Helper (alle nutzen `RegCreateKeyExA` mit `KEY_ALL_ACCESS` `0xF003F`!) |
| `0x00453DF4..0x00453E9A` | `undo_open_reset` | Öffnet/erstellt `c:\undo.hex` (`CREATE_ALWAYS`, `GENERIC_READ|GENERIC_WRITE`) |
| `0x00453E9B..0x00453EEA` | `undo_close_delete` | Schließt Handle `0x4F4054` und löscht `c:\undo.hex` (`0x5FBB30`) |
| `0x00453EEB..0x00454771` | `undo_write_record` | Schreibt Delta-Eintrag nach `c:\undo.hex` (im MP/Demo/KI-Zug deaktiviert) |
| `0x00401B20..0x00401EF7` | `update_highscore_file` | Liest Highscore-Datei, schreibt nach `c:\hi.t`, kopiert via `CopyFileA` zurück |
| `0x00427A38..0x00427A62` | `update_campaign_score` | Addiert Level-Score zu `DW_KAMPA` (`"Gesamte Kampagne: %d"`) |
| `0x00482654..0x0048276C` | `battle_exit_save_campaign` | Löscht `c:\undo.hex`, ruft `compact_player_army_for_campaign(1)` + `save_load_dispatch(0, "savegame.000")`, speichert `DW_THIS` |
| `0x0048C260..0x0048C42B` | `build_ingame_menu` | Registriert Menü-IDs: `0x7EE` Schnellspeichern, `0x7EF` Schnelladen, `0x825` Speichern, `0x826` Laden |
| `0x0048EBE0..0x0048ED78` | `handle_saveload_ui` | Löst `0x825`/`0x826` via `PostMessageA` aus; lädt/speichert `quick.gam` über `DW_SAVEGAME_PATH` |
| `0x00490F17..0x00491DB9` | `WinMain` | Kommandozeilen-Parser, `DW_GUID`, `LOADGAME:`, Hotseat `c:\temp.000`, ExitCodes `0/1/2` |
| `0x0049CD90..0x0049CE7F` | `saveload_dialog_finish` | Baut Pfad zu `.SNG`/`quick.gam` und ruft Speichern (`0x49D6CC`) / Laden (`0x49DC49`) |

### 2.2 `save_load_dispatch` (`0x0044B7F9`) — Modi & `lsdll.dll`-Suchreihenfolge

**Suchreihenfolge für `lsdll.dll` in `dw1.exe`:**
1. `"d:\msdev\projekte\demonworld\lsdll\debug\lsdll.dll"` (`0x0044BAD5` — Entwicklerpfad!)
2. `"lsdll.dll"` (`0x0044BAF3`)
3. `<DW_SAVEGAME_PATH>\lsdll.dll` (`0x0044BB11`)

**Exportierte Funktionen aus `lsdll.dll`:**
`load_ein`, `save_ein`, `load_gam`, `save_gam`, `load_add_ein`, `load_einheit`, `load_kampa`, `save_kampa` (sowie `fin_load` in `Isog.exe`).

**Modi (`mode`):**

| Mode | Hex | `lsdll.dll`-Aufruf | Verhalten |
|---|---|---|---|
| `0` | `0x000` | `save_ein(path, 0, &DW_STATE)` | Speichert Armee-Daten (Einheiten, Elemente, `UnitMod`, `0x694`-B-Kampagnen-Header) |
| `1` | `0x001` | `load_ein(path, 1, &DW_STATE)` | Lädt Armee-Daten und ruft `unpack_state_descriptor(0)` |
| `2` | `0x002` | `load_add_ein(&DW_STATE, owner, path)` | Fügt Armee hinzu (bei Hotseat `0x4F808C != 0` beide Seiten `1` und `2`), setzt danach Elemente & Formationen (`0x464217`) |
| `3` | `0x003` | `load_einheit(&DW_STATE, -1, name)` | Lädt einzelne Einheitenvorlage aus `ein.key` / `ein.dat` |
| `17` | `0x011` | `save_kampa(path, &DW_STATE, 0, 0)` | Speichert Kampagnen-/Hotseat-Zwischenstand (z. B. `c:\temp.000`) |
| `2030` | `0x7EE` | `save_gam(path, flags&1, &DW_STATE)` | **Schnellspeichern** (`quick.gam`); packt 7 Globals in `0x5BA752..0x5BA76D` |
| `2031` | `0x7EF` | `load_gam(path, flags&1, &DW_STATE)` | **Schnelladen** (`quick.gam`); reallokiert Kartenpuffer bei Größenwechsel, baut `Element.owner_uid` & Boden-/Luft-Layer neu auf |
| `2085` | `0x825` | → `0x7EE` (`full_map_mode = 1`) | **Speichern** (Dialog); zeigt im MP `"Mitspieler speichert"` |
| `2086` | `0x826` | → `0x7EF` (`full_map_mode = 1`) | **Laden** (Dialog); sendet im MP Sync-Paket `0x20` (`0x5F0A28`), wartet auf `0x4F9A71 & 2` |

### 2.3 Gemeinsames Binär-/ABI-Layout: `DW_STATE` (`0x1D4E` = 7.502 B)

Alle drei Executables übergeben denselben Descriptor an `lsdll.dll`:

| Offset | `dw1.exe` | `Kampagne.exe` | `Isog.exe` | Typ | Feld |
|---|---|---|---|---|---|
| `+0x0200` | `0x5CAF40` | `0x4C8F00` | `0x4E6DA0` | `char[256]` | Pfad `ein.key` / `e12.key` |
| `+0x0300` | `0x5CB040` | `0x4C9000` | `0x4E6EA0` | `char[256]` | Pfad `ein.dat` / `e12.dat` |
| `+0x0C00` | `0x5CB940` | `0x4C9900` | `0x4E77A0` | `char[256]` | Level-/Savegame-Dateipfad (`LOADGAME:` / `DW_HEX_LEVEL`) |
| `+0x1504` | `0x5CC244` | `0x4CA204` | `0x4E80A4` | `HANDLE` | `hHeap` (für Allokationen in `lsdll.dll`) |
| `+0x1508` | `0x5CC248` | — | `0x4E80A8` | `void*` | `0x4FA104` (`0x61A8` = 25.000 B Puffer) |
| `+0x150C` | `0x5CC24C` | — | `0x4E80AC` | `uint16_t` | `0x4FA108` |
| `+0x150E` | `0x5CC24E` | — | `0x4E80AE` | `void*` | `0x4FA114` (`0x61A8` = 25.000 B Puffer) |
| `+0x1512` | `0x5CC252` | `0x4CA212` | `0x4E80B2` | `StaticUnit*` | `0x56C628` (Stride `0x75` = 117 B) |
| `+0x1516` | `0x5CC256` | `0x4CA216` | `0x4E80B6` | `DynamicUnit*` | `0x5CD5D8` (Stride `0x2D` = 45 B) |
| `+0x151A` | `0x5CC25A` | `0x4CA21A` | `0x4E80BA` | `UnitMod*` | `0x5A64E8` (Stride `0x168` = 360 B) |
| `+0x151E` | `0x5CC25E` | `0x4CA21E` | `0x4E80BE` | `Element*` | `0x54BCF8` (Stride `0x41` = 65 B) |
| `+0x152A` | `0x5CC26A` | — | `0x4E80CA` | `GroundTile*` | `*(GroundTile**)0x5B903C` (Stride `0x0A` = 10 B) |
| `+0x152E` | `0x5CC26E` | — | — | `HexObj*` | `0x572C20` (Stride 8 B) |
| `+0x1532` | `0x5CC272` | — | `0x4E80D2` | `int32_t` | `map_w` (`0x5F1ED0`) |
| `+0x1536` | `0x5CC276` | — | `0x4E80D6` | `int32_t` | `map_h` (`0x5F1ED4`) |
| `+0x153A` | `0x5CC27A` | — | `0x4E80DA` | `int32_t` | `map_tiles` (`0x5CF91C` = `map_w * map_h`) |
| `+0x1D3E` | `0x5CCA7E` | `0x4CAA3E` | `0x4E88DE` | `int32_t` | `g_unit_count` (`0x4F8048` / `0x4599B0` / `0x451524`) |
| `+0x1D42` | `0x5CCA82` | `0x4CAA42` | `0x4E88E2` | `int32_t` | `g_elem_count` (`0x4F804C` / `0x4599B4` / `0x451528`) |
| `+0x1D46` | `0x5CCA86` | — | — | `uint8_t*` | `hazard_map` (`0x56C61C`) |
| `+0x1D4A` | `0x5CCA8A` | — | — | `EXT_DESC*` | Zeiger auf `0x5FBD40` (Extended Savegame Descriptor) |

### 2.4 Erweiterter Savegame-Deskriptor `EXT_DESC` (`0x005FBD40`, Header `0x18` B + Body `0xA4` B)

Erstellt in `pack_state_descriptor` (`0x0044CBE2..0x0044CDFA`), zurückgelesen in `unpack_state_descriptor` (`0x0044CE04..0x0044CF87`).

**Header (`0x5FBD40`, 24 B):**
- `+0x00`: Version = `1`
- `+0x04`: `0x5C91D8` (Unit-Sound-/Ressourcen-Array)
- `+0x08`: `0x5B9BB8` (Zusatz-Array)
- `+0x0C`: `0x5CAB78` (Level-/Text-Puffer, `0xC8` B)
- `+0x10`: `0x5EF860` (Fog-/Sichtbarkeits-Karte, `map_tiles` B)
- `+0x14`: Zeiger auf Body `0x5FBD60`

**Body (`0x5FBD60`, 164 B = `0xA4` B):**
- *Nur bei `full_map_mode == 1` (`0x825`/`0x826`):*
  - `+0x00` (`0x5FBD60`) / `+0x28` (`0x5FBD88`): `0x5B8998`, `0x0400` B
  - `+0x04` (`0x5FBD64`) / `+0x2C` (`0x5FBD8C`): `0x506420`, `0x0100` B
  - `+0x08` (`0x5FBD68`) / `+0x30` (`0x5FBD90`): `0x504420`, `0x2000` B
  - `+0x0C` (`0x5FBD6C`) / `+0x34` (`0x5FBD94`): `0x506520`, `0x10000` B
  - *(`+0x10` / `+0x38` werden übersprungen!)*
  - `+0x14` (`0x5FBD74`) / `+0x3C` (`0x5FBD9C`): `0x4F9818`, `0x84` B
  - `+0x18` (`0x5FBD78`) / `+0x40` (`0x5FBDA0`): `0x4F98A0`, `0x84` B
  - `+0x1C` (`0x5FBD7C`) / `+0x44` (`0x5FBDA4`): `*(char**)0x4F9E90`, `strlen + 1` (falls != NULL)
- *Immer:*
  - `+0x20` (`0x5FBD80`) / `+0x48` (`0x5FBDA8`): `0x4F9C80` (Fraktions-Flags), `0x10` B
  - `+0x24` (`0x5FBD84`) / `+0x4C` (`0x5FBDAC`): `0x4F9CD0`, `0x28` B
  - `+0x50` (`0x5FBDB0`): `0x4F9EDC` (`uint32_t`)
  - `+0x54..+0x80`: 12 Missions-/Sieges-Zähler (`0x4F9928..0x4F9960`, je `uint32_t`)
  - `+0x84` (`0x5FBDE4`): `0x4F9C98` (Spielmodus-Bitmaske)
  - `+0x88` (`0x5FBDE8`): `0x572BD4` (Zufalls-/Wetter-Wert `0..7`)
  - `+0x8C` (`0x5FBDEC`): `0x5D0074` (Wind-/Richtungs-Wert `0..5`)
  - `+0x90..+0x98`: `0x5F14A8`, `0x5F14AC`, `0x5F14B0` (wenn `0x5F14AC != 0x5F14A8` → `0x5F14A8 = 0`)
  - `+0x9C` (`0x5FBDFC`): `(0x4F9970 << 16) | 0x4F97F4` (**Bug `[SL4]`: low 16 bit `0x4F97F4` beim Laden verworfen!**)
  - `+0xA0` (`0x5FBE00`): `0` (Reserviert)

**Zusätzliche 7 gepackte Globals bei `save_gam`/`load_gam` (`0x0044C580` / `0x0044BF37`, abgelegt in `0x5BA752..0x5BA76D`):**
Alle 7 DWORDs setzen Bit 31 (`| 0x80000000`) als Präsenz-Marker; beim Laden wird `& 0x7FFFFFFF` maskiert:
- `0x5BA752` ↔ `0x4F97F8`
- `0x5BA756` ↔ `(0x5F1ED8 << 16) | 0x4F9CC0` (aktiver Spieler in Bits `16..30`, Runde/Zug in Bits `0..15`)
- `0x5BA75A` ↔ `0x4F9CC4` (Spezialfall: `0x7FFFFFFF` → `-1`!)
- `0x5BA75E` ↔ `0x4F9764` (globale Effekt-/Wetter-Flags!)
- `0x5BA762` ↔ `0x4F9CF8`
- `0x5BA766` ↔ `0x4F9CFC`
- `0x5BA76A` ↔ `0x4F9D00`

### 2.5 `compact_player_army_for_campaign` (`0x0044F281`) — Rückgabe an `Kampagne.exe`

Wird vor dem Verlassen einer Kampagnenschlacht (`0x0048267E`) für `owner = 1` aufgerufen, bevor `save_load_dispatch(0, "savegame.000")` ausgeführt wird:
1. Leert Boden- (`GroundTile.elem_id`) und Luft-Belegungskarte (`0x5D2178`).
2. Allokiert 4 temporäre Heap-Puffer für `StaticUnit`, `DynamicUnit`, `UnitMod`, `Element` (**Bug `[SL3]`: werden nie wieder freigegeben!**).
3. Entfernt doppelte Einheiten mit Subtyp `0x1A`/`0x1B` (`U+0x34`) und identischem Namen (`UnitMod+0`).
4. Entfernt beschworene/abhängige Einheiten (`U+0x38 != 0 && != 0xFF`) sowie Einheiten mit `U+0x30 & 0x02`.
5. Setzt verbrauchte/aktive Items in `DynamicUnit+0x0C..+0x10` (`5` Slots) zurück:
   - `item > 100` (`0x64`) → `item -= 100`
   - `0x11` → `0x0F`, `0x12` → `0x38`, `0x13` → `0x00` (verbraucht), `0x14` → `0x37`, `0x15` → `0x3E`, `0x16` → `0x3E`
   - `0x04` (wenn Einheit aktiv, `!(D+0x0A & 1)`) → `0x00`
6. Kopiert die 4 bereinigten Puffer zurück in die Live-Arrays und gibt Kontrolle an `save_ein("savegame.000")` ab.

### 2.6 Temp-Dateien, Save-Endungen & `undo.hex`

| Datei | Ort / Pfad | Zweck |
|---|---|---|
| `savegame.000` | `<DW_SAVEGAME_PATH>savegame.000` | Aktuelle Kampagnen-Armee (Austausch `Kampagne.exe ↔ dw1.exe / Isog.exe`) |
| `quick.gam` | `<DW_SAVEGAME_PATH>quick.gam` | Schnellspeicherstand (`0x7EE` / `0x7EF`) |
| `*.KPD` / `*.HOT` / `*.NET` / `*.SNG` | `<DW_SAVEGAME_PATH>` | Kampagne (`&0x01`), Hotseat (`&0x10`), Netzwerk (`&0x08`), Einzelspiel (Flag-Parsing via `strstr()`!) |
| `c:\undo.hex` | Hartcodiert `0x004F405C` | Binäres Undo-Delta-Protokoll (nur SP/Hotseat; beim Spielende gelöscht) |
| `c:\temp.000` | Hartcodiert `0x004F21AC`, `0x004FB050/5C/68/88` | Hotseat-Zwischenspeicher beim Armeekauf (`save_kampa` `0x11` + `load_ein` `0x01`) |
| `c:\hi.t` | Hartcodiert `0x004F0E14`, `0x004F0E2C` | Temporäre Highscore-Ausgabedatei vor `CopyFileA` |
| `c:\dw.pal` | Hartcodiert (`Kampagne.exe` `0x004B8244`, `Isog.exe` `0x00452120`) | 76-Byte-Backup der Windows-Systempalette (`0x4C` B) |
| `highscore.000` | `<DW_SAVEGAME_PATH>highscore.000` | Kampagnen-Highscore-Liste (10 Einträge, `%s\n%s\n%d\n`, **XOR `0xFF`**) |
| `*.kam` / `NEU.KAM` | `<DW_SAVEGAME_PATH>` | Gespeicherte Kampagnenstände (über `lsdll.dll!save_kampa` / `load_kampa`) |

### 2.7 `dw1.exe` Kommandozeilen-Flags & ExitCodes (`0x00490F17..0x00491DAB`)

| Flag | Bit in `0x4F9C98` | Wirkung |
|---|---|---|
| `HWND:<num>` | — | Übergebenes Eltern-Fensterhandle |
| `Kampagne` | `\|= 0x01` | Kampagnenmodus; überspringt Hauptmenü (`DialogBoxParamA(0xA5)`), setzt `DW_THIS = 0` |
| `Kampagne1` | `\|= 0x05` | Kampagne + Fenstermodus (`WIN`) |
| `16BIT` | `\|= 0x200` | 16-Bit HiColor erzwingen |
| `WIN` | `\|= 0x04` | Fenstermodus (`0x4F9A00 = 0`) |
| `Netzwerk` / `Netzwerk1` / `Netzwerk2` | `\|= 0x08` / `0x10` / `0x50` | MP / Hotseat / MP-Variante 2 |
| `CFG` | `\|= 0x20` | Lädt `dw.cfg` |
| `LOADGAME:<file>` / `loadgame:<file>` | `\|= 0x80` | Lädt Datei aus `<DW_SAVEGAME_PATH><file>`; setzt `0x4FA170 = -2` |

**ExitCodes zurück an `Kampagne.exe` (`0x00491D28..0x00491DAB`):**
- **`2`**: Imperium-Sieg (`0x4F994C == 0x4F992C`, identisch zur Meldung `"Das Imperium hat gewonnen"` @ `0x00401F12`)
- **`1`**: Imperium-Niederlage / Isthak-Sieg (`0x4F994C == 0 && 0x4F992C != 0`)
- **`0`**: Sonderbedingung (`0x5B9040 * 100 / 0x56BAD0 > 95` oder `0x4F992C & 0x80000000`) bzw. Abbruch/Fehler

*(In `Isog.exe` @ `0x0041AF7B..0x0041AF9C` existieren nur ExitCode **`2`** bei `0x4507C4 == -1` und sonst **`1`**.)*

---

## 3. `Script\kampagne.scr` — Format, Codec & Parser-Engine

### 3.1 Verschlüsselung / Dateiformat

`Script\kampagne.scr` wird von `scr_fgets` (`Kampagne.exe` @ `0x0040F114`) zeilenweise in einen **256-Byte-Puffer** (`0x00FC5F80`) gelesen und byteweise dekodiert:

```c
char *scr_fgets(char *buf, int size, FILE *fp) {
    char *ret = fgets(buf, size, fp);
    for (size_t i = 0; i < strlen(buf); i++) {
        if (buf[i] != '\n' && buf[i] != '\r' && buf[i] != '\0')
            buf[i] ^= 0xFF;
    }
    size_t len = strlen(buf);
    if (len < 1) len = 1;
    if (buf[len - 1] == '\n') buf[len - 1] = '\0';
    return ret;
}
```

- **Umfang Original-Skript:** 40.440 B, 1.979 Zeilen, **94 Tags** (`<START>`, 86× `<TAG...>`, `<SIEG>`, `<ENDE>`, 5× Passwort-Tags).
- **Kommentare:** `//` bis Zeilenende (von `scr_trim_line` @ `0x00423708` entfernt).
- **Trimmung:** Führende `<`, `' '`, `'\t'` und nachfolgende `>`, `' '`, `'\t'`, `'\r'`, `'\n'` werden entfernt.

### 3.2 Vollständige Befehls- & Direktivenreferenz (`Kampagne.exe` @ `0x004238C1..0x00424BDF`)

| Befehl / Direktive | Häufigkeit im Original | Rückgabe | Funktion / Semantik |
|---|---|---|---|
| `<START>`, `<TAG...>`, `<SIEG>`, `<ENDE>` | 94× | — | Abschnitts-/Sprungmarken; jedes Label enthält `<ENTER>` |
| `<SARDASIL>`, `<MERGURIN>`, `<ELIANHAY>`, `<MITHRIL>`, `<GANDALON>` | 5× | — | **Passwort-Einsprungmarken** (IDs `0x3E8..0x3EC` = `1000..1004`), setzen Startarmee & Karte |
| `<ENTER>` | 94× | — | Trennt Vorbereitungsblock (z. B. `KARTE`, `UNIT`, `DING`) vom Ausführungsblock |
| `KAMPAGNE` / `KAMPAGNE NOT` | 63× | `6` / `8` | Markiert nächste Schlacht als Kampagnen- bzw. Nicht-Kampagnen-Schlacht |
| `HEX <file.dhx>` | 59× | `1` | Startet `dw1.exe Kampagne` mit Hex-Level `<file.dhx>` |
| `ISO <file.12j>` | 18× | `2` | Startet `isog.exe Kampagne` mit isometrischem Kerker `<file.12j>` |
| `TAGEBUCH` | 8× | `7` | Öffnet Tagebuch-Zwischensequenz |
| `HIGHSCORE` | 2× | `17` (`0x11`) | Zeigt/speichert Kampagnen-Highscore (`highscore.000`) |
| `QUIT` | 2× | `-4` | Beendet Kampagne regulär |
| `GAMEOVER` | 1× | `12` (`0x0C`) | Game-Over-Bildschirm |
| `PLAY <id>` | 26× | `0x32..0x41` | Spielt Smacker-Szene/Dialog (`16` feste IDs, siehe 3.3) |
| `FRAGE <1..7>` | 18× | `0x47..0x4D` | Entscheidungsfrage im Dialog; setzt Auswahl `0xAD0738` |
| `PASSWORD <1..5>` | 5× | `0x51..0x55` | Zeigt Passwort-Freischaltung (Akt 2–6) |
| `LEIGRE <0\|1>` | 2× | `-2` | Setzt Story-Flag `0xAD0F70` (Leigre verteidigt?) |
| `SWITCH LEIGRE\|DIFFICULTY` | 4× | `-2` | Kopiert `0xAD0F70` bzw. `0xAD0F78` nach `0xAD0738` für nachfolgende `CASE`-Zeilen |
| `CASE <0\|1\|2>: <ziel>` | 185× | `-1` (bei Match) | Bedingter Sprung bei `0xAD0738 == n` (`START`/`ENDE`/`SIEG`/Passwort-Tags/`TAG<n><a>`) |
| `GOTO [+] <ziel>` | 92× | `-1` / `-3` | Unbedingter Sprung (`+` gibt `-3` zurück) |
| `DING <anz>,<"NAME"\|id>` | 76× | `-2` | Fügt `anz` Exemplare des Items (`0x0045B910`, 29 Einträge) in den Pool `0xAD09F0[100]` ein |
| `UNIT <d0>,<d1>,<d2>,"<Name>"` | 337× | `-2` | Fügt Einheit je nach Schwierigkeit (`0xAD0F74` bei `<START>`, sonst `0xAD0F78`) via `load_einheit` hinzu |
| `KARTE CLEAR` | — | `-2` | Setzt `map_point_count` (`0xAD0BA4`) auf `0` |
| `KARTE STATUS <1..6>` | — | `-2` | Setzt Karten-Status `0xAD0F2C = n - 1` (Clamp `0..5`) |
| `KARTE UPDATE` | — | `-2` | Wandelt Punkte mit Status `1→3`, `2→4` um (erledigte Wegpunkte) |
| `KARTE <st>,<x>,<y>` | 288× ges. | `-2` | Fügt Wegpunkt hinzu (max. `100` = `0x64`) |
| `TAGESBEFEHL <id>` | 71× | `-2` | Lädt `tb_<id>_1` aus der `kam_lib`-Datenbank |
| `RESET` | 5× | `-2` | Nullt Armee-Arrays + `0xAD09E8` (`0x694` B), restauriert `0xAD0F78 = DW_NACHSCHUB` |
| `ISTHAK <n1>,<n2>,...` | 52× | `-2` | Setzt `DWORD PTR [0xAD0F78 + n*4] = 1` (**Bug `[K3]`!**) |

### 3.3 `PLAY`-Szenen-IDs (`0x00423A65..0x00423CBE`) & Item-Tabelle (`0x0045B910`, Stride `0x18`)

**16 `PLAY`-IDs:** `0x32` `KAISER-ELKAR`, `0x33` `BARANOR`, `0x34` `ELKAR-ANIM`, `0x35` `KAISER-BERLAK`, `0x36` `SELAGETH-BERLAK`, `0x37` `BERLAK-ANIM`, `0x38` `KAISER-HARRANE`, `0x39` `HARRANE-ANIM`, `0x3A` `KAISER-SARRAD`, `0x3B` `SARRAD-ANIM`, `0x3C` `KAISER-NORDAG`, `0x3D` `NORDAG-ANIM`, `0x3E` `EISRIESE`, `0x3F` `KAISER-XERIBODAI`, `0x40` `SELAGETH-XERIBODAI`, `0x41` `XERIBODAI-ANIM`.

**29 `DING`-Items (Auszug wichtiger IDs, vollständig extrahiert aus `0x0045B910`):**
`0x01` `ARTORS_AXT`, `0x02` `MUT_BANNER`, `0x03` `BERSERKER`, `0x04` `MAGIEPFEILE`, `0x05` `BEHENDE`, `0x06` `RASER_BANNER`, `0x07` `DRACHEN_BANNER`, `0x08` `GODFREN`, `0x09` `FURCHT_SCHWERT`, `0x0A` `SIEG_BANNER`, `0x0B` `BETOER_BANNER`, `0x0C` `FROSTBRINGER`, `0x0D` `BLAUES_AMULETT`, `0x0E` `MELGUR_AMULETT`, `0x0F` `SCHIK_GEM1`, `0x10` `RAHGAIS_STIMME`, `0x2C` `ORDEN`, `0x33` `DARRAKS_RING`, `0x34` `GADANORS_STAB`, `0x35` `HEILTRANK`, `0x36` `HORN_ZERSTOER`, `0x37` `REIF_DER_VER`, `0x38` `SPIEGELBILD1`, `0x39` `FLAMMENRING`, `0x3A` `PERGAMANT_SCH` *(sic!)*, `0x3B` `ALGRIMS_RING`, `0x3C` `STARKTRANK1`, `0x3D` `EISIGERSPEER`, `0x3E` `ZEIT_RING`.

### 3.4 Auffälligkeiten direkt in `Script\kampagne.scr`

- **Zeilen 1659 & 1679:** `GOTO TAG 133a` (Tippfehler mit Leerzeichen nach `TAG`; funktioniert nur zufällig, weil `atoi(" 133a")` führende Leerzeichen überspringt und der letzte Buchstabe `'a'` genommen wird).
- **Verwaiste Labels:** `<TAG34d>` und `<TAG66a>` sind definiert, aber nirgends referenziert (Überbleibsel aus dem Schnitt; in `<TAG31a>` ist `// CASE 1: TAG34d` auskommentiert).
- **20× exakt 40-Zeichen-Einheitennamen** (`"Novizen vom Orden des Reinigenden Lichts"`, `"Krieger vom Orden des Reinigenden Lichts"`) — triggern direkt Parser-Bug **`[K4]`**!

---

## 4. `Kampagne.exe` — Kernfunktionen & Kampagnen-Datenstruktur

### 4.1 Funktionskarte (`Kampagne.exe`)

| VA-Bereich | Rekonstruierter Name | Aufgabe |
|---|---|---|
| `0x00401680..0x0040179C` | `load_ein_wrap` | Initialisiert `DW_STATE` (`0x4C8D00`), lädt `savegame.000`, kopiert `0x694`-B-Header nach `0xAD09E8` |
| `0x0040179D..0x0040186C` | `save_ein_wrap` | Allokiert `0x694` B auf `hHeap`, kopiert `0xAD09E8`, speichert `savegame.000` (**Leak `[K2]`!**) |
| `0x00401949..0x00401B00` | `add_unit_from_db` | Lädt `<DW_BIN_PATH>lsdll.dll`, ruft `load_einheit` auf `ein.key` / `ein.dat` |
| `0x00401B01..0x00401D7C` | `kampa_lsdll_call` | Wrapper für `load_kampa`, `save_kampa`, `load_ein`, `save_ein` |
| `0x0040BB2E..0x0040BC10` | `reg_get_dword` | Liest DWORD aus `HKLM\...\Demonworld` (mit `KEY_ALL_ACCESS`!) |
| `0x0040C24E..0x0040C68F` | `launch_dw1_battle` | Prüft `savegame.000`, setzt `DW_KAMPA` / `DW_HEX_LEVEL`, startet `dw1.exe Kampagne`, liest ExitCode & lädt `savegame.000` zurück |
| `0x0040C690..0x0040CC5B` | `launch_isog_battle` | Schreibt `isog.cfg` (4 Zeilen inkl. `FULL\n`, `8BIT\n`), startet `isog.exe Kampagne`, liest ExitCode & lädt `savegame.000` zurück |
| `0x0040CC5C..0x0040D0CB` | `launch_dw1_loadgame` | Startet `dw1.exe loadgame:<datei>` |
| `0x0040D20E..0x0040D77F` | `init_registry_and_ipc` | Schreibt bei Erststart alle 8 Registry-Pfade als `"c:\"`; erzeugt Shared-Memory-Mapping via `tmpnam(NULL)` (`0x0040D733`) |
| `0x0040F114..0x0040F1F5` | `scr_fgets` | XOR-`0xFF`-Zeilenleser |
| `0x0040F1F6..0x0040F3A6` | `save_highscore` | Schreibt 10 Einträge XOR-`0xFF`-kodiert nach `highscore.000` |
| `0x0040F9E2..0x0040FE2E` | `scan_campaign_saves` | Füllt Slot-Liste mit `NEU.KAM` + `*.kam` (`FindFirstFileA`) |
| `0x00423708..0x004238C0` | `scr_trim_line` | Strippt Kommentare `//`, `<`, `>`, Whitespace |
| `0x004238C1..0x00424BDF` | `scr_exec_line` | Vollständiger Skript-Interpreter (Abschnitt 3.2) |
| `0x00424BE0..0x0042501C` | `scr_open` / `scr_seek_tag` / `scr_step` | Öffnet `script\kampagne.scr`, springt zu `<TAG>`/`<ENTER>`/`HEX`/`ISO` |
| `0x0042E750..0x0042E83D` | `add_item` / `compact_items` | Verwaltung des 100-Slot-Item-Pools `0xAD09F0[100]` |
| `0x004393CE..0x004394AA` | `save_restore_sys_pal` | Speichert/lädt 76 B Systempalette nach/von `c:\dw.pal` |

### 4.2 Kampagnen-Zustandsblock (`0x00AD09E8`, genau `0x694` = 1.684 Bytes)

Wird in `savegame.000` und `*.kam` 1:1 mitgespeichert:

| Offset | VA | Typ | Feld |
|---|---|---|---|
| `+0x000` | `0xAD09E8` | `int32_t` | `current_tag_num` (numerischer Teil des aktuellen `<TAG>`) |
| `+0x004` | `0xAD09EC` | `char` | `current_tag_sub` (Buchstabensuffix `'a'..'z'`, gepaddet auf 4 B) |
| `+0x008` | `0xAD09F0` | `int32_t[100]` | **Item-Pool** (400 B, `DING`-Items; `0` = leer) |
| `+0x1BC` | `0xAD0BA4` | `int32_t` | `map_point_count` (`0..100`) |
| `+0x1C0` | `0xAD0BA8` | `uint8_t[100]` | `map_point_status[100]` (`1`/`2` aktiv, `3`/`4` erledigt nach `KARTE UPDATE`) |
| `+0x224` | `0xAD0C0C` | `int32_t[100]` | `map_point_y[100]` |
| `+0x3B4` | `0xAD0D9C` | `int32_t[100]` | `map_point_x[100]` |
| `+0x544` | `0xAD0F2C` | `int32_t` | `map_status` (`0..5`, aus `KARTE STATUS 1..6`) |
| `+0x588` | `0xAD0F70` | `int32_t` | `leigre_flag` (`0`/`1`, aus `LEIGRE`) |
| `+0x58C` | `0xAD0F74` | `int32_t` | `startarmee_difficulty` (`DW_STARTARMEE`, `0..2`) |
| `+0x590` | `0xAD0F78` | `int32_t` | `nachschub_difficulty` (`DW_NACHSCHUB`, `0..2`) **UND `isthak_flags[0]`!** |
| `+0x594` | `0xAD0F7C` | `int32_t[...]` | `isthak_flags[1..]` (geschrieben von `ISTHAK`) |
| `+0x690` | `0xAD1078` | `int32_t` | `campaign_score` (`DW_KAMPA`) |

### 4.3 Die 5 echten Kampagnen-Passwörter (`0x0045A96C..0x0045A998`)

| Akt / Befehl | Passwort | Interne Tag-ID |
|---|---|---|
| Nach `PASSWORD 1` (Akt 2) | `SARDASIL` | `0x3E8` (`1000`) |
| Nach `PASSWORD 2` (Akt 3) | `MERGURIN` | `0x3E9` (`1001`) |
| Nach `PASSWORD 3` (Akt 4) | `ELIANHAY` | `0x3EA` (`1002`) |
| Nach `PASSWORD 4` (Akt 5) | `MITHRIL` | `0x3EB` (`1003`) |
| Nach `PASSWORD 5` (Akt 6) | `GANDALON` | `0x3EC` (`1004`) |

---

## 5. `Isog.exe` — Rolle, Schnittstelle & Kernfunktionen

`Isog.exe` ist ein eigenständiges, aus derselben Ikarion-Codebasis abgeleitetes Taktik-Modul für **isometrische Innenraum-/Kerkermissionen** (z. B. `elkar.12j`, `harrane.12j`, `2.12`).

| VA-Bereich | Aufgabe |
|---|---|
| `0x00403076..0x004030C2` | Sucht Fenster `DW_HEX`/`HEX_BATTLE`, `DW_ISO`/`ISO_BATTLE`, `DW_KAMP`/`KAMP_BATTLE` |
| `0x00407210..0x004072B0` | Lädt Hintergrundmusik `kerker.adp` aus `DW_HEX_LEVEL_PATH` (132-KB-Stack-Puffer) |
| `0x00408535..0x004085C9` | `path_join(dir, file)` (sicherer Backslash-Join) |
| `0x00408AD0..0x00408DAF` | Lädt `ISO_LIB`-Pfade (`g12`/`e12`/`m12`/`o12`/`add`/`snd` `.key`/`.dat`), `DW_HEX_LEVEL`, `DW_SAVEGAME_PATH`, `DW_ANIISO`, `DW_AUFISO`, `DW_FX`, `DW_MUSIK`, `DW_SPRACH` |
| `0x00409BC0..0x0040A23F` | Dynamischer `lsdll.dll`-Dispatcher (`0x32CB` `load_gam`, `0x32CA` `save_gam`, `0` `save_ein`, `1` `load_ein`, `2` `load_add_ein`, inkl. Spezialfall `"Dar Kilmor"` @ `0x0040A06B`) |
| `0x0040A50B..0x0040A5A4` | Kopiert `savegame.000` → `temp.iso` für `elkar.12j` & `harrane.12j` |
| `0x0041ABD6..0x0041AF9C` | `WinMain`: parst `Kampagne` / `Kampagne1`, lädt `isog.cfg`, startet `0x41E4BB`, beendet mit ExitCode `2` (Sieg) oder `1` (Niederlage) |
| `0x0041E4BB..0x0041E5C0` | Initialisiert Iso-Kampagnenkarte; Sonderfall `"2.12"` lädt aus `temp.iso` statt `savegame.000` |
| `0x0042E258..0x0042E300` | Speichert/lädt 76-B-Systempalette nach/von `c:\dw.pal` |
| `0x0042EE43..0x0042EEEE` | Fehler-Logger — schreibt copy-pasted nach **`kampagne.err`** |

---

## 6. Priorisiertes Bug-Register

### 6.1 Save/Load-Bugs in `dw1.exe` (`[SL1..]`)

| ID | Schwere | VA in `dw1.exe` | Original-Bytes / Stelle | Ursache & Auswirkung | Fix-Vorschlag |
|---|---|---|---|---|---|
| **`[SL1]`** | **Kritisch** | `0x0044C045..0x0044C2CA` | `HeapFree`-Block (7 statt 9 Puffer) | Bei `load_gam` mit geänderter Kartengröße werden `hazard_map` (`0x56C61C`) und `fog_map` (`0x5EF860`) **nicht freigegeben, nicht reallokiert und nicht genullt** → **Heap-Buffer-Overflow** beim Laden einer größeren Karte (sowie Memory Leak & stale Gefahren/Nebel). | Beide Puffer analog zu den übrigen 7 mit `HeapFree` + `HeapAlloc(map_tiles)` reallokieren und mit `0` initialisieren. |
| **`[SL2]`** | **Hoch** | `0x00401B7D..0x00401D4D` | `e8 ae 99 0c 00 ... 83 bd ec fb ff ff 00` | `update_highscore_file` öffnet `c:\hi.t` (`"wt"`) in `[ebp-0x410]`, prüft aber nur `[ebp-0x414]` (Lesedatei) → **NULL-Pointer-Dereferenz/Crash** in `fputs(buf, NULL)`, wenn `c:\hi.t` nicht schreibbar ist. | Pfad auf `<DW_SAVEGAME_PATH>hi.t` umleiten (bereits via `TempUndHighscorePfadeKorrigieren` teilweise adressiert) und `[ebp-0x410] != NULL` prüfen. |
| **`[SL3]`** | **Hoch** | `0x0044F2F0..0x0045061C` | 4× `HeapAlloc`, 0× `HeapFree` | `compact_player_army_for_campaign` allokiert 4 temporäre Puffer (`StaticUnit`, `DynamicUnit`, `UnitMod`, `Element`) und gibt **keinen einzigen** frei → ~500 KB–1 MB Memory Leak pro beendeter Kampagnenschlacht. | Am Funktionsende (`0x00450615`) alle 4 Puffer per `HeapFree` freigeben. |
| **`[SL4]`** | Mittel | `0x0044CC93`, `0x0044CEE8` | `pack` `0x5FBDFC` vs `unpack` | `pack_state_descriptor` packt `(0x4F9970 << 16) \| 0x4F97F4` in `0x5FBDFC`, `unpack_state_descriptor` stellt aber **nur die oberen 16 Bit** (`0x4F9970`) wieder her; `0x4F97F4` geht still verloren. | Falls gewünscht, `0x4F97F4 = 0x5FBDFC & 0xFFFF` beim Entpacken wiederherstellen (nach Prüfung, ob `0x4F97F4` nicht bewusst konstant bleibt). |
| **`[SL5]`** | Mittel | `0x0044C9BD..0x0044C9CF` | `8b 85 dc fe ff ff 89 85 b4 fe ff ff` | MP-Retry-Zähler `[ebp-0x124]` wird nur im `load_gam`-Zweig (`0x0044BDDD`) auf `0` gesetzt, in allen anderen Modi (`save_gam`, `save_ein`, `load_ein`, etc.) liest die Schleife **uninitialisierten Stack-Müll**. | `[ebp-0x124] = 0` im Funktionsprolog (`0x0044B856`) initialisieren. |
| **`[SL6]`** | Mittel | `0x0044C580..0x0044C5F1` | `or eax, 0x80000000` (7×) | Alle 7 gepackten Savegame-Globals stehlen Bit 31 als Präsenz-Marker; negative Werte oder Bit-31-Flags in `0x4F9764`/`0x4F97F8` werden verfälscht (nur `0x4F9CC4 == -1` hat einen Sonderfall). | Sauberes Format-Extension-Feld statt Bit-31-Tagging (nur bei neuem Save-Format sinnvoll). |
| **`[SL7]`** | Mittel | `0x00450932..0x004509E7` | `uncompress` vor NULL-Check | `load_zlib_packed_chunk` prüft `if (uncomp_buf == NULL)` **erst nach** dem Aufruf von `uncompress(uncomp_buf, ...)`; bei zlib-Fehler werden `comp_buf` und `uncomp_buf` geleakt. | NULL-Check vor `uncompress` ziehen und beide Puffer im Fehlerpfad freigeben. |
| **`[SL8]`** | Niedrig | `0x0044BAD5`, `0x0049137C..0x004914C5`, `0x0045139F..0x00451514` | `LoadLibraryA`, `strstr`, `RegCreateKeyExA(KEY_ALL_ACCESS)` | (a) Hardcodierter Dev-Pfad `d:\msdev\projekte\demonworld\lsdll\debug\lsdll.dll`. (b) `LOADGAME:` erkennt `.hot`/`.net`/`.kpd` via `strstr()` statt Endungsvergleich → Ordnernamen mit `.net` setzen MP-Modus! (c) Unbegrenztes `strcat` in `0x5CAD40+0xC00`. (d) `reg_get_dword`/`reg_get_str` öffnen HKLM mit `KEY_ALL_ACCESS` (`0xF003F`). | `d:\msdev\...` entfernen, Suffix-Prüfung mit `_stricmp`, `strncat`, `RegOpenKeyExA(KEY_READ)` für Lesezugriffe. |

### 6.2 `Kampagne.exe`-Bugs (`[K1..]`)

| ID | Schwere | VA in `Kampagne.exe` | Original-Bytes / Stelle | Ursache & Auswirkung | Fix-Vorschlag |
|---|---|---|---|---|---|
| **`[K1]`** | **Kritisch** | `0x0040D733` + `0x0040D746..0x0040D77A` | `A1 BC 13 AD 00` *(bekannter Fix → `C6 00 5F 90 90`)*; `FF 15 4C 36 00 01 ... FF 15 50 36 00 01` | `tmpnam(NULL)` liefert unter Win10/11 einen Namen mit führendem `\`, sodass `CreateFileMappingA` fehlschlägt → `MapViewOfFile(NULL)` → `memset(NULL, 0xFF, 1000)` → Crash. Auch nach dem `tmpnam`-Patch fehlt **jeglicher NULL-Check** für `CreateFileMappingA` und `MapViewOfFile`. | Bestehenden `tmpnam`-Patch behalten + NULL-Checks vor `memset` ergänzen. |
| **`[K2]`** | **Hoch** | `0x004017B3..0x0040186C` | `a1 34 8a 45 00 50 6a 08 a1 04 a2 4c 00 50 ff 15 ac 36 00 01` | `save_ein_wrap` allokiert bei jedem Speichern vor einer Schlacht `0x694` (1.684 B) per `HeapAlloc` und gibt den Block **nie** per `HeapFree` frei. | `HeapFree(hHeap, 0, ptr)` nach `0x00401842` einfügen. |
| **`[K3]`** | **Hoch** | `0x00424B74` | `c7 04 85 78 0f ad 00 01 00 00 00` | `ISTHAK n1,n2,...` schreibt ohne jede Bereichsprüfung `*(int*)(0xAD0F78 + n * 4) = 1`. Index `0` **überschreibt `g_difficulty` (`0xAD0F78`)**; Indizes außerhalb `1..63` korrumpieren beliebige angrenzende Globals. | `if (n >= 1 && n < max_isthak)` prüfen (und `isthak`-Array von `0xAD0F78` trennen). |
| **`[K4]`** | **Hoch** | `0x00424642..0x004246CC` | Schleife `0..39` (`< 0x28`) ohne `buf[40] = '\0'` | `UNIT`-Parser kopiert max. 40 Zeichen in `[ebp-0xF8]`. Für die **20× exakt 40 Zeichen langen** Namen `"Novizen vom Orden des Reinigenden Lichts"` und `"Krieger vom Orden des Reinigenden Lichts"` wird **kein NUL-Terminator geschrieben** → liest uninitialisiertes `[ebp-0xD0]` (Zufallsbytes) als Teil des Einheitennamens! | Buffer auf 41+ B erweitern und nach Schleifenende explizit `buf[i] = '\0'` setzen. |
| **`[K5]`** | **Hoch** | `0x0042E7A4..0x0042E7FA` | `compact_items`-Schleife | Verschiebt nicht-leere Slots in `items[0..99]` nach links, **nullt aber die frei werdenden Rest-Slots `items[j..99]` nicht** → entfernte/benutzte Items können als Geister-Kopien wieder auftauchen! | Nach der Schleife `for (; j < 100; j++) items[j] = 0;` anhängen. |
| **`[K6]`** | **Hoch** | `0x00423795..0x004238AE` | `dec eax; mov [ebp-4], ax` | Wenn `scr_trim_line` eine 2-Zeichen-Kommentarzeile (`"//"`) auf Länge `0` kürzt, wird `len - 1 = 0xFFFF` → **64-KB-Out-of-Bounds-Read/-Write** ab `0xFC5F80 + 0xFFFF`. | Vor der Rückwärts-Trim-Schleife `if (len == 0) return;` prüfen. |
| **`[K7]`** | Mittel | `0x0042492A..0x00424995` | `68 20 be 45 00 68 80 5f fc 00 e8 27 92 01 00 83 c4 08 40` | `KARTE x,y,z` übergibt `strchr(line, ',') + 1` **ohne NULL-Check** an `scr_trim_line`. Fehlende Kommas verschieben ab Adresse `1` und parsen Müll. | Rückgabewert von `strchr` vor `+1` auf `!= NULL` prüfen. |
| **`[K8]`** | Mittel | `0x0040CC72..0x0040CCA6` | `strcat` in `[ebp-0x164]` (`0x108` B) | `launch_dw1_loadgame` verkettet `DW_BIN_PATH + "dw1.exe loadgame:" + dateiname` ohne Längenprüfung in einen 264-B-Stackpuffer (überläuft direkt in `STARTUPINFOA` bei `[ebp-0x5C]`). | `snprintf` mit Buffergröße `0x108` verwenden. |
| **`[K9]`** | Mittel | `0x0040BB2E..0x0040BB95`, `0x0040C487`, `0x0040CA53` | `KEY_ALL_ACCESS` (`0xF003F`); stiller `CreateProcessA`-Fehler | (a) Alle Registry-Lesezugriffe öffnen HKLM mit `KEY_ALL_ACCESS` → fehlschlagend ohne Adminrechte unter Win10/11. (b) Schlägt `CreateProcessA` fehl (`dw1.exe`/`isog.exe`), wird `GetLastError()` ignoriert und still `g_result = 0` (Niederlage!) gesetzt. | `RegOpenKeyExA(KEY_READ)` für Reads; `MessageBoxA` bei fehlgeschlagenem `CreateProcessA`. |
| **`[K10]`** | Niedrig | `0x00438F62`, `0x004393DE`, `0x00439471` | `EnumDisplaySettingsA` *(bereits gepatcht)*, `c:\dw.pal` | (a) Win11 *"Kein Modus Verfügbar"* (bereits auf `mov eax,1; ret` gepatcht). (b) Hartcodiertes `c:\dw.pal` schlägt ohne Adminrechte still fehl. (c) `Script\kampagne.scr` L1659/1679: `GOTO TAG 133a` (Tippfehler). | `c:\dw.pal` nach `%TEMP%` bzw. App-Ordner umleiten; Tippfehler in modernisiertem Skript korrigieren. |

### 6.3 `Isog.exe`-Bugs (`[I1..]`)

| ID | Schwere | VA in `Isog.exe` | Original-Bytes / Stelle | Ursache & Auswirkung | Fix-Vorschlag |
|---|---|---|---|---|---|
| **`[I1]`** | **Hoch** | `0x0040A563..0x0040A577` | `6a 5c 8d 85 20 f2 ff ff 50 e8 4e b6 02 00 83 c4 08 40 50 e8 74` | Bei `elkar.12j` / `harrane.12j` fehlt im Gegensatz zu `0x0041E4E4` der NULL-Check nach `strrchr(path, '\\')`: ohne Backslash wird `strcpy((char*)1, "temp.iso")` ausgeführt → **sofortiger Crash (0xC0000005 @ `0x1`)**! | `if (p != NULL) strcpy(p + 1, "temp.iso");` (wie in `0x0041E4EC`). |
| **`[I2]`** | Mittel | `0x00409C1D`, `0x00409C3B` | `LoadLibraryA("d:\\msdev\\...")` / `("s:\\msdev\\...")` | Zwei hartcodierte Entwickler-Laufwerkspfade (`D:\`, `S:\`) vor dem eigentlichen `"lsdll.dll"`-Aufruf (unnötige I/O-Wartezeiten bei nicht verbundenen Netzlaufwerken). | Direkt `<DW_BIN_PATH>lsdll.dll` laden. |
| **`[I3]`** | Mittel | `0x0040880C`, `0x0041F4EF..0x0041F507` (14 Stellen) | `RegCreateKeyExA(..., 0xF003F, ...)` | Alle Registry-Lesezugriffe öffnen `HKLM\...\Demonworld` mit `KEY_ALL_ACCESS` (`0xF003F`) → scheitern unter Win10/11 ohne Schreibrechte. | Für Lesezugriffe `RegOpenKeyExA(KEY_READ)` verwenden. |
| **`[I4]`** | Mittel | `0x00408C12..0x00408C8C` | `RegQueryValueExA` + `lstrcatA` | Rückgabewerte von `RegQueryValueExA` werden ignoriert und `DW_SAVEGAME_PATH` / `DW_HEX_LEVEL_PATH` ohne Trailing-Backslash-Prüfung mit `lstrcatA` verkettet. | Rückgabewerte prüfen und `path_join` (`0x00408535`) nutzen. |
| **`[I5]`** | Niedrig | `0x0042DDEE`, `0x0042E26B`, `0x0042EE48`, `0x00474354..0x0047F7C8` | `EnumDisplaySettingsA` *(gepatcht)*, `c:\dw.pal`, `kampagne.err`, `C:\WINDOWS\TEMP\lnk*` | (a) Win11-Display-Bug (bereits auf `mov eax,1; ret` gepatcht). (b) Hartcodiertes `c:\dw.pal`. (c) Copy-Paste-Logdateiname `kampagne.err`. (d) >20 unbereinigte Linker-Temp-String-Reste in `.data` (analog auch in `dw1.exe` `0x00536CE0..0x00543BA0`). | `c:\dw.pal` umleiten, Logdatei auf `isog.err` umbenennen (kosmetisch). |

---

## 7. Priorisierung für eine spätere Reborn-Implementierung

1. **Sofort-Stabilität (höchste Wirkung):** `[K1]` (NULL-Check nach `CreateFileMappingA`/`MapViewOfFile`), `[SL1]` (`hazard_map`/`fog_map`-Reallokation), `[SL2]` (`c:\hi.t` NULL-Check), `[I1]` (`strrchr` NULL-Check in `Isog.exe`).
2. **Kampagnen-Korrektheit (Gameplay-relevante Bugs):** `[K4]` (40-Zeichen-NUL-Terminator für beide Orden-Einheiten!), `[K5]` (Item-Duplizierung in `compact_items`), `[K3]` (`ISTHAK`-Bounds-Check / Trennung von `g_difficulty`), `[SL3]` & `[K2]` (Heap-Leaks nach jeder Schlacht).
3. **Win10/11-Portabilität ohne Adminrechte:** `[SL8]`, `[K9]`, `[I3]` (`KEY_READ` statt `KEY_ALL_ACCESS` in allen drei EXEs + verbleibende `c:\dw.pal`/`c:\temp.000`).
