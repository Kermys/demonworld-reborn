# Demonworld 1 (v1.31) — Full-REA 02A: Nahkampf-Kern & Stat-Getter

> **Ziel-Binary:** `dw1.exe` (PE32 i386, ImageBase `0x00400000`, `.text` VMA `0x00401000`, File-Offset `0x00000400`)  
> **Abgedeckte Bereiche:** 8 zusammenhängende Code-Blöcke / **18 Funktionen** / **30.805 Bytes** (`0x7855`)  
> **Calling Convention:** Durchgängig `__cdecl` (Caller räumt Stack per `add esp, N` auf; Standard-MSVC-Prolog `push ebp; mov ebp, esp; sub esp, ...; push ebx/esi/edi`).  
> **Hinweis zu Würfeln:** Im Gegensatz zu älteren Annahmen (`3W6`) nutzt `dw1.exe` im Nahkampf und im Duell einen **1W20** (`0x004237B0`), kombiniert mit einem rotierenden globalen Seed-Zähler (`0x005F9648`), sowie einen **1W6** (`0x00423755`) für die Ausweich-Prüfung von Item `0x0B`.

---

## 1. Übersicht der abgedeckten Funktionen

| # | VA-Bereich | Größe | Funktionsname (rekonstruiert) | Signatur (`__cdecl`) | Aufrufer |
|---|---|---|---|---|---|
| 1 | `0x00458B50..0x0045B75B` | 11.275 B | `melee_core` | `void melee_core(int att_uid, int def_uid)` | 6 |
| 2 | `0x0045B75B..0x0045C099` | 2.366 B | `calc_melee_hit` | `int calc_melee_hit(int att_elem, int def_elem, int mode, int attack_dir)` | 5 |
| 3 | `0x0045C099..0x0045C489` | 1.008 B | `validate_unit_elems` | `int validate_unit_elems(int uid)` | 2 |
| 4 | `0x0045C489..0x0045D57F` | 4.342 B | `reform_unit_after_melee` | `int16_t reform_unit_after_melee(int16_t uid, int16_t enemy_uid, int16_t my_loss, int16_t enemy_loss)` | 4 |
| 5 | `0x0045D57F..0x0045EE48` | 6.345 B | `exec_formation_moves` | `void exec_formation_moves(MoveCmd *cmds, int uid, int skip_redraw)` | 6 |
| 6 | `0x0045EE48..0x0045F10B` | 707 B | `turn_elem_to_enemy` | `int turn_elem_to_enemy(int elem_id, int target_uid, int16_t *out_weight)` | 1 |
| 7 | `0x0045F10B..0x0045F7CB` | 1.728 B | `find_best_facing` | `int16_t find_best_facing(int16_t x, int16_t y, int16_t elem_id, int16_t target_uid, int16_t *out_score)` | 16 |
| 8 | `0x0046375D..0x00463841` | 228 B | `get_morale` | `int get_morale(int uid)` | — |
| 9 | `0x00463841..0x004638ED` | 172 B | `get_stat_14` | `int get_stat_14(int uid)` | — |
| 10 | `0x004638ED..0x00463A28` | 315 B | `get_armor` | `int get_armor(int uid, int mode)` | — |
| 11 | `0x00463A28..0x00463B05` | 221 B | `get_init` | `int get_init(int uid)` | — |
| 12 | `0x00463B05..0x00463BA6` | 161 B | `get_stat_12` | `int get_stat_12(int uid)` | — |
| 13 | `0x00463BA6..0x00463E0B` | 613 B | `get_base_attack` | `int get_base_attack(int uid, int mode, int *out_weapon_class)` | — |
| 14 | `0x00463E0B..0x00463F96` | 395 B | `get_combat_skill` | `int get_combat_skill(int uid, int mode)` | — |
| 15 | `0x00463F96..0x00464065` | 207 B | `has_spell_effect` | `int has_spell_effect(int uid, int effect_id)` | — |
| 16 | `0x00464065..0x00464217` | 434 B | `has_item` | `int has_item(int uid, int item_id)` | — |
| 17 | `0x00464217..0x004642B0` | 153 B | `get_magic_cap` | `int get_magic_cap(int uid)` | — |
| 18 | `0x004642B0..0x0046433F` | 143 B | `calc_duel_roll` | `int calc_duel_roll(int att_uid, int def_uid)` | — |

---

## 2. Rekonstruierte Externe Helfer (Referenziert aus diesem Subsystem)

| VA | Rekonstruierte Bedeutung |
|---|---|
| `0x00408026(uid)` | Verarbeitung einer fliehenden/geschlagenen Einheit nach Moralverlust (`'X'`) |
| `0x00414468(-1, 0, uid)` | Kamera-/UI-Fokus auf Einheit `uid` |
| `0x0041DFF3(uid, elem_id, 1)` | Einheit/Element für Kampf-Animation vorbereiten bzw. aufdecken |
| `0x00422E3B(killer_uid, elem_id)` | Abschuss-/Kill-Gutschrift für `killer_uid` |
| `0x00423755()` | `roll_1d6()` — aktualisiert globalen Seed `0x005F9648`, liefert `1..6` |
| `0x004237B0()` | `roll_1d20()` — aktualisiert globalen Seed `0x005F9648`, liefert `1..20` |
| `0x00425E68(uid)` | Prüft, ob `uid` eine verlinkte/untergeordnete Einheit ist (`U+0x0D != 0xFF`) |
| `0x00453EEB(1, uid)` | Einheit aktualisieren/neu zeichnen (z. B. Kampfbeginn) |
| `0x0045F7CB(elem_id, turns_buf, target_uid)` | Berechnet Drehschritte (`0..3`) zum Ziel und füllt `turns_buf[0..6]` |
| `0x00460F89(x0, y0, x1, y1)` | Berechnet Bewegungsrichtung (`0..11`, 12er-Kompass) aus Pixel-Delta |
| `0x00461089(def_uid, att_uid)` | Sonderaktion bei verteidigender `'H'`-Einheit (`D+0x00==0`, `U+0x24!=0`, `U+0x25!=0`, `prev=='H'`) |
| `0x004630C1(uid, other_uid)` | Moralprobe (`1` = bestanden, `0` = fehlgeschlagen / Flucht; `other_uid == -2` für `U+0x03==0x13`-Sonderprobe) |
| `0x00467882(elem_id \| 0x1000, 1)` | Wendet 1 Trefferpunkt Schaden auf `elem_id` an (`0x1000`-Flag = Nahkampf) |
| `0x004686E6(uid, enemy_uid, contact_arr)` | Standard-Nachrücken / Umfassen nach Nahkampf |
| `0x0046C294(mode)` | Netzwerk-Message-Pump / Sync-Schleife |
| `0x0047E083(slot, snd_id, sub, 200, 200, 0, x, y)` | Sound-Effekt abspielen (Slots: `0` = Marsch/Bewegung, `2` = Angreifer-Kampfschrei, `3` = Verteidiger-Kampfschrei) |
| `0x0049FF76(uid)` | Einheiten-UI/Status-Refresh |
| `0x004A05D6(elem_id)` | Element vom Spielfeld entfernen / töten |
| `0x004A21C0(x, y, nx, ny, elem_id, &res)` | Nachbarfeld-Kontaktabfrage; liefert `0` bei gültigem Kontakt und füllt `res` (4× `int16`) |
| `0x004A2456(elem_id, dir)` | Zwischen-Drehschritt einer Element-Rotation |
| `0x004A2B7D(uid, dir)` | Gesamte Formation auf Richtung `dir` eindrehen |
| `0x004A4946(uid)` | Runden-Reset vor erneuter automatischer Nahkampfrunde (`0x4F9C94 != 0`) |
| `0x004A5C39(uid)` | Rückzugs-/Pushback-Bewegung der Einheit ausführen |
| `0x004A5E31(uid, form_type)` | Formation wechseln (z. B. `2` = Verteidigungs-/Kompaktformation) |
| `0x004AA58B()` | Globales Karten-/Viewport-Update nach Bewegung |
| `0x004AE4AA(anim_type, elem_id, dir)` | Element-Animation starten (`5` = Drehung/Ausrichtung, `0x15` = Kontakt-Ausrichtung) |
| `0x004AF2C1(elem_id)` | Element auf Hex-Karte registrieren/platzieren |
| `0x004AF8A3(hex_idx, layer)` | Liest belegendes Element auf Hex `hex_idx` (Layer `0` = Boden, `1` = Luft, `2` = Kontext-Abfrage) |
| `0x004AF95B(elem_id)` | Element von Hex-Karte abmelden/entfernen |
| `0x004B18B1(uid, stance)` | Setzt Haltung `D[uid].stance` (z. B. `0`, `'C'`, `'N'`, `'U'`, `'X'`) |
| `0x004B5D23(6, uid, enemy_uid, 'K')` | Meldet Kampfende/Wechsel zu `'K'` (Verfolger/Besetzungsstatus) |
| `0x004BDA89(pkt, 0)` | Multiplayer-Netzwerkpaket senden |
| `0x004BFB00(0)` | Frame-/Bildschirm-Neuzeichnen |
| `0x004CAE30(seed)` / `0x004CAE50()` | CRT `srand()` / `rand()` |
| `0x004CB9C0` / `0x004CBC80` | CRT `memset()` / `abs()` |
| `0x006086F8` / `0x00608888` | Win32 IAT `Sleep` / `GetTickCount` |

---

## 3. Haltungen (Stance-Alphabet, `DynamicUnit+0x02`)

| ASCII | Hex | Bedeutung im Nahkampf-Subsystem |
|---|---|---|
| `'A'` | `0x41` | **Angriff (Attack):** Priorität `2` (sofern `init + 1 != 0`); in `calc_melee_hit` bei `D+0x00 == 0` wird `U+0x46` addiert. |
| `'B'` | `0x42` | **Bereit / Block / Gebrochen:** Priorität `-= 20`; in `calc_melee_hit` wird die Ausrichtungs-Sperre (Facing-Lock) übersprungen. |
| `'C'` | `0x43` | **Verfolgung (Chase):** Wird dem Sieger nach Flucht (`'X'`) des Gegners gesetzt (`0x45B6C3`/`0x45B6E9`). |
| `'H'` | `0x48` | **Halten (Hold):** Priorität `2` (sofern `init + 1 != 0`); löst bei `D+0x00 == 0 && U+0x24 && U+0x25 && prev_stance == 'H'` den Hook `0x461089` aus. |
| `'K'` | `0x4B` | **Kampf / Stationär (Guard/Engaged):** `find_best_facing` wertet `'K'`-Einheiten immer als Ziel; `D+0x00` und Haltung bleiben nach Nahkampf erhalten. |
| `'N'` | `0x4E` | **Nahkampf fortsetzen:** Wird gesetzt, wenn nach der Runde noch Feindkontakt besteht. Bei globalem `0x4F9C94 != 0` und beiden Einheiten auf `'N'` läuft sofort die nächste Runde. |
| `'P'` | `0x50` | **Passiv / Parieren:** Priorität `1` (falls `init == 0`, sonst `2`). |
| `'U'` | `0x55` | **Unkontrolliert / Verwirrt / Raserei:** Für Einheitenklasse `U+0x03 == 0x13` bei `elem[0]+0x31 != 0` und fehlgeschlagener Moralprobe (`0x4630C1(u, -2)`): setzt Anim `6`, zufälliges Frame und zufällige Blickrichtung (`rand()%6`). |
| `'X'` | `0x58` | **Flucht / Panik (Rout):** Bei sofortigem Eintritt in `melee_core` werden alle angrenzenden Elemente entfernt (`kill_credit` + `remove_element`) und der Kampf übersprungen. |

---

## 4. Koordinatensystem, Hex-Tabellen & Globale Variablen

### 4.1 Hex-Nachbartabelle (`0x004F9768`)
Zugriff: `dx = *(int16_t*)(0x4F9768 + (y & 1) * 0x30 + dir * 4)`, `dy = *(int16_t*)(0x4F976A + (y & 1) * 0x30 + dir * 4)`.  
*(Hinweis: In `0x0045F37A`, `0x0045CC38`, `0x0045CFC0`, `0x0045DB2F` wird `dy` direkt aus Parität 0 gelesen — beide Zeilen haben identische `dy`-Werte.)*

| `dir` | `y` gerade (`y & 1 == 0`) `(dx, dy)` | `y` ungerade (`y & 1 == 1`) `(dx, dy)` |
|---|---|---|
| `0` | `( 0, -1)` | `(-1, -1)` |
| `1` | `(+1, -1)` | `( 0, -1)` |
| `2` | `(+1,  0)` | `(+1,  0)` |
| `3` | `(+1, +1)` | `( 0, +1)` |
| `4` | `( 0, +1)` | `(-1, +1)` |
| `5` | `(-1,  0)` | `(-1,  0)` |

### 4.2 Umrechnung Relativ- -> Welt-Hex & Pixel-Koordinaten
```c
// Einheiten-Anker (anchor_x, anchor_y) + Element-Offset (rel_x, rel_y)
int hx = unit->anchor_x + elem->rel_x - ((unit->anchor_y & 1) && (elem->rel_y & 1) ? 1 : 0);
int hy = unit->anchor_y + elem->rel_y;

// Welt-Hex -> Pixel (aus exec_formation_moves @ 0x0045DC01..0x0045DC42)
int px = hx * 56 - ((hy & 1) ? 28 : 0);
int py = hy * 46;
```

### 4.3 Wichtige Globale Variablen & Tabellen

| Adresse | Typ | Bedeutung |
|---|---|---|
| `0x004EB1A0` | `uint32_t[]` | Spieler-Bonus-Bitmaske (Index `active_player`): `& 0x01` = `+2` Basisangriff, `& 0x02` = `+2` Rüstung |
| `0x004F8048` | `int32_t` | Anzahl aktiver Einheiten (`num_units`) |
| `0x004F807C` | `uint32_t` | Animations-/Frame-Tick-Zähler |
| `0x004F9768` | `int16_t[]` | Hex-Nachbar-Offset-Tabelle (2 Paritäten × Stride `0x30`) |
| `0x004F97C8` | `int16_t` | Spiel-/Animationsgeschwindigkeits-Modus (`0` oder `5` = Vollanimation + Warten) |
| `0x004F97E8` | `int16_t` | Zuletzt von `find_best_facing` gefundene Gegner-`uid` |
| `0x004F99F8` | `int16_t` | Sync-Flag für Frame-Fortschritt in `exec_formation_moves` |
| `0x004F9C80` | `uint32_t[4]` | Fraktions-/Besitzer-Tabelle, initial `{2, 2, 2, 1}` (`& 0x01` = `+1` Angriff für `owner == 3`) |
| `0x004F9C94` | `int32_t` | Flag: automatische nächste Nahkampfrunde, solange beide Einheiten `'N'` sind |
| `0x004F9CF8` | `uint32_t[4]` | Aktiver-Spieler-Modifikator: `& 0x01` = `-20%` Rüstung / `-1/7` Treffer; `& 0x02` = `+20%` Rüstung (min +1 bei `<5`) / `+1/7` Treffer (min +1 bei `<7`) |
| `0x004F9F08` | `int16_t` | Flag: Formation-Reform aktiv |
| `0x004F9F0C` | `int32_t` | Sonder-Richtung für Elemente mit `anim_ptr[0] >= 13` |
| `0x004F9F1C` | `uint32_t` | Multiplayer-Wait-Flags (`0x02` = Host-Sync, `0x04` = Client-Sync, `0x20` = Formation-Move-Ack) |
| `0x004FC770..0x004FC77C` | `int32_t[4]` | Multiplayer-Handshake-Variablen (`0x4FC774`/`78` = Einheit-Paar, `0x4FC77C` = Move-Ack) |
| `0x0054BCE0` | `uint32_t` | Globale Engine-Statusflags (`0x10` = Nahkampf, `0x200` = Move-Exec, `0x20000` = Reform, `0x80000` = Turn-Elem, `0x100000` = Post-Hit/Reform, `0x4000000` = Map-Relocate) |
| `0x0054BCE4` | `uint8_t*` | Redraw-/Dirty-Grid pro Hex (1 B/Hex) |
| `0x005721B4` | `uint8_t*` | Temporäres Scratch-Grid für Blickrichtungen (`map_w * map_h`) |
| `0x005A6628` | `UnitMod[]` | Pro-Einheit-Modifikator-Array, **Stride `0x168` (360 B)** (`+0x00` Nahkampf-Skill, `+0x04` Rüstung, `+0x08` Moral-/Stat14-Abzug, `+0x10` Fernkampf-Skill, `+0x14` Magie-Cap) |
| `0x005B903C` | `MapTile*` | Boden-Hexkarte, **Stride 10 B/Hex** (`+0x00` int8 ungenutzt, `+0x01` uint8 Gelände-Flags, `+0x06` int16 Boden-Element-ID) |
| `0x005CF904` | `int32_t` | Globale aktuelle Einheiten-ID (irrtümlich in `get_combat_skill` `[R3]` verwendet!) |
| `0x005CF91C` | `uint32_t` | Kartengröße in Hexfeldern (`map_w * map_h`) |
| `0x005D007C` | `int16_t` | Animations-Abbruch-/Fertig-Flag |
| `0x005D2178` | `int16_t*` | Luft-Hexkarte, **Stride 2 B/Hex** (Element-ID fliegender Einheiten) |
| `0x005EF868` | `uint8_t[]` | MP-Paket `0x1E` (Element-Angriffstart, `elem_id` @ `+0x05`) |
| `0x005EF980` | `uint8_t[0xA6]` | MP-Paket `0x1C` (20× `MoveCmd` + `uid` @ `+0xA5`) |
| `0x005F09D0` | `int32_t` | Flag: Nahkampf-Verluste wurden bereinigt (`= 1`) |
| `0x005F09EC` | `int32_t` | Netzwerk-Player-Index (`-1` = Singleplayer) |
| `0x005F09F8` | `uint8_t*` | Temporäres Scratch-Grid für Element-Indizes (`map_w * map_h`) |
| `0x005F0A28` | `uint8_t[]` | MP-Paket `0x32` (Nahkampf-Anforderung: `0x0D` @ `+5`, `def` @ `+0x11`, `att` @ `+0x15`) |
| `0x005F1498` | `uint8_t[]` | MP-Paket `0x24` (Move-Ack, `uid` @ `+0x05`) |
| `0x005F1ED0` | `int32_t` | Kartenbreite (`map_w`, auch als `uint16_t` gelesen) |
| `0x005F1ED4` | `int32_t` | Kartenhöhe (`map_h`) |
| `0x005F1ED8` | `int32_t` | Lokaler/aktiver Spieler-Index |
| `0x005F2050` | `uint8_t[]` | MP-Pakete `0x21` (Sync-Start) & `0x17` (Nahkampf-Ende: `u1` @ `+5`, `u2` @ `+9`) |
| `0x005F7D40` | `uint8_t[]` | MP-Paket `0x20` (Einheiten-Refresh, `uid` @ `+5`) |
| `0x005F9648` | `uint16_t` | Rotierender Würfel-Seed (`roll_1d6` / `roll_1d20`) |

---

## 5. Vollständige Struct-Feld-Referenz (berührte Offsets)

### 5.1 `StaticUnit` — Basis `0x0056C628`, Stride `0x75` (117 Bytes)

| Offset | Abs. (Index 0) | Typ | Bedeutung |
|---|---|---|---|
| `+0x01` | `0x56C629` | `uint8_t` | Besitzer / Fraktion (`0..3`, Index in `0x4F9C80`; `0` = neutral/Umgebung) |
| `+0x03` | `0x56C62B` | `uint8_t` | Einheitenklasse (`0x13` = prüft bei Kontakt `'U'`-Sonderverhalten) |
| `+0x04` | `0x56C62C` | `uint8_t` | Typ-/Eigenschafts-Flags (`& 0x08` = aktiviert Item-Boni `0x02`/`0x06`/`0x07`/`0x0A`) |
| `+0x06` | `0x56C62E` | `uint8_t` | Anzahl lebender Elemente (`elem_count`, max. `20`) |
| `+0x07` | `0x56C62F` | `uint8_t` | Formations-Fähigkeiten (`& 0x02` = darf Kompaktformation `2` bilden) |
| `+0x08` | `0x56C630` | `uint8_t` | Aktive Formation (`0x02` = Block/Schildwall, `0x04` = Keil/Spezial `+4` Hit, `0x40` = nicht reformieren, `0x80` = Fix-Formation) |
| `+0x09` | `0x56C631` | `uint8_t` | Basis-Nahkampfwert (Standard, `wc = 2`) |
| `+0x0A` | `0x56C632` | `uint8_t` | Sekundär-/Sturmangriff (`wc = 3`, wenn `D+0x00 != 0`) |
| `+0x0B` | `0x56C633` | `uint8_t` | Bonus-Angriffswert (ermöglicht Zusatzangriff `mode = -1`, `wc = 9`) |
| `+0x0D` | `0x56C635` | `uint8_t` | Eltern-/Link-Einheit (`0xFF` = kein Link; genutzt in `calc_melee_hit` und `[M6]`) |
| `+0x0E` | `0x56C636` | `uint8_t` | Basis-Initiative (`get_init`) |
| `+0x0F` | `0x56C637` | `uint8_t` | Basis-Rüstung (`get_armor`) |
| `+0x10` | `0x56C638` | `uint8_t` | Basis-Fernkampffertigkeit (`get_combat_skill(uid, 2)`) |
| `+0x11` | `0x56C639` | `uint8_t` | Basis-Nahkampffertigkeit (`get_combat_skill(uid, 1)` und Verteidigungsabzug bei `!is_rear`) |
| `+0x12` | `0x56C63A` | `uint8_t` | `stat_12` (Tie-Breaker bei gleichen Verlusten & gleicher Priorität) |
| `+0x13` | `0x56C63B` | `uint8_t` | Basis-Moral (`get_morale`) |
| `+0x14` | `0x56C63C` | `uint8_t` | `stat_14` (zweiter Moral-/Disziplinwert, teilt Abzug `Mod+0x08`) |
| `+0x15` | `0x56C63D` | `uint8_t` | Basis-Magie-Kapazität (`get_magic_cap`) |
| `+0x1B` | `0x56C643` | `uint8_t` | Duell-Wert (Differenz in `calc_duel_roll`) |
| `+0x24` | `0x56C64C` | `uint8_t` | Flag für `'H'`-Spezialreaktion (`0x461089`) |
| `+0x25` | `0x56C64D` | `uint8_t` | Zweites Flag für `'H'`-Spezialreaktion (`0x461089`) |
| `+0x2C` | `0x56C654` | `uint8_t` | Sound-Gruppen-ID (Index in Tabellen `0x5B9BB8`/`0x5C91D8` mit Stride `0x1E`/`0x3C`) |
| `+0x2E` | `0x56C656` | `uint8_t` | Spezial-/Multi-Hex-Flag (`!= 0`: kein Reformieren, animiert alle Elemente gemeinsam) |
| `+0x30` | `0x56C658` | `uint8_t` | Eigenschaften (`& 0x02` = `+1` Init und `+1` Basisangriff) |
| `+0x31` | `0x56C659` | `uint8_t` | Größe/Reichweite/Rang (Differenz `att - def` in `calc_melee_hit`) |
| `+0x32` | `0x56C65A` | `uint8_t` | Sekundärangriffs-Flags (`& 0x11` triggert `wc = 3` in `get_base_attack`) |
| `+0x33` | `0x56C65B` | `uint8_t` | Angriffs-Trait (`& 0x01` = `-1` gegen `def->field_34 == 0x1B`) |
| `+0x34` | `0x56C65C` | `uint8_t` | Verteidiger-Typ (`0x1B` = Anti-Charge/Speerwall gegen `att->field_33 & 0x01`) |
| `+0x39` | `0x56C661` | `uint8_t` | Sonder-Flags (`& 0x01` = kann keinen Nahkampf starten; `& 0x02` = Ausrichtungs-Lock in `calc_melee_hit` & kein Anim-Reset) |
| `+0x45` | `0x56C66D` | `uint8_t` | Einheiten-Blickrichtung (`0..5`, genutzt in `reform_unit_after_melee`) |
| `+0x46` | `0x56C66E` | `int8_t` | Erstangriffs-/Sturm-Bonus (wird bei `D+0x00 == 0 && stance == 'A'` addiert) |
| `+0x49` | `0x56C671` | `uint16_t` | Anker-Koordinate `anchor_x` |
| `+0x4B` | `0x56C673` | `uint16_t` | Anker-Koordinate `anchor_y` |
| `+0x4D` | `0x56C675` | `uint16_t[20]` | Liste der zugehörigen `elem_id`s (`+0x4D` = `[0]`, `+0x53` = `[3]`, `+0x57` = `[5]`) |

### 5.2 `DynamicUnit` — Basis `0x005CD5D8`, Stride `0x2D` (45 Bytes)

| Offset | Abs. (Index 0) | Typ | Bedeutung |
|---|---|---|---|
| `+0x00` | `0x5CD5D8` | `int16_t` | Nahkampf-Folgerunden-/Siegeszähler (wird bei weiterem Kontakt inkrementiert; `0` = erste Runde) |
| `+0x02` | `0x5CD5DA` | `char` | Aktuelle Haltung (`'A'`,`'B'`,`'C'`,`'H'`,`'K'`,`'N'`,`'P'`,`'U'`,`'X'`) |
| `+0x04` | `0x5CD5DC` | `uint8_t` | Kampf-Status-Bits (`& 0x01` = hat gekämpft, `& 0x02` = geflohen/Moralbruch) |
| `+0x0A` | `0x5CD5E2` | `uint8_t` | Inaktiv-/Tot-Flag (`0` = Einheit aktiv auf Karte) |
| `+0x0C..0x10` | `0x5CD5E4` | `uint8_t[5]` | 5 Item-Slots (`1..99`; `51..99` für Sondergruppe `item_id == -2`) |
| `+0x11` | `0x5CD5E9` | `int16_t` | Runden-Aktions-Flags (`& 0x02` = hat diese Runde bereits im Nahkampf gekämpft) |
| `+0x15` | `0x5CD5ED` | `int16_t` | Vorherige Haltung (`'H'`-Prüfung bei `0x45939B`) |
| `+0x1B..0x24` | `0x5CD5F3` | `struct { uint8_t id; uint8_t val; }[5]` | 5 aktive Zaubereffekt-Slots (`id = effect_id - 0x84B`, `val` = Stärke/Betrag) |

### 5.3 `Element` — Basis `0x0054BCF8`, Stride `0x41` (65 Bytes)

| Offset | Abs. (Index 0) | Typ | Bedeutung |
|---|---|---|---|
| `+0x01` | `0x54BCF9` | `uint8_t` | Besitzer-`uid` (Index in `StaticUnit`/`DynamicUnit`) |
| `+0x02` | `0x54BCFA` | `uint8_t` | Blickrichtung (`0..5`) |
| `+0x04` | `0x54BCFC` | `uint8_t` | Unteres Nibble (`0x0F`): Anim-Typ/Waffenklasse (`0` = idle, `1` = marsch, `2` = Nahkampf, `3` = Sekundär, `4` = Spezial, `6` = verwirrt, `9` = Bonus). Bits oben: `0x20` = Lufteinheit, `0x40` = hat Feindkontakt, `0x80` = hat in dieser Runde angegriffen |
| `+0x05` | `0x54BCFD` | `uint8_t` | Aktuelles Animations-Frame |
| `+0x0F` | `0x54BD07` | `int16_t` | Relativer X-Offset zum Einheiten-Anker |
| `+0x11` | `0x54BD09` | `int16_t` | Relativer Y-Offset zum Einheiten-Anker |
| `+0x13` | `0x54BD0B` | `int16_t` | Sub-Pixel-Offset X (1/100 px) |
| `+0x15` | `0x54BD0D` | `int16_t` | Sub-Pixel-Offset Y (1/100 px) |
| `+0x17` | `0x54BD0F` | `int16_t` | Aktuelle Lebenspunkte (`< 0` = tot) |
| `+0x1D` | `0x54BD15` | `int8_t*` | Zeiger auf Animations-Deskriptor (`[0]` = Typ, `[1]` = Frame-Anzahl) |
| `+0x25` | `0x54BD1D` | `uint32_t` | Sekundärangriffs-Flag (in `get_base_attack` geprüft) |
| `+0x31` | `0x54BD29` | `int8_t*` | Zeiger auf Sonder-Animations-Deskriptor für `'U'`-Status (`[1] + 1` = Frame-Teiler) |

---

## 6. Detaillierte Funktions-Spezifikationen & C-Pseudocode

### 6.1 `melee_core` (`0x00458B50..0x0045B75B`)

**Stack-Locals (Auszug):**
- `[ebp+0x08]` `att_uid`, `[ebp+0x0C]` `def_uid` (werden bei Swap-Blöcken vertauscht!)
- `[ebp-0x5C]` `int16_t dead_list[20]` (20 Einträge bis `[ebp-0x34]`), `[ebp-0x100]` `int16_t dead_count`
- `[ebp-0xCC]` `int16_t crit_flag[20]` (Bit `0x01` = Crit `>=25` bereits genutzt, Bit `0x02` = Drehbewegung erfolgreich)
- `[ebp-0x60]` `int16_t hit_roll_or_tmp`, `[ebp-0x64]` `int16_t rout_mask` (`1` = att, `2` = def)
- `[ebp-0x68]` `int16_t elem_tmp`, `[ebp-0x6C]` `StaticUnit *att_u`, `[ebp-0x70]` `StaticUnit *def_u`
- `[ebp-0x78]` `int16_t pushback_flags` (`1` = att, `2` = def)
- `[ebp-0x80]` `int16_t att_loss`, `[ebp-0x88]` `int16_t def_loss`
- `[ebp-0x84]` `int16_t att_contact_or_dir`, `[ebp-0x90]` `int16_t def_contact_or_dir`
- `[ebp-0x94]` `int16_t i / swap_tmp`, `[ebp-0x98]` `int16_t att_prio`, `[ebp-0xA4]` `int16_t def_prio`
- `[ebp-0xA0]` `int16_t atk_pass` (`1` = Normal, `2` = Bonus durch Effekt `0x883`/Item `0x14`, `0` = Bonus durch `U+0x0B`)
- `[ebp-0x108]` `int16_t att_elem_id` (im Verteidiger-Block: `def_elem_id`)

```c
void melee_core(int att_uid, int def_uid) {
    int16_t crit_flag[20] = {0}, dead_list[20] = {0};
    int16_t dead_count = 0, rout_mask = 0, pushback_flags = 0;
    int16_t att_loss = 0, def_loss = 0;

next_round: // 0x00458CE8 — BUG [N7]: überspringt obige Initialisierungen!
    // 1. Gültigkeitsprüfungen
    if (U[att_uid].owner == 0 && U[def_uid].owner == 1) return;
    if (U[def_uid].owner == 0 && U[att_uid].owner == 1) return;
    if ((E[U[att_uid].elem_ids[0]].flags & 0x20) != (E[U[def_uid].elem_ids[0]].flags & 0x20))
        return; // Boden vs. Luft nicht im Nahkampf
    if (D[att_uid].action_flags & 0x02) return; // bereits gekämpft

    g_engine_flags |= 0x10;
    srand(GetTickCount());
    redraw_unit(1, att_uid);
    redraw_unit(1, def_uid);

    // 2. Multiplayer-Synchronisation (Pakete 0x21 / 0x32) & Reset Anim-Nibble (!= 4)
    mp_sync_melee_start(&att_uid, &def_uid);

    // 3. Flucht-Sonderfall ('X'): sofortige Gelegenheits-Kills an Nachbarn, dann Abbruch
    int routed_entry = 0;
    if (D[att_uid].stance == 'X') { remove_adjacent_on_rout(att_uid, def_uid); routed_entry++; }
    if (D[def_uid].stance == 'X') { remove_adjacent_on_rout(def_uid, att_uid); routed_entry++; }
    if (routed_entry) goto finalize;

    // 4. Verteidiger-'H'-Sonderreaktion
    if (D[def_uid].streak == 0 && U[def_uid].f24 && U[def_uid].f25 &&
        D[def_uid].stance == 'H' && D[def_uid].prev_stance == 'H') {
        handle_hold_reaction(def_uid, att_uid);
    }

    // 5. Kampfschreie (Sound-Slots 2 und 3) & Vorbereitung
    prep_elem(att_uid, U[att_uid].elem_ids[0], 1);
    prep_elem(def_uid, U[def_uid].elem_ids[0], 1);
    play_unit_sound(2, att_uid);
    play_unit_sound(3, def_uid);

    // 6. Initiative / Erstschlags-Priorität
    int16_t att_prio = calc_prio(att_uid); // (init + (stance=='A'||'H')) ? 2 : (stance=='P' ? 1 : 0); if ('B') -= 20;
    int16_t def_prio = calc_prio(def_uid);

    // [M1] Block 1 (0x0045968E): Im Original sind att<->def und att_prio<->def_prio No-Op-Swaps!
    if (att_prio < def_prio) {
        SWAP(att_uid, def_uid);
        SWAP(att_prio, def_prio);
    }

    // 7. Erstschlags-Schleife (Angreifer, sofern att_prio >= 0)
    if (att_prio >= 0) {
        for (int i = 0; i < U[att_uid].elem_count; i++) {
            int atk_pass = 1;
            int ae = U[att_uid].elem_ids[i];
        att_retry:
            int de = find_front_arc_target(ae, def_uid, &atk_dir); // prüft facing, dann (facing+1)%6
            if (de < 0) continue;

            E[ae].flags |= 0x80; // hat angegriffen
            int roll = calc_melee_hit(ae, de, (atk_pass ? 0 : -1), atk_dir);
            if (roll >= 20) {
                take_damage(de | 0x1000, 1);
                if (E[de].hp < 0) {
                    dead_list[dead_count++] = de;
                    def_loss++;
                }
                // Nachstoß / kritischer Treffer (>= 25) nur bei Erstschlags-Überlegenheit
                if (roll >= 25 && att_prio > def_prio && !(crit_flag[i] & 1)) {
                    if (E[de].hp < 0) {
                        dead_list[--dead_count] = 0;
                        kill_credit(att_uid, de);
                        remove_elem(de);
                    }
                    crit_flag[i] |= 1;
                    g_engine_flags |= 0x100000;
                    if (turn_elem_to_enemy(ae, def_uid, 0)) crit_flag[i] |= 2;
                    g_engine_flags &= ~0x100000;
                    goto att_retry;
                }
            }
            if ((has_spell_effect(att_uid, 0x883) || has_item(att_uid, 0x14)) && atk_pass == 1) {
                atk_pass = 2; goto att_retry;
            }
            if (atk_pass != 0 && U[att_uid].bonus_atk != 0) {
                atk_pass = 0; goto att_retry;
            }
        }
    }

    // 8. Wenn att_prio > def_prio: Tote des Verteidigers sofort entfernen (verhindert Rückschlag)
    if (att_prio > def_prio) {
        wait_one_tick();
        flush_dead_list(dead_list, &dead_count, att_uid, def_uid);
        dead_count = 0;
    }

    // 9. Gegenschlag-Schleife (Verteidiger, sofern def_prio >= 0) — analog zu (7), ohne >=25-Nachstoß
    if (def_prio >= 0) {
        for (int i = 0; i < U[def_uid].elem_count; i++) {
            int atk_pass = 1;
            int de = U[def_uid].elem_ids[i];
        def_retry:
            int ae = find_front_arc_target(de, att_uid, &atk_dir);
            if (ae < 0) continue;

            E[de].flags |= 0x80;
            int roll = calc_melee_hit(de, ae, (atk_pass ? 0 : -1), atk_dir);
            if (roll >= 20) {
                take_damage(ae | 0x1000, 1);
                if (E[ae].hp < 0) {
                    dead_list[dead_count++] = ae;
                    att_loss++;
                }
            }
            // [M2] 0x0045A38D: Original vergleicht atk_pass == 2 (toter Code!), gepatcht auf == 1
            if (atk_pass == 1 && (has_spell_effect(def_uid, 0x883) || has_item(def_uid, 0x14))) {
                atk_pass = 2; goto def_retry;
            }
            if (atk_pass != 0 && U[def_uid].bonus_atk != 0) {
                atk_pass = 0; goto def_retry;
            }
        }
    }

    // 10. Animations-Reset & Tote entfernen (setzt 0x5F09D0 = 1)
    if (g_speed_mode == 0 || g_speed_mode == 5) Sleep(1000);
    reset_anim_nibbles_if_not_locked(att_uid); // (fliegend: Nibble = 4)
    reset_anim_nibbles_if_not_locked(def_uid);
    flush_dead_list(dead_list, &dead_count, att_uid, def_uid); // BUG [N7]: dead_count nicht auf 0 gesetzt!
    g_losses_cleared = 1;
    cleanup_remaining_negative_hp(att_uid, def_uid);
    cleanup_remaining_negative_hp(def_uid, att_uid);

    // 11. Sieger/Verlierer sortieren — [M1] Blöcke 2..5 (alle 3 Variablen im Original No-Op-Swaps!)
    if (def_loss == att_loss) {
        if (att_prio == def_prio) {
            if (get_stat_12(def_uid) == get_stat_12(att_uid)) {
                if ((rand() % 10 + 1) <= 5) SWAP_ALL(att, def, prio, loss);
            } else if (get_stat_12(def_uid) > get_stat_12(att_uid)) {
                SWAP_ALL(att, def, prio, loss);
            }
        } else if (att_prio < def_prio) {
            SWAP_ALL(att, def, prio, loss);
        }
    } else if (def_loss > att_loss) {
        SWAP_ALL(att, def, prio, loss);
    }

    // 12. Moralproben (nur bei erlittenen Verlusten und lebenden Elementen auf beiden Seiten)
    if (U[att_uid].elem_count && U[def_uid].elem_count && att_loss && !morale_check(att_uid, def_uid)) {
        D[att_uid].combat_bits |= 0x02; att_prio = -1; set_stance(att_uid, 'X'); rout_mask |= 1;
    }
    if (D[att_uid].stance != 'X' && U[def_uid].elem_count && U[att_uid].elem_count &&
        def_loss && !morale_check(def_uid, att_uid)) {
        D[def_uid].combat_bits |= 0x02; def_prio = -1; set_stance(def_uid, 'X'); rout_mask |= 2;
    }

    // 13. Tie-Break & Sieger bestimmen (falls keiner flieht) — [M1] Blöcke 6..7
    if (D[att_uid].stance != 'X' && D[def_uid].stance != 'X') {
        if (def_loss < att_loss || (def_loss == att_loss && (rand() % 100 + 1) >= 50)) { // [N12] 51/49-Bias
            SWAP_ALL(att, def, prio, loss);
        }
        if (def_loss == att_loss && U[def_uid].formation == 2) {
            SWAP_ALL(att, def, prio, loss);
        }
        g_engine_flags |= 0x100000;
        if (att_prio >= 0) att_contact = reform_unit_after_melee(att_uid, def_uid, att_loss, def_loss);
        if (def_prio >= 0) def_contact = reform_unit_after_melee(def_uid, att_uid, def_loss, att_loss);
        g_engine_flags &= ~0x100000;
        // Kontakt-Nachzählung + Anim 0x15 (falls !(U.formation & 0x06))
        recount_and_face_contacts(att_uid, def_uid, &att_contact);
        recount_and_face_contacts(def_uid, att_uid, &def_contact);
    }

    // 14. Neue Haltungen ('N', 0, 'U'), Pushback/Rückzug & Verfolgung ('C')
    update_post_melee_stance(att_uid, def_uid, att_contact, &pushback_flags, 1);
    update_post_melee_stance(def_uid, att_uid, def_contact, &pushback_flags, 2);

    if (pushback_flags == 3 ||
        ((pushback_flags & 1) && D[def_uid].stance == 'N') ||
        ((pushback_flags & 2) && D[att_uid].stance == 'N')) {
        reform_unit_after_melee(att_uid, def_uid, att_loss, def_loss);
        reform_unit_after_melee(def_uid, att_uid, def_loss, att_loss);
    } else {
        if (pushback_flags & 1) { execute_retreat(att_uid); set_stance(att_uid, 0); }
        if (pushback_flags & 2) { execute_retreat(def_uid); set_stance(def_uid, 0); }
    }

finalize:
    D[att_uid].action_flags |= 0x02;
    D[def_uid].action_flags |= 0x02;
    mp_sync_melee_end(att_uid, def_uid);
    refresh_unit_ui(att_uid);
    refresh_unit_ui(def_uid);
    if (rout_mask & 1) { handle_rout(att_uid); set_stance(def_uid, 'C'); }
    if (rout_mask & 2) { handle_rout(def_uid); set_stance(att_uid, 'C'); }
    g_engine_flags &= ~0x10;

    if (g_auto_continue_melee && D[att_uid].stance == 'N' && D[def_uid].stance == 'N') {
        reset_for_next_round(att_uid);
        reset_for_next_round(def_uid);
        goto next_round; // [N7]
    }
}
```

---

### 6.2 `calc_melee_hit` (`0x0045B75B..0x0045C099`)

Berechnet den Nahkampf-Trefferwert (mit `roll_1d20()` im Normalmodus; bei negativem `def_elem` im **Preview-/Trockenmodus** ohne Facing-Lock und ohne Würfelwurf). Ein Wert `>= 20` trifft, `>= 25` triggert in `melee_core` den kritischen Nachstoß.

```c
int calc_melee_hit(int att_elem_id, int def_elem_id, int mode, int attack_dir) {
    int dry_run = 0;
    int is_front = 0, is_flank = 0, is_rear = 0;
    int att_wc = 2, def_wc = 2;

    if (def_elem_id < 0) { def_elem_id = -def_elem_id; dry_run = 1; }
    if (g_net_player >= 0 && g_net_player != g_active_player) return 0;

    Element *ae = &E[att_elem_id], *de = &E[def_elem_id];
    int att_uid = ae->owner_uid;
    if ((D[att_uid].action_flags & 0x02) || (U[att_uid].f39 & 0x01)) return 0;

    // Parent/Link-Umleitung (falls verlinkte Einheit dasselbe Anker-Element hält)
    if (is_linked_unit(att_uid) && U[U[att_uid].parent_uid].elem_ids[0] == att_elem_id)
        att_uid = U[att_uid].parent_uid;
    int def_uid = de->owner_uid;
    if (is_linked_unit(def_uid) && U[U[def_uid].parent_uid].elem_ids[0] == def_elem_id)
        def_uid = U[def_uid].parent_uid;

    StaticUnit *au = &U[att_uid], *du = &U[def_uid];
    if (au->owner == 0) return 0;
    if (du->owner == 0) return 20; // Automatik-Treffer gegen neutrale/unbemannte Objekte

    // Item 0x0B beim Verteidiger: 50% Ausweichchance (1W6 < 4 -> 0)
    if (has_item(def_uid, 0x0B) && roll_1d6() < 4) return 0;

    // Geländeflags an Angreifer- und Verteidiger-Hex (map_byte0 wird geladen, aber nie genutzt!)
    int att_terrain = ground_map[att_hy * map_w + att_hx].terrain_flags;
    int def_terrain = ground_map[def_hy * map_w + def_hx].terrain_flags;

    // Ausrichtung: Front / Flanke / Rücken
    if (du->formation & 0x02) {
        is_front = 1; // Block-/Schildwall-Formation gilt immer als Front
    } else {
        // [N1] 0x0045BAE2: add ecx, 6 -> bei def_facing==0 && attack_dir==5 entsteht -1!
        int rel = ((int)de->facing + 6 - attack_dir - 2) % 6;
        if (rel == 0 || rel == 1) is_front = 1;
        if (rel == 5 || rel == 2) is_flank = 1;
        if (rel == 4 || rel == 3) is_rear  = 1;
    }

    // Basisangriff + Nahkampf-Fertigkeit
    int score;
    if (mode == -1) {
        if (has_item(att_uid, 0x14)) { score = 10; att_wc = 2; }
        else                         { score = au->bonus_atk; att_wc = 9; }
    } else {
        score = get_base_attack(att_uid, 1, &att_wc);
    }
    get_base_attack(def_uid, 1, &def_wc);
    score += get_combat_skill(att_uid, 1);
    if (score == 0) return 0;

    // Animations-Waffenklasse in Element+0x04 schreiben (übersprungen bei dry_run, 'B' oder U+0x39 & 2)
    if (!dry_run) {
        if (D[att_uid].stance != 'B' && !(au->f39 & 0x02)) set_elem_anim_nibble(au, ae, att_wc);
        // [M3] 0x0045BCED: Original prüft au->f39 statt du->f39!
        if (D[def_uid].stance != 'B' && !(du->f39 & 0x02)) set_elem_anim_nibble(du, de, def_wc);
    }

    // Spezielle Boden-Klassen (0x09 / 0x19) am Angreifer-Hex
    if (ae->field_00 == 0x09 || ae->field_00 == 0x19) score++;

    // Rüstungsabzug (ignoriert wenn Angreifer Item 0x0C trägt)
    if (!has_item(att_uid, 0x0C)) score -= get_armor(def_uid, 1);

    // Nahkampf-Abwehr des Verteidigers (nur wenn NICHT von hinten)
    if (!is_rear) score -= du->melee_skill;

    // Reichweiten-/Größendifferenz
    score += (int)au->f31 - (int)du->f31;

    // Typ-Bonus/-Malus
    if (au->owner == 0x25) score += 2;
    // [M4] 0x0045BE82: Original hatte (!=0x24 || !=0x23) => immer +1; Fix: (du->owner != 0x24 && du->owner != 0x23)
    if (du->owner != 0x24 && du->owner != 0x23) score++;

    // Anti-Charge-Malus (Front)
    if ((au->f33 & 0x01) && du->f34 == 0x1B && is_front) score--;

    // Flanken- (+2) / Rücken- (+4) Bonus (außer bei speziellen Feldtypen 0x1F/0x20 bzw. 0x1D->0x1F/0x20)
    if (!is_blocked_flank_tile(ae->field_00, de->field_00)) {
        if (is_flank) score += 2;
        else if (is_rear) score += 4;
    }

    // Deckung/Gelände (7, 0x11, 0x12) — je -1 für Angreifer & Verteidiger
    if (att_terrain == 7 || att_terrain == 0x11 || att_terrain == 0x12) score--;
    // [M5] 0x0045BF71: Original prüft att_terrain ein zweites Mal statt def_terrain!
    if (def_terrain == 7 || def_terrain == 0x11 || def_terrain == 0x12) score--;

    // Erstrunden-Sturmangriff & zweiter Anti-Charge-Abzug
    if (D[att_uid].streak == 0) {
        if (D[att_uid].stance == 'A') score += au->charge_bonus; // signed int8!
        if ((au->f33 & 0x01) && du->f34 == 0x1B) score--;
    }

    // Keil-/Spezialformation (+4)
    if (au->formation & 0x04) score += 4;

    // Aktiver-Spieler-Modifikatoren (0x4F9CF8)
    if (g_player_mods[g_active_player] & 0x01) score -= score / 7;
    if (g_player_mods[g_active_player] & 0x02) {
        score += score / 7;
        if (score < 7) score++;
    }

    if (mode > 0) score += mode * 3;
    if (!dry_run) score += roll_1d20();
    return score;
}
```

---

### 6.3 `validate_unit_elems` (`0x0045C099..0x0045C489`)

Prüft alle Elemente einer Einheit auf korrekte Karten-Registrierung und identische Doppel-Koordinaten. Gibt die Anzahl der gefundenen Duplikate zurück.

```c
int validate_unit_elems(int uid) {
    int16_t dup_flags[20] = {0}, dup_count = 0;
    int is_air = (E[U[uid].elem_ids[0]].flags & 0x20) != 0;
    if (uid >= g_num_units) return 0;

    for (int i = 0; i < U[uid].elem_count; i++) {
        // [N2] 0x0045C19B: Liest D[i].inactive statt D[uid].inactive!
        if (D[i].inactive != 0) continue;

        int16_t eid = U[uid].elem_ids[i];
        int hx = U[uid].anchor_x + E[eid].rel_x - ((U[uid].anchor_y & 1) && (E[eid].rel_y & 1) ? 1 : 0);
        int hy = U[uid].anchor_y + E[eid].rel_y;
        int16_t idx = (int16_t)(hy * map_w + hx);

        if ((!is_air && ground_map[idx].elem_id != eid) || (is_air && air_map[idx] != eid)) {
            // [N3] 0x0045C2F7: Tote Schleife (for j = 0; j < 0; j++), entfernt dann per 0x4AF2C1
            for (int j = 0; j < 0; j++) {
                if (ground_map[idx].elem_id == eid) ground_map[idx].elem_id = 0;
                if (air_map[idx] == eid)            air_map[idx] = 0;
            }
            place_elem_on_map(eid); // 0x4AF2C1
        }
        for (int j = 0; j < U[uid].elem_count; j++) {
            if (j == i || dup_flags[i]) continue;
            int16_t other = U[uid].elem_ids[j];
            if (other == eid || (E[other].rel_x == E[eid].rel_x && E[other].rel_y == E[eid].rel_y)) {
                dup_count++;
                dup_flags[j] = 1;
            }
        }
    }
    return dup_count;
}
```

---

### 6.4 `reform_unit_after_melee` (`0x0045C489..0x0045D57F`)

Steuert Formationswechsel, Eindrehen und Vorrücken nach einer Nahkampfrunde (kein reines Rückzugs-Handling!).

```c
int16_t reform_unit_after_melee(int16_t uid, int16_t enemy_uid, int16_t my_loss, int16_t enemy_loss) {
    if (U[uid].special_multi_hex != 0) return 0;
    if (U[enemy_uid].elem_count < 1 || D[enemy_uid].stance == 'X') return 0;
    if ((U[uid].elem_count == 1 || U[uid].special_multi_hex) &&
        (U[enemy_uid].elem_count == 1 || U[enemy_uid].special_multi_hex)) return 0;
    if (U[uid].formation & 0x40) return 0;

    g_engine_flags |= 0x20000;
    g_reform_active = 1;
    int is_air = (E[U[uid].elem_ids[0]].flags & 0x20) != 0;
    int16_t contact_arr[20] = {0}, max_contacts = 0, running_max_updates = 0;
    MoveCmd cmds[20] = {0};

    // Nachbar-Feindkontakt pro Element ermitteln, Flag 0x40 setzen
    for (int i = 0; i < U[uid].elem_count; i++) {
        int16_t eid = U[uid].elem_ids[i];
        E[eid].flags &= ~0x40;
        for (int d = 0; d < 6; d++) {
            int nx = hx + hex_dx(hy, d), ny = hy + hex_dy(hy, d);
            if (nx < 0 || ny < 0 || nx >= map_w || ny >= map_h) continue;
            int16_t occ = get_hex_occupant(ny * map_w + nx, is_air);
            if (occ && (E[occ].owner_uid == enemy_uid || U[E[occ].owner_uid].owner != U[uid].owner)) {
                E[eid].flags |= 0x40;
                contact_arr[i]++;
            }
        }
        if (contact_arr[i] > max_contacts) {
            max_contacts = contact_arr[i];
            best_elem_idx = i;
            running_max_updates++; // [N4] 0x0045C951: Zählt neue Maxima statt Elemente mit Kontakt > 0!
        }
    }

    if (U[uid].special_multi_hex) { g_reform_active = 0; g_engine_flags &= ~0x20000; return 0; }

    // Kompaktformation 2 bilden (falls !(formation & 2) && (f07 & 2) && count >= 6)
    if (!(U[uid].formation & 0x02) && (U[uid].f07 & 0x02) &&
        U[uid].elem_count >= 6 && running_max_updates < U[uid].elem_count) {
        if (D[uid].stance != 'N') set_stance(uid, 'N');
        set_formation(uid, 2);
        if (U[uid].formation & 0x02) goto finish_turn_all;
        goto end_return;
    }

    // Sonder-Eindrehen / Vorrücken für Block- & Keilformationen (count >= 6)
    if ((U[uid].formation & 0x06) && U[uid].elem_count >= 6 &&
        running_max_updates < U[uid].elem_count) {
        if (my_loss == 0 && enemy_loss == 0) goto finish_turn_all;
        if (my_loss == 0 && enemy_loss != 0 && (U[uid].formation & 0x02)) goto finish_turn_all;
        if (my_loss == 0 && enemy_loss != 0 && (U[uid].formation & 0x04)) {
            if (max_contacts > 1) goto finish_turn_all;
            // Prüft 2 Drehrichtungen (dir, dir+1) vor elem[0] -> [N5] OHNE Bounds-Check!
            // Dreht bei Erfolg über 0x4A2B7D(uid, best_dir) + Redraw
            goto finish_turn_all;
        }
        if (my_loss == 1 && (E[U[uid].elem_ids[0]].rel_x || E[U[uid].elem_ids[0]].rel_y)) {
            // Prüft freies Feld in (facing+1)%6 vor elem[0] -> [N6] OHNE Bounds-Check!
            // Baut MoveCmd-Liste (elem[0] action=2, elem[3] action=4, ab 10 Elem. auch elem[5] action=4)
            exec_formation_moves(cmds, uid, 0);
            goto finish_turn_all;
        }
        if (D[uid].stance != 'N') set_stance(uid, 'N');
        uint8_t old_f = U[uid].formation;
        set_formation(uid, old_f);
        if (U[uid].formation != old_f) goto end_return;
    } else {
        U[uid].formation = 0;
        goto end_return;
    }

finish_turn_all:
    // Scratch-Grids füllen, jedes Element via find_best_facing(enemy_uid) + Anim 5 drehen, Grids leeren
    g_reform_active = 0; g_engine_flags &= ~0x20000;
    return 1;

end_return:
    g_reform_active = 0; g_engine_flags &= ~0x20000;
    return standard_wrap_after_melee(uid, enemy_uid, contact_arr); // 0x4686E6
}
```

---

### 6.5 `exec_formation_moves` (`0x0045D57F..0x0045EE48`)

```c
typedef struct {
    int16_t a;      // +0x00: dir1 (action 1/2/3) oder rel_x (action 4/5/6)
    int16_t b;      // +0x02: final_dir (2), dir2 (3) oder rel_y (4/5/6)
    int16_t c;      // +0x04: final_dir (3/4/5/6)
    int16_t action; // +0x06: 0=skip, 1=turn, 2=1-hex, 3=2-hex, 4=jump, 5=fast(20), 6=ultra(6)
} MoveCmd; // Stride 8 B, 20 Einträge = 0xA0 B
```

Ablauf:
1. Negatives `uid` aktiviert Remote-Modus (`remote = 1; uid = -uid - 1;`); sonst Synchronisation über MP-Paket `0x1C` (Send/Wait) bzw. `0x24` (Ack).
2. Setzt `g_engine_flags |= 0x200`. Bestimmt `frame_count = anim_ptr ? anim_ptr[1] : 6` (min `1`).
3. **Phase 1 (Start-Anim):** Für jedes Element mit `action > 1` (außer `formation == 0x80 && anim_nibble == 1`): Spielt einmalig Marsch-Sound (`Slot 0`), setzt Anim-Nibble `1`. Falls `anim_ptr[0] > 2` und `formation` `0` oder `1`: `frame = rand() % anim_ptr[1]` (**[N9]:** keine Prüfung auf `anim_ptr[1] == 0`!).
4. **Phase 2 (Ziel & Schritte):** Berechnet Ziel-Hex und Pixel-Delta `(dx_px, dy_px)` für `action` `2`, `3`, `4/5/6`, markiert Ziel-Hex im Dirty-Grid `0x54BCE4`. Bestimmt `steps` (`max(|dx|*10/56, |dy|*10/46)`).  
   - **Quirk `[N8]` (`0x0045DF11`):** `steps_mode` (`[ebp-0x164]`) ist funktionsweit statt schleifenlokal — `action == 5` setzt `steps = 20`, `action == 6` setzt `steps = 6` für *alle nachfolgenden* Elemente in `cmds[]`.
   - Berechnet `step_x = (dx * 100) / steps`, `step_y = (dy * 100) / steps` (1/100-px-Festkomma).
5. **Phase 3 (Karten-Umsetzung):** Wartet auf Bit `0x02` in `0x54BCE3`, setzt `0x54BCE0 |= 0x4000000`, ruft `unregister_elem(eid)` -> setzt `rel_x/y` + `subpixel_x/y` -> `place_elem_on_map(eid)`.
6. **Phase 4 (Interpolation):** Im Sofort-Modus (`g_speed_mode != 0 && != 5`) direkt Endrichtung (`action = 0`, `subpixel = 0`); sonst Subpixel-Interpolation über `steps` Ticks (bzw. 6 Ticks bei `steps_mode == 2`) mit `Sleep(0)`-Sync über `0x4F807C` und `0x4F99F8`.
7. **Phase 5 (Abschluss):** Setzt `0x5D007C = 0`, redraws falls `skip_redraw != 1`, setzt finale Blickrichtung (`Anim 5`), löscht `0x54BCE0 &= ~0x200` und ruft (außer bei `formation == 0x80`) `0x4AA58B()`.

---

### 6.6 `turn_elem_to_enemy` (`0x0045EE48..0x0045F10B`)

Wird ausschließlich aus dem kritischen Nachstoß (`>= 25`) in `melee_core` (`0x00459CC7`) aufgerufen, um das angreifende Element auf ein neues Ziel auszurichten.

```c
int turn_elem_to_enemy(int elem_id, int target_uid, int16_t *out_weight) {
    int turns_buf[7];
    g_engine_flags |= 0x80000;
    int steps = compute_turn_steps(elem_id, target_uid, turns_buf, out_weight); // 0x45F7CB
    for (int i = 0; i < steps; i++) {
        if (turns_buf[i] > 5) { // ungültige Richtung
            g_anim_done = 0;
            g_engine_flags &= ~0x80000;
            return 0;
        }
    }
    if (steps >= 1 && steps <= 3) {
        for (int i = 0; i < steps - 1; i++) exec_turn_step(elem_id, turns_buf[i]);
        uint32_t old_tick = g_anim_tick;
        start_elem_anim(5, elem_id, turns_buf[steps - 1]);
        while (g_anim_tick == old_tick && g_anim_done == 0) Sleep(0);
    }
    E[elem_id].flags &= ~0x0F;
    E[elem_id].anim_frame = 0;
    g_anim_done = 0;
    g_engine_flags &= ~0x80000;
    return steps;
}
```

---

### 6.7 `find_best_facing` (`0x0045F10B..0x0045F7CB`)

Sucht die beste Blickrichtung (`0..5`) für `elem_id`, sodass möglichst wenig angrenzende Gegner in Flanke/Rücken stehen.

- **Sonderwerte für `target_uid`:**
  - `-2` -> wird zu `-1` (beliebiger Gegner) + `(x, y)` wird auf aktuelle Position von `elem_id` überschrieben.
  - `<= -1000` -> `target_uid = -target_uid - 1000` + `(x, y)` wird auf aktuelle Position überschrieben.
- **Nachbar-Scan (`d = 0..5`):** Ruft `0x4A21C0(x, y, nx, ny, elem_id, &res)` auf. Markiert `weight[d] = 1`, falls `res_ret == 0 && res.val > 0`, der Nachbar `target_uid` / ein Gegner (`target_uid == -1`) / Haltung `'K'` ist, und nicht neutral (außer `my_owner == 2`).
- **Bewertungsgewichte pro Richtung `f = 0..5`** (nur Richtungen mit `weight[f] & 1` sind Kandidaten; kleinstes Gewicht gewinnt):
  - `(f + 1) % 6`: **`+2`** (Front-Rechts)
  - `(f + 2) % 6`, `(f + 5) % 6`: **`+4`** (Flanken)
  - `(f + 3) % 6`, `(f + 4) % 6`: **`+12`** (Rücken)
- **Nebeneffekt:** Schreibt den Besitzer der Boden-Einheit auf `best_f` (Fallback `(best_f + 1) % 6`) nach `*(int16_t*)0x004F97E8`. Rückgabe: `best_f` oder `-1`.

---

### 6.8 Die 11 Stat-, Effekt- & Item-Getter (`0x0046375D..0x0046433F`)

Alle Modifikator-Zugriffe nutzen `UnitMod` @ `0x005A6628` (Stride `0x168` = 360 B):

| Funktion & VA | Formel / Logik |
|---|---|
| **`get_morale(uid)`**<br>`0x0046375D` | `v = U.morale; if (has_item(2) && (U.f04 & 8)) v--; if (eff(0x854)) v -= 3; if (eff(0x856)) v += 3; if (eff(0x895)) v--; v -= Mod[uid].moral_pen; return max(0, v);` |
| **`get_stat_14(uid)`**<br>`0x00463841` | `v = U.stat_14; if (eff(0x856)) v += 3; if (has_item(6) && (U.f04 & 8)) v -= 2; v -= Mod[uid].moral_pen; return max(0, v);` |
| **`get_armor(uid, mode)`**<br>`0x004638ED` | `v = has_item(0x14) ? 2 : U.armor; if (eff(0x882)) v += 2; if (eff(0x84E) && mode==2) v += 2; if (eff(0x84F) && mode==1) v += 2; if (g_player_bonus[active] & 2) v += 2; if (g_player_mods[active] & 1) v -= v/5; if (g_player_mods[active] & 2) { v += v/5; if (v < 5) v++; } return v + Mod[uid].armor_mod;` |
| **`get_init(uid)`**<br>`0x00463A28` | `v = has_item(0x14) ? 4 : U.init; if (eff(0x896)) v++; if (eff(0x892)) v++; if (has_item(3)) v += 2; if (has_item(5)) v += 2; if (U.f30 & 2) v++; return v;` |
| **`get_stat_12(uid)`**<br>`0x00463B05` | `v = has_item(0x14) ? 3 : U.stat_12; if (has_item(7) && (U.f04 & 8)) v++; if (has_item(9)) v += 2; return v;` |
| **`get_base_attack(uid, mode, *wc)`**<br>`0x00463BA6` | Wenn `mode == 1`: Items `0x14`→`(10, wc=2)`, `1`→`(5, 2)`, `3`→`(8, 2)`, `5`→`(5, 2)`; sonst wenn `D.streak == 0`→`(U.atk_base, 2)`; sonst wenn `(U.f32 & 0x11) \|\| U.atk_alt \|\| E[elem0].f25`→`(U.atk_alt ? U.atk_alt : U.atk_base, 3)`; sonst `(U.atk_base, 2)`. Danach immer: `if (0x4F9C80[U.owner] & 1) v++; if (U.f30 & 2) v++; if (0x4EB1A0[active] & 1) v += 2; return v;` |
| **`get_combat_skill(uid, mode)`**<br>`0x00463E0B` | `mode==2`: `v += U.ranged_skill + Mod[g_curr_uid /* BUG [R3] */].ranged_mod;` `mode==1`: `v += U.melee_skill; if (eff(0x857)) v++; if (eff(0x892)) v++; if (eff(0x858)) v--; if (has_item(1)) v += 2; if (has_item(0x13)) v += 3; v += Mod[uid].melee_mod;` Immer: `if (has_item(0x0A) && (U.f04 & 8)) v++; return v;` |
| **`has_spell_effect(uid, eff_id)`**<br>`0x00463F96` | `eff_id == -1`: zählt Slots `i=0..4` mit `D.eff[i].id != 0`. Sonst: `target = (uint8_t)(eff_id - 0x84B)` (**[N10]**!), liefert erstes `D.eff[i].val` oder `0`. |
| **`has_item(uid, item_id)`**<br>`0x00464065` | Wenn `has_spell_effect(uid, 0x889)` aktiv: immer `0`! `1..99`: `1` falls in Slots `0..4`. `-1`: Anzahl `1..99`. `-2`: Anzahl `51..99`. `-100..-96`: liefert Slot `item_id + 100` direkt. |
| **`get_magic_cap(uid)`**<br>`0x00464217` | `if (U.magic_cap == 0) return 0; v = U.magic_cap; if ((e = eff(0x858)) != 0) v -= (256 - e); /* [N11] */ return v + Mod[uid].magic_mod;` |
| **`calc_duel_roll(att, def)`**<br>`0x004642B0` | `return 10 + (get_init(att) - get_init(def)) + (U[att].duel_stat - U[def].duel_stat) - get_armor(def, 1) + roll_1d20();` |

---

## 7. Bug-Register (Bekannt + Neu entdeckt)

### 7.1 Bereits behobene Phase-2-Bugs (aktiv in `dplayx.dll`)

| ID | VA | Original-Bytes | Beschreibung | Status |
|---|---|---|---|---|
| **`[M1]`** | 7 Blöcke in `0x004596A5..0x0045ACF7` | `89 45 08` (7×), `66 89 85 68 FF FF FF` (7×), 33-B-Swap (6×) | **20 kaputte `SWAP`-Makros** in `melee_core`: `att<->def`, `att_prio<->def_prio` und `att_loss<->def_loss` waren No-Ops (Angreifer schlug immer zuerst; Sieger/Verlierer wurden nie getauscht). | Behoben (`NahkampfSwapBugBeheben=1`) |
| **`[M2]`** | `0x0045A386` | `0F BF 85 60 FF FF FF 83 F8 02` | Verteidiger-Zusatzangriff (Effekt `0x883` / Item `0x14`) prüfte `atk_pass == 2` statt `== 1` (toter Code). | Behoben (`NahkampfModifikatorenBeheben=1`) |
| **`[M3]`** | `0x0045BCED` | `8B 45 C0` | Ausrichtungs-Lock beim Verteidiger in `calc_melee_hit` las `[ebp-0x40]` (`att_uid`) statt `[ebp-0x48]` (`def_uid`). | Behoben (`NahkampfModifikatorenBeheben=1`) |
| **`[M4]`** | `0x0045BE82` | `0F 85 11 00 00 00` | Unmögliche Bedingung `(du->owner != 0x24 \|\| du->owner != 0x23)` gab *immer* `+1` Treffer. Fix: `je 0x45BEA1` (`&&`). | Behoben (`NahkampfModifikatorenBeheben=1`) |
| **`[M5]`** | `0x0045BF71` | `83 7D BC 07 ...` (30 B) | Doppelte Prüfung auf `att_terrain` (`[ebp-0x44]`) statt `def_terrain` (`[ebp-0x4C]`). | Behoben (`NahkampfModifikatorenBeheben=1`) |
| **`[M6]`** | `0x00463414` | `0F 8F 78 00 00 00` | Off-by-one Bounds-Check (`jg` statt `jge`) für Kommandanten-Index in Moralprobe (außerhalb der 8 Bereiche). | Behoben (`NahkampfModifikatorenBeheben=1`) |
| **`[R3]`** | `0x00463E46` | `A1 04 F9 5C 00` | `get_combat_skill(uid, 2)` las globale `0x005CF904` statt Argument `[ebp+0x08]`. | Behoben (`FernkampfBugsBeheben=1`) |

### 7.2 Neu entdeckte Bugs in Phase 2A (noch **nicht** gepatcht)

| ID | Schwere | VA | Original-Bytes | Disassembly-Nachweis & Auswirkung | Fix-Vorschlag |
|---|---|---|---|---|---|
| **`[N1]`** | **Hoch** | `0x0045BAE2` | `83 C1 06` | `add ecx, 6` → `sub ecx, attack_dir` → `lea eax, [ecx-2]` → `idiv 6`. Bei **exakt `def_facing == 0 && attack_dir == 5`** (Flankenangriff von Ost auf NW-schauendes Ziel) ergibt `(0 + 6 - 5 - 2) % 6 = -1` statt `5`! Dadurch bleiben **`is_front == is_flank == is_rear == 0`**: kein **`+2` Flankenbonus**! | `83 C1 06` → `83 C1 0C` (`add ecx, 12`; 1-Byte-Patch, immer positiv für `0..5`). |
| **`[N2]`** | **Hoch** | `0x0045C19B` | `0F BF 45 B4 8D 04 80 33 C9 8A 8C C0 E2 D5 5C 00` | In `validate_unit_elems` wird `DynamicUnit[i].inactive` (Element-Schleifenindex `i`!) statt `DynamicUnit[uid].inactive` geprüft. Überspringt Elemente zufällig abhängig davon, ob die Einheiten `0..elem_count-1` tot sind. | `mov eax, [ebp+0x08]` statt `movsx eax, word ptr [ebp-0x4C]` (mit NOP-Padding). |
| **`[N3]`** | Mittel | `0x0045C2F7` | `66 C7 45 F8 00 00 E9 04 00 00 00 66 FF 45 F8 0F BF 45 F8 85 C0 0F 8D` | Tote Bereinigungsschleife `for (j = 0; j < 0; j++)` vor `place_elem_on_map` in `validate_unit_elems`. Falls das Element falsch auf einem anderen Hex registriert war, bleiben Geister-Referenzen stehen. | Durch echte Karten-Bereinigung oder `j < g_map_tile_count` (`0x5CF91C`) ersetzen. |
| **`[N4]`** | **Hoch** | `0x0045C951` | `66 FF 85 A4 FE FF FF` | In `reform_unit_after_melee` steht `contact_elem_count++` (`[ebp-0x15C]`) **innerhalb** von `if (contact_count[i] > max_contacts)` statt `if (contact_count[i] > 0)`. Dadurch zählt es nur strikt neue Maxima (max. 6, real meist `1..2`), sodass `elem_count > contact_elem_count` ab 6 Elementen **fast immer fälschlich wahr** ist und die Einheit unnötig reformiert! | Trampolin oder In-Place-Umordnung: `if (contact_count[i] > 0) contact_elem_count++;`. |
| **`[N5]`** | Mittel | `0x0045CD10` | `8B 45 FC 0F AF 05 D0 1E 5F 00 03 85 A8 FE FF FF 66 89 85 18` | In der Drehprüfung von `reform_unit_after_melee` werden `nx`/`ny` für alle 6 Nachbarn ohne Bounds-Check (`0 <= nx < map_w && 0 <= ny < map_h`) zu einem Hex-Index verrechnet → potenzieller Out-of-Bounds-Read am Kartenrand. | Bounds-Check vor `imul` und `0x4AF8A3` einfügen (analog zu `0x0045C7FD`). |
| **`[N6]`** | Mittel | `0x0045CFE8` | `8B 85 18 FF FF FF 25 FF FF 00 00 8D 04 80 8B 0D` | Vor dem Zugriff auf `ground_map[idx]` beim Vorrücken (`my_loss == 1`) in `reform_unit_after_melee` fehlt ebenfalls der Kartenrand-Bounds-Check. | Bounds-Check für `(nx, ny)` vor Zugriff auf `0x5B903C`. |
| **`[N7]`** | **Hoch** | `0x0045B751` | `E9 92 D5 FF FF` | Bei aktivem `0x4F9C94` (Auto-Folgerunde für zwei `'N'`-Einheiten) springt `jmp 0x458CE8` **hinter** die Initialisierung von `crit_flag[20]`, `dead_count`, `rout_mask`, `pushback_flags`, `att_loss` und `def_loss`! Verluste kumulieren über Runden, `crit_flag` bleibt gesetzt, und `dead_count` (das nach dem 2. Flush nicht zurückgesetzt wird) kann bei `>= 20` Toten einen **Stack-Buffer-Overflow** in `dead_list[20]` auslösen! | 5-Byte-Patch: `E9 92 D5 FF FF` → `E9 06 D4 FF FF` (`jmp 0x458B5C`). |
| **`[N8]`** | Niedrig | `0x0045DF11` | `83 F8 05 0F 85 09 00 00 00 66 C7 85 9C FE FF FF 01 00 0F BF` | In `exec_formation_moves` ist `steps_mode` (`[ebp-0x164]`) funktionsweit statt schleifenlokal. Ein `action == 5` oder `6` überschreibt die Schrittzahl (`20`/`6`) für alle nachfolgenden Elemente. | `steps_mode = -1` am Anfang jeder Schleifeniteration zurücksetzen. |
| **`[N9]`** | Niedrig | `0x0045D9C8` | `0F BE 49 01 99 F7 F9` | `idiv ecx` teilt durch `anim_ptr[1]` ohne Null-Prüfung (anders als `0x0045D800`). Defekte Anim-Daten können Division-by-Zero auslösen. | Vor `idiv` auf `ecx == 0` prüfen und ggf. `frame = 0` setzen. |
| **`[N10]`** | Niedrig | `0x00463FF6` | `81 6D 0C 4B 08 00 00` | `has_spell_effect(uid, 0x84B)` subtrahiert `0x84B` → `target == 0`, was mit **leeren Effect-Slots (`id == 0`)** übereinstimmt (liefert dann deren `val` statt `0`). | Vor der Schleife `if (effect_id == 0x84B) return 0;` (bzw. `target == 0`). |
| **`[N11]`** | Niedrig | `0x0046427F` | `33 C0 B9 00 01 00 00 2B 4D F8 2B C1 F7 D8 29 45` | `get_magic_cap` interpretiert das `uint8_t`-Betragsfeld von Effekt `0x858` über `v -= (256 - e)` immer als negativen Zwei-Komplement-Wert. Bei positivem `e` (z. B. `1..127`) würde `v` um bis zu `255` reduziert statt erhöht. | Als `int8_t` behandeln: `v += (int8_t)e;`. |
| **`[N12]`** | Info | `0x0045ABFB` | `83 F8 32 0F 8C 65 00 00 00` | Tie-Break nutzt `1 + rand() % 100 >= 50` (**51 %** Swap-Chance statt 50 %; bei `> 50` exakt 50/50). | `cmp eax, 0x33` (`>= 51`) bzw. `> 50`. |

---

## 8. Zusammenfassung der neuen Erkenntnisse gegenüber dem bisherigen Stand

1. **Würfelsystem korrigiert:** `0x004237B0` ist **`1W20`** (kein `3W6`), `0x00423755` ist **`1W6`** — beide nutzen den rotierenden Seed `0x005F9648`.
2. **Vollständige Haltungs-Tabelle (`'A'`,`'B'`,`'C'`,`'H'`,`'K'`,`'N'`,`'P'`,`'U'`,`'X'`):** Erstmalig inkl. `'C'` (Verfolgung), `'K'` (Stationär/Engaged) und `'U'` (Kontrollverlust für Klasse `0x13`) exakt belegt.
3. **Echte Funktion der Bereiche 3, 4, 5, 6 präzisiert:**
   - `0x0045C099` ist `validate_unit_elems` (Integritätsprüfung/Duplikat-Zähler, mit 2 echten Bugs `[N2]`/`[N3]`).
   - `0x0045C489` ist `reform_unit_after_melee` (Formationswechsel/Eindrehen/Nachrücken nach Nahkampf, mit `[N4]`/`[N5]`/`[N6]`).
   - `0x0045D57F` ist `exec_formation_moves` (Bewegungs-Koordinator mit 6 Action-Typen, `56×46`-Hex-Pixelprojektion & MP-Paketen `0x1C`/`0x24`).
   - `0x0045EE48` ist `turn_elem_to_enemy` (Helfer des kritischen `>=25`-Nachstoßes in `melee_core` @ `0x00459CC7`).
4. **Drei besonders lohnende Patch-Kandidaten außerhalb von `[M1..M6]`/`[R3]`:**
   - **`[N1]`** (`0x0045BAE2`, 1 Byte `06 -> 0C`) — behebt fehlenden `+2`-Flankenbonus bei `def_facing == 0, attack_dir == 5`.
   - **`[N7]`** (`0x0045B751`, 4 Bytes `jmp 0x458B5C`) — verhindert kumulierende Verluste, blockierte Crits und möglichen Stack-Buffer-Overflow in Auto-Folgerunden.
   - **`[N4]`** (`0x0045C951`) — behebt dauerhaft fehlerhaftes Reformieren von Einheiten mit `>= 6` Elementen.
   - Zusätzlich **`[N2]`** (`0x0045C19B`) — falscher `DynamicUnit`-Index in `validate_unit_elems`.
