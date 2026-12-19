# Demonworld 1 (v1.31) — Full-REA 09: `lsdll.dll`, Launcher (`demonworld.exe` / `dxyz.exe`), `ddf.exe` & Binärformate

> **Ziel-Binaries (alle PE32 i386, MSVC Linker 4.20 Debug-Builds mit `ILT`, `dbgheap.c` & Assert-Strings):**
> - `lsdll.dll` (`192.512 B`, SHA-256 `ad9b1f4f…6af8c2af`, Timestamp `0x34E96809` = 1998-02-17 10:35:53 UTC, ImageBase `0x10000000`, EP `0x1000F630`, SizeOfImage `0x00032000`, PDB-String `D:\MSDEV\projekte\demonworld\lsdll\Debug\lsdll.pdb`)
> - `demonworld.exe` (`364.032 B`, SHA-256 `99c53f22…c7f2f578a`, Timestamp `0x34D1A717` = 1998-01-30 10:10:31 UTC, ImageBase `0x00400000`, EP `0x004093C0`, SizeOfImage `0x00068000`)
> - `dxyz.exe` (`364.032 B`, SHA-256 `99c53f22…c7f2f578a` — **100 % byte-identisch** zu `demonworld.exe`!)
> - `ddf.exe` (`91.648 B`, SHA-256 `40da8c9a…9c9da5c22`, Timestamp `0x34384605` = 1997-10-06 01:59:33 UTC, ImageBase `0x00400000`, EP `0x00402C00`, SizeOfImage `0x0001F000`)
> - `ZLIB.DLL` (`37.888 B`, SHA-256 `c11a94ca…f2e21bf84e`, Timestamp `0x3234A060` = 1996-09-09 22:55:28 UTC, ImageBase `0x10000000`, 27 Exporte: `#2 compress` @ `0x10008350`, `#26 uncompress` @ `0x10008400`)
>
> **Querverweise:** Vertieft das `DW_STATE`-ABI aus [04_campaign_saveload_exes.md](04_campaign_saveload_exes.md) sowie die `lsdll.dll`-Wrapper und den Prozess-Round-Trip aus [08_kampagne_exe.md](08_kampagne_exe.md).  
> **Calling Convention:** Alle Exporte und internen Hilfsfunktionen in `lsdll.dll` nutzen `__cdecl` (Standard-MSVC-4.20-Prolog).

---

## 1. `lsdll.dll` — Vollständige Reverse-Engineering-Architektur

### 1.1 PE-Layout & Imports

| Sektion | VA | VSize | Raw | RSize | Chars | Inhalt |
|---|---|---|---|---|---|---|
| `.text` | `0x10001000` | `0x26770` | `0x00400` | `0x26800` | `0x60000020` | `ILT` (`0x10001000..0x10001081`, 26 Thunks), 26 App-Funktionen (`0x10001110..0x1000C121`), MSVC-4.20-Debug-CRT (ab `0x1000EE40`) |
| `.rdata` | `0x10028000` | `0x01EA7` | `0x26C00` | `0x02000` | `0x40000040` | Read-only-Daten |
| `.data` | `0x1002A000` | `0x04D98` | `0x28C00` | `0x03600` | `0xC0000040` | Strings, globale Puffer (`DW_STATE`-Kopie, `EXT_DESC`-Kopie `0x1002D770`/`0x1002D790`) |
| `.idata` | `0x1002F000` | `0x00B98` | `0x2C200` | `0x00C00` | `0xC0000040` | 3 importierte DLLs |
| `.reloc` | `0x10030000` | `0x01DED` | `0x2CE00` | `0x01E00` | `0x42000040` | Relokationen |

**Importierte DLLs:**
- **`KERNEL32.dll` (79 Imports):** Datei-/Mapping-I/O (`CreateFileA`, `ReadFile`, `WriteFile`, `SetFilePointer`, `GetFileSize`, `MoveFileA`, `DeleteFileA`, `CreateFileMappingA`, `MapViewOfFile`, `UnmapViewOfFile`, `CloseHandle`), Heap (`HeapAlloc`, `HeapFree`, `HeapReAlloc`, `HeapValidate`), CRT-Debug-Unterstützung (`IsBadReadPtr`, `IsBadWritePtr`, `DebugBreak`, `OutputDebugStringA`).
- **`USER32.dll` (1 Import):** `MessageBoxA` (`0x1002F3FC`) — ausschließlich für `"Zip Error"`- und `"Warnung"`-Meldungen (`"Einheitenmaximum erreicht."`, `"Basenmaximum erreicht."`).
- **`zlib.dll` (2 Imports per Ordinal):**
  - `#2` (`compress`, IAT `0x1002F42C`, Thunk `0x1000EBB2`)
  - `#26` (`uncompress`, IAT `0x1002F430`, Thunk `0x1000EBAC`)

### 1.2 Vollständige Export-Tabelle (9 Exporte, `base = 1`, alle `__cdecl`)

| Ord | Name | ILT-VA | Reale VA | Rekonstruierte Signatur & Rückgabewert |
|---|---|---|---|---|
| `#1` | `fin_load` | `0x1000106E` | `0x100015D8` | `int fin_load(...)` — finalisiert Laden nach `load_ein`/`load_gam` (Objekte, Einheiten-Nachbearbeitung, `add_satellite_hex_element` @ `0x10009CFF`) |
| `#2` | `load_add_ein` | `0x10001037` | `0x1000248B` | `int load_add_ein(DW_STATE *st, int owner, const char *path)` — lädt zusätzliche Armee hinzu (Sonderfälle `"temp.iso"`, `"Arquebusier"`, `"Bogenschütze 1..3"`, `"ORDENS"`, `"QUERIN"`, `"KOPIE"`, `"BAUM"`; `MessageBoxA` bei Einheiten-/Basenmaximum) |
| `#3` | `load_ein` | `0x1000104B` | `0x10004B35` | `int load_ein(const char *path, int add_mode, DW_STATE *st)` — lädt Chunk `0` (`Einheiten`) aus Armee-Datei; bei `add_mode == 0` werden alle 4 Live-Arrays vorher genullt |
| `#4` | `load_einheit` | `0x10001005` | `0x10008E08` | `int load_einheit(DW_STATE *st, int unit_id, char *name)` — sucht und lädt eine Einheitenvorlage aus `EIN.KEY`/`EIN.DAT` (bzw. `E12.KEY`/`E12.DAT`); gibt Slot-Index oder negativen Fehlercode (`-2` `.dat`-Fehler, `-3` `.key`-Fehler, `-4` `unit_id`-Mismatch, `-5` nicht gefunden) zurück |
| `#5` | `load_gam` | `0x10001041` | `0x100053BD` | `int load_gam(char *path, int flags, DW_STATE *st)` — entpackt `"ZIP"`-Container (`0x1000BA17`) und liest Chunks `0..9` via Sprungtabelle `0x10008191` |
| `#6` | `load_kampa` | `0x1000105A` | `0x10001110` | `int load_kampa(const char *path, DW_STATE *st, void **ext_ptr, uint32_t *ext_len)` — liest Chunk `0` (Armee) und Chunk `6` (`0x694`-B-Kampagnen-Header via `HeapFree`+`HeapAlloc`) |
| `#7` | `save_ein` | `0x10001055` | `0x10005048` | `int save_ein(const char *path, int unused, DW_STATE *st)` — kopiert Nicht-`0`-Chunks in `"c:\dwtemp.tmp"`, ersetzt Chunk `0`, löscht Original und führt `MoveFileA` aus |
| `#8` | `save_gam` | `0x10001078` | `0x10008286` | `int save_gam(const char *path, int full_mode, DW_STATE *st)` — serialisiert alle Spiel-Chunks (s. 1.4), bettet `savegame.000` als Chunk `8` (`"C2EINHEIT"`) ein und komprimiert die Datei in-place via `zip_file` (`0x1000BDBD`) |
| `#9` | `save_kampa` | `0x10001050` | `0x100014B6` | `int save_kampa(const char *path, DW_STATE *st, const void *ext_ptr, uint32_t ext_len)` — schreibt Chunk `0` (`Einheiten`) und optional Chunk `6` (`"Add from Kampa"`) |

### 1.3 Interne Schlüssel-Funktionen (`0x10009CFF..0x1000C121`)

| ILT | VA | Rekonstruierte Rolle |
|---|---|---|
| `0x10001023` | `0x10009CFF` | `add_satellite_hex_element(int unit_idx, int dx, int dy)` — legt Zusatz-Element (Byte `0x00 = 0xFF`, `dx` @ `+0x0F`, `dy` @ `+0x11`) für Großkreaturen an (z. B. `sub_type == 0x1F` → 7-Hex-Ring) |
| `0x10001046` | `0x10009FC9` | `init_state_globals(DW_STATE *st)` — spiegelt alle Pointer/Zähler aus `DW_STATE` in DLL-Globals (`0x1002D52C..0x1002D850`) und kopiert `EXT_DESC` (`version == 1`: `0x18` B nach `0x1002D770` + `0xA4` B nach `0x1002D790`; sonst Legacy-12-B nach `0x1002D774`) |
| `0x10001028` | `0x1000A18E` | `writeback_state_globals(DW_STATE *st)` — schreibt modifizierte Pointer/Zähler und `EXT_DESC` zurück in `DW_STATE` |
| `0x1000100A` | `0x1000A289` | `write_units_chunk(HANDLE hFile, int flag)` — schreibt Chunk `0` (`"Einheiten"`), alle aktiven Einheiten (`StaticUnit+0x02 > 0`) mit `StaticUnit` (`0x75` B), `DynamicUnit` (`0x2D` B), `UnitMod` (`0x168` B) und `max(max_elem, elem_count)` `Element`-Records (`0x41` B) |
| `0x10001014` | `0x1000B911` | `normalize_upper_strip_quotes(char *s)` — `_strupr(s)`, überspringt führende `' '`, entfernt `'"'` (**Bug `[L5]`!**) |
| `0x1000105F` | `0x1000B99A` | Namens-Nachbearbeitung für `UnitMod+0` (aufgerufen in `load_einheit` @ `0x100095F2`) |
| `0x10001032` | `0x1000BA17` | `unzip_file(char *path)` — prüft 3-B-Magic `"ZIP"`, entpackt via `zlib!#26` (`uncompress`) über **`c:\tmpuzip.001`** → **`c:\tmpuzip.000`** (max. `0x100000` B = **1 MB**!) und überschreibt `path` mit `"c:\\tmpuzip.000"` (**Bugs `[L3]`, `[L4]`!**) |
| `0x1000101E` | `0x1000BDBD` | `zip_file(const char *path)` — komprimiert via `zlib!#2` (`compress`) mit 3-B-Magic `"ZIP"` über **`c:\tmpuzip.000`** (max. `0xFFFFD` B) und überschreibt `path` in 256-B-Blöcken (**Bugs `[L3]`, `[L4]`!**) |

### 1.4 Chunk-Format für Savegames (`.gam` / `.kam` / `.ein`)

Jede Datei besteht aus einer Folge selbstbeschreibender Chunks mit einem **28-Byte-Header (`0x1C` B)**:
- `+0x00` (`uint32_t`): `chunk_id` (`0..9`)
- `+0x04` (`uint32_t`): `chunk_size` (**inklusive** der 28-Byte-Headerlänge!)
- `+0x08` (`char[20]`): NUL-terminierter Chunk-Name

| ID | Name in `save_gam` | `load_gam`-Handler (`0x10008191`) | Inhalt |
|---|---|---|---|
| `0` | `"Einheiten"` | `0x100055D6` | `uint32_t count` + pro Einheit: `uint32_t slot`, `StaticUnit` (`0x75`), `DynamicUnit` (`0x2D`), `UnitMod` (`0x168`), `Element[max(max_e, cnt_e)]` (`0x41`) |
| `1` | `"Objektstrukturen"` | `0x1000702F` | Kartenobjekte / Strukturen (`.nin`-Referenzen) |
| `2` | `"MAP Elemente"` | `0x100073B9` | `GroundTile`-Raster (`.nin`-Referenzen) |
| `3` | `"Terrestrukturen"` | `0x10007A4B` | Terrain-Basisstrukturen |
| `4` | `"HASCH Elemente"` | `0x10007DD6` | Hash-/Lookup-Elemente (Deckelung `0x2710` = 10.000) |
| `5` | `"Events TR + Boden"` | `0x10007C2C` | Terrain-/Boden-Events (Deckelung `0x200` = 512) |
| `6` | `"Add from Kampa"` | `0x10008152` *(in `load_gam` übersprungen!)* | **`0x694`-B-Kampagnen-Zustandsblock** (`0x00AD09E8` in `Kampagne.exe`, s. Kap. 08) |
| `7` | `"Timerwerte"` | `0x10005593` | Spiel-/Zug-Timer & gepackte Globals |
| `8` | `"C2EINHEIT"` | `0x10007ED8` | Eingebettetes `savegame.000` (beim Speichern in 4-B-Schritten kopiert → **`[L9]`**) |
| `9` | `"Paletten"` | `0x10008059` | `EXT_DESC`-Body (`0x50` B ab `+0x50`) + 10 Puffer (Slot `7` variabel per `HeapAlloc` für den Text-Zeiger `0x4F9E90`) |

**Speicher-Komprimierung (`zip_file` / `unzip_file`):**
- Magic: 3 Bytes ASCII **`"ZIP"`** (`5A 49 50`), unmittelbar gefolgt vom Standard-zlib-Stream (`78 9C ...`) ohne gespeicherte Dekompressionslänge.
- Ohne `"ZIP"`-Magic liest `unzip_file` die Datei unverändert direkt ein (Rückgabe `1`).

### 1.5 Bug- & Sicherheits-Audit (`lsdll.dll`, `[L1..L10]`)

| ID | Schwere | VA(s) in `lsdll.dll` | Befund & Auswirkung | Fix-Strategie |
|---|---|---|---|---|
| **`[L1]`** | **Kritisch** | `0x10008F66..0x10009044` | **Stack-Buffer-Overflow in `load_einheit`:** Das lokale `KeyEntry`-Array `[ebp-0x5444]` fasst exakt **`500 × 43 B = 21.500 B`**. Die Lese-Schleife prüft `count < 500` **nicht**, obwohl `EIN.KEY`/`E12.KEY` **`750` Slots (`32.250 B`)** besitzen → >500 gültige Einheiten überschreiben `hKey` (`[ebp-0x48]`) und die Rücksprungadresse. | `if (count >= 500) break;` bzw. dynamisches Heap-Array. |
| **`[L2]`** | **Hoch** | `0x10009C9C..0x10009CBA` | **Handle-Leak & Double-Close im Fehlerpfad von `load_einheit`:** Prüft `hDat` (`[ebp-0xC]`) auf gültigen Wert, übergibt dann aber fälschlich **`hKey` (`[ebp-0x48]`)** an `CloseHandle` → `hDat` bleibt offen, `hKey` wird zweimal geschlossen. | `mov eax, [ebp-0xc]` statt `[ebp-0x48]`. |
| **`[L3]`** | **Hoch** | `0x1000BB1A`, `0x1000BBC3`, `0x1000BF31` | **Hardcodiertes 1-MB-Limit & `C:\`-Temp-Pfade:** Sowohl `unzip_file` als auch `zip_file` erzeugen `CreateFileMappingA` mit fixer Größe `0x100000` (1 MB) für **`c:\tmpuzip.000`** / **`c:\tmpuzip.001`**. Größere Savegames scheitern mit `Z_BUF_ERROR`; fehlende Schreibrechte auf `C:\` brechen Speichern/Laden komplett ab. | Auf `%TEMP%` bzw. In-Memory-zlib (`compress2`/`uncompress` auf wachsendem Heap-Puffer) umstellen. |
| **`[L4]`** | **Hoch** | `0x1000BB15`, `0x1000BBD8..0x1000BC85`, `0x1000BD95`, `0x1000C03B` | **Dateikorrumpierungs-, Leak- & BOF-Risiken in `zip_file`/`unzip_file`:** (a) Fehlende `UnmapViewOfFile`- und `DeleteFileA`-Aufrufe bei zlib-Fehlern. (b) Kein `INVALID_HANDLE_VALUE`-Check nach `CreateFileA("c:\\tmpuzip.001")` (`0x1000BB15`). (c) `zip_file` überschreibt die Zieldatei direkt per `CREATE_ALWAYS` (`0x1000C03B`) in 256-B-Chunks — bei Disk-Full/Fehler ist der alte Spielstand zerstört. (d) `unzip_file` führt `strcpy(path, "c:\\tmpuzip.000")` (`0x1000BD95`) auf dem **Aufrufer-Puffer** aus (Crash bei String-Literal oder `< 15 B`). | Fehlerpfade sauber aufräumen, atomares Temp-Write + `ReplaceFile`, separates `out_path`-Argument. |
| **`[L5]`** | **Hoch** | `0x1000B911..0x1000B998`, `0x1000909D` | **OOB-Read / fehlendes NUL in `normalize_upper_strip_quotes`:** Schleife prüft `s[dst] != '\0'` statt `s[src] != '\0'` und schreibt am Ende **kein `s[dst] = '\0'`**. Bei führenden Leerzeichen oder `'"'` liest `s[src]` über das String-Ende hinaus und korrumpiert das Ziel. Außerdem mutiert `load_einheit` (`0x1000909D`) damit den `const char *name` des Aufrufers in-place. | `while (s[src] != '\0')`, abschließend `s[dst] = '\0'`; lokale Kopie in `load_einheit`. |
| **`[L6]`** | **Mittel** | `0x10009565..0x100095B7` | **Off-by-One in `load_einheit`:** Akzeptiert `name_len <= 0x50` (80) und schreibt danach `UnitMod[name_len] = '\0'` — bei genau 80 Zeichen wird das erste Byte von **`UnitMod+0x50`** (`display_name`) überschrieben. | Grenze `< 0x50` (79) prüfen. |
| **`[L7]`** | **Mittel** | `0x10005048..0x10005341` | **Hardcodiertes `"c:\dwtemp.tmp"` & destruktives `MoveFileA` in `save_ein`:** Kopiert Temp-Dateinamen aus `0x1002AB2C`, **löscht erst die Originaldatei** (`0x10005328`) und ruft dann `MoveFileA("c:\\dwtemp.tmp", target)` auf. Scheitert ohne `C:\`-Schreibrechte oder laufwerksübergreifend — mit totalem Datenverlust der Zieldatei! | Temp-Datei im selben Verzeichnis wie `target` anlegen und atomar ersetzen (`MoveFileExA(MOVEFILE_REPLACE_EXISTING)`). |
| **`[L8]`** | **Mittel** | `0x100053BD..0x10008285` | **5× `HeapAlloc`, 0× `HeapFree` & ungeprüfte `ReadFile`-Ziele in `load_gam`:** Chunk `9` (`0x100080D8..0x10008127`) allokiert Slot `7` ohne Bounds-/NULL-Check und liest Slots `0..9` direkt in die Zielzeiger aus `EXT_DESC`. | Vorherige Puffer freigeben; vor jedem `ReadFile` Pointer `!= NULL` prüfen. |
| **`[L9]`** | **Mittel** | `0x10008CE8..0x10008D77` | **4-Byte-Syscall-Schleife in `save_gam`:** Kopiert `savegame.000` in Chunk `8` (`"C2EINHEIT"`) mit je einem `ReadFile`/`WriteFile`-Aufruf pro 4 Bytes (zehntausende Kernel-Übergänge pro Speichervorgang!). | 64-KB-Puffer verwenden. |
| **`[L10]`** | **Niedrig** | `0x100013A3..0x100013F5`, PDB | **`load_kampa` ohne `HeapAlloc`-NULL-Check** vor `ReadFile` in Chunk `6`; unnötiger MSVC-4.20-Debug-CRT-Overhead (`dbgheap.c`, `IsBadReadPtr`). | NULL-Check nach `HeapAlloc`; Release-Reimplementierung in Reborn. |

---

## 2. `demonworld.exe` (inkl. `dxyz.exe`) & `ddf.exe`

### 2.1 Vergleich `demonworld.exe` vs. `dxyz.exe`

- Beide Dateien sind exakt **`364.032 B`** groß und teilen denselben SHA-256-Hash **`99c53f22a19186b94700055c93a6378885112fad99be273ac790020c7f2f578a`** — **`dxyz.exe` ist eine unveränderte 1:1-Kopie des Launchers `demonworld.exe`** (vermutlich ein Installer-/Bonus-CD-Alias oder Überbleibsel aus dem Release-Build).

### 2.2 `demonworld.exe` — Ablauf, Dialoge, Buttons, Registry & CD-Checks

- **`WinMain` (`0x00401000..0x004011A8`):**
  1. Single-Instance-Prüfung über named FileMapping **`"MyTestMap"`** (32 B); bei `ERROR_ALREADY_EXISTS` (`0xB7`) sofortige Rückkehr (`0`).
  2. Spielt `startup.wav` asynchron via `WINMM.dll!#2` (`PlaySoundA`, Flags `0x20001`).
  3. Erstellt Font `"Arial"` (`15 px`, Weight `600`) und öffnet Hauptdialog Resource **`0x65`** (Proc **`0x004011A9`**).
  4. Beim Beenden: spielt `<DW_BIN_PATH>ende.wav` synchron (`0x20000`) ab.

- **Hauptdialog-Buttons (`WM_COMMAND` in `0x004011A9`, Sprungtabellen `0x0040198F` & `0x004019D7`):**

| Control-ID | Handler-VA | Aktion / Zielprozess |
|---|---|---|
| `2` (`0x002`) | `0x0040153E` | Spielstand-Laden-Dialog (`0x78`, Proc `0x00405786`) — benötigt `g_installed != 0` |
| `4` (`0x004`) | `0x004014CC` | Startet `<DW_BIN_PATH>dw1.exe` (Einzel-/Mehrspieler) über `launch_exe` (`0x00402A9A`) |
| `6` (`0x006`) | `0x00401578` | Beendet Launcher (`EndDialog(hwnd, 6)`) |
| `9` (`0x009`) | `0x00401589` | Öffnet Homepage `http://www.ikarion.com` über aus `HKCR\HTTP\shell\open\command` gelesenen Browser |
| `1002` (`0x3EA`) | `0x00401492` | Neue-Kampagne-Dialog (`0x72`, Proc `0x00402BAA`: Schwierigkeit `Leicht`/`Mittel`/`Schwer` für `Zeit`, `Stärke`, `Nachschub`, `Startarmee` → schreibt `DW_ZEIT`, `DW_STAERKE`, `DW_NACHSCHUB`, `DW_STARTARMEE` & startet `kampagne.exe`) |
| `1014` (`0x3F6`) | `0x004015AB` | CD2-Prüfung (`MOVIES\intro.smk`) und Start von **`ddf.exe intro.smk`** |
| `1033` (`0x409`) | `0x0040180F` | **Optionen-Dialog** (`0x74`, Proc `0x00403B5A`: schreibt `DW_COLDEEP`, `DW_AUFHEX`, `DW_ANIHEX`, `DW_AUFISO`, `DW_ANIISO`, `DW_MUSIK`, `DW_FX`, `DW_SPRACH`) |
| `1034` (`0x40A`) | `0x00401876` | **Passwort-Dialog** (`0x77`, Proc `0x004049ED`: prüft die 5 Akt-Passwörter `SARDASIL`, `MERGURIN`, `ELIANHAY`, `MITHRIL`, `GANDALON` — gespeichert ab Dateioffset `0x136C8..0x13748` — und startet `kampagne.exe <PASSWORT>`) |
| `1035` (`0x40B`) | `0x0040182B` | Startet **`kampagne.exe credits`** |
| `1036` (`0x40C`) | `0x0040189E` | Startet **`kampagne.exe hiscore`** |
| `1045` (`0x415`) | `0x004018E9` | Startet **`kampagne.exe load`** |

- **Registry-Prüfung & -Initialisierung (`0x0040240D..0x00402A99`):**
  - Öffnet `HKLM\SOFTWARE\IKARION Software GmbH\Demonworld` mit **`KEY_ALL_ACCESS` (`0xF003F`)**.
  - Falls der Key neu angelegt wurde (`disp == 1` → Spiel nicht installiert), löscht er ihn sofort wieder (`RegDeleteKeyA`) und setzt `g_installed = 0` (`0x00415168`).
  - Liest 10 Pfad-Keys (`DW_BIN_PATH`, `DW_HEX_PATH`, `DW_ISO_PATH`, `DW_KAMPAGNE_PATH`, `DW_SAVEGAME_PATH`, `DW_HEX_LEVEL`, `DW_HEX_LEVEL_PATH`, `DW_MOVIE_PATH`, `DW_MOVIE_SHOW_PATH`, `DW_MOVIE_SPEAK_PATH`) und 13 DWORD-Optionen (`DW_COLDEEP` *(doppelt abgefragt!)*, `DW_AUFHEX`, `DW_ANIHEX`, `DW_AUFISO`, `DW_ANIISO`, `DW_MUSIK`, `DW_FX`, `DW_SPRACH`, `DW_ZEIT_EINZEL`, `DW_STAERKE_EINZEL`, `DW_ZEIT`, `DW_STAERKE`, `DW_NACHSCHUB`, `DW_STARTARMEE`).
- **CD-Checks:** Prüft CD1 über `hex_lib\` (`"Bitte legen Sie die\nDemonworld CD1 ein."`, `0x004013CF`/`0x004017A6`) und CD2 über `MOVIES\intro.smk` (`"Bitte legen Sie die\nDemonworld CD2 ein."`, `0x004015D7..0x0040166C`).
- **Vorschau-Leser für `single.lev` / `multi.lev` (`0x00401BD9`):** Lädt die eingebettete 8-Bit-Vorschau-BMP (`CreateDIBitmap`) für die Einzel-/Mehrspieler-Kartenauswahl (Parameter `" Netzwerk1"`).
- **Dateikopier-Helper (`0x00405F71`):** Kopiert in 64-KB-Stack-Puffer (`0x10000` B) mit Fehlermeldungen für Quell-/Zieldatei (`.KAM` Savegame-Verwaltung).

### 2.3 `ddf.exe` — Standalone-DirectDraw-Smacker-Player

> **Richtigstellung:** `ddf.exe` ist **kein** DirectDraw-Setup- oder Auflösungs-Testtool, sondern der **eigenständige Intro-/Demo-Videoplayer** (`"Demonworld Demo"`), der von `demonworld.exe` als `ddf.exe intro.smk` aufgerufen wird.

- **Imports:** `DDRAW.dll` (`DirectDrawCreate`), `GDI32.dll` (`GetSystemPaletteEntries`), `USER32.dll` (16), `KERNEL32.dll` (49) und **`smackw32.DLL` (9 Ordinals):** `#14` `_SmackOpen@12`, `#18` `_SmackClose@4`, `#19` `_SmackDoFrame@4`, `#21` `_SmackNextFrame@4`, `#23` `_SmackToBuffer@28`, `#27` `_SmackGoto@8`, `#28` `_SmackToBufferRect@8`, `#32` `_SmackWait@4`, `#38` `_SmackSoundUseDirectSound@4`.
- **Kommandozeilen-Parser (`0x00401410..0x00401514`):**
  - Default-Dateiname (`0x00414A70`): `"intro.smk"`, Token-Trennzeichen (`0x00414A84`): `" ,/\n"`.
  - Wandelt die gesamte Kommandozeile in Großbuchstaben um (`0x0040CDD0`).
  - Tokens mit `".SMK"` werden an den Puffer `[ebp-0x124]` angehängt (**Bug `[D7]`!**); Token `"LOOP"` setzt `g_loop = 1` (`0x00414A60`).
- **Playback-Pipeline (`0x00401576..0x00401CB1`):**
  1. `_SmackSoundUseDirectSound@4(NULL)` (`0x00401578`).
  2. `_SmackOpen@12(file, 0xFE000, -1)` (`0x0040158C`); bricht sofort ab, wenn `width > 640` oder `height > 480` (`0x004015BA..0x004015D3`).
  3. `DirectDrawCreate` → `SetCooperativeLevel(hwnd, 0x11 = DDSCL_EXCLUSIVE|DDSCL_FULLSCREEN|DDSCL_ALLOWREBOOT)` → **`SetDisplayMode(640, 480, 8)`** (`0x00401647..0x00401660`, **`[D6]`**).
  4. Dekodiert Frames über `SmackToBuffer` + `SmackDoFrame` + `SmackToBufferRect` in den DirectDraw-Surface-Speicher (nur solange `GetFocus() == hwnd`).

### 2.4 Bug-Register (`demonworld.exe` / `ddf.exe`, `[D1..D7]`)

| ID | Schwere | Binary / VA | Ursache & Auswirkung | Fix-Strategie |
|---|---|---|---|---|
| **`[D1]`** | **Hoch** | `demonworld.exe` `0x00402420..0x004024CF`, `0x004026A1`/`0x004026D2` | `RegCreateKeyExA(HKLM, ..., KEY_ALL_ACCESS)` scheitert ohne Adminrechte → `g_installed = 0` (alle Spiel-Buttons gesperrt!). Bei Fehlschlag von `0x00402486` wird trotzdem `RegCloseKey([ebp-0x24])` auf dem bereits geschlossenen Handle aufgerufen. `DW_COLDEEP` wird redundant zweimal abgefragt. | `RegOpenKeyExA(KEY_READ)` für Lesezugriffe; `RegCloseKey` in `if`-Zweig verschieben. |
| **`[D2]`** | **Mittel** | `demonworld.exe` `0x00402A9A..0x00402BA5` | `launch_exe` baut einen ungenutzten 1024-B-Befehlsstring per unbegrenztem `lstrcpyA`/`lstrcatA`, übergibt `lpApplicationName`/`lpCommandLine` unquotet an `CreateProcessA` (bricht bei Leerzeichen im Pfad) und **leakt `hProcess` + `hThread`**, falls `wait == 0` (`0x00402B46`). | Pfad quoten, Handles auch bei `wait == 0` schließen. |
| **`[D3]`** | **Niedrig** | `demonworld.exe` `0x0040100C..0x00401047` | Single-Instance-Check `"MyTestMap"` beendet sich bei zweitem Start still, ohne das bestehende Fenster in den Vordergrund zu holen. | `FindWindowA`/`SetForegroundWindow` ergänzen. |
| **`[D4]`** | **Niedrig** | `demonworld.exe` `0x004013CF`, `0x004015D7`, `0x00403B5A`, `0x004049ED` | Hardcodierte CD1-/CD2-Prüfungen (`hex_lib\`, `MOVIES\intro.smk`); mehrere UI-Tippfehler im Original (`"Auflösumg HEX"`, `"Aninmation Iso"`, `"Keien"`, inkonsistentes `"Password"`/`"Passwort"`). | In Reborn/Modern-Launcher weglassen bzw. korrigieren. |
| **`[D5]`** | **Info** | `demonworld.exe` == `dxyz.exe` | Beide EXEs sind **byte-identisch** (364.032 B, MSVC-4.20-Debug-Build). | Nur ein Launcher nötig. |
| **`[D6]`** | **Hoch** | `ddf.exe` `0x00401647..0x00401660` | Erzwingt exklusives **`640 × 480 × 8 bpp`** (`SetDisplayMode(0x280, 0x1E0, 8)`), was auf Windows 10/11 ohne `cnc-ddraw` fehlschlägt. | Via `cnc-ddraw` ausführen oder Video in Reborn nativ dekodieren. |
| **`[D7]`** | **Mittel** | `ddf.exe` `0x004014CE`, `0x00401578`, `0x004015BA..0x004015D3` | Unbegrenzte String-Verkettung von `".SMK"`-Tokens in `0x104`-B-Stackpuffer `[ebp-0x124]`; `_SmackSoundUseDirectSound@4(NULL)` ohne gültiges `HWND`; lehnt alle Videos `> 640×480` still ab. | Längenprüfung, gültiges `HWND`, flexible Auflösung. |

---

## 3. Verifizierte Binär- & Datenformate

### 3.1 `EIN.KEY` / `EIN.DAT` & `E12.KEY` / `E12.DAT` (Einheiten-Datenbank)

Beide Paare teilen exakt dasselbe Format — **426 / 426 Einheiten (338 `Ein` + 88 `E12`) wurden bytegenau ohne einzigen Fehler geparst**.

**Index-Datei (`EIN.KEY`, `E12.KEY`):**
- Feste Größe **`32.250 B`** = exakt **`750` Slots × `43 B` (`0x2B`)**:
  - `+0x00` (`char[35]`): Einheitenname (CP1252, in Anführungszeichen `"...`)
  - `+0x23` (`uint32_t`): Byte-Offset in `.DAT` (validiert `0..10.000.000`)
  - `+0x27` (`uint32_t`): Record-Größe in Bytes (validiert `117 <= size < 100.000`)
- Belegung: **`Ein.key`: 338/750** gültige Einträge (`Ein.dat` = `2.361.462 B`), **`E12.key`: 88/750** gültige Einträge (`E12.dat` = `513.707 B`), **0 Out-of-Bounds-Offsets**.

**Record-Layout in `EIN.DAT` / `E12.DAT` (sequenziell, unkomprimiert, unverschlüsselt):**

| Offset / Bereich | Größe | Typ / Inhalt |
|---|---|---|
| `+0x000` | `0x75` (117 B) | **`StaticUnit`** (`+0x01` owner, `+0x02` sub/type, `+0x05` `max_elem`, `+0x06` `elem_count`, `+0x0E..+0x17` Kampf-Stats, `+0x34` subtype, `+0x47` `uint16_t` `point_cost`, `+0x4D` `elem_ids[20]`) |
| `+0x075` | `max(max_e, cnt_e) × 0x41` | **`Element[]`** (je 65 B) |
| danach | `4 B` | `uint16_t pad` (`0`), `uint16_t anim_count` (z. B. `468` für `#0`, `126` für `#31`, `0` für `E12#51`) |
| danach | `anim_count × 2 B` | `uint16_t anim_sprite_ids[anim_count]` |
| danach | `2 B` | `uint16_t num_extra_blocks` (z. B. `4` für `#31`, `0` für `E12#51`) |
| danach | `num_extra_blocks × 0x297` | **Einheiten-Skript-/Animationsblöcke** (je **663 B**, Offset-Formel in `lsdll.dll @ 0x10009505`: `(((n*5)*8+n)*2+n)*8-n = 663*n`, beginnen mit ASCII-Label z. B. `"E01_0"`) |
| danach | **`0x3C` (60 B)** | **`uint32_t sound_event_table[15]`** (s. u.!) |
| danach bis Record-Ende | `4..80 B` | **`display_name`** (ohne NUL-Terminator; von `load_einheit @ 0x100095B7` terminiert) |

**Sound-/Event-Zuordnungsschema (`uint32_t[15]` vor `display_name`):**
- `slot[0..2]` (`+0x00..+0x08`): Bewegungs-/Bestätigungs-/Idle-Sound-IDs (häufigste: `188` = 145×, `171/174/173` = 79×, `182/226/183` = 58× in `Ein`)
- `slot[3..4]` (`+0x0C..+0x10`): Nahkampf-/Treffer-Sound-Paar (z. B. `29`, `602`, `42`, `41`, `28`, `52`)
- `slot[5]` (`+0x14`): Fernkampf-/Spezial-Sound (`0` = keiner; z. B. `582`, `585`, `238`, `581`, `513`)
- `slot[6]` (`+0x18`): Sekundärer Spezial-/Zauber-Sound (`0` = keiner; `587`, `262`)
- `slot[7]` (`+0x1C`): Tod-/Treffer-/Auswahl-Sound (`34`, `111`, `211`, `209`, `85`, `84`, `572`)
- **`slot[8..14]` (`+0x20..+0x38`):** Konstant **`[0, 2, 3, 4, 5, 6, 7]`** in **allen 426/426 Einheiten**!
- **Sound-Validierung:** Alle **94** eindeutigen Non-Zero-Sound-IDs (Bereich `28..602`) aus `Ein.dat` + `E12.dat` sind vollständig in [SOUND_CATALOG.md](../SOUND_CATALOG.md) (1.365 Einträge) vorhanden — **0 fehlende/ungültige Sound-IDs!**

**Festgestellte Daten-Anomalien in der Original-Datenbank (1997/1998):**
1. **`E12.dat` `#51` (`"Arquebusieranführer"`):** `max_elem == 0`, `elem_count == 0` **UND** `anim_count == 0`! (Gefahr von Division-by-Zero bei `max_elem`!)
2. **`E12.dat` `#86` (`"Schneekanone"`):** `anim_count == 0` (statisches Objekt).
3. **`Ein.dat` `#323` (`"Kuh 2\r\n`):** Buchstäbliches **eingebettetes `\r\n`** im Einheitennamen in `.KEY` **und** `.DAT`!
4. **Abgeschnittene 35-Byte-Schlüsselnamen (`key_name != display_name`):** **5 Einträge in `Ein.key`** (`#21`, `#24`, `#28`, `#101`, `#102` — 41–42 B real) und **2 Einträge in `E12.key`** (`#66` = 42 B, `#67` = 55 B).
5. **127 Namens-Duplikate in `Ein.dat`** (z. B. gepaarte Subtypen `26`/`27` = `0x1A`/`0x1B`, identisch zur Deduplizierung in `dw1.exe @ 0x0044F281`, sowie `#30`/`#129` `"Eisriese"` und `#335`/`#336` `"Selageth"`) und **3 Duplikate in `E12.dat`** (`#60..62`, `#64..65`, `#78..79`).
6. **`point_cost (+0x47) == 0`:** **26 Einheiten in `Ein.dat`** (Elementare, Kopien, Bosse mit Subtyp `26`/`27`) sowie **alle 88 Einheiten in `E12.dat`** (`Isog.exe` nutzt keinen Punkte-Pool).
7. **15 Einheiten mit komplett genullten Stats (`+0x0E..+0x18 == 0`):** `#316..#330` in `Ein.dat` (ausschließlich neutrale Dorf-/Tier-Ambiente-Einheiten).

### 3.2 `level.key` & `.lev`-Szenario-Archive (`level.lev`, `single.lev`, `single1.lev`, `multi.lev`)

**`level.key` (`960 B` = `48 × 20 B`):**
- `+0x00` (`char[16]`): `.DHX`-Dateiname (z. B. `"6_a_3.DHX\0"`, mit uninitialisiertem MSVC-Debug-Heap-Müll **`0xCD`** aufgefüllt!)
- `+0x10` (`uint32_t`): Map-Index `0..47`

**`.lev`-Container-Layout:**
- Kopf: Offset-Tabelle aus `(map_count × 3 + 2)` `uint32_t`-Einträgen (`offs[0] = table_size = first_payload_offset`).
- Pro Karte `i = 0..map_count-1`:
  - `offs[1 + 3*i + 0]`: **zlib-komprimiertes `.DHX`** — 4-Byte-`uint32_t uncompressed_size` + roher zlib-Stream (`78 9C ...`).
  - `offs[1 + 3*i + 1]`: **8-Bit-Vorschau-BMP** (`130 × 107 × 8 bpp`, `15.202 B`, leer in `level.lev`).
  - `offs[1 + 3*i + 2]`: **Szenario-Kurzbeschreibung** (CP1252-Klartext, leer in `level.lev`, da Kampagnen `TAGESBEFEHL` nutzen).

| Datei | Größe | Tabelle (`DWORD`s) | Karten | Vorschau-BMP | Beispiel `.DHX` (dekomprimiert) |
|---|---:|---:|---:|---|---|
| `level.lev` | `4.169.281 B` | `146` | **`48`** | — (0 B) | Map `#0`: `393.782 B` (`120 × 180` Hex, `560` Obj., `33` Einh.) |
| `single.lev` | `1.646.789 B` | `50` | **`16`** | `130×107×8` | Map `#0`: `564.036 B` (`180 × 180` Hex, `2.412` Obj., `138` Einh.) |
| `single1.lev` | `1.440.574 B` | `47` | **`15`** | `130×107×8` | Bonus-/Zusatz-Einzelspiel-Paket |
| `multi.lev` | `2.889.180 B` | `89` | **`29`** | `130×107×8` | Mehrspieler-Kartenpaket |

**`.DHX`-Header (nach zlib-Dekomprimierung):**
- `+0x00`: `uint16_t map_w` (`120`..`180`), `+0x02`: `uint16_t map_h` (`180`), `+0x04`: `uint16_t obj_count`, `+0x06`: `uint16_t unit_count`, `+0x08`: `uint32_t extra_count`.

### 3.3 `.12j` / `.12J` (Isometrische Kerkermissionen für `Isog.exe`)

Unkomprimierte Binärkarten; **10-Byte-Header** gefolgt von einer 19-Einträge-Systempalette (`RGBQUAD[19]` = `76 B`, identisch zu `c:\dw.pal`!) und Karten-/Objekt-/Einheitendaten:

| Datei | Größe | `w × h` | `obj` (`+0x04`) | `n2` (`+0x06`) | `npal` (`+0x08`) |
|---|---:|---:|---:|---:|---:|
| `berlak.12j` | `206.688 B` | `80 × 60` | `72` | `13` | `19` |
| `elkar.12j` | `219.600 B` | `75 × 75` | `344` | `16` | `19` |
| `elkar2.12j` | `203.621 B` | `62 × 65` | `228` | `11` | `19` |
| `harrane.12j` | `227.363 B` | `80 × 85` | `187` | `11` | `19` |
| `harrane2.12j` | `191.934 B` | `59 × 57` | `117` | `11` | `19` |
| `nordag.12J` | `227.345 B` | `80 × 80` | `439` | `15` | `19` |
| `sarrad.12J` | `233.149 B` | `100 × 72` | `276` | `18` | `19` |
| `Xeribodai.12J` | `333.615 B` | `127 × 126` | `1.127` | `45` | `19` |

### 3.4 `.ADP`-Musikdateien

Headerlose, rohe **Ikarion-4-Bit-IMA-ADPCM**-Streams (s. [01_sound_engine.md](01_sound_engine.md)): `KERKER.ADP` (`4.490.983 B`), `a.ADP` (`3.974.847 B`), `b.ADP` (`3.852.894 B`), `c.ADP` (`3.849.215 B`).

### 3.5 `Savegame/highscore.000..002`

Klartext-Zeilenformat (`name\nlevel\nscore\n`, CP1252), **byteweise XOR `0xFF`** (wobei `0x00`, `0x0A`, `0x0D` unverändert bleiben — s. Bug **`[K12]`** in Kap. 08!):
- **`highscore.000`** (`244 B`, 10 Einträge): Kampagnen-Highscore (`25000`..`2500`, leeres Level-Feld).
- **`highscore.001`** (`543 B`, 13 Einträge): Einzelspiel-Szenario-Bestwerte (12 Einträge mit Default `0`, 1 Eintrag `2091`).
- **`highscore.002`** (`92 B`, 3 Einträge): Entwickler-Testdatei mit `"Loudness"` / `"Blubber"` / `"Equator"` (je `5000` — **dasselbe `"LOUDNESS"`-Easter-Egg wie in `Kampagne.exe`**!).

### 3.6 `Kampa.cfg` & `kampa2.cfg`

Zeilenorientierte ASCII/CP1252-Konfigurationsdateien (Kommentar `//`, **866** nicht-leere Zeilen in `Kampa.cfg`, `656 B` in `kampa2.cfg`), geparst von `Kampagne.exe @ 0x0040754D`:
- **Audio- & Grafik-Archive:** `SND`/`NAME:`/`end_snd` (`ka_snd`), `GRF`/`NAME:`/`FULL`/`end_grf` (`kampa`).
- **Paletten-/Asset-Mapping:** `<id>,<name>` (587×) sowie Makro-Schleifen `LOOP:<start>,<count>,<step>` … `LOOP_END` (44×, mit `*+<offset>`-Platzhaltern).
- **UI-/Animations-Blöcke:** `annimation:`/`typ:CYCLE`/`name:`/`time:`/`annimation_end` (9×), `konf:`/`nr:`/`end_konf:` (14×), `me:` (30×), `pic:` (28×), `ac:` (16×), `mau:` (10×), `gruppe:` (6×), `ann:` (3×).
- **`kampa2.cfg`** ist eine Minimal-Konfiguration für die Standalone-Modi `CREDITS` und `HISCORE` (nur `Palette`, `Palette_credits`, `Palette_highscore_a/b`, `credit0..8`, `Maus1..5` und `highscore_a/b*`).
