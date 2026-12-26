# Changelog

Alle wesentlichen Änderungen an **Demonworld: Reborn** werden in dieser Datei dokumentiert.

## [v1.0-rc3] – 2026-12-26

### Behoben
- **4:3-Ladebildschirm mit `cnc-ddraw` (`widescreen.c @ 0x004816ED`):** Patcht nun direkt den `StretchBlt`-Call bei `0x004816ED` statt nur den IAT-Slot `0x00608548`, sodass `cnc-ddraw` den 4:3-Pillarbox-Hook beim Start nicht überschreibt.

## [v1.0-rc2] – 2026-12-26

### Behoben
- **`[MV2]` Sturmangriff breiter Formationen (`dw1.exe @ 0x00444AE8`):** Bei breiten Einheiten (z. B. 5-breiten *Adligen Lanzenreitern*) prüfte `player_move_or_charge` vor dem zweiten Pfadfindungs-Pass nur das einzelne Anker-Hex auf Feindkontakt statt alle Elemente der Formation — Flanken- und Mitten-Angriffe brachen still mit 0 verbrauchten AP ab, obwohl der Gegner als erreichbar angezeigt wurde. Scannt nun alle lebenden Elemente der Formation am Zielpunkt.
- **`[MV1]` Fallback auf `elem0_dest_hex` (`dw1.exe @ 0x00444B9E`):** Verhindert abgebrochene Bewegungen/Angriffe, wenn nach Verlusten kein lebendes Element mehr auf dem relativen Offset `(0, 0)` steht.

### Verbessert
- **4:3-Ladebildschirm im Widescreen-Modus (`widescreen.c`):** Die GDI-`StretchBlt`-Aufrufe des Ladebildschirms (`0x004816ED`, `0x004818B2`) werden jetzt seitenverhältnis-treu in 4:3 (zentriert mit schwarzen Seitenbalken und `HALFTONE`-Filterung) statt auf 16:9 gestreckt dargestellt.

## [v1.0-rc1] – 2026-12-26

### Neu
- **Echter Widescreen- & 4K-Modus** (`1280×720` bis `3840×2160`) mit automatischer Desktop-Erkennung, Live-Mausrad-Zoom, skalierbarem HUD & Minimap, flüssiger WASD-Kamerasteuerung und seitenverhältnis-treuer Skalierung der Vollbild-Ergebnis-/Wappen-Screens.
- **64-Stimmen 44,1-kHz Audio-Engine** (`audio_engine.c`) mit 64 Kanälen, sanftem Stereo-Panning, WAV-Override-Support und behobenem Multi-Core-Spinlock.
- **100 % portabler, Registry-freier Betrieb** inkl. modernem Win32-Starter (`Demonworld_Start.exe`), relativen Speicher-/Temp-Pfaden und rotierenden Autosaves.
- **Über 100 behobene Original-Bugs** aus 1997/1998 in `dw1.exe`, `Kampagne.exe`, `lsdll.dll` und `Isog.exe` — u. a. `[LV1]` (Level-Up-Stack-Overflow beim Töten gegnerischer Helden/Magier), `[M1]` (20 defekte Nahkampf-SWAP-Makros), `[R1..R4]`/`[RB1..RB15]` (Fernkampf/Artillerie/Sichtlinie), `[AI1..AI18]` (KI-Fernkampf, Fokus & Befehlsüberlauf) und `[K18]`/`[K19]` (Win10/11-Registry-Strings & Video-Timer).
- **11-teilige Full-REA-Dokumentation** unter `docs/rea/` und vollständiges [BUGFIX_LOG.md](docs/BUGFIX_LOG.md).
