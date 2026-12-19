# Demonworld 1 (v1.31) — Full-REA 08: `Kampagne.exe` (Kampagnen-Hub, Verwaltung, Skript-Engine, Medien & Audit)

> **Ziel-Binary:** `Kampagne.exe` (PE32 i386, MSVC 4.20 **Debug-Build** mit Inkrementallink-Thunk-Tabelle `ILT` @ `0x00401000..0x0040167F`, CRT-Debug-Heap `dbgheap.c` & Assert-Strings, ImageBase `0x00400000`, Dateigröße `1.753.600 B`, Timestamp `0x348D683D` = 1997-12-09 15:48:13 UTC, EntryPoint `0x0043DBA0`, SizeOfImage `0x00CE9000`, Subsystem `2` / Win32 GUI).  
> **Aufbau auf Kapitel 04:** Dieses Kapitel vertieft und ergänzt [04_campaign_saveload_exes.md](04_campaign_saveload_exes.md) zu einer vollständigen **Full-REA** von `Kampagne.exe` — einschließlich aller Dispatch-Tabellen, Speicher-/Struct-Layouts, des 17-Einheiten-Rekrutierungskatalogs mit 3×3-Punkte-Pool, aller 16 Smacker-Szenen, des vollständigen Prozess-Round-Trips und der Verifikation/Erweiterung des Bug-Registers (`[K1..K10]` inkl. Korrektur **`[K5]`** & Präzisierung **`[K7]`**, sowie Neu-Funde **`[K11..K17]`**).  
> **Calling Convention:** Durchgängig `__cdecl` (Standard-MSVC-4.20-Frame-Prolog), Win32-Callbacks (`WinMain`, `WndProc`) `__stdcall`.

---

## 1. PE-Übersicht, Imports, Architektur & Hauptschleife

### 1.1 PE-Sektionen & Build-Eigenschaften

| Sektion | VA | VSize | Raw Offset | RSize | Chars | Inhalt / Besonderheit |
|---|---|---|---|---|---|---|
| `.text` | `0x00401000` | `0x00054636` | `0x000400` | `0x054800` | `0x60000020` | `ILT`-Thunks (`0x401000..0x40167F`), App-Code (`0x401680..0x433BBF`), Audio/DDraw/Smack-Lib (`0x433BC0..0x4394EF`), MSVC-4.20-Debug-CRT (`0x4394F0..0x455635`) |
| `.rdata` | `0x00456000` | `0x00001618` | `0x054C00` | `0x001800` | `0x40000040` | Read-only-Tabellen, Debug-/RTTI-Reste |
| `.data` | `0x00458000` | `0x00BAAA98` | `0x056400` | `0x070E00` | `0xC0000040` | Initialisierte Kataloge/Strings (`0x458000..0x4C8DFF`) + **~12,2 MB BSS** (u. a. `DW_STATE`, `wabel.fad` 6,1 MB, `TAGEBUCH.FAD` 2,6 MB, 640-KB-Blend-LUT `0xD51530`) |
| `.idata` | `0x01003000` | `0x00001732` | `0x0C7200` | `0x001800` | `0xC0000040` | Import-Tabellen (7 DLLs) |
| `.rsrc` | `0x01005000` | `0x000D3BB3` | `0x0C8A00` | `0x0D3C00` | `0x40000040` | Icons, Bitmaps, Dialoge, Versionsressourcen |
| `.reloc` | `0x010D9000` | `0x0000F642` | `0x19C600` | `0x00F800` | `0x42000040` | Relokationen |

- **Debug-Build-Merkmale:** `0x00401000..0x0040167F` enthält die MSVC-Inkrementallink-Sprungtabelle (`E9 rel32` für funktionsübergreifende Aufrufe). Ab `0x00439790` liegt der vollständige Debug-CRT-Code (`sprintf.c`, `dbgheap.c`, `fclose.c`, `fopen.c`, `fseek.c`, `ftell.c`, `fgets.c`, `tmpfile.c`, `rewind.c`, `output.c`, `dbgrpt.c`).
- **Bereits gepatchte Stellen in der vorliegenden Binary (vs. Backup-Binary):**
  - `0x0040D733` (`tmpnam`-Pfad-Fix): Original `A1 BC 13 AD 00` → gepatcht **`C6 00 5F 90 90`** (`mov byte [eax], '_'; nop; nop`).
  - `0x00438F62` (`EnumDisplaySettingsA`-Prüfung): bereits in Backup- und aktiver Binary **`B8 01 00 00 00 C3 90 90 90`** (`mov eax, 1; ret`).

### 1.2 Importierte DLLs & Proxy-DLL-Empfehlung

| DLL | Imports | IAT-Basis | Rolle / Bewertung als Runtime-Proxy für `Kampagne.exe` |
|---|---|---|---|
| `KERNEL32.dll` | 97 | `0x01003604` | Win32-Basis (System-DLL, nicht als App-Proxy geeignet) |
| `USER32.dll` | 38 | `0x01003800` | Fenster, Timer, Messages (System-DLL) |
| `GDI32.dll` | 18 | `0x01003584` | Fonts, Palette, `DrawTextA`, `TextOutA` (System-DLL) |
| `ADVAPI32.dll` | 4 | `0x01003518` | Registry (`RegCreateKeyExA`, `RegQueryValueExA`, `RegSetValueExA`, `RegCloseKey`) |
| `DDRAW.dll` | 1 | `0x01003554` | `DirectDrawCreate` — **bereits belegt** durch `cnc-ddraw` (`ddraw.dll`) |
| `WINMM.dll` | 12 | `0x010038E0` | `waveOut*` (6) & ungenutztes `waveIn*` (6) — **bereits belegt** durch den OGG-Musik-Wrapper |
| **`smackw32.DLL`** | **7** | **`0x01003944`** | **Optimaler Proxy-DLL-Kandidat** (s. u.) |

> [!TIP]
> **Empfohlene Runtime-Proxy-DLL für `Kampagne.exe`:** **`smackw32.DLL`**!  
> 1. **Exklusiv:** Weder `dw1.exe` noch `Isog.exe` importieren `smackw32.DLL` (beide nutzen nur `KERNEL32`, `USER32`, `GDI32`, `ADVAPI32`, `WINMM`, `DDRAW`, sowie `dw1.exe` zusätzlich `DPLAYX`, `COMCTL32`, `zlib`).  
> 2. **Frühes Laden:** Da `smackw32.DLL` statisch importiert wird, läuft `DllMain` **vor** `WinMain` (`0x0041374E`) und **vor** `init_registry_and_ipc` (`0x0040D162`) — ideal für Inline-Patches gegen `[K1]..[K17]`, Registry-Umleitung und Logging.  
> 3. **Minimaler Export-Aufwand:** Die Original-`SMACKW32.DLL` exportiert 39 Symbole (`base = 1`, `#1..#39`); `Kampagne.exe` importiert ausschließlich **7 Ordinals**:
>    - `#14` `_SmackOpen@12` (`0x01003950`)
>    - `#18` `_SmackClose@4` (`0x0100394C`)
>    - `#19` `_SmackDoFrame@4` (`0x01003958`)
>    - `#21` `_SmackNextFrame@4` (`0x01003944`)
>    - `#23` `_SmackToBuffer@28` (`0x01003954`)
>    - `#25` `_SmackColorRemap@16` (`0x01003948`)
>    - `#32` `_SmackWait@4` (`0x0100395C`)  
>    *(Im Gegensatz dazu ist `lsdll.dll` ungünstig: sie wird erst dynamisch via `LoadLibraryA` / `FreeLibrary` geladen und von allen drei EXEs geteilt.)*

### 1.3 `WinMain` (`0x0041374E`), `init_app` (`0x00414522`), `WndProc` (`0x0041357A`) & Timer

- **`WinMain` (`0x0041374E..0x0041451F`):**
  1. Initialisiert `0x4F2B2C = 1`, `0x4CB16C = 1`, speichert `hInstance` in `0xAD0740`.
  2. Parst **Kommandozeilen-Shortcuts** via `strncmp` (`0x43BC20`) in `0x004CB170`:
     - `"SARDASIL"` → `0x3E8` (`1000`), `"MERGURIN"` → `0x3E9` (`1001`), `"ELIANHAY"` → `0x3EA` (`1002`), `"MITHRIL"` → `0x3EB` (`1003`), `"GANDALON"` → `0x3EC` (`1004`)
     - `"LOAD"` → `0x7D0` (`2000`, lädt sofort `savegame.000`)
     - `"CREDITS"` → `0xBB8` (`3000`, lädt `Palette_credits` + `TAGEBUCH.FAD`-Chunk 3)
     - `"HISCORE"` → `0xBB9` (`3001`, lädt `Palette_highscore_a` + `load_highscore(0)`)
  3. Ruft `srand(time(NULL))` (`0x43D7C0`/`0x43D750`), `init_registry_and_ipc()` (`0x0040D162`) und `init_app()` (`0x00414522`).
  4. Öffnet `script\kampagne.scr` (falls nicht `CREDITS`/`HISCORE`), startet 4 Win32-Timer (`0x00413AEA..0x00413B32`) und ruft `setup_screen_timers(hwnd, 99999)` (`0x0040A710`).
  5. Hauptschleife (`0x00413B4B..0x004144ED`): wertet `g_script_ret` (`0x004D8FA0`) über eine 90-Einträge-Sprungtabelle (`0x4142A0`/`0x4142E8`, Werte `-4..0x55`) aus, pumpt Nachrichten (`PeekMessageA`/`GetMessageA`/`TranslateMessage`/`DispatchMessageA`), initialisiert bei `0xAD13AC != 0` den aktiven Screen (`0xAD12CC`) und ruft im Leerlauf `render_frame(hwnd)` (`0x0041558F`) oder `WaitMessage()` auf.
  6. Beim Beenden (`0x004144F2..0x0041451F`): speichert bei `0x4CB170 == 0` `savegame.000` und zerstört `hHeap` (`0x0040186D`).

- **`init_app` (`0x00414522..0x004149AD`):**
  - Registriert zwei Fensterklassen:
    - **`KA_M4`** (`WndProc` = `0x00413535`, leerer `DefWindowProcA`-Wrapper): Vollbild-Hintergrundfenster `"Its a Level"` (`GetSystemMetrics(0) × GetSystemMetrics(1)`), Handle in `0x00AD118C`.
    - **`KA_M3`** (`WndProc` = ILT `0x401285` → `0x0041357A`): Hauptfenster `"Kampagne Demonworld"` (**`800 × 600 px`**, `0x320 × 0x258`), Handle in `0x00AD1344`.
  - Lädt `kampa2.cfg` (falls `0x4CB170 != 0`) oder `kampa.cfg` via `0x0040754D`.
  - Allokiert zwei Framebuffer (`0x00421730`, `0x0042190A`), initialisiert DirectDraw (`0x004379C4`) + Surface/Palette (`0x004383A7`); bei `DDERR_UNSUPPORTED` (`0x88760091`) im Fenstermodus wechselt es automatisch auf Vollbild (`0x1001570 = 1`) und ruft `0x00438E4C(1)`.
  - Erstellt Font `"arial"`, Höhe `0x16` (22 px), Gewicht `0x320` (800 / Bold) in `0x004599DC`.
  - Öffnet `waveOut` bei `0x00DF1530 != 0` mit **`22.050 Hz` (`0x5622`)**, Puffergröße `0x5DC` (1.500 Samples) via `0x00433F6A` + `0x00434158`.

- **Feste Win32-Timer (`0x00413AEA..0x00413B32`, neu gestartet nach Schlacht-Rückkehr @ `0x0040C63B..0x0040C67B`):**
  - Timer **`0x0B` (11)** & **`0x0D` (13)**: `1000 ms` (`0x3E8`)
  - Timer **`0x0C` (12)** & **`0x0E` (14)**: `100 ms` (`0x64`)
  - Zusätzlich dynamische Screen-Timer über `setup_screen_timers(hwnd, 0x1869F)` (`0x0040A710`) aus `0x00FE241C[g_screen_mode]`.

- **Benutzerdefinierte Window-Messages in `WndProc` (`0x0041357A`):**
  - **`0x1771`** → `launch_dw1_battle(hwnd)` (`0x0040C24E`)
  - **`0x1772`** → `launch_isog_battle(hwnd)` (`0x0040C690`)
  - **`0x1773`** → `launch_dw1_loadgame(hwnd)` (`0x0040CC5C`)

### 1.4 Top-Level-Bildschirm-/Zustandsmaschine (`g_screen_mode` @ `0x00AD12CC`)

Alle drei Dispatcher — `WinMain`-Init (`0x00414476`), `WndProc` (`0x00413643`) und `render_frame` (`0x0041558F`) — verzweigen identisch auf `0x00AD12CC`:

| Modus | Bildschirm / Funktion | Init-VA | WndProc-VA | Render-VA | Typische Assets / Paletten |
|---|---|---|---|---|---|
| **`1`** (`default`) | Hauptmenü / Hub / Laden & Speichern / Optionen | — | `0x004109F9` | `0x00414D6A` | `palette`, `.KAM`, `main.act`, `tb_%s_%d` |
| **`2`** | **Kampagnenkarte** (Weltkarte & Wegpunkte) | `0x00402D70` | `0x00402E9F` | `0x00403523` | `Karte1`, `maus2`, `pfr1`, `pfb6`, `palette` |
| **`5`** | **Tagebuch / Briefing-Buch** | `0x004040E3` | `0x004048FF` | `0x004055DD` | `elkar`..`nordag`, `palette_tb_a/b/c`, `TAGEBUCH.FAD` |
| **`6`** | **Armeeverwaltung** (Punkte-Pool, Rekrutierung, Auffrischung, Items) | `0x0042601F` | `0x0042C383` | `0x0042EB1C` | `palette_buch`/`palette_ver`, `exit_akt`, `haufen_akt`, `E%da/b/c`, `dinge1..28`, `tv_hgrd` |
| **`7`, `8`, `9`** | **Isthak-Armeeauswahl / Einheiten- & Item-Lexikon** | `0x0041E246` | `0x0041E40A` | `0x0041F23E` | `ISTHAK`, `deckel_isthak`, `ists*`, `dinge*`, `palette_buch`, `maus_magie_l/r` |
| **`0x0A`** (`default`) | Credits | `0x00413916` | `0x004109F9` | `0x00414D6A` | `Palette_credits`, `TAGEBUCH.FAD`-Chunk 3 |
| **`0x0C`** (`default`) | Game Over + Niederlage-Voiceover | `0x00413E44` | `0x004109F9` | `0x00414D6A` | `Palette_verloren`, Sounds `200..202` + `203..208` |
| **`0x11`** (`default`) | Highscore-Bildschirm | `0x004139C0`/`0x0041414A` | `0x004109F9` | `0x00414D6A` | `Palette_highscore_a`, `highscore.000` |
| **`0x32..0x41`** (`default`) | Smacker-Videos & Dialog-Szenen (16 IDs) | `0x0040DD77` | `0x004109F9` | `0x00414D6A` | `*.smk`, `movieback`, `Palette_movie_*` |
| **`0x47..0x4E`** (`default`) | Entscheidungsfragen (`FRAGE 1..7`) | `0x0041420E`/`0x00414218` | `0x004109F9` | `0x00414D6A` | `question`, `question%d`, `palette` |
| **`0x51..0x55`** (`default`) | Passwort-Freischaltung (Akt 2–6) | `0x00414218` | `0x004109F9` | `0x00414D6A` | `pass%d`, `palette` |

**`WinMain`-Script-Rückgabe-Switch (`0x004D8FA0` @ `0x00414277..0x00414342`):**
`-4` → `PostQuitMessage` (`0x413B5B`), `-3` → Seek ab Anfang (`0x413B72`), `-2` → `scr_step` (`0x413BAE`), `-1` → `scr_seek_tag` (`0x413BCE`), `0` → No-Op (`0x413CF9`), `1` → `SendMessage(0x1771)` `dw1.exe` (`0x413CFE`), `2` → `SendMessage(0x1772)` `isog.exe` (`0x413DA1`), `6`/`7`/`8` → Kampagnenkarte/Tagebuch/Nicht-Kampagne (`0x413C00`/`0x413C66`/`0x413CCC`), `12` → Game Over (`0x413E44`), `17` → Highscore (`0x41414A`), `50..65` → Smacker-Play (`0x41425B`), `71..78` & `81..85` → Frage/Passwort (`0x41420E`/`0x414218`).

---

## 2. Speicher- & Datenstrukturen

### 2.1 Globale Variablen, Registry-Pfade & Audio-/Grafik-Puffer

| VA | Typ / Größe | Registry-Schlüssel / Funktion |
|---|---|---|
| `0x004599B0` | `int32_t` (= `100`) | `MAX_UNITS` (Kapazität, gesetzt @ `0x0040DAEB`, **nicht** aktueller Zähler!) |
| `0x004599B4` | `int32_t` (= `1000`) | `MAX_ELEMS` (Kapazität, gesetzt @ `0x0040DAF5`) |
| `0x004599C0/C4/C8` | `int32_t[3]` | Auflösung / Farbtiefe (`800`, `600`, `8`) |
| `0x004599DC` | `HFONT` | Arial Bold 22 px (`CreateFontIndirectA`) |
| `0x00459D4C` | `void*` | Kopie von `movieback` während Smacker-Wiedergabe |
| `0x00458A30` / `0x00458A34` | `void*` / `uint32_t` | `g_ext_hdr_ptr` / `g_ext_hdr_len` (`0x694` B Kampagnen-Header für `lsdll.dll`) |
| `0x004C8D00` | `DW_STATE` (`0x1D4E` B) | Gemeinsamer Save/Load-Deskriptor (identisches ABI mit `dw1.exe` & `Isog.exe`) |
| `0x004CB170` | `int32_t` | Kommandozeilen-Einsprungcode (`0x3E8..0x3EC`, `0x7D0`, `0xBB8`, `0xBB9`) |
| `0x004D8F68` | `Element*` | Heap-Array, `(MAX_ELEMS + 10) × 0x41` = **`65.650 B`** (`+0x17` `int16_t` HP/Status) |
| `0x004D90B0` | `char[260]` | `DW_BIN_PATH` |
| `0x004D91B4` | `StaticUnit*` | Heap-Array, `(MAX_UNITS + 10) × 0x75` = **`12.870 B`** (`+0x01` owner, `+0x04` flags, `+0x05` max_elem, `+0x06` elem_count, `+0x47` `uint16_t` point_cost, `+0x4D` `uint16_t elem_ids[20]`) |
| `0x004D91C0` | `uint8_t[0x19960]` | Highscore-Aux-Puffer (bei `load_highscore` genullt) |
| `0x004F2B20` / `0x00AD12A4` | `HANDLE` / `void*` | FileMapping-Handle / 1.000-B-View (erzeugt via `tmpnam` @ `0x0040D733`) |
| `0x004F2B30` | `int32_t` | `DW_SPRACH` |
| `0x004F2B40` | `char[260]` | `DW_HEX_PATH` (`ein.key`/`ein.dat`-Verzeichnis) |
| `0x004F2C48` / `0x004F2C4C` | `int32_t` / `void*` | Aktuelle Sound-Länge & Sample-Zeiger aus `KA_SND.DAT` |
| `0x004F2C68` | `char[260]` | `DW_ISO_PATH` |
| `0x004F2D74` | `UnitMod*` | Heap-Array, `(MAX_UNITS + 50) × 0x168` = **`54.000 B`** (`+0x00` Basisname, `+0x50` Anzeigename / `"LOUDNESS"`-Check, `+0xA4` `int32_t` Rekrutierungsgruppe `0x46..0x4D`, `+0xA8` Lexikon-ID) |
| `0x004F2D98` | `Highscore[10]` | Stride **`0x20C` (524 B)**: `+0x000` `char name[260]`, `+0x104` `char date[260]`, `+0x208` `int32_t score` (Ende: `0x004F420F`!) |
| `0x004F4210` | `uint32_t[256]` | Aktive 256-Farben-RGBA-Palette (`0x4F4210..0x4F460F`, **liegt direkt hinter `Highscore[10]` → `[K13]`!**) |
| `0x004F4618` | `char[260]` | `DW_KAMPAGNE_PATH` |
| `0x004F4728` | `uint8_t[0x5DC000]` | **`wabel.fad`** (6.144.000 B = 10× `640×480×2` B Displacement-Frames) |
| `0x00AD0734` / `0x00AD0758` | `int32_t` | `DW_AUFISO` / `DW_AUFHEX` |
| `0x00AD0738` | `int32_t` | Letztes `CASE`-Ergebnis (ExitCode von `dw1.exe`/`Isog.exe`, `FRAGE`-Antwort oder `SWITCH`-Wert) |
| `0x00AD0748` | `int32_t` | `DW_MUSIK` |
| `0x00AD074C` | `uint8_t*` | `malloc(0x4B000)` = `307.200 B` (`640×480×8`) Smacker-Framepuffer |
| `0x00AD0750` | `DynamicUnit*` | Heap-Array, `(MAX_UNITS + 50) × 0x2D` = **`6.750 B`** (`+0x0C..+0x10` 5 Item-Slots) |
| `0x00AD07C0` | `char[260]` | `DW_MOVIE_SHOW_PATH` |
| `0x00AD08C4` | `int32_t` | `tag_seek_done` (`0` = `<TAG>` neu suchen, `1` = im Tag fortfahren) |
| `0x00AD08D0` | `char[260]` | `DW_SAVEGAME_PATH` |
| `0x00AD09E8` | `CampaignState` (`0x694` B) | Persistenter Kampagnen-Zustandsblock (s. Tabelle 2.2) |
| `0x00AD1080` | `char[260]` | Aktueller Level-Dateiname (`HEX`/`ISO`) bzw. Savegame-Name (`LOADGAME:`) |
| `0x00AD1190` | `char[260]` | `DW_HEX_LEVEL_PATH` |
| `0x00AD1298` / `0x00D514DC` | `int32_t` | `DW_ANIHEX` / `DW_ANIISO` |
| `0x00AD1338` / `0x00AD13A0` | `int32_t` | `DW_STARTARMEE` / `DW_NACHSCHUB` (beim Start auf `0..2` geclampt, Default `1`) |
| `0x00AD13B4` | `HANDLE` | `hHeap` für Armee-Arrays und `save_ein_wrap` |
| `0x00AD13C4` / `0x00AD13C8` | `int32_t` / `char[260]` | `DW_FX` / `DW_MOVIE_SPEAK_PATH` |
| `0x00AD14D0` | `uint8_t[0x280000]` | **`TAGEBUCH.FAD`** (4× `0xA0000`-B-Shade-/Alpha-Blend-LUTs) |
| `0x00D51514` | `int32_t` | `DW_KAMPA` (Registry-Zwischenspeicher) |
| `0x00D51530` | `uint8_t[0xA0000]` | Aktive 640-KB-Blend-LUT (10× `256×256` B) |
| `0x00DF1530` | `int32_t` | `g_sound_enabled` (`1` = `waveOut` aktiv) |
| `0x00FC5F78` / `0x00FC5F80` | `FILE*` / `char[256]` | Offenes `kampagne.scr` / Zeilenpuffer für `scr_fgets` & `scr_trim_line` |
| `0x00FC65E8` | `int32_t[300]` (`0x4B0` B) | Gefilterte Liste der aktiven Spieler-Einheitenindizes (`build_army_list` @ `0x00425C21`) |
| `0x00FC6B60` | `int32_t[3][3]` | Aktuelle Auffrischungs-Punktekosten pro Gruppe (Anzeige/Abzug in Verwaltung) |
| `0x00FD29A0` / `0x0100009C` | `void*` / `KeyEntry*` | Gemappte **`KA_SND.DAT`** & **`KA_SND.KEY`** |
| `0x00FE2414` / `0x00FFFD84` | `void*` / `KeyEntry*` | Gemappte **`KAMPA.DAT`** & **`KAMPA.KEY`** |
| `0x010002C4` | `char*` | Aktueller Palettenname (z. B. `"Palette"`, `"palette_buch"`) |
| `0x0100154C` / `0x01001570` | `HRESULT` / `int32_t` | Letzter DirectDraw-Fehler / Fullscreen-Flag (`0` Fenster, `1` Vollbild) |

### 2.2 Vollständige Karte des Kampagnen-Zustandsblocks (`0x00AD09E8`, `0x694` = 1.684 B)

Gegenüber Kapitel 04 wurden die zuvor unbenannten Lücken **`+0x198..+0x1BB`** (`g_reinforce_points[3][3]`) und **`+0x620..+0x68F`** (`item_discovered[28]`) vollständig aufgeklärt:

| Offset | VA | Typ | Größe | Feld / Bedeutung |
|---|---|---|---|---|
| `+0x000` | `0x00AD09E8` | `int32_t` | 4 B | `current_tag_num` (numerischer Teil des `<TAG>`) |
| `+0x004` | `0x00AD09EC` | `char` | 4 B | `current_tag_sub` (`'a'..'z'`, gepaddet) |
| `+0x008` | `0x00AD09F0` | `int32_t[100]` | 400 B | **Item-Pool** (`DING`-Items; `0` = leer) |
| **`+0x198`** | **`0x00AD0B80`** | **`int32_t[3][3]`** | **36 B** | **`g_reinforce_points[faction][tier]`** (Punkte-Budget für Rekrutierung & Auffrischung in der Armeeverwaltung!) |
| `+0x1BC` | `0x00AD0BA4` | `int32_t` | 4 B | `map_point_count` (`0..100`) |
| `+0x1C0` | `0x00AD0BA8` | `uint8_t[100]` | 100 B | `map_point_status[100]` (`1`/`2` aktiv → `3`/`4` erledigt nach `KARTE UPDATE`) |
| `+0x224` | `0x00AD0C0C` | `int32_t[100]` | 400 B | `map_point_y[100]` |
| `+0x3B4` | `0x00AD0D9C` | `int32_t[100]` | 400 B | `map_point_x[100]` |
| `+0x544` | `0x00AD0F2C` | `int32_t` | 4 B | `map_status` (`0..5`, aus `KARTE STATUS 1..6`) |
| `+0x588` | `0x00AD0F70` | `int32_t` | 4 B | `leigre_flag` (`0`/`1`, aus `LEIGRE`) |
| `+0x58C` | `0x00AD0F74` | `int32_t` | 4 B | `startarmee_difficulty` (`DW_STARTARMEE`, `0..2`) |
| `+0x590` | `0x00AD0F78` | `int32_t` | 4 B | `nachschub_difficulty` (`DW_NACHSCHUB`, `0..2`) **UND `isthak_flags[0]`** (Bug **`[K3]`**) |
| `+0x594` | `0x00AD0F7C` | `int32_t[35]` | 140 B | **`isthak_flags[1..35]`** (alle 35 Einträge aus `ISTHAK` im Original-Skript) |
| **`+0x620`** | **`0x00AD1008`** | **`int32_t[28]`** | **112 B** | **`item_discovered[28]`** (Lexikon-Freischaltflags für die 28 magischen Items; s. `0x00423470`) |
| `+0x690` | `0x00AD1078` | `int32_t` | 4 B | `campaign_score` (`DW_KAMPA`) |

### 2.3 `DW_STATE`-Felder in `Kampagne.exe` (`0x004C8D00`, `0x1D4E` B)

Von `Kampagne.exe` befüllte Felder (Wrapper `0x00401680`, `0x0040179D`, `0x0040186D`, `0x00401949`):

| Offset | VA | Feld |
|---|---|---|
| `+0x200` | `0x004C8F00` | `char[256]` Pfad `<DW_HEX_PATH>ein.key` |
| `+0x300` | `0x004C9000` | `char[256]` Pfad `<DW_HEX_PATH>ein.dat` |
| `+0x1504` | `0x004CA204` | `HANDLE hHeap` (`0x00AD13B4`) |
| `+0x1512` | `0x004CA212` | `StaticUnit*` (`*(0x004D91B4)`) |
| `+0x1516` | `0x004CA216` | `DynamicUnit*` (`*(0x00AD0750)`) |
| `+0x151A` | `0x004CA21A` | `UnitMod*` (`*(0x004F2D74)`) |
| `+0x151E` | `0x004CA21E` | `Element*` (`*(0x004D8F68)`) |
| `+0x1D3E` | `0x004CAA3E` | `MAX_UNITS` (`0x004599B0`, = `100`) |
| `+0x1D42` | `0x004CAA42` | `MAX_ELEMS` (`0x004599B4`, = `1000`) |

---

## 3. Kampagnenskript-Interpreter (`Script\kampagne.scr`) & Missions-Fortschritt

### 3.1 Skript-Pipeline & Helper-Funktionen

- **`scr_fgets` (`0x0040F114..0x0040F1F5`):** Liest bis zu 255 B in `0x00FC5F80`, XOR-`0xFF`-dekodiert jedes Byte außer `'\n'`, `'\r'`, `'\0'` und strippt ein abschließendes `'\n'`. *(Siehe Bug **`[K16]`**: EOF wird erst nach der XOR-Schleife geprüft!)*
- **`scr_trim_line(int shift)` (`0x00423708..0x004238C0`):** Schiebt `0x00FC5F80` via `memmove` um `shift` Bytes nach links, entfernt führende `'<'`/`' '`/`'\t'`, schneidet Kommentare ab `"//"` ab und entfernt abschließende `'>'`/`' '`/`'\t'`/`'\n'`/`'\r'`. *(Siehe Bug **`[K6]`**!)*
- **`scr_seek_tag(int *tag_num, char *tag_sub, int wait_enter, int skip_mode)` (`0x00424C3F..0x00424FBB`):** Spult `kampagne.scr` zurück (`fseek(0)`), sucht das Ziel-Tag (`<START>`, `<TAG...>`, `<SARDASIL>`..`<GANDALON>`, `<SIEG>`, `<ENDE>`), überspringt optional bis `<ENTER>` (`wait_enter == 0`) bzw. bis zur nächsten `HEX`- (`skip_mode == 1`) oder `ISO`-Zeile (`skip_mode == 2`), und führt dann Zeilen via `scr_exec_line` aus.
- **`scr_step(int *tag_num, char *tag_sub)` (`0x00424FBB`):** Liest und interpretiert Zeilen ab der aktuellen Dateiposition bis ein Befehl einen Rückgabewert `!= -2` liefert.

### 3.2 Vollständige Opcode-Handler-Tabelle (`scr_exec_line` @ `0x004238C1..0x00424BDF`)

| Befehl | Handler-VA | Return | Wirkung / Besonderheiten |
|---|---|---|---|
| `KAMPAGNE` / `KAMPAGNE NOT` | `0x004238F3..0x00423943` | `6` / `8` | Markiert nächste Schlacht als Kampagne (`6`) oder Nicht-Kampagne (`8`) |
| `HIGHSCORE` | `0x00423949..0x00423969` | `0x11` | Öffnet Highscore-Bildschirm + `load_highscore(DW_KAMPA)` |
| `QUIT` | `0x0042396F..0x0042398F` | `-4` | Sendet `WM_CLOSE` (`0x10`) an Hauptfenster |
| `TAGEBUCH` | `0x00423995..0x004239B5` | `7` | Öffnet Tagebuch-Screen (`g_screen_mode = 5`) |
| `HEX <datei.dhx>` | `0x004239BB..0x004239F7` | `1` | Kopiert Levelnamen nach `0x00AD1080`; löst `0x1771` (`dw1.exe`) aus |
| `ISO <datei.12j>` | `0x004239FD..0x00423A39` | `2` | Kopiert Levelnamen nach `0x00AD1080`; löst `0x1772` (`isog.exe`) aus |
| `PLAY <name>` | `0x00423A3F..0x00423CC9` | `0x32..0x41` | Startet eine der 16 Smacker-Szenen (Tabelle 5.2) |
| `FRAGE <1..7>` | `0x00423CCF..0x00423D4B` | `0x47..0x4D` | Entscheidungsdialog (`question%d`); schreibt Antwort nach `0x00AD0738` |
| `PASSWORD <1..5>` | `0x00423D51..0x00423DBB` | `0x51..0x55` | Passwort-Einblendung (`SARDASIL`/`MERGURIN`/`ELIANHAY`/`MITHRIL`/`GANDALON`) |
| `LEIGRE <0\|1>` | `0x00423DC1..0x00423DFD` | `-2` | Schreibt Story-Flag `0x00AD0F70 = atoi(arg)` |
| `SWITCH LEIGRE\|DIFFICULTY` | `0x00423E03..0x00423EA1` | `-2` | Kopiert `0x00AD0F70` bzw. `0x00AD0F78` nach `0x00AD0738` |
| `CASE <0\|1\|2>: <ziel>` | `0x00423EA7..0x00424144` | `-1` (Match) | Setzt `*tag_num` / `*tag_sub` (`START`/`ENDE`/`SIEG`/5 Passwörter/`TAG<n><a>`); bei `TAG` ohne Buchstabe wird `'a'` erzwungen (`0x42412E`) |
| `GOTO [+] <ziel>` | `0x0042414A..0x00424391` | `-1` / `-3` | Unbedingter Sprung (`+` liefert `-3`, was `tag_seek_done = 0` erzwingt) |
| `DING <anz>,<"NAME"\|id>` | `0x00424397..0x00424539` | `-2` | Sucht Namen in `0x0045B910` (29 Einträge, Stride `0x18`) oder nutzt `atoi`; ruft `anz×` `add_item(0, id)` (`0x0042E750`) + `mark_item_discovered(id)` (`0x00423470`) |
| `UNIT <d0>,<d1>,<d2>,"<Name>"[,id]` | `0x0042453F..0x00424791` | `-2` | Wenn `*tag_num == 0`: nutzt `0x00AD0F74` (`DW_STARTARMEE`), sonst `0x00AD0F78` (`DW_NACHSCHUB`). Ruft `load_einheit` via `0x00401949`. **Bugs `[K4]` & `[K11]`!** |
| `KARTE CLEAR` | `0x004247B3..0x004247E7` | `-2` | `map_point_count = 0` (`0x00AD0BA4`) |
| `KARTE STATUS <1..6>` | `0x004247ED..0x0042484E` | `-2` | `map_status = clamp(n - 1, 0, 5)` (`0x00AD0F2C`) |
| `KARTE UPDATE` | `0x00424854..0x00424900` | `-2` | Wandelt alle Wegpunkte mit Status `1→3`, `2→4` um |
| `KARTE <st>,<x>,<y>` | `0x00424904..0x004249A2` | `-2` | Fügt Wegpunkt hinzu (max. `100` = `0x64`); nutzt `strcspn` (`0x43DB60`) — **präzisiertes `[K7]`!** |
| `TAGESBEFEHL <id>` | `0x004249A8..0x00424A1D` | `-2` | Formatiert `"tb_%s_1"` und lädt Grafik via `0x00406FD4` |
| `RESET` | `0x00424A23..0x00424AEC` | `-2` | Nullt alle 4 Heap-Arrays + `0x00AD09E8` (`0x694` B), restauriert **nur** `0x00AD0F78 = DW_NACHSCHUB`. **Bug `[K11]`!** |
| `GAMEOVER` | `0x00424AF2..0x00424B1C` | `0x0C` | Triggert Game-Over-Screen & Niederlage-Voiceovers |
| `ISTHAK <n1>,<n2>,...` | `0x00424B22..0x00424BCD` | `-2` | Setzt `*(int32_t*)(0x00AD0F78 + n*4) = 1` (parst nur 1–2 Ziffern per `buf[2]==','`/`buf[1]==','`). **Bug `[K3]`!** |

### 3.3 Vollständige `DING`-Item-Tabelle (`0x0045B910`, 29 Einträge) & Discovery-Flags (`0x00423470`)

`mark_item_discovered(int item_id)` (`0x00423470..0x00423707`) dekrementiert `item_id` um 1 (`0x0042362D`) und prüft `<= 0x3D` (also `item_id` `1..62`). Alle **28 magischen Items** belegen je ein `int32_t` in `0x00AD1008..0x00AD1074` (nur `ORDEN` = `0x2C` besitzt keinen Discovery-Slot):

| # | ID | Skript-Name | Discovery-Slot | # | ID | Skript-Name | Discovery-Slot |
|---|---|---|---|---|---|---|---|
| 0 | `0x01` | `ARTORS_AXT` | `0` (`0xAD1008`) | 15 | `0x10` | `RAHGAIS_STIMME` | `18` (`0xAD1050`) |
| 1 | `0x02` | `MUT_BANNER` | `1` (`0xAD100C`) | 16 | `0x2C` | `ORDEN` | *— (kein Flag)* |
| 2 | `0x03` | `BERSERKER` | `3` (`0xAD1014`) | 17 | `0x33` | `DARRAKS_RING` | `5` (`0xAD101C`) |
| 3 | `0x04` | `MAGIEPFEILE` | `14` (`0xAD1040`) | 18 | `0x34` | `GADANORS_STAB` | `10` (`0xAD1030`) |
| 4 | `0x05` | `BEHENDE` | `23` (`0xAD1064`) | 19 | `0x35` | `HEILTRANK` | `12` (`0xAD1038`) |
| 5 | `0x06` | `RASER_BANNER` | `26` (`0xAD1070`) | 20 | `0x36` | `HORN_ZERSTOER` | `13` (`0xAD103C`) |
| 6 | `0x07` | `DRACHEN_BANNER` | `6` (`0xAD1020`) | 21 | `0x37` | `REIF_DER_VER` | `17` (`0xAD104C`) |
| 7 | `0x08` | `GODFREN` | `11` (`0xAD1034`) | 22 | `0x38` | `SPIEGELBILD1` | `25` (`0xAD106C`) |
| 8 | `0x09` | `FURCHT_SCHWERT` | `22` (`0xAD1060`) | 23 | `0x39` | `FLAMMENRING` | `8` (`0xAD1028`) |
| 9 | `0x0A` | `SIEG_BANNER` | `24` (`0xAD1068`) | 24 | `0x3A` | `PERGAMANT_SCH` *(sic!)* | `16` (`0xAD1048`) |
| 10 | `0x0B` | `BETOER_BANNER` | `2` (`0xAD1010`) | 25 | `0x3B` | `ALGRIMS_RING` | `19` (`0xAD1054`) |
| 11 | `0x0C` | `FROSTBRINGER` | `9` (`0xAD102C`) | 26 | `0x3C` | `STARKTRANK1` | `27` (`0xAD1074`) |
| 12 | `0x0D` | `BLAUES_AMULETT` | `4` (`0xAD1018`) | 27 | `0x3D` | `EISIGERSPEER` | `7` (`0xAD1024`) |
| 13 | `0x0E` | `MELGUR_AMULETT` | `15` (`0xAD1044`) | 28 | `0x3E` | `ZEIT_RING` | `20` (`0xAD1058`) |
| 14 | `0x0F` | `SCHIK_GEM1` | `21` (`0xAD105C`) | | | | |

---

## 4. Armeeverwaltung, Rekrutierung, Verstärkung, Items & Carry-Over

> [!IMPORTANT]
> **Kein Gold, kein Shop, kein XP-/Level-Up-System!**  
> `Kampagne.exe` enthält **weder** eine Goldwährung, einen Gegenstands-Shop **noch** Erfahrungspunkte/Veteranenstufen. Die Texte/Bezeichnungen werden stattdessen über Bitmap-Grafiken abgebildet; die tatsächliche Ökonomie basiert ausschließlich auf einem **3×3-Punkte-Pool (`0x00AD0B80[3][3]`)** für Rekrutierung, Auffrischung und Entlassung von Standard-Einheiten (nach Fraktion × Truppengattung).

### 4.1 Der 17-Einheiten-Rekrutierungskatalog (`0x0045BFE8`, Stride `0x40` = 64 B)

Jeder Eintrag hat `+0x00` `char name[50]`, `+0x34` `int32_t cost` (`0x45C01C`) und `+0x38` `uint8_t group_char` (`'F'..'M'` = `0x46..0x4D`, `0x45C020`). Die Pool-Indizes berechnen sich über `row = (group - 0x46) / 3`, `col = (group - 0x46) % 3` (Eimer `'N'`/`[2][2]` bleibt leer):

| Fraktion (`row`) | Gattung (`col`) | Gruppe | Einheit | Punktekosten |
|---|---|---|---|---|
| **Imperium (`0`)** | Kavallerie (`0`) | `'F'` (`0x46`) | `Berittene Bogenschützen` | **240** |
| **Imperium (`0`)** | Kavallerie (`0`) | `'F'` (`0x46`) | `Lanzenreiter` | **210** |
| **Imperium (`0`)** | Infanterie (`1`) | `'G'` (`0x47`) | `Pikeniere` | **160** |
| **Imperium (`0`)** | Infanterie (`1`) | `'G'` (`0x47`) | `Fußvolk` | **120** |
| **Imperium (`0`)** | Infanterie (`1`) | `'G'` (`0x47`) | `Mammutjäger` | **120** |
| **Imperium (`0`)** | Infanterie (`1`) | `'G'` (`0x47`) | `Berserker` | **210** |
| **Imperium (`0`)** | Schützen (`2`) | `'H'` (`0x48`) | `Waldläufer` | **190** |
| **Imperium (`0`)** | Schützen (`2`) | `'H'` (`0x48`) | `Armbrustschützen` | **130** |
| **Adel (`1`)** | Kavallerie (`0`) | `'I'` (`0x49`) | `Adlige Sturmreiter` | **200** |
| **Adel (`1`)** | Kavallerie (`0`) | `'I'` (`0x49`) | `Adlige Lanzenreiter` | **250** |
| **Adel (`1`)** | Infanterie (`1`) | `'J'` (`0x4A`) | `Adliges Fußvolk` | **120** |
| **Adel (`1`)** | Schützen (`2`) | `'K'` (`0x4B`) | `Adlige Armbrustschützen` | **210** |
| **Adel (`1`)** | Schützen (`2`) | `'K'` (`0x4B`) | `Adlige Langbogenschützen` | **210** |
| **Orden (`2`)** | Elite / Kav. (`0`) | `'L'` (`0x4C`) | `Ordensmeister` | **430** |
| **Orden (`2`)** | Elite / Kav. (`0`) | `'L'` (`0x4C`) | `Ritter vom Orden des Reinigenden Lichts` | **330** |
| **Orden (`2`)** | Infanterie (`1`) | `'M'` (`0x4D`) | `Krieger vom Orden des Reinigenden Lichts` | **280** |
| **Orden (`2`)** | Infanterie (`1`) | `'M'` (`0x4D`) | `Novizen vom Orden des Reinigenden Lichts` | **110** |

### 4.2 Kernfunktionen der Armeeverwaltung & des Carry-Overs

| VA | Funktion | Exakte Logik / Formeln / Limits |
|---|---|---|
| `0x00425A65` | `recover_unit_items_after_battle(int include_slot0)` | Läuft nach `load_ein_wrap` (`include_slot0 = 0`) und beim `haufen_akt`-Button (`include_slot0 = 1`, `0x0042D91C`). Für alle Spieler-Einheiten (`StaticUnit+0x01 == 1`): Bei `include_slot0 != 0` oder vernichteter Einheit (`elem_count == 0`) werden Slots **`0..4`**, sonst nur **`1..4`** (`DynamicUnit+0x0C..+0x10`) via `add_item(0, id)` + `mark_item_discovered(id)` in den 100-Slot-Pool zurückgelegt und im Slot genullt. |
| `0x00425C21` | `build_army_list(int flag)` | Filtert bis zu `MAX_UNITS = 100` Spieler-Einheiten (`owner == 1`, `elem_count > 0`, `strlen(UnitMod) > 0`) in `0x00FC65E8` und verknüpft Lexikon-ID (`UnitMod+0xA8`, Schleife `1..0x45` = 69 Einträge). |
| `0x0042E750` | `add_item(int pos, int item_id)` | Schiebt `items[pos..98]` nach `items[pos+1..99]` und setzt `items[pos] = item_id`. **Bug `[K15]`:** keine `pos`-Grenzenprüfung; `items[99]` verfällt still bei vollem Pool. |
| `0x0042E7A4` | `compact_items(int adj_scroll)` | Schiebt nicht-leere Slots in `items[0..99]` nach links, passt optional Scroll-Offset `0x00FC61DC` an und **nullt Rest-Slots `j..99` @ `0x0042E83D..0x0042E858`** *(widerlegt `[K5]`!)*. |
| `0x0042E867` | `dismiss_unit_for_points(int slot, int grp_idx)` | Erstattet Punkte in `0x00AD0B80[grp_idx/3][grp_idx%3]`: falls `max_elem == 1` → `point_cost` (`StaticUnit+0x47`), sonst **`(elem_count × point_cost) / max_elem`** (`idiv`, **Bug `[K14]`**: kein `max_elem != 0`-Check!). Gibt **nur Slot 0** (`+0x0C`) zurück, nullt dann alle 20 Elemente (`0x41` B) und `StaticUnit` (`0x75` B). |
| `0x0042EB9F..0x0042EC7C` | `recruit_unit` (in `0x0042EB1C`) | Ruft `add_unit_from_db(-1, catalog[i].name)` (`0x00401949`), schreibt `catalog[i].group_char` nach `UnitMod+0xA4` und zieht `catalog[i].cost` von `0x00AD0B80[r][c]` ab. |
| `0x0042F406..0x0042F99C` | `reinforce_unit` (Auffrischen) | Setzt `StaticUnit+0x06 = StaticUnit+0x05` (`elem_count = max_elem`), aktualisiert Flags in `StaticUnit+0x04` (Bit `0x01→0x02`, Bit `0x10→0x20`), setzt **`*(int16_t*)(Element+0x17) = 0`** für `0..elem_count-1` (`0x0042F8FD`) und zieht die Kosten `0x00FC6B60[r][c]` von `0x00AD0B80[r][c]` ab. |
| `0x0042F103..0x0042F140` | Item-Drag&Drop | Pool-Rückgabe über `add_item(scroll + slot - 0x5B, id)` + `compact_items(1)`; Ausrüsten auf Einheit schreibt in **`DynamicUnit+0x0C` (Slot 0)**. |

### 4.3 Verstecktes Cheat-/Easter-Egg: `"LOUDNESS"` (`0x0042C736`, `0x0042CE29`, `0x0042D0F8`, `0x0042D5C9`)

An **vier Stellen** in `Armeeverwaltung::WndProc` (`0x0042C383`) prüft das Spiel `strncmp(UnitMod + 0x50, "LOUDNESS", 8) == 0` (also Einheiten-Anzeigename beginnt mit `"LOUDNESS"`). Bei Treffer werden **alle 9 Einträge** des Punkte-Pools **`0x00AD0B80[0..2][0..2]`** auf **`1000` (`0x3E8`)** gesetzt!

---

## 5. Grafik-, Audio-, Video- & `kam_lib`-Subsystem

### 5.1 DirectDraw, Paletten, `wabel.fad`, `TAGEBUCH.FAD` & `kam_lib`

- **DirectDraw-Wrapper (`0x004379C4..0x004394F0`):** 8-Bit-Palettenmodus **`800 × 600 × 8`**, Fehler-Mapper `0x00401F50` (inkl. Klartexten für alle `DDERR_*`-Codes). Bei `WIN`-Modus sichert `save_restore_sys_pal` (`0x0043933E`) 19 Systemfarben (`0x13 × 4 = 76 B`) nach **`c:\dw.pal`**.
- **TGA-Screenshot-Exporter (`0x00406460`):** Speichert `%s\k%7.7ld.tga` (unkomprimiertes 8-Bit-Colormap-TGA, 256 RGB-Einträge aus `0x004F4212`, Stride `4` B).
- **`wabel.fad` (`0x004F4728`, `6.144.000 B` = `0x5DC000` B):** Wird in `0x0040DCA7` komplett geladen. **`0x004149AE`** nutzt es als **10 Frames à `614.400 B` (`640 × 480 × 2` B `int16_t`-Delta-Paare)** für einen Wellen-/Ripple-Übergang kombiniert mit einer 3×64-KB-Blend-Tabelle ab `0x004881EC` (5 Stufen via `mod 5`, Stufen `3..4` gespiegelt).
- **`TAGEBUCH.FAD` (`0x00AD14D0`, `2.621.440 B` = `0x280000` B):** Enthält **4× `0xA0000`-B-LUTs** (je 10× `256×256` B Shade-/Alpha-Blending), die bei Bedarf in `0x00D51530` umkopiert werden:
  - Chunk `0`: `palette_tb_a` (`0x004045AB`)
  - Chunk `1`: `palette_tb_b` (`0x004045F6`)
  - Chunk `2`: `palette_tb_c` (`0x00404647`)
  - Chunk `3`: `Palette_credits` (`0x00413984`)
- **`kam_lib`-Archive (`0x0040680E`, `0x00406AC8`, `0x00406D6B`, `0x00406FD4`, `0x0040707F`):** Memory-Mapped Files via `CreateFileMappingA(PAGE_READONLY)` + `MapViewOfFile`:
  - **`KAMPA.KEY` (`524.288 B` = `65.536` Slots à `{int32_t offset; int32_t size;}`) / `KAMPA.DAT` (`94,2 MB`):** **`1.964`** belegte Grafik-/UI-/Paletten-Einträge.
  - **`KA_SND.KEY` (`80.000 B` = `10.000` Slots à 8 B) / `KA_SND.DAT` (`97,9 MB`):** **`210`** belegte Sprach-/SFX-Einträge; direkter Zeiger-Lookup ohne Heap-Kopie durch `snd_get_sample(id, dat, key, &len)` (`0x00409B37`).
  - **`kam_lib\STEUERUNG\STB.STE` (`25.827 B`):** Klartext-Steuerdatei für Tagebuch-Seiten (`KAMP:`, `TAG:`, `pic:`, `picb:`, `palette:`), geparst von `0x00409D81`.
  - **`Kampa.cfg` / `kampa2.cfg`:** Definiert `SND`/`GRF`-Archive (`ka_snd`, `kampa`, `FULL`) sowie Paletten-IDs (`0..56+`), geparst von `0x0040754D`.

### 5.2 Audio-Subsystem (`0x00433DE6..0x0043468B`) & Niederlage-Voiceovers

- **`waveOutOpen` (`0x00433F6A`):** Akzeptiert `44.100`, `22.050`, `11.025` und `8.000 Hz`; `Kampagne.exe` öffnet **`22.050 Hz` (`0x5622`)**, Puffer auf `<= 0x800` (2.048 Samples) begrenzt (`0x5DC` = 1.500 Samples übergeben).
- **`waveIn*` (`0x0043446E`, `0x00434646`):** Unbenutzter Code aus der gemeinsamen Ikarion-Audio-Bibliothek (0 Aufrufe aus Spielcode).
- **Game-Over-Voiceovers (`0x00413E97..0x00414138`):** Spielt zuerst zufällig **`200..202`** (`(QPC_low >> 16) % 3 + 0xC8`). Bei den 6 Iso-Endboss-Karten wird `0x004F2C4C` unmittelbar vor `0x00434351` durch die karten-spezifische Voiceover-ID überschrieben: `elkar.12j` → **`203`**, `berlak.12j` → **`204`**, `harrane.12j` → **`205`**, `sarrad.12j` → **`206`**, `nordag.12j` → **`207`**, `xeribodai.12j` → **`208`**.

### 5.3 Alle 16 Smacker-Videoszenen (`0x0040DD77..0x0040EF24`)

Szenen mit Start+Loop-Dateien nutzen einen `640×480×8`-Puffer (`0x4B000` B @ `0x00AD074C`) an Position `(80, 60)` mit separatem `KA_SND`-Voiceover; Vollbild-One-Shots setzen `0x004F2C4C = 0`, schließen `waveOut` (`0x004340D0`) und spielen die Smacker-eigene Audiospur:

| ID (`PLAY`) | VA | `.smk`-Datei(en) | `KA_SND`-ID | Palette | Pos / Modus |
|---|---|---|---|---|---|
| `0x32` (`KAISER-ELKAR`) | `0x0040DD91` | `fstart.smk`, `floop.smk` | `101` | `Palette_movie_feuer` | `(80,60)`, Loop (`m=1`) |
| `0x33` (`BARANOR`) | `0x0040DE72` | `bstart.smk`, `bloop.smk` | `111` | `Palette_movie_baranor` | `(80,60)`, Loop (`m=2`) |
| `0x34` (`ELKAR-ANIM`) | `0x0040DF53` | `elkar.smk` | *SMK-Audio* | `Palette_movie_elkar` | One-Shot |
| `0x35` (`KAISER-BERLAK`) | `0x0040DFBB` | `mstart.smk`, `mloop.smk` | `102` | `Palette_movie_mond` | `(80,60)`, Loop (`m=3`) |
| `0x36` (`SELAGETH-BERLAK`) | `0x0040E09C` | `s3start.smk`, `s3loop.smk` | `112` | `Palette_movie_selageth1` | `(80,60)`, Loop (`m=4`) |
| `0x37` (`BERLAK-ANIM`) | `0x0040E17D` | `berlak.smk` | *SMK-Audio* | `Palette_movie_berlak` | One-Shot |
| `0x38` (`KAISER-HARRANE`) | `0x0040E1E5` | `mstart.smk`, `mloop.smk` | `103` | `Palette_movie_mond` | `(80,60)`, Loop (`m=5`) |
| `0x39` (`HARRANE-ANIM`) | `0x0040E2C6` | `harrane.smk` | *SMK-Audio* | `Palette_movie_harrane` | One-Shot |
| `0x3A` (`KAISER-SARRAD`) | `0x0040E32E` | `mstart.smk`, `mloop.smk` | `104` | `Palette_movie_mond` | `(80,60)`, Loop (`m=6`) |
| `0x3B` (`SARRAD-ANIM`) | `0x0040E40F` | `sarrad.smk` | *SMK-Audio* | `Palette_movie_sarrad` | One-Shot |
| `0x3C` (`KAISER-NORDAG`) | `0x0040E477` | `mstart.smk`, `mloop.smk` | `105` | `Palette_movie_mond` | `(80,60)`, Loop (`m=7`) |
| `0x3D` (`NORDAG-ANIM`) | `0x0040E558` | `nordag.smk` | *SMK-Audio* | `Palette_movie_nordag` | One-Shot |
| `0x3E` (`EISRIESE`) | `0x0040E5C0` | `estart.smk`, `eloop.smk` | `115` | `Palette_movie_eisriese` | `(80,60)`, Loop (`m=8`) |
| `0x3F` (`KAISER-XERIBODAI`) | `0x0040E6A1` | `mstart.smk`, `mloop.smk` | `106` | `Palette_movie_mond` | `(80,60)`, Loop (`m=9`) |
| `0x40` (`SELAGETH-XERIBODAI`) | `0x0040E782` | `s4start.smk`, `s4loop.smk` | `116` | `Palette_movie_selageth2` | `(80,60)`, Loop (`m=10`) |
| `0x41` (`XERIBODAI-ANIM`) | `0x0040E863` | `xeribodai.smk` | *SMK-Audio* | `Palette_movie_xeribodai` | One-Shot |

- **CD-Swap-Mechanismus (`0x0040EB58..0x0040EC10`):** Scheitert `SmackOpen` (`#14`), entmappt `Kampagne.exe` `KAMPA`/`KA_SND`, ruft `0x004223E9` (*`"Bitte legen Sie die CD\n'CD 2'\nein."`*, prüft `iso_lib\g12.dat`), wiederholt `SmackOpen`, ruft danach `0x00421E54` (*`"Bitte legen Sie die CD\n'CD 1'\nein."`*, prüft `kam_lib\kampa.dat`) und lädt `kampa.cfg` neu. Cleanup in `0x0040EF24`.

---

## 6. Prozess-Übergabe (`dw1.exe` / `Isog.exe`) & Save/Load (`lsdll.dll`)

### 6.1 Vollständiger Schlacht-Round-Trip (`0x0040C24E`, `0x0040C690`, `0x0040CC5C`)

```text
1. Vorbereitung (in Kampagne.exe):
   - KillTimer(11, 12, 13, 14) + DirectDraw abbauen (0x40C160 ×2)
   - save_ein_wrap("savegame.000") @ 0x40179D  (inkl. 0x694-B-Block 0xAD09E8)
   - Registry setzen: DW_KAMPA = 0xAD1078, DW_HEX_LEVEL = 0xAD1080
   - [nur isog.exe]: schreibt <DW_BIN_PATH>isog.cfg (4 Zeilen: DW_ISO_PATH, Levelpfad, "FULL", "8BIT")
   - waveOutReset/Close, Display-Reset (0x438E4C(1)), Hauptfenster verstecken
   - KAMPA.DAT/KEY & KA_SND.DAT/KEY entmappen (UnmapViewOfFile + CloseHandle @ 0x406731 / 0x406D6B)

2. Kindprozess starten (CreateProcessA mit bInheritHandles = 1, lpTitle = "Gemetzel"):
   - 0x1771: <DW_BIN_PATH>dw1.exe Kampagne
   - 0x1772: <DW_BIN_PATH>isog.exe Kampagne
   - 0x1773: <DW_BIN_PATH>dw1.exe loadgame:<0xAD1080>
   - WaitForSingleObject(hProcess, INFINITE) -> GetExitCodeProcess -> Clamp 0..2 nach 0xAD0738

3. Rückkehr (in Kampagne.exe):
   - kampa.cfg neu laden (0x40754D), UI-Metadaten neu aufbauen (0x40BC1A)
   - DirectDraw & Palette neu erstellen (0x4379C4, 0x4383A7), waveOut (22.050 Hz) öffnen
   - Vorheriges (tag_num, tag_sub) merken -> load_ein_wrap("savegame.000") @ 0x401680
     (ruft intern recover_unit_items_after_battle(0) @ 0x425A65 auf!)
   - DW_KAMPA aus Registry zurücklesen (0x40BB2E -> 0xAD1078)
   - Falls (tag_num, tag_sub) sich im Kindprozess geändert hat (Mid-Campaign-Load in dw1.exe):
       g_screen_mode = 1; g_script_ret = -1; tag_seek_done = 0;  (Re-Seek im Skript!)
   - SetFocus, Timer 11..14 neu setzen, Screen-Redraw anstoßen (0xFD0B38 = 1)
```

### 6.2 `lsdll.dll`-Wrapper in `Kampagne.exe`

- `load_ein_wrap` (`0x00401680`) → ruft `kampa_lsdll_call(path, 0)` (`load_ein`) + kopiert `g_ext_hdr_ptr` nach `0x00AD09E8` (max. `0x694` B) + `recover_unit_items_after_battle(0)`.
- `save_ein_wrap` (`0x0040179D`) → `HeapAlloc(0x694)` → `memcpy` aus `0x00AD09E8` → `kampa_lsdll_call(path, 1)` (`save_ein`). *(Leak **`[K2]`**!)*
- `save_kampa_and_destroy_heap` (`0x0040186D`) → identisch zu `0x0040179D`, zerstört danach `hHeap` (nur bei Programmende).
- `add_unit_from_db(int item_id, const char *name)` (`0x00401949`) → lädt **`<DW_BIN_PATH>lsdll.dll`** per `LoadLibraryA`, ruft `load_einheit(&DW_STATE, item_id, name)` auf `ein.key`/`ein.dat` und entlädt `lsdll.dll` direkt wieder (**`[K17b]`**).
- `kampa_lsdll_call(const char *path, int mode)` (`0x00401B01`): Switch `0` `load_kampa`, `1` `save_kampa`, `2` `load_ein`, `3` `save_ein` *(Hinweis: `0x00401680`/`0x0040179D` übergeben `0`/`1`, also `load_kampa`/`save_kampa`, welche das `0x694`-B-Headerfeld `0x00458A30`/`0x00458A34` direkt serialisieren)*.

---

## 7. Vollständiger Bug- & Sicherheits-Audit (`[K1..K10]` + Neu-Funde `[K11..K17]`)

### 7.1 Überprüfung der bestehenden Einträge `[K1..K10]`

| ID | Status | Schwere | VA(s) | Verifizierter Befund & Fix-Strategie |
|---|---|---|---|---|
| **`[K1]`** | **Bestätigt** | **Kritisch** | `0x0040D733`, `0x0040D746..0x0040D77F` | `tmpnam(NULL)` (in aktiver Binary auf `C6 00 5F 90 90` gepatcht, Backup hat `A1 BC 13 AD 00`). Es fehlen weiterhin **alle NULL-Checks** nach `CreateFileMappingA` & `MapViewOfFile` vor `memset(NULL, 0xFF, 1000)`. **Fix:** NULL-Checks ergänzen (bzw. `smackw32`-Proxy-Hook / anonyme Mapping ohne Dateinamen). |
| **`[K2]`** | **Bestätigt** | **Hoch** | `0x004017B3..0x0040186C` | `save_ein_wrap` allokiert `0x694` B auf `hHeap` (`0x00AD13B4`) ohne `HeapFree`. **Fix:** `HeapFree(hHeap, 0, ptr)` nach `0x00401842`. |
| **`[K3]`** | **Bestätigt** | **Hoch** | `0x00424B74` | `ISTHAK` schreibt `DWORD PTR [eax*4 + 0xAD0F78] = 1` ohne Bounds-Check. Index `0` überschreibt `nachschub_difficulty`; Index `>= 36` trifft `item_discovered[28]` / `campaign_score`. *(Original-Skript nutzt `1..35`.)* **Fix:** `1 <= n && n <= 35` prüfen. |
| **`[K4]`** | **Bestätigt** | **Hoch** | `0x00424642..0x004246CC` | `UNIT`-Namensschleife stoppt bei `0x28` (40 Zeichen) ohne `buf[40] = '\0'`. Trifft **20×** im Original-Skript (`"Novizen/Krieger vom Orden des Reinigenden Lichts"`). **Fix:** 41+-B-Puffer + explizites `'\0'` nach Schleife. |
| **`[K5]`** | **WIDERLEGT (False Positive)** | — | `0x0042E7A4..0x0042E866` | **Korrektur gegenüber Kapitel 04:** `compact_items` **nullt** die Rest-Slots `items[j..99]` korrekt in der Schleife **`0x0042E83D..0x0042E858`** (`mov DWORD PTR [eax*4 + 0xAD09F0], 0`). Kein Bug vorhanden! |
| **`[K6]`** | **Bestätigt** | **Hoch** | `0x00423795..0x004238B2` | `scr_trim_line` dekrementiert 16-Bit-Index `[ebp-4]` ohne `len == 0`-Check. Sowohl `"//"` als auch reine Leerzeichen/`">>>"`-Zeilen führen zu `0xFFFF` → liest/nullt `0x00FD5F7F`. **Fix:** `if (len == 0) return;` vor `0x00423822`. |
| **`[K7]`** | **Präzisiert** | Mittel | `0x0042492A..0x0042498F` | **Korrektur gegenüber Kapitel 04:** `0x0043DB60` ist **`strcspn`**, nicht `strchr`! Fehlt ein Komma in `KARTE`, liefert `strcspn` `strlen(line)`, `inc eax` ergibt `len + 1`, und `scr_trim_line(len + 1)` führt `memmove(buf, buf + len + 1, 0x100 - (len + 1))` aus — verschiebt Müll hinter dem `'\0'` (und riskiert bei `len >= 256` ~4-GB-Underflow). **Fix:** `if (idx >= len) return -2;` vor `scr_trim_line`. |
| **`[K8]`** | **Bestätigt (erweitert)** | Mittel | `0x0040CC72..0x0040CCAB`, `0x0040C264..0x0040C289`, `0x0040C6A6..0x0040C6CB` | Unbegrenztes `strcat` in `[ebp-0x164]` (`0x108` B) direkt vor `STARTUPINFOA` (`[ebp-0x5C]`) in **allen drei** Launcher-Funktionen. **Fix:** `snprintf` mit Kapazität `0x108`. |
| **`[K9]`** | **Bestätigt** | Mittel | `0x0040BB2E`, `0x0040D17B`, `0x00421ECD`, `0x0040C3E8..0x0040C497`, `0x0040CA53` | `KEY_ALL_ACCESS` (`0xF003F`) für reine HKLM-Lesezugriffe (inkl. CD-Checks `0x00421E54`/`0x004223E9`); `CreateProcessA` mit unquoteten Pfaden (Leerzeichen brechen Launch) und stillem `GetLastError()`-Drop (`0xAD0738 = 0`). **Fix:** `RegOpenKeyExA(KEY_READ)`, Pfad in `"` quoten, Fehlermeldung bei `!CreateProcessA`. |
| **`[K10]`** | **Bestätigt** | Niedrig | `0x00438F62`, `0x0043933E` (`0x4393DE`/`0x439471`) | `EnumDisplaySettingsA` bereits gepatcht; hartcodiertes `"c:\\dw.pal"` (76 B) schlägt ohne Adminrechte still fehl; Tippfehler `GOTO TAG 133a` in `kampagne.scr` L1659/1679. **Fix:** `dw.pal` nach `%TEMP%` bzw. App-Ordner umleiten. |

### 7.2 Neu gefundene Bugs (`[K11..K17]`)

| ID | Schwere | VA(s) | Ursache & Gameplay-/Sicherheits-Auswirkung | Fix-Strategie |
|---|---|---|---|---|
| **`[K11]`** | **Hoch (Gameplay!)** | `0x00424A23..0x00424AE6`, `0x004246E7..0x00424736`, `0x0040DD40..0x0040DD5E` | **`RESET` zerstört `current_tag_num` und `DW_STARTARMEE` bei allen 5 Passwort-Starts (`SARDASIL`, `MERGURIN`, `ELIANHAY`, `MITHRIL`, `GANDALON`).** `RESET` nullt ganz `0x00AD09E8` (`0x694` B → `*tag_num = 0`, `0xAD0F74 = 0`) und stellt **nur** `0xAD0F78 = DW_NACHSCHUB` wieder her (nicht `0xAD0F74`!). Alle nachfolgenden `UNIT`-Zeilen prüfen `*tag_num == 0` und geben daher **immer** die `Leicht`-Armee (`DW_STARTARMEE = 0`) — z. B. immer 2× `Adlige Armbrustschützen`, 1× `Ordensmeister`, 0× `Ritter`, 1× `Druidenzirkel`. | In `RESET` vor `memset` `tag_num`/`tag_sub` sichern oder nach `memset` `0x00AD0F74 = 0x00AD1338` (`DW_STARTARMEE`, bzw. gewünschte Schwierigkeit) restaurieren. |
| **`[K12]`** | **Hoch (Stack-BOF)** | `0x0040F273..0x0040F365` | **`save_highscore` Stack-Buffer-Overflow & Textmodus-Korruption:** `sprintf(buf, "%s\n%s\n%d\n", name, date, score)` schreibt bis zu **~535 B** (zwei `0x104`-B-Felder + int) in einen nur **`0x104`-B (260 B)** großen Stack-Puffer `[ebp-0x208]` direkt unter `filename[260]` (`[ebp-0x104]`). Zudem erzeugt XOR-`0xFF` im `"wt"`-Textmodus bei `0xF5` → `\n`, `0xF2` → `\r` und `0xE5` → **`0x1A` (EOF)** eine kaputte/abgeschnittene `highscore.000`. | `snprintf` mit >= 540-B-Puffer nutzen und `highscore.000` binär (`"wb"`/`"rb"`) bzw. mit Escaping speichern. |
| **`[K13]`** | **Kritisch / Hoch** | `0x0040F55A..0x0040F6B4` | **`load_highscore` 524-B-OOB-Write über Palette & Datenverlust:** Schleife läuft `i = 0..9`. Beim Einfügen an Rang **`i = 9`** kopiert der Code nach `highscore[i + 1]` = **`highscore[10]`** (`0x004F4210..0x004F441B`) — überschreibt **524 B**, darunter die gesamte 256-Farben-RGBA-Palette **`0x004F4210`**! Außerdem überschreibt die nächste Iteration `i + 1` direkt beim Einlesen aus der Datei, sodass der verdrängte Rang **gelöscht** statt nach unten verschoben wird. | `if (i + 1 < 10)` prüfen und korrekt von hinten nach vorne (`for j = 9; j > i; j--`) verschieben. |
| **`[K14]`** | **Mittel** | `0x0042E867..0x0042E9E3` | **`dismiss_unit_for_points` Division-by-Zero & Item-Verlust:** `idiv ebx` @ `0x0042E952` teilt ungeprüft durch `StaticUnit+0x05` (`max_elem`). Zudem wird vor dem Nullen der Einheit **nur Slot 0** (`DynamicUnit+0x0C`) in den Pool zurückgelegt; eventuelle Items in Slots `1..4` (`+0x0D..+0x10`) gehen still verloren. | `if (max_elem > 0)` prüfen und Schleife über Slots `0..4` ausführen. |
| **`[K15]`** | **Mittel** | `0x0042E750..0x0042E7A3` | **`add_item(int pos, int item_id)` ohne Bounds-Check & stiller Überlauf:** Keine Prüfung von `0 <= pos < 100`; bei vollem 100-Slot-Pool wird `items[99]` beim Rechts-Shift stillschweigend verworfen. | `if (pos < 0 || pos >= 100) return;` prüfen und bei `items[99] != 0` Warnung/Block. |
| **`[K16]`** | **Niedrig / Mittel** | `0x0040F114..0x0040F1E9` | **`scr_fgets` XOR-`0xFF`t veralteten Puffer bei EOF:** Rückgabewert von `fgets` wird erst bei `0x0040F1E9` zurückgegeben — bei `NULL` (EOF) wird der vorherige Zeileninhalt in `buf` erneut XOR-`0xFF`-invertiert. | Direkt nach `0x0040F129`: `if (!ret) return NULL;`. |
| **`[K17]`** | **Niedrig / Mittel** | `0x0040173F..0x00401786`, `0x00401949..0x00401AC3` | (a) `load_ein_wrap` prüft `g_ext_hdr_ptr != NULL` (`0x00458A30`) vor `memcpy` nicht (Crash falls `lsdll.dll` Länge > 0 ohne Zeiger liefert). (b) `add_unit_from_db` ruft für jede einzelne `UNIT`-Zeile (337×) `LoadLibraryA("lsdll.dll")` + `FreeLibrary` auf. | (a) NULL-Check ergänzen. (b) `lsdll.dll`-Handle in `smackw32`-Proxy oder App-Lifetime cachen. |
