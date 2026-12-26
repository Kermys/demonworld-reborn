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
| **`[RB3]`** | **Hoch** | `0x004669EC`, `0x00466FC8`, `0x0046722A`, `0x00467309` | Mörser und Kanone addierten `ranged_skill` (`U+0x10`) doppelt (zusätzlich zu `get_combat_skill(uid, 2)`) — inkl. Kanonen-Geländeschaden (`0x46722A`) und Durchschlag (`0x467309`). | `FernkampfBugsBeheben` |
| **`[RB4b]`** | **Kritisch** | `0x00461ACB` | Gebündelte Unterstützer in Gruppenfeuer-Salven behielten `att_elems[i] > 0` und landeten **garantierte 1-HP-Auto-Treffer ohne Wurf**. | `FernkampfBugsBeheben` |
| **`[RB15]`** | **Hoch** | `0x00495EBB`, `0x00495F41` | Zielkegel-Maximalreichweite rechnete hart mit `long_range * 2 + 20`: Bei Fernkämpfern mit `long_range == 0` (z. B. *Dorthiven Warden*, *Borak Urkor*, *Adlige Langbogenschützen* mit `short_range = 12` → 24 Felder, *Altar* → 30 Felder) wurden alle Felder jenseits von 20 Feldern abgeschnitten. Jetzt `max(short, med, long) * 2 + 20`. | `FernkampfBugsBeheben` |
| **`[AI17]`** | **Hoch** | `0x004AD94D` (Aufrufer `0x409D40`, `0x409E72`, `0x41362B`) | **KI-Fernkampf-Zielkegel las `short_power`/`med_power` statt `med_range`/`long_range`:** Alle 3 KI-Aufrufer von `mark_ranged_cone` übergaben 4 aufeinanderfolgende Bytes (`+0x25..+0x28`: `sr`, `sp`, `mr`, `mp`) statt `(sr, mr, lr)`. Sobald `short_power < short_range` galt (z. B. *Gefolge der Ritter*, *Langbogenschützen*, *Berittene Bogenschützen*), klemmte `0x004AD94D` (`r2 < r1`) alle größeren Reichweiten hart auf `short_range * 2` ab — die KI ignorierte mittlere & lange Reichweite komplett. Korrigiert für Standard-Fernkämpfer (`rt 1/2/3/53`) bei `mode == 0` (Artillerie bleibt unberührt). | `FernkampfBugsBeheben` |
| **`[AI18]`** | **Hoch** | `0x0040A484` | **KI-Fernkämpfer drehten/reformierten/liefen nutzlos herum statt zu schießen:** Der Bogenschützen-Block (`0x40A484..0x40A714`) prüfte ausschließlich `g_ai_targets[0]` ohne Sichtlinien-Check (`los_raycast`) und gab unnötige `DO_DIR`-/`DO_FORM`-/`DO_GO_SLOW`-Befehle aus, obwohl ein Gegner in Reichweite mit freier Sichtlinie stand. Prüft nun alle 10 Kandidaten in `g_ai_targets[0..9]` per `los_raycast` (`0x004B04B2`) und feuert (`DO_SHOOT`) direkt auf das beste sichtbare Ziel in Reichweite. | `FernkampfBugsBeheben` |
| **`[RB5]`** | **Hoch** | `0x00462C6B` | Fernkampf-Flanken-Modulo `(0 + 6 - 5 - 2) % 6 == -1` verlor den `+2`-Flankenbonus (`add edx, 6` → `12`). | `FernkampfBugsBeheben` |
| **`[RB6]`** | **Hoch** | `0x00465CA2` | Streu-Fernkampf (`ranged_type != 4, 7, 8`) verwarf den Rückgabewert (`hit_uid`) von `beschuss`, sodass `0x5F6530[25]` leer blieb (Kill-Credits, Moralprobe, Flucht, Haltung `'R'` und MP-Paket `0x20` waren toter Code). | `FernkampfBugsBeheben` |
| **`[RB9]`** | **Hoch** | `0x004B0E92` | Wald-Sichtlinie (`terrain == 0x02`) lieferte bei Budget-Ablauf `0` fälschlich `1` (freie Sicht) statt `0` (blockiert) zurück. | `FernkampfBugsBeheben` |

---

## 5. Phase 2 – Magie & Gegenstände (`combat_fixes.c`)

| ID | Schwere | VA in `dw1.exe` | Originalfehler (1997) | INI-Schalter |
|---|---|---|---|---|
| **`[G1]`** | **Hoch** | `0x0046AF76` | Geschwindigkeitstrank addierte `bp * 48` in `uint8_t AP` (`D+0x03`) → Überlauf ab `bp >= 5` (konnte AP auf `0` wickeln!); korrigiert auf `ap = max(ap, 48)`. | `MagieUndTrankBugsBeheben` |
| **`[G2]`** | Mittel | `0x0046B8A5`, `0x004A4C34` | Effekt `0x84d` zog `12` bzw. `18` ohne Unterlauf-Clamp von `uint8_t AP` ab → langsame Einheiten wickelten auf `238..255` AP! | `MagieUndTrankBugsBeheben` |
| **`[S1]`** | Mittel | `0x00418745` | Zauber-Fehlschlag-Mana-Abzug hatte fehlende `else if` (doppelter Abzug bei Wurf `15..19`), toten unsigned `< 0`-Check und `> 20`-Lösch-Hack. | `MagieUndTrankBugsBeheben` |
| **`[SM1]`** | **Kritisch** | `0x0041B43E..0x0041B812` (10×) | **Flammenwand (`0x85C`)** teilte sich die Richtungs-Variable `[ebp-0x13C]` mit dem Treffer-Dedup-Schleifenindex `0..6` → 2. Wand-Hex sprang in zufällige Richtung (bei `6` OOB-Read in `0x4F9768`); Richtung in eigenes `cf_fw_dir` ausgelagert. | `MagieUndTrankBugsBeheben` |
| **`[SM2]`** | **Kritisch** | `0x0041C12A` | **Wahnsinn (`0x88D`)** würfelte `rand() % 7` statt `% 6` → Out-of-Bounds-Read in Hex-Nachbartabelle `0x4F9768` bei Richtung `6`. | `MagieUndTrankBugsBeheben` |
| **`[SM6]`** | **Hoch** | `0x0041C52A` | **Unheiliges Leben (`0x897`)** setzte die HP hartcodiert auf `150` (`0x96`) statt `U[target].max_hp` (`U+0x1D`) und kopierte Flags / rief `place_element` (`0x4AF2C1`) mit `old_id` statt `dead_id` auf. | `MagieUndTrankBugsBeheben` |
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
| **`[AI1]`** | **Kritisch** | `0x00402E86..0x00404512` (39×) | **Root-Cause-Fix `cmds[15]`-Stack-Buffer-Overflow:** `copmi` reservierte nur 15 Slots auf dem Stack (`[ebp-0x168]`) ohne Längenprüfung in `was_soll_ich_tun`/`instans_2`/`microcode`. Umgeleitet auf statischen 256-Slot-Puffer (`0x1800` B), Limit-Check `0x0F` → `0x7F` (`127`). | `KIBugsBeheben` |
| **`[AI2]`** | **Kritisch** | `0x00405858` | **`DO_UNIT_NEW`** inkrementierte `list_len` (`0x605510`) nicht und verschob/nullte `done`/`acted` (`0x605520`/`0x605380`) per Listen-Index statt `new_uid`. Korrigiert inkl. Bounds-Check (`< 991` / `< 200`). | `KIBugsBeheben` |
| **`[AI3]`** | **Hoch** | `0x00407839`, `0x00407879` | `get_next_geg` las `target_uid` (`[ebp-0x48]`) statt `self_uid` (`[ebp+0x08]`) für den BP-Radius-Check → langsame KI jagte schnelle Kavallerie, schnelle KI unterschätzte eigene Reichweite. | `KIBugsBeheben` |
| **`[AI5]`** | **Hoch** | `0x0049F5A9` | `pf_try_step` speicherte den Vorgänger-Anker `(x, y)` statt `(new_x, new_y)` (aus `0x4F9768`/`0x4F976A`) in `g_pf_best_x/y` (`0x572BE0`/`0x572BE4`). | `KIBugsBeheben` |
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

---

## 11. Kapitel 07 – DirectPlay-Multiplayer & Savegame-Transfer (`combat_fixes.c`)

| ID | Schwere | VA in `dw1.exe` | Originalfehler (1997) | INI-Schalter |
|---|---|---|---|---|
| **`[MP1]`** | **Kritisch** | `0x004BDB57` | `send_mp_packet` dereferenzierte `g_mp_last_pkt` (`0x4FC7B8`) im ACK-Resend-Pfad ohne NULL-Prüfung → Absturz bei leerem Puffer; springt bei `NULL` sauber in die Puffer-Allokation (`0x4BDBFC`). | `MultiplayerBugsBeheben` |
| **`[MP8]`** | **Kritisch** | `0x004BD083` | Paket `0x32` Sub-Kommando `0x21` (`state=0`) hing den Netzwerk-Dateinamen ungeprüft per `strcat` an `DW_SAVEGAME_PATH` an (**Path Traversal & Stack-Buffer-Overflow**). Bereinigt auf Basename, lehnt `..`, Steuer-/Wildcard-Zeichen ab und erzwingt `MAX_PATH` (öffnet via `dw1.exe`-CRT `0x4CB530`). | `MultiplayerBugsBeheben` |
| **`[MP13]`** | **Hoch** | `0x004BEBC5` | `mp_deferred_worker` (Job 7) sendete `state=2` (Abschluss/Schließen) nur bei `bytes_read < 256` → Dateien mit exaktem Vielfachen von 256 B (oder 0 B) hängten beim Empfänger mit offenem Handle. Sendet bei EOF und `state != 2` ein abschließendes 0-Byte-Paket (`state=2`). | `MultiplayerBugsBeheben` |
| **`[MV1]`** | **Kritisch** | `0x00444B9E` | **Heap-OOB-Bug in `player_move_or_charge` (`0x0044465B`):** Die Clear-Flags-Schleife (`0x00444B27..0x00444B55`) nutzte dieselbe lokale Variable `[ebp-0x14]` wie `target_hex` und verließ die Schleife mit `[ebp-0x14] == map_tiles`. Der anschließende Erreichbarkeits-Check bei `0x00444B9E` las dadurch 10 Bytes hinter dem Ende von `g_ground_map` (`0x005B903C`): je nach zufälligem Heap-Inhalt (`(byte & 0xC0) == 0`) brach die Bewegung still mit 0 verbrauchten AP ab (während Fernkampf weiterhin funktionierte). Berechnet `target_hex` sauber neu (inkl. Fallback auf `elem0_dest_hex` `[ebp-0xB4]`). | `BewegungTargetHexBugBeheben` |
| **`[MV2]`** | **Hoch** | `0x00444AE8` | **Abgebrochener Sturmangriff breiter Formationen in `player_move_or_charge` (`0x0044465B`):** Vor dem zweiten `pathfind_reachable_hexes(-uid-1)` las `0x00444AE8` die Ziel-Einheit `g_charge_target_uid` (`0x4F9ED4`) ausschließlich aus `g_pf_enemy_map[anchor_hex]` statt über alle Elemente der angreifenden Formation. Wenn eine breite Einheit (z. B. 5-breite *Adlige Lanzenreiter*) einen Gegner mit Flanken-/Mittelelementen angriff, während ihr eigener Anker-Hex auf einem freien Feld lag, wurde `g_charge_target_uid = -1` gesetzt und `pf_try_step` (`0x0049F322`) lehnte den Sturmangriff still mit 0 verbrauchten AP ab (obwohl der Gegner als erreichbar angezeigt wurde). Prüft nun nach `anchor_hex` alle lebenden Elemente der Formation am Zielpunkt. | `BewegungTargetHexBugBeheben` |
| **`[LV1]`** | **Kritisch** | `0x00423391..0x004236C7` | **100-Byte-Stack-Buffer-Overflow in `check_unit_level_up` (`0x00423270`):** Der Meldungspuffer `[ebp-0x68]` fasst nur 100 Bytes; wenn eine Einheit mit langem Namen (z. B. *„Ritter vom Orden des Reinigenden Lichts“*) durch das Töten eines gegnerischen Helden/Magiers 2+ Stufen aufsteigt, überschreibt unbegrenztes `strcat` (`"\nErhöhung der Reichweite"` etc.) gesichertes `EBP` & `EIP` → sofortiger `0xC0000005`-Absturz (`Kampagne.exe` wertet dies als *„Das Imperium hat verloren“*). Leitet alle 2 `sprintf`-, 8 `strcat`- und den `show_msg`-Aufruf sicher auf einen 1024-Byte-Puffer um. | immer aktiv (`dplayx.dll`) |

---

## 12. `Kampagne.exe` (`kampagne_proxy/smackw32.dll`)

> **Installation:** Originale `SMACKW32.DLL` im Spielordner in **`smackw32_orig.dll`** umbenennen und anschließend die Proxy-DLL **`kampagne_proxy/smackw32.dll`** neben `Kampagne.exe` ablegen. Fehlt `smackw32_orig.dll`, erscheint beim Start eine deutsche Fehlermeldung (`DllMain` liefert `FALSE`).  
> Alle 39 Original-Exporte (`Ordinal Base 1`, `#1..#39`) werden per stack- und registererhaltender `jmp dword ptr [...]`-Thunks an `smackw32_orig.dll` weitergeleitet (sicher für `__stdcall` und `__cdecl`). Optionale Schalter stehen unter `[Kampagne]` in `dw1_cheats.ini` (alle Fehlerbehebungen standardmäßig `1` = aktiv, `LogAktiv=0`).

### Behobene Bugs (`[K1..K17]`)

| ID | Schwere | VA in `Kampagne.exe` | Originalfehler (1997) & Fix | INI-Schalter |
|---|---|---|---|---|
| **`[K1]`** | **Kritisch** | `0x0040D738` | `CreateFileMappingA` nutzte den von `tmpnam(NULL)` erzeugten Namen (Crash unter Win10/11 durch fehlende NULL-Checks vor `memset(NULL, 0xFF, 1000)`). Ersetzt durch anonymes Mapping (`INVALID_HANDLE_VALUE`, `lpName=NULL`), NULL-Checks und statischen 1.000-B-Fallback — funktioniert sowohl mit gepatchter als auch mit ungepatchter Original-Binary. | `MappingNullCheckBeheben` |
| **`[K2]`** | **Hoch** | `0x00401842` | `save_ein_wrap` allokierte `0x694` B auf `hHeap` ohne `HeapFree`. Gibt den Puffer nach `kampa_lsdll_call` sauber frei und nullt `0x00458A30`. | `SaveHeapLeakBeheben` |
| **`[K3]`** | **Hoch** | `0x00424B74` | `ISTHAK` schrieb ohne Bereichsprüfung in `[eax*4 + 0x00AD0F78]` (Index `0` überschrieb `nachschub_difficulty`, `>= 36` traf `item_discovered`/`campaign_score`). Auf `1 <= index <= 35` begrenzt. | `IsthakBoundsBeheben` |
| **`[K4]`** | **Hoch** | `0x00424642`, `0x00424663`, `0x0042471D`, `0x0042476D` | `UNIT`-Namensschleife stoppte bei 40 Zeichen ohne NUL-Terminator (trifft 20× im Original-Skript bei beiden Orden-Einheiten). Kopiert bis zu 63 Zeichen in eigenen NUL-terminierten Puffer ohne `[ebp-0xD0]` zu berühren. | `UnitNameTerminatorBeheben` |
| **`[K6]`** | **Hoch** | `0x00423822`, `0x004238AE` | `scr_trim_line` dekrementierte 16-Bit-Index `[ebp-4]` bei Länge `0` (z. B. `"//"`) oder reinen Leerzeichen/`">>>"`-Zeilen auf `0xFFFF` (64-KB-OOB-Zugriff). Beide Stellen auf `len == 0` / `idx == 0` abgesichert. | `ScriptTrimUndKarteBeheben` |
| **`[K7]`** | Mittel | `0x0042493C`, `0x00424972` | `KARTE` übergab `strcspn(line, ",") + 1` ungeprüft an `scr_trim_line`; fehlte ein Komma, wurden Bytes hinter `'\0'` verschoben. Prüft `idx < 0xFF && buf[idx] == ','` und bricht sonst sauber ab. | `ScriptTrimUndKarteBeheben` |
| **`[K8]`** | Mittel | `0x0040C264`, `0x0040C6A6`, `0x0040C830`, `0x0040CC72` | Unbegrenztes `strcat` in `0x108`-B-Stack-Puffer vor `STARTUPINFOA` in allen drei Launchern (`dw1.exe`, `isog.exe`, `dw1.exe loadgame:`) sowie im `isog.cfg`-Pfad. Ersetzt durch längenbegrenztes Bauen mit automatischem Quoting bei Leerzeichen im Pfad. | `LauncherPfadeUndFehlerBeheben` |
| **`[K9a]`** | Mittel | `0x0040BB60..0x0040BBBE`, `0x0040D193..0x0040D1F7`, `0x00421ECD`, `0x00422462` | `RegCreateKeyExA` mit `KEY_ALL_ACCESS` (`0xF003F`) auf HKLM scheitert ohne Adminrechte unter Win10/11. Versucht zuerst dynamisch aufgelöstes `RegOpenKeyExA(KEY_READ)` (ohne statisches `ADVAPI32`-Link) und fällt nur bei Bedarf auf `RegCreateKeyExA` zurück. | `RegistryReadAccessBeheben` |
| **`[K9b]`** | Mittel | `0x0040C487`, `0x0040CA53`, `0x0040CEB5` | Stiller Fehler bei fehlgeschlagenem `CreateProcessA` (`dw1.exe`, `isog.exe`, `loadgame:`). Zeigt nun eine deutsche `MessageBoxA` mit dem Win32-Fehlercode (`GetLastError`). | `LauncherPfadeUndFehlerBeheben` |
| **`[K10]`** | Niedrig | `0x004393DE`, `0x00439471` | Hartcodiertes `"c:\dw.pal"` auf `<Spielordner>\dw.pal` umgeleitet. *(Hinweis: `EnumDisplaySettingsA` @ `0x00438F62` ist bereits gepatcht; der Tippfehler `GOTO TAG 133a` liegt in der externen Skriptdatei `Script\kampagne.scr`.)* | `DwPalPfadKorrigieren` |
| **`[K11]`** | **Hoch** | `0x00424ADC` | `RESET` nullte den gesamten Kampagnenblock `0x00AD09E8`, restaurierte danach aber nur `DW_NACHSCHUB` (`0x00AD0F78`), nicht `DW_STARTARMEE` (`0x00AD0F74`) → Passwort-Starts gaben immer die `Leicht`-Startarmee. Restauriert nun auch `0x00AD0F74 = *(0x00AD1338)`. | `ResetSchwierigkeitBeheben` |
| **`[K12]`** | **Hoch** | `0x0040F1F6` | `save_highscore` schrieb bis zu ~535 B via `sprintf` in einen `0x104`-B-Stack-Puffer und nutzte Textmodus (`"wt"` → Korruption/EOF `0x1A` durch XOR-`0xFF`). Vollständig durch sichere 600-B-Pufferung im Binärmodus (`"wb"`) ersetzt. | `HighscoreBugsBeheben` |
| **`[K13]`** | **Kritisch** | `0x0040F420` | `load_highscore` schrieb beim Einfügen an Rang `9` 524 B über `highscore[10]` (überschrieb die 256-Farben-RGBA-Palette `0x004F4210`!) und verlor den verdrängten Eintrag. Vollständig ersetzt: Binärmodus (`"rb"`), sicheres Einlesen und korrektes Abwärts-Verschieben `9 → insert_pos + 1`. | `HighscoreBugsBeheben` |
| **`[K14]`** | Mittel | `0x0042E94F`, `0x0042E97D` | `dismiss_unit_for_points` führte ungeprüft `idiv ebx` (`max_elem == 0` → Division-by-Zero) aus und legte nur Item-Slot `0` in den Pool zurück (Slots `1..4` gingen verloren). Div0-Guard + Rückgabe aller Slots `0..4`. | `ArmeeUndItemBugsBeheben` |
| **`[K15]`** | Mittel | `0x0042E750` | `add_item` hatte keine Grenzenprüfung für `pos` (`0..99`) und verwarf `items[99]` selbst bei freien Slots weiter hinten. Prüft `0 <= pos < 100`, schiebt nur bis zum ersten freien Slot und blockiert/loggt bei wirklich vollem Pool (100/100). | `ArmeeUndItemBugsBeheben` |
| **`[K16]`** | Niedrig / Mittel | `0x0040F129` | `scr_fgets` prüfte den Rückgabewert von `fgets` erst nach der XOR-`0xFF`-Schleife und invertierte bei EOF den veralteten Zeilenpuffer. Gibt bei `NULL` sofort `NULL` zurück. | `ScriptTrimUndKarteBeheben` |
| **`[K17a]`** | Niedrig / Mittel | `0x0040176D` | `load_ein_wrap` prüfte `g_ext_hdr_ptr` (`0x00458A30`) und `g_ext_hdr_len` (`0x00458A34`) vor `memcpy` nicht auf `NULL`/`0`. Überspringt `memcpy` sicher bei `NULL`/`0`. | `LsdllGuardUndCacheAktiv` |
| **`[K17b]`** | Niedrig / Mittel | `0x00401987`, `0x00401AB6` | `add_unit_from_db` rief für jede einzelne `UNIT`-Zeile (337×) `LoadLibraryA("lsdll.dll")` + `FreeLibrary` auf. Cached das `lsdll.dll`-Handle bis `DLL_PROCESS_DETACH`. | `LsdllGuardUndCacheAktiv` |
| **`[K18]`** | **Kritisch** | IAT `0x01003520` (`0x0040BA29` + 8 Init-Sites) | **Win10/11-String-Abschneidung in `RegSetValueExA` (`cbData = 4`):** `Kampagne.exe` übergab für `REG_SZ`-Werte (`DW_HEX_LEVEL` u. a.) `sizeof(char*) = 4` statt `strlen + 1`. Unter Win95/98 wurde `cbData` ignoriert, unter WinNT/10/11 wurde `"1_a_1.dhx"` auf `"1_a_"` abgeschnitten → `dw1.exe` meldete `Windows Fehler:2`. IAT-Hook korrigiert `cbData = lstrlenA(lpData) + 1` für `REG_SZ`/`REG_EXPAND_SZ`. | `RegistryReadAccessBeheben` |
| **`[K19]`** | **Hoch** | `0x00414D73` (`0x00414D89`) | **Hardcodierte 1997-PIT-Frequenz (`0x1D1EB` = 1,193 MHz / 10) im Video-Timer:** Auf Win10/11 (`QueryPerformanceFrequency` = 10 MHz) lief der 10-Hz-Zähler `0x00AD09D8` **8,38× zu schnell**, wodurch alle 10 Kampagnen-Videoszenen (inkl. Intro `KAISER-ELKAR`) vorzeitig abgebrochen wurden und Dialoge (`FRAGE 1`) zu früh erschienen. Ersetzt durch 64-Bit-`QPC`-Differenz gegen echte `QueryPerformanceFrequency()`. | *immer aktiv* |

### Bewusst übersprungene Einträge

- **`[K5]` (`compact_items` @ `0x0042E7A4..0x0042E866`):** False Positive — die Schleife `0x0042E83D..0x0042E858` nullt alle Rest-Slots `items[j..99]` bereits korrekt.
- **`[K10]`-Teil `EnumDisplaySettingsA` (`0x00438F62`) & `GOTO TAG 133a`:** Ersteres ist bereits in der vorliegenden und Backup-Binary auf `mov eax, 1; ret` gepatcht; letzteres ist ein Tippfehler in der externen Datendatei `Script\kampagne.scr`.

---

## 13. `lsdll.dll` (`lsdll_proxy/lsdll.dll`)

> **Installation:** Originale `lsdll.dll` im Spielordner in **`lsdll_orig.dll`** umbenennen und anschließend die Proxy-DLL **`lsdll_proxy/lsdll.dll`** neben `dw1.exe` / `Kampagne.exe` / `Isog.exe` ablegen. Fehlt `lsdll_orig.dll`, erscheint beim Start eine deutsche Fehlermeldung (`DllMain` liefert `FALSE`).  
> Alle 9 `__cdecl`-Exporte (`Ordinal Base 1`, `#1..#9`: `fin_load`, `load_add_ein`, `load_ein`, `load_einheit`, `load_gam`, `load_kampa`, `save_ein`, `save_gam`, `save_kampa`) werden exakt durchgereicht. Alle Patch-Adressen werden **relokationssicher** relativ zur Laufzeit-Basisadresse (`g_orig_base + RVA`) berechnet; bei dynamischem `FreeLibrary` (`reserved == NULL`) werden sämtliche Original-Bytes vor dem Entladen sauber zurückgesetzt. Optionale Schalter stehen unter `[LSDLL]` in `dw1_cheats.ini` (alle Fehlerbehebungen standardmäßig `1` = aktiv, `LogAktiv=0`).

### Behobene Bugs (`[L1..L10]`)

| ID | Schwere | RVA in `lsdll_orig.dll` | Originalfehler (1998) & Fix | INI-Schalter |
|---|---|---|---|---|
| **`[L1]`** | **Kritisch** | `0x8F6D`, 14 Refs in `0x8F86..0x92B9` | **Stack-Buffer-Overflow in `load_einheit`:** Lokales `KeyEntry[500]` fasste nur 500 Einträge, obwohl `EIN.KEY`/`E12.KEY` 750 Slots besitzen. Alle 14 Zugriffe auf einen statischen 1.024-Slot-Puffer (`44.032 B`) umgeleitet und Schleife zusätzlich bei `1024` gedeckelt. | `EinheitKeyOverflowBeheben` |
| **`[L2]`** | **Hoch** | `0x9CB0` | **Handle-Leak & Double-Close in `load_einheit`:** Fehlerpfad prüfte `hDat` (`[ebp-0x0C]`), übergab aber fälschlich `hKey` (`[ebp-0x48]`) an `CloseHandle`. Ein-Byte-Fix (`0xB8 → 0xF4`). | `EinheitHandleLeakBeheben` |
| **`[L3]` / `[L4]`** | **Hoch** | `0x54AA`, `0x54D2`, `0xBA17`, `0xBDBD` | **1-MB-Limit, `C:\`-Temp-Pfade, Leaks & Datenverlust in `zip_file`/`unzip_file`:** Ersetzt durch dynamische `HeapAlloc`-Puffer (über `lsdll_orig.dll`-IAT aufgelöstes `zlib.dll!#2/#26` mit **`__stdcall`**/`ZLIB_WINAPI`-Aufrufkonvention, kein 1-MB-Limit), eindeutige `%TEMP%`-Dateien pro PID/Sequenz (in `load_gam` ohne den Aufrufer-Puffer zu mutieren und unter Erhalt von `[ebp-0x19C]` für Chunk 8 `savegame.000`!), sauberes Cleanup in allen Fehlerpfaden sowie atomares Schreiben per `MoveFileExA` in `zip_file`. | `ZipUndTempPfadeBeheben` |
| **`[L5]`** | **Hoch** | `0xB911` + Export-Wrapper `#4` | **OOB-Read / fehlendes NUL in `normalize_upper_strip_quotes`:** Prüfte `s[dst] != '\0'` statt `s[src] != '\0'` ohne abschließendes `'\0'`. Vollständig ersetzt (`CharUpperA`, `s[src] != '\0'`, NUL-Terminierung, entfernt zudem vergessene `\r`/`\n`-Zeilenumbrüche wie `"Kuh 2\r\n"` in `EIN.KEY`); `load_einheit`-Wrapper übergibt eine lokale Kopie, sodass der Aufrufer-String unverändert bleibt. | `NormalizeStringBeheben` |
| **`[L6]`** | Mittel | `0x9565` | **Off-by-One in `load_einheit`:** Erlaubte `name_len <= 0x50` (80) und überschrieb damit `UnitMod+0x50`. Grenze auf `0x4F` (79) reduziert. | `EinheitNameOffByOneBeheben` |
| **`[L7]`** | Mittel | `0x5068`, `0x5324` | **Hardcodiertes `"c:\dwtemp.tmp"` & destruktives `MoveFileA` in `save_ein`:** Legt die Temp-Datei im selben Verzeichnis wie die Zieldatei (Fallback `%TEMP%`) an und ersetzt die Zieldatei atomar per `MoveFileExA` (mit Fehlerbereinigung und korrekter Rückgabe `0` bei Fehlschlag). Relokationssichere Prüfung des `mov eax, imm32`-Operanden gegen `g_orig_base + 0x2AB2C`. | `SaveEinTempPfadBeheben` |
| **`[L8]`** | Mittel | `0x807A` | **Ungeprüfte `ReadFile`-Ziele & `HeapAlloc`-Größe in `load_gam` Chunk 9:** Prüft Slot-7-Allokationsgröße (`<= 16 MB`) und `ptrs[slot] != NULL` vor `ReadFile` (überspringt ungültige Slots per `SetFilePointer`). *(Alte Pointer in Chunks 3/5/9 werden bewusst nicht per `HeapFree` freigegeben, da der Host-Prozess `dw1.exe` Eigentümer ist — Double-Free-Risiko.)* | `LoadGamNullChecksAktiv` |
| **`[L9]`** | Mittel | `0x8CE8` | **4-Byte-Syscall-Schleife in `save_gam` Chunk 8 (`"C2EINHEIT"`):** Ersetzt durch 64-KB-Kopierpuffer (`HeapAlloc` mit 4-KB-Stack-Fallback) inkl. Fehlerprüfung. | `SaveGamFastCopyAktiv` |
| **`[L10]`** | Niedrig | `0x13D4` | **`load_kampa` Chunk 6 ohne `HeapAlloc`-NULL-Check:** Überspringt `ReadFile` bei `eax == NULL` und setzt `*ext_ptr = NULL`, `*ext_len = 0`. | `LoadKampaNullCheckAktiv` |

---

## 14. `Isog.exe` (`lsdll_proxy/lsdll.dll`)

> **Aktivierung & Schutz:** Sobald `lsdll_proxy/lsdll.dll` innerhalb von **`Isog.exe` (v1.31)** geladen wird (`GetModuleHandleA(NULL) == 0x00400000`, `SizeOfImage >= 0x001FE000`, exakte 16-Byte-`WinMain`-Signatur @ `0x0041ABD6` sowie `FreeLibrary`-Call @ `0x0040A235`), pinnt sich die DLL dauerhaft im Prozess (`GetModuleHandleExA(PIN | FROM_ADDRESS)` mit `LoadLibraryA`-Fallback gegen das `FreeLibrary(hLib)` bei `0x0040A235` / **`[I13]`**), setzt einen Patch-Once-Guard und wendet die `[Isog]`-Fixes genau einmal an. `dw1.exe` und `Kampagne.exe` bleiben vollständig unberührt. Optionale Schalter stehen unter `[Isog]` in `dw1_cheats.ini` (alle standardmäßig `1` = aktiv).

### Behobene Bugs (`[I1]`, `[I6..I10]`, `[I12]`, `[I14]`, `[I15a]`)

| ID | Schwere | VA in `Isog.exe` | Originalfehler (1997) & Fix | INI-Schalter |
|---|---|---|---|---|
| **`[I1]`** | **Hoch** | `0x0040A572` | **`strrchr`-NULL-Dereferenz bei `temp.iso`:** `inc eax; strcpy(eax, "temp.iso")` stürzte ohne Backslash im Pfad ab (`0xC0000005` @ `0x1`). Prüft `eax == NULL` und schreibt in diesem Fall an den Pufferanfang `[ebp-0xDE0]`. | `TempIsoPfadBeheben` |
| **`[I5b]`** | Niedrig | `0x0042E26A`, `0x0042E2FD` | **Hartcodiertes `"c:\dw.pal"` beim Alt-Tab-Paletten-Save/Restore:** Auf `<Spielordner>\dw.pal` umgeleitet (kein Schreibzugriff auf `C:\` unter Win10/11 nötig). | `DwPalPfadBeheben` |
| **`[I6]`** | **Kritisch** | `0x0040DD7D`, `0x0040DE18` | **Kaputte Kampf- & Schadensformel:** (a) Las die Kampfstärke (`(+0x1D<<8)\|0x3E`, tatsächlich `max_hp` lt. `0x40701F`/`0x4254F6`) vom **Verteidiger** (`[ebp-0x18]`) statt vom Angreifer (`[ebp-0x14]`) → Zombies trafen Helden mit 250 Basisstärke, Helden trafen Zombies mit 30; `Dar Kilmor` (`E12#0`) hatte `0`. Liest nun `atk_unit` und fällt bei `0` auf `Waffe` (`(+0x09<<8)\|0x42`) zurück. (b) Rüstungsverschleiß lief auch bei Fehlschlägen; Fehlschlagzweig (`0x40DE18`) springt nun direkt nach `0x40DEDA`. | `KampfFormelBeheben` |
| **`[I7]`** | **Kritisch** | `0x0040E197` | **Ungeprüfter `.data`-Buffer-Overflow in `kill_element`:** `memset(0x50A3C8 + (slot << 14), 0, 0x4000)` prüfte `slot` nicht; ab Slot `13` wurden `EXT_DESC` (`0x541550`) und `hHeap` (`0x541CA0`) überschrieben. Begrenzt auf `slot < 13`. | `KillElementBoundsBeheben` |
| **`[I8]`** | **Hoch** | `0x00409AF1` | **Ungeprüfte `HeapAlloc`-Pointer in `lsdll_dispatch`:** `0x450814` und `0x450870` wurden ohne NULL-Check an `memset` übergeben. Überspringt die Initialisierung sicher bei `NULL` oder `count <= 0` *(ab dem 2. `lsdll_dispatch`-Aufruf)*. | `HeapAllocNullCheckBeheben` |
| **`[I9]`** | **Hoch** | `0x00409BE4` | **1-Byte-Stack-Underread bei leerem `DW_BIN_PATH`:** Las `[ebp + strlen(path) - 0x111]` ohne `len > 0`-Prüfung. Springt bei `len == 0` direkt zu `"lsdll.dll"` (`0x409C09`) *(ab dem 2. `lsdll_dispatch`-Aufruf)*. | `BinPathUnderreadBeheben` |
| **`[I10]`** | **Hoch** | `0x0040AAD3` | **Fehlender `(x, y)`-Bounds-Check in `recursive_ap_floodfill`:** Prüft `0 <= x < map_w` (`0x50A330`) und `0 <= y < map_h` (`0x50A334`) vor Zugriff auf `GroundTile[]`. | `PathfindingBoundsBeheben` |
| **`[I12]`** | Mittel | `0x00403C32` | **Division-by-Zero in `sample_cdf_table`:** Gibt bei `*(0x44E368) <= 1` sofort `1` zurück (erhält `eax` = `rand()` auf dem Normalpfad). | `CdfDivZeroBeheben` |
| **`[I13]`** | Mittel | `0x0040A235` | **`FreeLibrary(hLib)` nach jedem `lsdll_dispatch`-Aufruf:** Gelöst durch dauerhaftes Modul-Pinning (`GET_MODULE_HANDLE_EX_FLAG_PIN`) und Patch-Once-Guard in `isog_fixes.c`. | *(immer aktiv)* |
| **`[I14]`** | Mittel | `0x00401671` | **Ungeprüfter Mixer-Kanal in `play_sound_channel`:** Begrenzt Kanalindex per `cmpl $20; jae` auf `0..19` (fängt negative und `>= 20`-Indizes ab). | `MixerKanalBoundsBeheben` |
| **`[I15a]`** | Niedrig | `0x0041836A` | **CD-1-Prompt (`kampa.dat`) beim Beenden:** Überspringt `call 0x41F490` per `nop × 5`. | `KeinCDCheck` |

### Bewusst übersprungene / konservative Einträge

- **`[I6]` `5/11`-Trefferchance:** `Geschick` (`+0x14`) und `Wahrscheinlichkeit` (`+0x3F`) werden in keinem Kampfpfad von `Isog.exe` gelesen (nur HUD @ `0x41C277`/`0x41C296`); eine kombinierte Formel wäre spekulativ und bleibt daher unverändert.
- **`[I8]` Script-Loader (`0x00409866`):** Wird ausschließlich von `0x0040540B` (Schritt 7 in `WinMain`) vor dem ersten Laden von `lsdll.dll` (`0x0041ADF7`) aufgerufen.
- **`[I10]` `cost >= ap_left` (`0x0040ABEA`):** `GroundTile+0x03 == 0` dient zugleich als „unbesucht/unerreichbar"-Sentinel (u. a. in `move_unit_along_path` @ `0x0040B583`); ein isolierter Wechsel auf `cost > ap_left` wäre ohne separates Visited-Flag fehlerhaft.
- **`[I15d]` `0x888`-`dur--`-Quirk (`0x00426881`):** Identischer Sonderfall wie in `dw1.exe` (*Melghurs Rache*); bleibt konservativ unverändert.
- **`[I3]` / `[I4]` / `[I5a]` / `[I11]` / `[I14]`-`22050 Hz`:** Laufen vor dem ersten Laden von `lsdll.dll` (`0x0041ADF7`).
