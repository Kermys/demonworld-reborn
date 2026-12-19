# Demonworld: Reborn – Vollständiges Bugfix-Protokoll

Dieses Dokument protokolliert alle durch Reverse Engineering in `dw1.exe` (v1.31) entdeckten und über `dplayx.dll` zur Laufzeit behobenen Original-Bugs von 1997 (inkl. zugehörigem Schalter in `dw1_cheats.ini`).

---

## 1. Basis-Fehlerbehebungen (Initial-Release)

| Bug | VA in `dw1.exe` | Originalfehler (1997) | INI-Schalter |
|---|---|---|---|
| **Undo-Pfad `c:\undo.hex`** | `0x00453E14` | Hartcodierter Pfad auf `C:\` (unter Win10/11 ohne Schreibrechte). | `UndoPfadKorrigieren` |
| **Temp-/Highscore-Pfade** | `c:\temp.000` (5×), `c:\hi.t` (2×) | Hartcodierte Pfade auf `C:\`. | `TempUndHighscorePfadeKorrigieren` |
| **Falscher Registry-Schlüssel** | `0x0042E206` | Las `Software\Ikarion\Demonworld` statt `SOFTWARE\IKARION Software GmbH\Demonworld`. | `RegistryPfadKorrigieren` |
| **Klick-Absturz bei Animationen** | `0x00483ADD`, `0x00483EEF` | Mausklicks während laufender Zauber-/Einheiten-Animationen führten zum Absturz. | `KlickAbsturzBeiAnimationBeheben` |
| **Isthak-Niederlage-Bug** | `0x004B9AF5`, `0x004B9B35` | Copy-Paste-Fehler in beiden Isthak-Niederlage-Zweigen. | `IsthakNiederlageBugBeheben` |
| **KI-Befehlsüberlauf** | `0x00402ECF` | Harter Abbruch (`MessageBox("Befehlsüberlauf")` → `exit(0)`) bei KI-Pfadfindungs-Schleifen. | `KIBefehlsueberlaufBeheben` |
| **Zauber-Rückschlag `\|\|`-Bug** | `0x00418595` | Fehlerhafter `\|\|`-Operator im Zauber-Rückschlag (auch bei `KeinZauberRueckschlag=0` behoben). | `KeinZauberRueckschlag` |

---

## 2. Phase 1 – Sound-Engine (`audio_engine.c`)

| Bug | VA in `dw1.exe` | Originalfehler (1997) | INI-Schalter |
|---|---|---|---|
| **Nicht-atomarer Audio-Spinlock** | `0x00502358` | Busy-Wait ohne atomare Instruktion → Multi-Core-Race-/Deadlock-Risiko; ersetzt durch `CRITICAL_SECTION`. | `AudioEngineUpgrade` |
| **4-Stimmen-Gameplay-Flaschenhals** | `0x0047E083` | Alle Gameplay-/Zauber-/UI-SFX wurden auf Kanäle `0..3` gedrückt → abgeschnittene Schlachtgeräusche; erweitert auf 64 Stimmen. | `ErweiterteKanaele` |
| **Kaputtes Spatial-Panning & OOB-Write** | `0x0047E083`, `0x0049B5C2` | Fehlender Sprung nach `dist > 25`, leeres `if`, `(v+256)/2`-Verwaschung und OOB-Write auf `0x5FA700` bei `ch == -1` / `ch >= 4`. | `VerbessertesStereo` |
| **Unit-Sound-Slot-6 Copy-Paste-Bug** | `0x0043C12E` | Prüfte vor dem Laden von Nahkampf-/Einschlag-Sound Slot `6` (`0x5C91F0`) fälschlich Slot `7` (`0x5C91F4`). | `UnitSlot6BugBeheben` |

---

## 3. Phase 2 – Nahkampf-Kern (`combat_fixes.c`)

| ID | Schwere | VA in `dw1.exe` | Originalfehler (1997) | INI-Schalter |
|---|---|---|---|---|
| **`[M1]`** | **Kritisch** | 7 Blöcke in `0x004596A5..0x0045ACF7` | **20 defekte `SWAP`-Makros** (`a=b; a=tmp` statt `b=tmp`): Verteidiger mit höherer Initiative bekamen **nie den Erstschlag**, und der Gewinner-/Verlierer-Tausch nach dem Kampf war ein kompletter No-Op. | `NahkampfSwapBugBeheben` |
| **`[M2]`** | **Hoch** | `0x0045A38D` | Verteidiger-Bonus-Gegenangriff (Effekt `0x883` / Item `0x14`) prüfte `cmp eax, 2` statt `1` → toter Code (und Endlosschleife bei `== 2`). | `NahkampfModifikatorenBeheben` |
| **`[M3]`** | **Hoch** | `0x0045BCED` | Verteidiger-Ausrichtungs-Lock prüfte Flag `U+0x39 & 2` des **Angreifers** (`[ebp-0x40]`) statt des Verteidigers (`[ebp-0x48]`). | `NahkampfModifikatorenBeheben` |
| **`[M4]`** | **Hoch** | `0x0045BE82` | Unmögliche Tautologie `(type != 0x24 \|\| type != 0x23)` war immer wahr → gewährte fälschlich immer `+1` Nahkampf-Bonus. | `NahkampfModifikatorenBeheben` |
| **`[M5]`** | **Hoch** | `0x0045BF71` | Gelände-Check prüfte `att_terrain` (`[ebp-0x44]`) zweimal und las `def_terrain` (`[ebp-0x4C]`) nie → Angreifer `-2`, Verteidiger `0`. | `NahkampfModifikatorenBeheben` |
| **`[M6]`** | Niedrig | `0x00463414` | Off-by-One (`jg` statt `jge`) bei der Kommandanten-Index-Prüfung in der Moralprobe. | `NahkampfModifikatorenBeheben` |
| **`[N1]`** | **Hoch** | `0x0045BAE2` | Modulo-Bug `(def_facing + 6 - att_dir - 2) % 6 == -1` bei `def_facing == 0, att_dir == 5` → verlor den `+2`-Flankenbonus (`add ecx, 6` → `12`). | `NahkampfModifikatorenBeheben` |
| **`[N2]`** | **Hoch** | `0x0045C19B` | `validate_unit_elems` prüfte `DynamicUnit[i].inactive` (Schleifenindex `i`) statt `DynamicUnit[uid].inactive`. | `NahkampfModifikatorenBeheben` |
| **`[N4]`** | **Hoch** | `0x0045C926` | `reform_unit_after_melee` zählte `contact_elem_count++` nur bei strikt neuem Maximum statt für alle Elemente mit `contact > 0` → Einheiten ab 6 Elementen reformierten fast immer unnötig. | `NahkampfModifikatorenBeheben` |
| **`[N7]`** | **Hoch** | `0x0045B751` | Auto-Folgerunde sprang nach `0x458CE8` statt `0x458B5C` und übersprang das Zurücksetzen von `crit_flag[20]`, `dead_count`, Verlusten und `pushback_flags` (Stack-Buffer-Overflow-Risiko in `dead_list[20]`). | `NahkampfModifikatorenBeheben` |

---

## 4. Phase 2 – Fernkampf, Artillerie & Sichtlinie (`combat_fixes.c`)

| ID | Schwere | VA in `dw1.exe` | Originalfehler (1997) | INI-Schalter |
|---|---|---|---|---|
| **`[R1]`** | **Kritisch** | `0x0041DF09`, `0x0041DFC9` | `beschuss` prüfte `jg` (`hp > 0`) statt `jge` (`hp >= 0`) nach `apply_damage` → jede Mehrfach-LP-Einheit starb im Fernkampf/Artillerie **1 LP zu früh**. | `FernkampfBugsBeheben` |
| **`[R2]`** | **Hoch** | `0x0041DE0B`, `0x0041DF5C` | `beschuss` mutierte Parameter `dmg` im Boden-Block, sodass eine darüber fliegende Einheit falschen/invertierten Schaden bekam (100 % reentrant über `edi` gerettet). | `FernkampfBugsBeheben` |
| **`[R3]`** | **Hoch** | `0x00463E46` | `get_combat_skill(uid, 2)` las die globale UI-Auswahl `0x5CF904` statt Parameter `uid` (falscher Wert / OOB-Read in KI-Zügen). | `FernkampfBugsBeheben` |
| **`[R4]`** | **Kritisch** | `0x00462D14` | Einzelelement-Einheiten (`U+0x05 == 1`: Helden, Magier, Geschütze, Monster) erhielten `flank=1` und `rear=1` → **+6 Treffer-/Schadensbonus aus jedem Winkel (selbst frontal!)**. | `FernkampfBugsBeheben` |
| **`[RB1]`** | **Kritisch** | `0x00467122` | Kanonen-Splash übergab `(x, y)` statt `(nx, ny)` an `beschuss` → Ziel-Hex wurde **7×** getroffen (1× voll + 6× Splash) und **kein Nachbarfeld**! | `FernkampfBugsBeheben` |
| **`[RB2]`** | **Hoch** | `0x00466B78`, `0x00467120` | Doppeltes `-1` im Mörser- und Kanonen-Splash (`Zentrum - 2` statt `Zentrum - 1`). | `FernkampfBugsBeheben` |
| **`[RB4b]`** | **Kritisch** | `0x00461ACB` | Gebündelte Unterstützer in Gruppenfeuer-Salven behielten `att_elems[i] > 0` und landeten **garantierte 1-HP-Auto-Treffer ohne Wurf**. | `FernkampfBugsBeheben` |
| **`[RB5]`** | **Hoch** | `0x00462C6B` | Fernkampf-Flanken-Modulo `(0 + 6 - 5 - 2) % 6 == -1` verlor den `+2`-Flankenbonus (`add edx, 6` → `12`). | `FernkampfBugsBeheben` |
| **`[RB9]`** | **Hoch** | `0x004B0E92` | Wald-Sichtlinie (`terrain == 0x02`) lieferte bei Budget-Ablauf `0` fälschlich `1` (freie Sicht) statt `0` (blockiert) zurück. | `FernkampfBugsBeheben` |

---

## 5. Phase 2 – Magie & Gegenstände (`combat_fixes.c`)

| ID | Schwere | VA in `dw1.exe` | Originalfehler (1997) | INI-Schalter |
|---|---|---|---|---|
| **`[G1]`** | **Hoch** | `0x0046AF76` | Geschwindigkeitstrank addierte `bp * 48` in `uint8_t AP` (`D+0x03`) → Überlauf ab `bp >= 5` (konnte AP auf `0` wickeln!); korrigiert auf `ap = max(ap, 48)`. | `MagieUndTrankBugsBeheben` |
| **`[G2]`** | Mittel | `0x0046B8A5`, `0x004A4C34` | Effekt `0x84d` zog `12` bzw. `18` ohne Unterlauf-Clamp von `uint8_t AP` ab → langsame Einheiten wickelten auf `238..255` AP! | `MagieUndTrankBugsBeheben` |
| **`[S1]`** | Mittel | `0x00418745` | Zauber-Fehlschlag-Mana-Abzug hatte fehlende `else if` (doppelter Abzug bei Wurf `15..19`), toten unsigned `< 0`-Check und `> 20`-Lösch-Hack. | `MagieUndTrankBugsBeheben` |
| **`[SM2]`** | **Kritisch** | `0x0041C12A` | **Wahnsinn (`0x88D`)** würfelte `rand() % 7` statt `% 6` → Out-of-Bounds-Read in Hex-Nachbartabelle `0x4F9768` bei Richtung `6`. | `MagieUndTrankBugsBeheben` |
| **`[SM8]`** | **Hoch** | `0x0046BA18` | **`replace_item`** ohne `break` → verbrauchte bei doppelten Tränken/Items im Inventar alle Kopien gleichzeitig (außer Runden-Resets `0x97`/`0x13`/`0x15`). | `MagieUndTrankBugsBeheben` |
| **`[SM9]`** | **Hoch** | `0x0046ADF0` | **Heiltrank (`0x35`)** überschrieb die HP *aller* Elemente mit `min(elem[0].hp + 2, max_hp)` (konnte gesunde Elemente verletzen); heilt nun jedes lebende Element individuell. | `MagieUndTrankBugsBeheben` |
| **`[SM11]`** | Mittel | `0x00419CA1` | **Kleine Freunde (`0x862`)** überschrieb globale Flags `0x4F9764 = 0x02000000` statt `\|=` und löschte aktive Wettereffekte. | `MagieUndTrankBugsBeheben` |
| **`[SM15]`** | Niedrig | `0x00418E35` | MP-Wait-Flag `0x4F9F1C` wurde nach Bestätigung mit `or 0x08` gesetzt statt mit `and ~0x08` gelöscht. | `MagieUndTrankBugsBeheben` |

---

## 6. Phase 3 – Moral, Formationen & Gelände (`combat_fixes.c`)

| ID | Schwere | VA in `dw1.exe` | Originalfehler (1997) | INI-Schalter |
|---|---|---|---|---|
| **`[MT1]`** | **Hoch** | `0x0046369D` | Off-by-One (`jg` statt `jge`) bei der Kommandanten-Index-Prüfung in `discipline_check` (analog zu `[M6]`). | `MoralFormationGelaendeBeheben` |
| **`[MT2]`** | **Hoch** | `0x00408273`, `0x0040872C` | `rout_unit` füllte MP-Paket `0x1F` in `0x5F8798`, sendete aber 2× den falschen Puffer `0x5F7D40`. | `MoralFormationGelaendeBeheben` |
| **`[MT4]`** | **Kritisch** | `0x004A77E3` | Uninitialisiertes `[ebp-0x24]` (nur im Karree-Zweig gesetzt) überschrieb bei jedem Formationswechsel `D[uid]+0x0B` (Speed-Trank-Überdosis-Zähler → Soforttod-Gefahr); auf Karree (`active_form == 2`) beschränkt. | `MoralFormationGelaendeBeheben` |
| **`[MT5]`** | **Hoch** | `0x0049FA4F` | `calc_step_move_cost` las globale `0x5EF724` statt Argument `uid` (`[ebp+0x10]`) → 15 von 16 Aufrufern nutzten den `move_type` einer fremden Einheit. | `MoralFormationGelaendeBeheben` |
| **`[MT7]`** | Mittel | `0x004A51BD` | `check_hex_hazard_damage` übergab Spell-ID `0x88F` statt `elem_id` (`[ebp-0x04]`) an `chck_effx`. | `MoralFormationGelaendeBeheben` |
| **`[MT9]`** | Mittel | `0x004F833C` | Karree Stufe 3 Slot `[14]` hatte doppelte Koordinate `(1, 2)` wie Slot `[12]` statt fehlendem Innenring-Hex `(2, 1)`. | `MoralFormationGelaendeBeheben` |

---

## 7. Phase 4 – Save/Load & Stabilität (`combat_fixes.c`)

| ID | Schwere | VA in `dw1.exe` | Originalfehler (1997) | INI-Schalter |
|---|---|---|---|---|
| **`[SL1]`** | **Kritisch** | `0x0044C2CA` | `hazard_map` (`0x56C61C`) und `fog_map` (`0x5EF860`) wurden bei Kartengrößenwechsel nicht freigegeben/reallokiert/genullt → **Heap-Buffer-Overflow** beim Laden einer größeren Karte. | `SaveLoadBugsBeheben` |
| **`[SL2]`** | **Hoch** | `0x00401B8B` | `update_highscore_file` prüfte nur das Lese-Handle (`[ebp-0x414]`), nicht aber das Schreib-Handle (`[ebp-0x410]`) für `hi.t` → NULL-Pointer-Absturz in `fputs`. | `SaveLoadBugsBeheben` |

---

## 8. Kapitel 05 – KI-Engine & Pfadfindung (`combat_fixes.c`)

| ID | Schwere | VA in `dw1.exe` | Originalfehler (1997) | INI-Schalter |
|---|---|---|---|---|
| **`[AI3]`** | **Hoch** | `0x00407839`, `0x00407879` | `get_next_geg` las `target_uid` (`[ebp-0x48]`) statt `self_uid` (`[ebp+0x08]`) für den BP-Radius-Check → langsame KI jagte schnelle Kavallerie, schnelle KI unterschätzte eigene Reichweite. | `KIBugsBeheben` |
| **`[AI7]`** | Mittel | `0x00405794`, `0x00405827`, `0x00405993` | `DO_C_UNIT`, `DO_UNIT_NEW` und `DO_C_UNIT_NEW` prüften `U+0x02` (`race`) statt `U+0x06` (`elem_count`) > 0 → tote Einheiten wurden als aktiv gewertet. | `KIBugsBeheben` |
| **`[AI8]`** | Mittel | `0x004142E2` | `check_hex_ring_around_unit` prüfte `elem.dy != 0` statt `elem.dy & 1` → bei geradem `dy != 0` auf ungeraden Zeilen um 1 Hex verschobene Ring-Treffer. | `KIBugsBeheben` |

---

## 9. Kapitel 06 – DirectDraw-16-Bit-Renderer & Sprite-Cache (`combat_fixes.c`)

| ID | Schwere | VA in `dw1.exe` | Originalfehler (1997) | INI-Schalter |
|---|---|---|---|---|
| **`[UI1]`** | **Kritisch** | `0x004930C4` | Single-Surface-Fallback machte `shl [0x5023F4], 1` statt `sar 1` → `g_clip_right` × 4 pro Frame (Overflow auf `0` nach ~15 Frames). | `GrafikRendererBugsBeheben` |
| **`[UI2]`** | **Kritisch** | `0x004C8F99` | `dd_lock_offscreen` rief bei `DDERR_SURFACELOST` `Restore()` auf **Primary** (`0x606D74`) statt **Offscreen** (`0x60636C`) auf. | `GrafikRendererBugsBeheben` |
| **`[UI3]`** | **Hoch** | `0x0049AF0B`, `0x0049AF4D` | Falsche RGB565-LSB-Maske `0x0861` statt `0x0821` löschte beim 16-Bit-Alpha-Blending/Schatten ein zusätzliches Grün-Bit (Grünstich/Banding). | `GrafikRendererBugsBeheben` |
| **`[UI5]`** | **Hoch** | `0x004C132B` | Off-by-One (`jge` statt `jg`) beim Kopieren der RGB555-Sprite-Palette in `alpha_blit` (+2 B Überlesefehler). | `GrafikRendererBugsBeheben` |
| **`[UI9]`** | Mittel | `0x0047DD95` | Off-by-One (`jg` statt `jge`) bei der 30.000-Slot-Grenze im Sprite-Cache. | `GrafikRendererBugsBeheben` |

---

## 10. Kapitel 07 – Szenario-Scripts & Sieg-/Niederlagen-Logik (`combat_fixes.c`)

| ID | Schwere | VA in `dw1.exe` | Originalfehler (1997) | INI-Schalter |
|---|---|---|---|---|
| **`[SC1]`** | **Hoch** | `0x004B232C` | Script-Opcode `0x28` setzte `found_uid = 1` statt Schleifenindex `i` (`[ebp-0x14]`). | `SzenarioScriptBugsBeheben` |
| **`[SC2]`** | **Kritisch** | `0x004B26AA` | Script-Opcode `0x2C` hatte ein invertiertes `strcmp` (`je` statt `jne`) → wählte erste nicht-passende Einheit als Missionsziel. | `SzenarioScriptBugsBeheben` |
| **`[SC9]`** | Mittel | `0x004B6E83` | `eval_victory_defeat` prüfte `0x816` doppelt statt `0x817`. | `SzenarioScriptBugsBeheben` |
| **`[SC10]`** | **Kritisch** | `0x004B88D8` (3×) | Sieg-Bedingung `0x80` las `0x4F982C` statt `0x4F9830` (zweites Struktur-Ziel war komplett kaputt). | `SzenarioScriptBugsBeheben` |
| **`[SC11]`** | **Kritisch** | `0x004B8A4B` (3×) | Niederlagen-Bedingung `0x80` las `0x4F98B4` statt `0x4F98B8`. | `SzenarioScriptBugsBeheben` |
| **`[SC12]`** | **Kritisch** | `0x004B8D80` (5×) | Sieg-Bedingung `0x200` las `0x4F9828` statt `0x4F9838` (Zielbereichs-Siegbedingung unbrauchbar). | `SzenarioScriptBugsBeheben` |
| **`[SC13]`** | **Kritisch** | `0x004B8F60` (5×) | Niederlagen-Bedingung `0x200` las `0x4F98B0` statt `0x4F98C0`. | `SzenarioScriptBugsBeheben` |
