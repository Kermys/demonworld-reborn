# Demonworld: Reborn

Inoffizielles Community-Patch-, Bugfix- und KI-Verbesserungsprojekt für den deutschen Rundenstrategie-Klassiker **Demonworld** (Ikarion Software GmbH, 1997, Version **v1.31**).

Die Patches für `dw1.exe` arbeiten als leichtgewichtige **32-Bit-Proxy-DLL (`dplayx.dll`)** zur Laufzeit im Speicher — die originale `dw1.exe` bleibt auf der Festplatte unverändert. Alle Funktionen lassen sich bequem über eine deutschsprachige Konfigurationsdatei (`dw1_cheats.ini`) an- und ausschalten.

---

> ### Hinweis zu KI-Unterstützung
> Teile der Reverse-Engineering-Analyse, des Quellcodes (`dw1_proxy/dplayx.c`), der Patch-Skripte sowie dieser Dokumentation wurden mithilfe von Künstlicher Intelligenz erstellt und anschließend geprüft.
>
> ### Urheberrechts- & Rechtshinweis
> **Demonworld: Reborn** ist ein unabhängiges, nicht-kommerzielles Fan- und Community-Projekt und steht in keiner Verbindung zu Ikarion Software GmbH, Hobby Products, Ral Partha Europe oder FASA Games.
> Alle Marken-, Namens- und Urheberrechte an *Demonworld* liegen bei den jeweiligen Rechteinhabern.
> **Dieses Repository enthält keinerlei urheberrechtlich geschützte Original-Spieldateien, Grafiken, Sounds oder ausführbare Originaldateien.** Zur Nutzung wird eine eigene, rechtmäßig erworbene Installation von *Demonworld* (v1.31) benötigt.

---

## Enthaltene Features (`dw1_proxy/dplayx.dll` + `dw1_cheats.ini`)

### `[Cheats]` *(live im Spiel umschaltbar)*
| Schalter | Standard | Beschreibung |
|---|---|---|
| `KeineArtillerieSelbstzerstoerung` | `1` | Verhindert, dass sich Geschütze (Kanonen, Katapulte, Mörser) bei Doppel-Patzer selbst zerstören; wird stattdessen zu einem harmlosen *„Bedienungsfehler“*. |
| `KeineArtillerieLadehemmung` | `0` | Optional: Verhindert zusätzlich alle Ladehemmungen (*„Nasse Lunte“* / *„Bedienungsfehler“*) — Geschütze feuern immer. |
| `KeinZauberRueckschlag` | `1` | Verhindert Eigenverletzung und Tod von Magiern/Druiden bei fehlgeschlagenen Zaubern. *(Behebt selbst im Zustand `0` zusätzlich den Original-`\|\|`-Bug an `0x00418595`, durch den jeder Zauber-Fehlschlag Schaden verursachte.)* |

### `[Komfort]` *(live im Spiel umschaltbar)*
| Schalter | Standard | Beschreibung |
|---|---|---|
| `SchnellspeichernF5F9` | `1` | `F5` = Schnellspeichern, `F9` = Schnellladen (ohne Strg/Alt, sodass `Strg+F8` etc. erhalten bleiben). |
| `TabNaechsteEinheit` | `1` | `Tab` zentriert die Kamera auf die nächste noch zugfähige eigene Einheit. |
| `AutoSpeichern` | `1` | Speichert automatisch einmalig zu Beginn jeder neuen Spielerrunde (ab Runde 2). |

### `[Fehlerbehebungen]`
| Schalter | Standard | Beschreibung |
|---|---|---|
| `UndoPfadKorrigieren` | `1` | Leitet hartcodiertes `c:\undo.hex` (`0x00453E14`) auf `<Spielordner>\undo.hex` um — verhindert *„Windows Fehler:5“* (Zugriff verweigert) unter Windows 10/11 ohne Adminrechte. |
| `TempUndHighscorePfadeKorrigieren` | `1` | Leitet hartcodiertes `c:\temp.000` (5 Stellen) und `c:\hi.t` (2 Stellen, Highscore) auf `<Spielordner>\temp.000` bzw. `<Spielordner>\hi.t` um. |
| `RegistryPfadKorrigieren` | `1` | Korrigiert den abweichenden Registry-Schlüssel `Software\Ikarion\Demonworld` (`0x0042E206`) auf `SOFTWARE\IKARION Software GmbH\Demonworld`. |
| `KlickAbsturzBeiAnimationBeheben` | `1` | Ignoriert Links-/Rechtsklicks während laufender Zauber- und Einheiten-Animationen (`0x00483ADD` / `0x00483EEF`) und verhindert so die Thread-Race-Condition-Abstürze. |
| `IsthakNiederlageBugBeheben` | `1` | Behebt den Copy-Paste-Bug in beiden Isthak-Niederlage-Zweigen (`0x004B9AF5`, `0x004B9B35`), bei denen *„Die Isthak haben verloren.“* intern fälschlich als Sieg für Isthak gewertet wurde. |
| `KIBefehlsueberlaufBeheben` | `1` | Verhindert den harten Spielabbruch (`MessageBox("Befehlsüberlauf")` → `exit(0)` @ `0x00402ECF`) bei KI-Pfadfindungs-Schleifen; die betroffene KI-Einheit wird stattdessen sauber übersprungen. |

### `[KI]` *(Verbesserungen gegen passive Einzelgänger-KI)*
| Schalter | Standard | Beschreibung |
|---|---|---|
| `KIKoordinierterFokus` | `1` | Erweitert den Radius der koordinierten Zielbewertung in `get_next_geg` (`0x0040788D`) von `BP / 3` auf `BP`, sodass KI-Einheiten gemeinsame Ziele im Verbund fokussieren. |
| `KIAggressivesVorruecken` | `1` | *(live umschaltbar)* Verdoppelt die Angriffs-/Vorstoß-Distanz für KI-Nahkämpfer (`BP` statt `BP / 2` @ `0x0040A224` & `0x0040A433`), statt sich langsam von Fernkämpfern zermürben zu lassen. |
| `KIFernkampfSchutz` | `1` | *(live umschaltbar)* Schützt KI-Fernkämpfer und Magier davor, durch `KIAggressivesVorruecken` sinnlos in den Nahkampf zu stürmen. |
| `KIFernkampfZuerst` | `1` | *(live umschaltbar)* Sortiert den KI-Zug vor `copmi` (`0x00402D23`) taktisch um: **1. Artillerie → 2. Magier → 3. Fernkämpfer → 4. langsame Infanterie → 5. schnelle Kavallerie**. |
| `KIFernkampfZielPrioritaet` | `1` | *(live umschaltbar)* Priorisiert gegnerische Geschütze (`KIGeschuetzBonus=45`), Magier (`KIMagierBonus=35`), Fernkämpfer (`KIFernkampfBonus=25`) und stark angeschlagene Einheiten (`KIAngeschlagenBonus=15`) in `get_next_geg` (`0x004072A4`). |

### `[Balancing]` *(live im Spiel umschaltbar)*
| Schalter | Standard | Beschreibung |
|---|---|---|
| `MagieRegenerationBonus` | `0` | Zusätzliche Magiepunkte für Spieler-Magier bei erfolgreicher Regeneration (`0x0046ACAA`, gedeckelt auf Max-Mana; `0` = Original). |

---

## Zusätzlicher Patch für `Kampagne.exe` (Windows 10/11)

Unter Windows 10/11 stürzt `Kampagne.exe` beim Start einer neuen Kampagne häufig sofort mit einer Access Violation (`0xC0000005` @ `0x00439681`) ab, da `tmpnam(NULL)` einen Shared-Memory-Namen mit führendem Backslash (`\s123.1`) an `CreateFileMappingA` übergibt.

Das mitgelieferte Python-Skript legt automatisch ein Backup an und behebt das Problem mit einem 5-Byte-Patch an `0x0040D733`:

```bash
python patches/patch_kampagne_tmpnam.py "PFAD\ZU\DEMONWORLD\Kampagne.exe"
```

---

## Selbst kompilieren & installieren

### Voraussetzungen
* 32-Bit MinGW-w64 / LLVM-MinGW (`i686-w64-mingw32-gcc`)
* Optional: Python 3 für `patches/patch_kampagne_tmpnam.py`

### Build
```bat
build.bat
```
oder direkt:
```bash
i686-w64-mingw32-gcc -shared -O2 -Wall -Wextra -s -static-libgcc -o dw1_proxy/dplayx.dll dw1_proxy/dplayx.c dw1_proxy/dplayx.def
```

### Installation
1. `dw1_proxy/dplayx.dll` und `dw1_proxy/dw1_cheats.ini` in den eigenen *Demonworld*-Spielordner (neben `dw1.exe`) kopieren.
2. Optional `patches/patch_kampagne_tmpnam.py` auf die eigene `Kampagne.exe` anwenden.
3. Einstellungen nach Wunsch in `dw1_cheats.ini` anpassen (`1` = An, `0` = Aus).

---

## Projektstruktur

```text
├── build.bat                         # Build-Skript für die 32-Bit-Proxy-DLL
├── dw1_proxy/
│   ├── dplayx.c                      # Proxy-DLL & Runtime-Patches für dw1.exe (v1.31)
│   ├── dplayx.def                    # DirectPlay-Export-Definitionen (@1..@9)
│   └── dw1_cheats.ini                # Beispiel-Konfiguration (Deutsch)
├── patches/
│   └── patch_kampagne_tmpnam.py      # Win10/11-Crash-Fix für Kampagne.exe (v1.31)
├── LICENSE                           # MIT-Lizenz
└── README.md
```

---

## Lizenz

Veröffentlicht unter der [MIT-Lizenz](LICENSE).
