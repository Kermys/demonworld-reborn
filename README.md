# Demonworld: Reborn

Inoffizielles Community-Projekt für den deutschen Rundenstrategie-Klassiker **Demonworld** (Ikarion Software GmbH, 1997, Version **v1.31**).

**Status:** `v1.0-rc1` (Public Beta — im Spielbetrieb unter Windows 11 getestet)

**Demonworld: Reborn** macht den Klassiker unter **Windows 10/11** wieder rundum stabil, modern und komfortabel spielbar — mit echtem **Widescreen bis 4K**, **Mausrad-Zoom**, **WASD-Kamera**, **64-Stimmen-Audio-Engine**, **verbesserter KI**, **100 % portablem Betrieb ohne Registry** und **über 100 behobenen Original-Fehlern** aus dem Jahr 1997.

Alle Änderungen arbeiten sauber über leichtgewichtige 32-Bit-Proxy-DLLs zur Laufzeit im Speicher — die originalen Spieldateien (`dw1.exe`, `Kampagne.exe`, `Isog.exe`) bleiben auf der Festplatte unverändert. Jede Funktion lässt sich bequem über die deutschsprachige Datei `dw1_cheats.ini` ein- oder ausschalten.

---

## Alle Verbesserungen auf einen Blick

### Grafik, Widescreen & 4K
- **Echtes Widescreen bis 4K (`3840×2160`):** Startet automatisch in der nativen 16:9-Auflösung des Monitors und merkt sich die zuletzt gewählte Einstellung.
- **Live-Zoom per Mausrad:** Stufenloses Umschalten zwischen 5 Auflösungen (`1280×720` bis `3840×2160`) direkt in der Schlacht — automatisch begrenzt auf den aktuellen Monitor.
- **Skalierendes HUD & große Minimap:** Sanduhr, Kompass, Einheitenkarten und Minimap skalieren sauber mit (inkl. passender Klickflächen); der starre alte 1280×1024-Zierrahmen wird bei Widescreen ausgeblendet.
- **Hochskalierte Menüs & Ergebnisbildschirme:** Lade-, Ergebnis- und Sieg-/Niederlage-Bildschirme werden seitenverhältnistreu hochskaliert.

### Komfort & Steuerung
- **Flüssige WASD-Kamera:** Direktes, ruckelfreies 60-FPS-Scrollen (inkl. Diagonalen) mit angepasster Geschwindigkeit für Full-HD und 4K.
- **Schnellspeichern & Schnellladen:** `F5` speichert, `F9` lädt sofort.
- **Automatisches Speichern mit Rotation:** Legt zu Beginn jeder neuen Spielerrunde lautlos einen Spielstand an (`Savegame\autosave_1.kpd` .. `autosave_5.kpd`).
- **Einheiten-Sprung per `Tab`:** Zentriert die Kamera sofort auf die nächste noch zugfähige eigene Einheit.
- **Live-Kampflog & W20-Würfel (`F8`):** Optional einblendbare Übersicht über Trefferchancen und Würfelergebnisse direkt im Gefecht.

### 100 % Portabel (ohne Registry & ohne Adminrechte)
- **Läuft aus jedem Ordner:** Egal ob lokale Festplatte, USB-Stick oder Netzlaufwerk/NAS — alle Spielpfade, Optionen (`dw1_registry.ini`) und Spielstände bleiben vollständig im eigenen Spielverzeichnis.
- **Eigener portabler Starter (`Demonworld_Start.exe`):** Startet Kampagne, Einzel-/Mehrspieler, Intro-Video, `dw1_cheats.ini` oder den Original-Launcher direkt mit Single-Core-Affinität — komplett ohne Registry-Einträge.
- **Keine Schreibfehler mehr unter Windows 10/11:** Alle fest einprogrammierten `C:\`-Pfade (`undo.hex`, `temp.000`, `hi.t`, `dw.pal`, `tmpuzip.*`) werden automatisch in den Spielordner umgeleitet.

### Moderne Sound-Engine (44,1 kHz, 64 Stimmen)
- **Stabiler Ton unter Windows 10/11:** Ersetzt das alte, deadlock-anfällige `waveOut`-Callback-Verfahren durch einen eigenen Audio-Thread — kein stummes Spiel mehr.
- **8× geringere Latenz:** Kampfgeräusche kommen sofort (46 ms statt 371 ms Verzögerung im Original).
- **64 statt 4 gleichzeitige Stimmen:** Große Schlachten schneiden keine Sounds mehr ab; sanftes Stereo-Panning ohne störendes Wegdämpfen am Bildschirmrand.
- **HD-WAV-Unterstützung:** Legt man eigene WAV-Dateien (`sounds\<ID>.wav`) ab, werden diese automatisch statt der alten 4-Bit-ADPCM-Sounds abgespielt. Das beiliegende Werkzeug `tools/remaster_sounds.py` kann die originalen Spielsounds direkt in 44,1-kHz-Stereo-WAVs umwandeln.

### Klügere, aktivere KI
- **Bessere Fernkampf-KI:** Behebt originale Reichweiten- und Sichtlinien-Bugs — feindliche Bogenschützen greifen zuverlässig an und weichen Hindernissen aus, statt untätig hin- und herzulaufen.
- **Taktische Zugreihenfolge:** Artillerie → Magier → Fernkämpfer → Infanterie → Kavallerie.
- **Koordiniertes Vorgehen & Zielpriorität:** Nahkämpfer rücken konsequent vor, Fernkämpfer und Magier stürzen nicht mehr kopflos in den Nahkampf, und die KI merkt sich kurzzeitig zuletzt gesehene Gegner.

### Über 100 behobene Original-Bugs (1997)
- **Kampagne & Videos:** Behebt den sofortigen Start-Absturz von `Kampagne.exe` unter Windows 10/11, verhindert abgeschnittene Dateinamen beim Missionsstart und sorgt dafür, dass Intro- und Zwischensequenz-Videos wieder in voller Länge laufen.
- **Stabilität:** Behebt den Absturz beim Speichern (falsche `zlib.dll`-Aufrufkonvention), Klick-Abstürze während laufender Animationen, „Befehlsüberlauf“-Abbrüche der KI, das plötzliche Nicht-Bewegen-Können eigener Einheiten sowie Speicherüberläufe im Isometrie-Modus (`Isog.exe`).
- **Spielregeln:** Korrigiert u. a. 20 defekte Nahkampf-Swap-Blöcke, falsche Treffer-/Schadensberechnungen im Fernkampf, den Magie-Fehlschlag-Bug, fehlerhafte Isthak-Niederlagen sowie Moral- und Formationsfehler.
- Eine vollständige Übersicht aller behobenen Fehler findet sich in [docs/BUGFIX_LOG.md](docs/BUGFIX_LOG.md).

### Optionale Komfort- & Balancing-Schalter (`dw1_cheats.ini`)
Alle Extras sind frei konfigurierbar (`1` = An, `0` = Aus), u. a.:
- `KeineArtillerieSelbstzerstoerung` — Geschütze explodieren nicht mehr bei Doppel-Patzer.
- `KeinZauberRueckschlag` — Magier verletzen sich bei fehlgeschlagenen Zaubern nicht selbst.
- `KurzstreckenBogenFix` — Gibt Einheiten wie dem *Gefolge der Ritter* eine realistische Bogenreichweite statt 4 Feldern.
- `MagieRegenerationBonus` — Optionaler Bonus auf die Mana-Regeneration eigener Magier.

---

## Installation

> **Voraussetzung:** Eine eigene, rechtmäßig erworbene Installation von *Demonworld* (v1.31) sowie für optimale DirectDraw-Darstellung unter Windows 10/11 [cnc-ddraw](https://github.com/FunkyFr3sh/cnc-ddraw).

1. Die 4 Dateien aus dem Release (oder eigenem Build) in den *Demonworld*-Spielordner kopieren:
   - `dplayx.dll` (für `dw1.exe`)
   - `dw1_cheats.ini` (Konfiguration)
   - `Demonworld_Start.exe` (portabler Starter)
   - `smackw32.dll` *(vorher die originale `SMACKW32.DLL` in `SMACKW32_orig.DLL` umbenennen)*
   - `lsdll.dll` *(vorher die originale `lsdll.dll` in `lsdll_orig.dll` umbenennen)*
2. Das Spiel bequem über **`Demonworld_Start.exe`** starten.
3. Optional Einstellungen in `dw1_cheats.ini` nach eigenem Geschmack anpassen.

---

## Selbst kompilieren

### Voraussetzungen
- 32-Bit MinGW-w64 (`i686-w64-mingw32-gcc`)
- Optional: Python 3 für `tools/remaster_sounds.py`

### Build (Windows oder Linux-Cross-Compile)
Unter Windows genügt `build.bat`, unter Linux/MSYS2 direkt:

```bash
# 1. Hauptspiel-Proxy (dw1.exe)
i686-w64-mingw32-gcc -shared -O2 -Wall -Wextra -Werror -s -static-libgcc \
  -o dw1_proxy/dplayx.dll dw1_proxy/dplayx.c dw1_proxy/dplayx.def -Wl,--enable-stdcall-fixup

# 2. Kampagnen-Proxy (Kampagne.exe)
i686-w64-mingw32-gcc -shared -O2 -Wall -Wextra -Werror -s -static-libgcc \
  -o kampagne_proxy/smackw32.dll kampagne_proxy/smackw32.c kampagne_proxy/smackw32.def -Wl,--enable-stdcall-fixup

# 3. Save/Load- & Isometrie-Proxy (lsdll.dll / Isog.exe)
i686-w64-mingw32-gcc -shared -O2 -Wall -Wextra -Werror -s -static-libgcc \
  -o lsdll_proxy/lsdll.dll lsdll_proxy/lsdll.c lsdll_proxy/lsdll.def -Wl,--enable-stdcall-fixup

# 4. Portabler Starter
i686-w64-mingw32-gcc -O2 -Wall -Wextra -Werror -s -mwindows -static-libgcc \
  -o launcher/Demonworld_Start.exe launcher/Demonworld_Start.c -lwinmm
```

---

## Projektstruktur & Dokumentation

```text
├── build.bat                         # Build-Skript für alle 4 Binaries
├── common/
│   └── portable_reg.h                # Registry-freie Pfad- & Einstellungs-Virtualisierung
├── dw1_proxy/                        # Proxy-DLL für dw1.exe (Widescreen, Audio, KI, HUD, Fixes)
├── kampagne_proxy/                   # Proxy-DLL für Kampagne.exe (Crash-, Video- & Pfad-Fixes)
├── lsdll_proxy/                      # Proxy-DLL für lsdll.dll & Isog.exe (Save/Load & Iso-Fixes)
├── launcher/
│   └── Demonworld_Start.c            # Portabler Win32-Starter
├── tools/
│   └── remaster_sounds.py            # Konverter für eigene ADPCM-Spielsounds -> 44,1 kHz WAV
├── docs/
│   ├── BUGFIX_LOG.md                 # Vollständige Liste aller 100+ behobenen Original-Bugs
│   ├── SOUND_CATALOG.md              # Katalog der 1.365 Sound-IDs
│   └── rea/                          # Komplette 11-Kapitel-Reverse-Engineering-Dokumentation
└── LICENSE                           # MIT-Lizenz
```

---

> ### Hinweis zu KI-Unterstützung
> Teile der Reverse-Engineering-Analyse, des Quellcodes, der Werkzeuge sowie dieser Dokumentation wurden mithilfe von Künstlicher Intelligenz erstellt und anschließend manuell geprüft sowie im laufenden Spiel verifiziert.
>
> ### Urheberrechts- & Rechtshinweis
> **Demonworld: Reborn** ist ein unabhängiges, nicht-kommerzielles Fan- und Erhaltungsprojekt und steht in keiner Verbindung zu Ikarion Software GmbH (aufgelöst), Hobby Products, Ral Partha Europe oder FASA Games.
> Alle Marken-, Namens- und Urheberrechte an *Demonworld* liegen bei den jeweiligen Rechteinhabern.
> **Dieses Repository enthält keinerlei urheberrechtlich geschützte Original-Spieldateien, Grafiken, Sounds oder ausführbare Originaldateien.** Sollte ein Rechteinhaber Einwände gegen Inhalte dieses Projekts haben, genügt eine kurze Nachricht per GitHub-Issue für eine umgehende Entfernung.

---

## Lizenz

Veröffentlicht unter der [MIT-Lizenz](LICENSE).
