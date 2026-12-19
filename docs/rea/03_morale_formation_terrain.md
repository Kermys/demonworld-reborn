# Demonworld 1 (v1.31) — Full-REA 03: Moral-, Formations- & Gelände-/Bewegungs-System

> **Ziel-Binary:** `dw1.exe` (PE32 i386, ImageBase `0x00400000`, `.text` VMA `0x00401000`, File-Offset `0x00000400`)  
> **Abgedeckte Bereiche:** **12 Kernfunktionen** (**~21.1 KB** Maschinencode) + **5 extrahierte `.data`-Tabellen** (`Horde`, `Keil`, `Karree T0..T3`, `g_terrain_cost[15][26]`, Terrain-Namen `0x00..0x19`)  
> **Calling Convention:** Durchgängig `__cdecl` (Standard-MSVC-Prolog `push ebp; mov ebp, esp; sub esp, ...; push ebx/esi/edi`).  
> **Würfel & Zufall:** `roll_1d6()` @ `0x00423755` (`1..6`, Seed `0x005F9648`), `roll_1d20()` @ `0x004237B0` (`1..20`, Seed `0x005F9648`), CRT `rand()` @ `0x004CAE50` / `srand(GetTickCount())` @ `0x004CAE30`.  
> **Namenskonvention:** Einheitlich mit `02a_melee_combat.md`, `02b_ranged_artillery_los.md` und `02c_magic_spells_items.md` (`StaticUnit`, `DynamicUnit`, `Element`, `UnitMod`, `GroundTile`).

---

## 1. Übersicht der abgedeckten Funktionen & Blöcke

| # | VA-Bereich | Größe | Rekonstruierter Name | Signatur (`__cdecl`) | System |
|---|---|---|---|---|---|
| 1 | `0x004630C1..0x00463512` | 1.105 B (`0x451`) | `morale_check` | `int morale_check(int uid, int other_uid)` | Moral |
| 2 | `0x00463512..0x0046375D` | 587 B (`0x24B`) | `discipline_check` | `int discipline_check(int uid, int other_uid)` | Moral / Disziplin |
| 3 | `0x00469FC9..0x0046A2CB` | 770 B (`0x302`) | `calc_cohesion_bonus` | `int calc_cohesion_bonus(int uid)` | Moral / Zusammenhalt |
| 4 | `0x00408026..0x00408748` | 1.826 B (`0x722`) | `rout_unit` | `void rout_unit(int16_t uid)` | Flucht / Kartenrand |
| 5 | `0x00408748..0x004088D7` | 399 B (`0x18F`) | `calc_dominant_facing` | `int calc_dominant_facing(int uid)` | Fluchtrichtung |
| 6 | `0x004A4946..0x004A5054` | 1.806 B (`0x70E`) | `turn_update_unit` | `void turn_update_unit(int16_t uid)` | Rundenbeginn / AP |
| 7 | `0x004A5053..0x004A543F` | 1.004 B (`0x3EC`) | `check_hex_hazard_damage` | `int check_hex_hazard_damage(int uid)` | Gelände-Gefahren |
| 8 | `0x004A543F..0x004A5C39` | 2.042 B (`0x7FA`) | `check_turn_start_stance` | `char check_turn_start_stance(int uid)` | Rally / Kontrolle |
| 9 | `0x004A5C39..0x004A5E31` | 504 B (`0x1F8`) | `restore_formation_after_rally` | `int restore_formation_after_rally(int uid)` | Formation / Rally |
| 10 | `0x004A5E31..0x004A7818` | 6.631 B (`0x19E7`) | `change_formation` | `int change_formation(int uid, int form_type)` | Formation |
| 11 | `0x004B1480..0x004B15C9` | 329 B (`0x149`) | `consume_formation_change_ap` | `void consume_formation_change_ap(int uid)` | Formations-Kosten |
| 12 | `0x0049F655..0x0049FEB0` | 2.139 B (`0x85B`) | `calc_step_move_cost` | `int calc_step_move_cost(int to_hex, int from_hex, int uid, int elem_id)` | Gelände / Bewegung |
| 13 | `0x00425FA8..0x00426141` | 409 B (`0x199`) | `is_hex_passable` | `int is_hex_passable(int hex_idx)` | Gelände-Passierbarkeit |
| 14 | `0x004AFABE..0x004AFD10` | 594 B (`0x252`) | `get_hex_struct` / `damage_hex_struct` / `remove_hex_struct` | Objekt-Typ-`5`-Kette | Brücken / Strukturen |

*Zusätzlich querschnittlich geprüft:* `0x004686E6` (`standard_wrap_after_melee`), `0x0049E240` (`pathfind_reachable_hexes`), `0x004A8A10` (`rotate_unit`, 60°-Rotation mit Fließkomma `pi/3`), `0x00499830..0x00499F3A` (UI-Rally- & Formations-Befehle), `0x00492CB0..0x00492E2F` (Terrain-Namens-Tabelle), `0x004B1D39..0x004B3A30` (Struktur-/Brücken-Bytecode-Interpreter).

---

## 2. Erweiterte Datenstrukturen & Globale Variablen

### 2.1 Ergänzte Struct-Offsets

**`StaticUnit` (`0x0056C628`, Stride `0x75` = 117 B):**

| Offset | Abs. (Index 0) | Typ | Bedeutung |
|---|---|---|---|
| `+0x01` | `0x56C629` | `uint8_t` | Besitzer/Fraktion (`owner`; `0x4F9C80[owner]` = Fraktions-Flags) |
| `+0x02` | `0x56C62A` | `uint8_t` | Volk/Rasse (`race`: `0x0B`, `0x10`, `0x14`, `0x15`, `0x29` für Summon-Bindung) |
| `+0x03` | `0x56C62B` | `uint8_t` | Einheitenklasse (`unit_class`: `0x08` = Kommandant, `0x10`/`0x13`/`0x16`/`0x17` = Angst/Furcht-Trigger; `0x16` zerfällt sofort bei Moralbruch!) |
| `+0x04` | `0x56C62C` | `uint8_t` | Eigenschafts-Flags (`& 0x02` = `+1` Zusammenhalt/Disziplin, `& 0x08` = Item-Flag, `& 0x20` = `+1` Moralprobe bei `other == -2`) |
| `+0x06` | `0x56C62E` | `uint8_t` | Lebende Elementanzahl (`elem_count`) |
| `+0x07` | `0x56C62F` | `uint8_t` | **Erlaubte Formationen** (`allowed_forms` Bitmaske `0x01..0x80`) |
| `+0x08` | `0x56C630` | `uint8_t` | **Aktive Formation** (`active_form`: `0x00`, `0x01`, `0x02`, `0x04`, `0x08`, `0x10`, `0x20`, `0x40`, `0x64`, `0x80`) |
| `+0x0C` | `0x56C634` | `uint8_t` | Kontroll-Radius (für beschworene/abhängige Einheiten bei `'K'`) |
| `+0x0D` | `0x56C635` | `uint8_t` | Link zu übergeordneter/Kommandanten-Einheit (`0xFF` = kein Link) |
| `+0x16` | `0x56C63E` | `uint8_t` | Führungs-/Kommandanten-Bonus (`leadership`, aufaddiert in `morale_check` & `discipline_check`) |
| `+0x17` | `0x56C63F` | `uint8_t` | Basis-Bewegungspunkte (`bp`; Rundenbeginn `ap = 2 * bp`; Formationswechsel kostet `bp`) |
| `+0x1B` | `0x56C643` | `uint8_t` | Körperhöhe/Größe für Durchgangs-/Blockierungsprüfung in `calc_step_move_cost` |
| `+0x1C` | `0x56C644` | `uint8_t` | Basis-Fernkampfsalven (`base_shots`) |
| `+0x23` | `0x56C64B` | `uint8_t` | **Bewegungstyp (`move_type` `0..14`)** — Zeile in `g_terrain_cost` @ `0x004F8360` |
| `+0x2E` | `0x56C656` | `uint8_t` | Multi-Hex-/Einzelkörper-Flag (`!= 0` → keine Formationen, kein Formationswechsel-AP) |
| `+0x30` | `0x56C658` | `uint8_t` | Sonder-Flags (`& 0x02` = **furchtlos** / auto-pass Moral, kein Formationswechsel!) |
| `+0x34` | `0x56C65C` | `uint8_t` | Furcht-/Subtyp-ID (`0x1F`, `0x20` für `UnitMod+0x24` Furcht-Flags) |
| `+0x38` | `0x56C660` | `uint8_t` | Beschwörer-/Kontroll-`uid` (`0xFF` = unabhängig) |
| `+0x45` | `0x56C66D` | `uint8_t` | Einheiten-Blickrichtung (`0..5`) |
| `+0x49`/`+0x4B` | `0x56C671`/`73` | `uint16_t` | Anker-Koordinaten `(anchor_x, anchor_y)` |
| `+0x4D` | `0x56C675` | `uint16_t[20]` | Array der Element-IDs |

**`DynamicUnit` (`0x005CD5D8`, Stride `0x2D` = 45 B):**

| Offset | Abs. (Index 0) | Typ | Bedeutung |
|---|---|---|---|
| `+0x02` | `0x5CD5DA` | `char` | Haltung (`'A'`,`'B'`,`'C'`,`'F'`,`'H'`,`'K'`,`'N'`,`'P'`,`'R'`,`'T'`,`'U'`,`'X'`) |
| `+0x03` | `0x5CD5DB` | `uint8_t` | Aktuelle AP (`48` mit Item `0x14`, sonst `2 * bp + Mod+0x0C * 9`) |
| `+0x04` | `0x5CD5DC` | `uint8_t` | Status-Bits (`& 0x01` = geflohen/gehandelt, `& 0x02` = Moralbruch, `& 0x08` = Sonder-Rout/Hazard-Flucht, `& 0x80` = keine Sofort-Sammlung in `rout_unit`) |
| `+0x05` | `0x5CD5DD` | `uint8_t` | Verbleibende Fernkampfsalven |
| `+0x08` | `0x5CD5E0` | `uint8_t` | Gespeicherte Formation (`saved_form`, von `restore_formation_after_rally` genutzt) |
| `+0x09` | `0x5CD5E1` | `uint8_t` | Gespeicherte Blickrichtung (`saved_facing`, `0..5`) |
| `+0x0A` | `0x5CD5E2` | `uint8_t` | Inaktiv-/Tot-Flag (`!= 0` → übersprungen) |
| `+0x0B` | `0x5CD5E3` | `uint8_t` | **DOPPELBELEGUNG!** Speed-Trank-Überdosis-Zähler **UND** Karree-Stufe `0..3` (**Bug `[MT4]`**!) |
| `+0x11` | `0x5CD5E9` | `int16_t` | Runden-Flags (`& 0x01` = Zug beendet, `& 0x02` = Nahkampf durchgeführt) |
| `+0x15` | `0x5CD5ED` | `int16_t` | Vorherige/temporäre Haltung (nur bei `'H'` erhalten) |

**`UnitMod` (`0x005A6628`, Stride `0x168` = 360 B) — relevante Offsets:**

| Offset | Abs. (Index 0) | Typ | Bedeutung |
|---|---|---|---|
| `+0x0C` | `0x5A6634` | `int32_t` | AP-Multiplikator-Bonus (`+ val * 9` AP bei Rundenbeginn) |
| `+0x18` | `0x5A6640` | `int32_t` | Kommandanten-Führungsbonus-Modifikator (`+` auf `U[cmdr]+0x16`) |
| `+0x24` | `0x5A664C` | `uint32_t` | **Furcht-/Entsetzens-Resistenz-Flags** (`0x01`..`0x80` gegen bestimmte Gegnertypen inkl. `"Orden"` & `"Abyss"`) |

**`GroundTile` (`*(GroundTile**)0x005B903C`, Stride `10` B = `0x0A`):**

| Offset | Typ | Bedeutung |
|---|---|---|
| `+0x00` | `int8_t` | **Geländehöhe (`height`)** (signed; für Steigung `dh`, LOS & Leichen-Anhebung bis `8`) |
| `+0x01` | `uint8_t` | **Terrain-ID (`terrain_id`)** (`0x00..0x19`, siehe Abschnitt 5.1) |
| `+0x03` | `uint8_t` | Sichtbarkeits-/Auswahl-Bitmaske (gelöscht vor Pfadsuche/Flucht; `0xC0` = erreichbar) |
| `+0x06` | `int16_t` | Belegendes Boden-Element (`elem_id`; Luftschicht in `*(int16_t**)0x005D2178`) |
| `+0x08` | `int16_t` | Listenkopf für Hex-Objekte (`obj_head` -> Array `0x00572C20`, Stride `8` B) |

**Hex-Objekt-Knoten (`0x00572C20`, Stride `8` B):**

| Offset | Typ | Bedeutung |
|---|---|---|
| `+0x00` | `uint8_t` | Objekttyp (`5` = zerstörbare Struktur / Brücke / Tor / Falle) |
| `+0x04` | `int16_t` | `script_id` (Index in `0x005CBA44[]`-Bytecode-Tabelle für `0x004B1D39`) |
| `+0x06` | `int16_t` | `next`-Index (`0` = Ende) |

**Globale Variablen:**

| Adresse | Typ | Bedeutung |
|---|---|---|
| `0x004F8048` | `int32_t` | `g_unit_count` (exklusive Obergrenze für gültige `uid`: `0 <= uid < g_unit_count`) |
| `0x004F9C80` | `uint32_t[]` | Fraktions-Flags (`& 0x01` = immun gegen Moralverlust/furchtlos; `& 0x10` = Bewegungskosten `× 5/4`) |
| `0x004F9767` | `uint8_t` | Karten-/Umwelt-Flags (`& 0x02` = brennender Wald: `terrain == 2` macht Schaden `3` Layer `2`!) |
| `0x004F9CCC` | `int32_t` | Kollisions-Ausnahme-Einheit beim Pfadfinden (`Kolonne`-Sperre) |
| `0x0056C61C` | `uint8_t*` | Gefahren-/Feuer-Overlay-Karte (`> 1 && != 0xFF` = Flammenwand/Feuer-Objekt!) |
| `0x005D2178` | `int16_t*` | Luftschicht-Element-Karte (`elem_id` pro Hex) |
| `0x005EF724` | `int32_t` | Globaler Pfadsuch-`uid` (fälschlich in `calc_step_move_cost` statt Parameter `uid` gelesen → **`[MT5]`**) |
| `0x005F1ED0` / `0x5F1ED4` | `int32_t` | Kartenbreite (`map_w`) / Kartenhöhe (`map_h`) |
| `0x005F7D40` / `0x5F8798` | `uint8_t[]` | MP-Paketpuffer `0x20` (Refresh) / `0x1F` (Moral-/Flucht-Sync; **vertauscht in `rout_unit` → `[MT2]`!**) |

### 2.2 Vollständiges Haltungs-Alphabet (`DynamicUnit+0x02`)

| ASCII | Hex | Bedeutung |
|---|---|---|
| `'A'` | `0x41` | Angriff (Attack) |
| `'B'` | `0x42` | Bereit / Block (Facing-Lock im Nahkampf übersprungen) |
| `'C'` | `0x43` | Verfolgung (Chase — Sieger nach Flucht des Gegners im Nahkampf @ `0x0045B6C3`/`E9`) |
| `'F'` | `0x46` | Fernkampf-Modus (`0x00496105`/`0x0049619F`) |
| `'H'` | `0x48` | Halten / Normal (Hold / Ready) |
| `'K'` | `0x4B` | Kontrollverlust (Summon ohne lebenden Beschwörer; kehrt bei Distanz `<= f0C` zurück zu `'H'`) |
| `'N'` | `0x4E` | Nahkampf aktiv (Engaged) |
| `'P'` | `0x50` | Passiv / Parieren |
| `'R'` | `0x52` | Reaktion / Rückzugsbereit (nach bestandener Fernkampf-Moralprobe) |
| `'T'` | `0x54` | **Vom Kartenrand geflohen / Entfernt** (`rout_unit` @ `0x004085E9` & Skelett-Zerfall @ `0x004A575C`) |
| `'U'` | `0x55` | Unkontrolliert / Raserei / Verwirrt (sammelt sich über `morale_check(uid, -2)`) |
| `'X'` | `0x58` | **Flucht / Panik (Rout)** |

---

## 3. System 1: Moral-, Panik-, Flucht- & Sammel-System

### 3.1 `morale_check(int uid, int other_uid)` (`0x004630C1..0x00463512`)

> **Wichtige Korrektur gegenüber `02a_melee_combat.md` (Abschnitt 2):**  
> Der Rückgabewert von `morale_check` ist **`1` = BESTANDEN** und **`0` = FEHLGESCHLAGEN (Moralbruch)**. Die Probe ist ein **Überwürfeln** (`1W6 + mod >= get_morale(uid)`), wobei eine natürliche **`6`** und `get_morale(uid) == 0` immer automatisch bestehen.

```c
int morale_check(int uid, int other_uid) {
    // 1. Immunitäten
    if (g_owner_flags[U[uid].owner] & 0x01) return 1;  // Fraktion furchtlos
    if (U[uid].f30 & 0x02)                  return 1;  // Einheit furchtlos
    srand(GetTickCount());
    chck_effx(uid, U[uid].elem_ids[0], 4);             // Moralproben-VFX
    if (has_item(uid, 0x0E))                return 1;  // Anti-Panik-Item (z. B. Banner/Talisman)

    // 2. Basis: größter zusammenhängender Element-Cluster (Kohäsion)
    int mod = calc_cohesion_bonus(uid);

    // 3. Modus nach other_uid
    if (other_uid >= 0) {
        // Vergleich gegen Gegner (Nahkampf): eigene Stärke minus Gegnerstärke
        mod += get_stat_12(uid) - get_stat_12(other_uid);
    } else if (other_uid == -2) {
        // Sammel-/Kontrollprobe (Rally, Raserei)
        if (U[uid].f04 & 0x20) mod += 1;
    } else if (other_uid <= -90) {
        // Direkter Modifikator: other_uid = -100 + bonus (z. B. -98 => +2, -102 => -2)
        mod += other_uid + 100;
    }
    // (other_uid == -1: Fernkampf / Artillerie -> kein Zusatzmodifikator)

    // 4. Furcht- / Entsetzens-Resistenz (UnitMod[uid].fear_flags @ +0x24)
    if (other_uid >= 0 && UnitMod[uid].fear_flags != 0) {
        uint32_t ff = UnitMod[uid].fear_flags;
        if (U[other_uid].f34 == 0x20 && (ff & 0x01)) mod++;
        if (U[other_uid].f34 == 0x1F && (ff & 0x02)) mod++;
        if (U[other_uid].unit_class == 0x13 && (ff & 0x04)) mod++;
        if (U[other_uid].unit_class == 0x10 && (ff & 0x08)) mod++;
        if (U[other_uid].unit_class == 0x16 && (ff & 0x10)) mod++;
        if (strcmp(UnitName[other_uid], "Orden") && (ff & 0x20)) mod++;
        if (strcmp(UnitName[other_uid], "Abyss") && (ff & 0x40)) mod++;
        if (U[other_uid].unit_class == 0x17 && (ff & 0x80)) mod++;
    }

    // 5. Kommandanten-Aura (Link auf Einheit mit unit_class == 8)
    if (is_linked_unit(uid)) {
        int cmdr = U[uid].link;
        // [M6] BEHOBEN @ 0x00463414: Original nutzte `>` statt `>=` (cmdr <= g_unit_count)
        if (cmdr < g_unit_count && U[cmdr].unit_class == 8) {
            mod += U[cmdr].leadership + UnitMod[cmdr].leadership_mod + 1;
        }
    }

    // 6. Wurf: 1W6 (0x00423755)
    int roll = roll_1d6();
    mod += roll;
    if (roll == 6 || get_morale(uid) <= mod || get_morale(uid) == 0) {
        return 1;  // BESTANDEN
    }
    // FEHLGESCHLAGEN
    if (other_uid != -2) {
        D[uid].combat_bits |= 0x02;  // Moralbruch-Bit
    }
    return 0;
}
```

### 3.2 `discipline_check(int uid, int other_uid)` (`0x00463512..0x0046375D`)

Einziger Aufrufer: `0x004A46CD` (bei fehlgeschlagener Probe -> `set_stance(uid, 'U')` und automatischer Angriff über `0x004B191D`).

```c
int discipline_check(int uid, int other_uid) {
    if (g_owner_flags[U[uid].owner] & 0x01) return 1;
    srand(GetTickCount());
    chck_effx(uid, U[uid].elem_ids[0], 4);
    if (has_item(uid, 0x0E)) return 1;

    int mod = U[uid].elem_count;
    if (U[uid].f04 & 0x02) mod += 1;
    mod += get_stat_12(uid) - get_stat_12(other_uid);
    mod += U[uid].f31 - U[other_uid].f31;
    if      (D[uid].stance == 'A') mod += 1;
    else if (D[uid].stance == 'H') mod -= 1;
    else                           mod += 1;

    if (is_linked_unit(uid)) {
        int cmdr = U[uid].link;
        // [MT1] 0x0046369D: Derselbe Off-by-One wie [M6]! Original prüft `cmdr <= g_unit_count` (`jg`)!
        if (cmdr < g_unit_count && U[cmdr].unit_class == 8) {
            mod += U[cmdr].leadership + UnitMod[cmdr].leadership_mod; // OHNE +1
        }
    }

    int roll = roll_1d6();
    mod += roll;
    // ANOMALIE (s. Bug-Register): `>=` gegen `mod` (umgekehrt zu morale_check!)
    if (roll == 6 || get_stat_14(uid) >= mod) {
        return 1;
    }
    return 0;
}
```

### 3.3 `calc_cohesion_bonus(int uid)` (`0x00469FC9..0x0046A2CB`)

Berechnet den **Zusammenhalts-Bonus** der Einheit (in `02c` fälschlich über die Unterfunktion `0x0046A2CB` nur als `recursive_heal` bezeichnet — `0x0046A2CB` ist ein allgemeiner **Flood-Fill über verbundene Elemente mit `hp == 0`**):

```c
int calc_cohesion_bonus(int uid) {
    if (U[uid].active_form == 0x40) {  // Plänkel: zählt pauschal alle lebenden Elemente
        int b = U[uid].elem_count;
        if (U[uid].f04 & 0x02) b++;
        if (U[uid].f04 & 0x08) b++;
        return b;
    }
    int16_t saved_hp[20];
    int best = 0;
    for (int i = 0; i < U[uid].elem_count; i++)
        saved_hp[i] = E[U[uid].elem_ids[i]].hp;

    for (int i = 0; i < U[uid].elem_count; i++) {
        for (int j = 0; j < U[uid].elem_count; j++)
            E[U[uid].elem_ids[j]].hp = 0;
        flood_fill_connected(U[uid].elem_ids[i]);  // 0x0046A2CB: setzt erreichbare auf hp=1
        int cnt = 0;
        for (int j = 0; j < U[uid].elem_count; j++) {
            Element *e = &E[U[uid].elem_ids[j]];
            if (e->hp != 0) cnt++;
            // [MT8] 0x0046A1F8: Zählt f00==0x09 / 0x19 OHNE Prüfung auf e->hp != 0!
            // Addiert sie also auch bei getrennten Clustern / doppelt!
            if (e->f00 == 0x09) cnt++;
            if (e->f00 == 0x19) cnt++;
        }
        if (cnt > best) best = cnt;
    }
    for (int i = 0; i < U[uid].elem_count; i++)
        E[U[uid].elem_ids[i]].hp = saved_hp[i];
    return best;
}
```

### 3.4 Flucht-Logik: `rout_unit` (`0x00408026`) & `calc_dominant_facing` (`0x00408748`)

```c
// Flucht-Zieloffset pro Blickrichtung 0..5 (auf Stack in rout_unit):
static const int flee_dx[6] = {   0, +25, +25,   0, -25, -25 };
static const int flee_dy[6] = { -30, -25, +25, +30, +25, -25 };

void rout_unit(int16_t uid) {
    // 1. Einheitenklasse 0x16 (instabile Beschwörung/Untote?): sofortige Auflösung statt Flucht!
    if (U[uid].unit_class == 0x16) {
        while (U[uid].elem_count > 0) remove_element(U[uid].elem_ids[0]);
        return;
    }

    // 2. Erstmaliger Moralbruch (combat_bits & 2): Audio-Event + 180°-Kehrtwende
    if (D[uid].combat_bits & 0x02) {
        if (!(D[uid].combat_bits & 0x08)) {
            if (g_flags_4f9760 & 0x40) send_event(2, uid, 0, 75);
            else                       send_event(4, uid, 0, 100);
            int dir = (calc_dominant_facing(uid) + 3) % 6;  // 180° weg vom Schwerpunkt
            play_unit_anim(0, uid, dir);
        }
    } else if (!(D[uid].combat_bits & 0x80) && !(D[uid].combat_bits & 0x08)) {
        // 3. Sofort-Sammelprobe bei erneutem Rout-Aufruf ohne frischen Moralbruch
        if (morale_check(uid, -2)) {
            send_event(5, uid, 0, 100);
            D[uid].stance = 'H';
            if (g_net_mode == g_local_player) {
                g_pkt_1f[0] = 0x1F; *(int32_t*)(g_pkt_1f + 5) = uid;
                // [MT2] 0x00408273: Füllt 0x5F8798, sendet aber 0x5F7D40 (falschen Puffer)!
                send_mp_packet(0x5F7D40, 0);
            }
            restore_formation_after_rally(uid);
            return;
        }
    }

    // 4. Haltung 'X' setzen (oder Pfad-Overlay bei Flag 0x08) & Fluchtbewegung ausführen
    if (!(D[uid].combat_bits & 0x08)) set_stance(uid, 'X');
    D[uid].combat_bits |= 0x01;
    int f = U[uid].facing;
    g_target_x = U[uid].anchor_x + flee_dx[f];
    g_target_y = U[uid].anchor_y + flee_dy[f];
    pathfind_reachable_hexes(uid);          // 0x0049E240
    if (g_path_start != -1) move_unit_along_path(uid, g_path_start, g_path_end); // 0x0044465B
    D[uid].combat_bits &= ~0x08;

    // 5. Kartenrand-Prüfung -> Flucht vom Schlachtfeld ('T')
    if (D[uid].stance == 'X') {
        for (int i = 0; i < U[uid].elem_count; i++) {
            Element *e = &E[U[uid].elem_ids[i]];
            int hx = U[uid].anchor_x + e->rel_x - ((U[uid].anchor_y & 1) && (e->rel_y & 1) ? 1 : 0);
            int hy = U[uid].anchor_y + e->rel_y;
            if (hx == 0 || hx == map_w - 1 || hy == 0 || hy == map_h - 1) {
                set_stance(uid, 'T');
            }
        }
    }
    if (D[uid].stance == 'T') {
        for (int i = 0; i < U[uid].elem_count; i++) {
            uint16_t eid = U[uid].elem_ids[i];
            unregister_elem(eid);
            E[eid].hp = -1;
            E[eid].flags = (rand() & 1) ? 0xFF : 0x00;
        }
        U[uid].elem_count = 0;
        if (g_net_mode == g_local_player) {
            g_pkt_20[0] = 0x20; *(int32_t*)(g_pkt_20 + 5) = uid;
            send_mp_packet(0x5F7D40, 0);
        }
    }
    if (g_net_mode == g_local_player) {
        g_pkt_1f[0] = 0x1F; *(int32_t*)(g_pkt_1f + 5) = uid;
        // [MT2] 0x0040872C: Ebenfalls falscher Puffer 0x5F7D40 statt 0x5F8798!
        send_mp_packet(0x5F7D40, 0);
    }
}
```

### 3.5 Sammel-Wege (Rally), Kontrollverlust & Rundenwechsel

Es existieren **drei** getrennte Pfade zurück in `'H'`:

1. **Rundenstart / `check_turn_start_stance(uid)` (`0x004A543F..0x004A5C38`):**
   - `'X'` (Flucht): Falls `!(D.combat_bits & 0x03)`, wird `rout_unit(uid)` aufgerufen (Flucht wird fortgesetzt).
   - **Beschwörer-Tod (`U.summoner` @ `+0x38` tot):**
     - `race == 0x0B` (`"FEUER-ELE"`), `0x10` (`"EIS-ELE"`), `0x14` (`"BAUM-E"`), `0x15` (`"SCHRECKE"`, `"PEIND"`, `"DAI RE"` bei `size == 1`) → Haltung **`'K'`** (Kontrollverlust).
     - `race == 0x29` (`"SKELETTE"`, `"SKELETTR"`, …) → alle Elemente werden entfernt, Rückgabe **`'T'`**.
   - **Rückgewinnung von `'K'`:** `"STIER"`/`"Stier"` mit `U.f04 & 2` → `'H'`; sonst falls Kontroll-Einheit (folgt `link`) lebt und `unit_dist_euclid(uid, ctrl) <= U[orig_ctrl].f0C` → `'H'`.
   - **Sammeln aus `'U'` (Raserei/Verwirrt):** Ruft `morale_check(uid, -2)` auf → bei Erfolg `set_stance(uid, 'H')` + `restore_formation_after_rally(uid)`.
   - Nach Abschluss: Nicht-`'U'/'K'/'X'`-Einheiten drehen alle Elemente via `find_best_facing`; ohne Feindkontakt springt `'N'` zurück auf `'H'`.
2. **Automatische Flucht-Sammlung (`0x004999BD..0x00499AAA`):**
   - Setzt `D.combat_bits |= 0x02`, hebt `ap` ggf. auf `U.bp`, ruft `rout_unit(uid)`, danach `morale_check(uid, -1)`.
   - Bei Erfolg: `send_event(5, uid, 0, 100)`, `restore_formation_after_rally(uid)`, `set_stance(uid, 'H')`. Anschließend `shots = 0; ap = 0`.
3. **Kommandanten-/Verbündeten-Sammlung (`0x00499847..0x004998C7`):**
   - Ruft `0x44D2B8(cmdr_uid, target_uid)` + `morale_check(target_uid, -2)` auf; bei Erfolg `set_stance(target_uid, 'H')` + `restore_formation_after_rally(target_uid)`.
4. **Gefahren-Schaden am Hex (`check_hex_hazard_damage` @ `0x004A5053..0x004A543E`):**
   - `g_hazard_map[idx] > 1 && != 0xFF`: Löst bei Artillerie (`ranged_type` `7`/`8`) Sofortzerstörung von `elem_ids[0]` aus; sonst `D.combat_bits |= 0x0A` + `rout_unit(uid)` (außer Effekt `0x88F` Feuerschutz; **Bug `[MT7]`**). Im zweiten Pass: `beschuss(hx, hy, 2, 1)`.
   - **Brennender Wald:** Falls `(g_env_flags & 2) && tile.terrain == 2 && U.owner != 1`: `beschuss(hx, hy, 3, 2)`.

---

## 4. System 2: Formations-System

### 4.1 Alle Formations-Typen (`allowed_forms` `U+0x07` / `active_form` `U+0x08`)

Mapping 100 % verifiziert aus UI-Registrierung (`0x0048BE55..0x0048C125`), Befehls-Dispatch (`0x00499D4A..0x00499E1F`) und `change_formation` (`0x004A5E31..0x004A7818`):

| Bitmaske | UI-ID | Name (`dw1.exe`) | Geometrie / Tabelle | Kampf-/Bewegungseffekte (verifiziert) |
|---:|---:|---|---|---|
| `0x00` | — | *(Keine / Standard)* | Fällt in `0x4A6444` (`rows = 3`) | — |
| `0x01` | `0x809` | **Horde** | Tabelle `0x004F8090` (14 von 20 Slots belegt → **`[MT10]`**) | Frei beweglich |
| `0x02` | `0x806` | **Karree** | 4-Stufen-Tabelle `0x004F8180` (`6..7`, `8..10`, `11..12`, `13..19` Elem.; **Duplikat → `[MT9]`**) | **Ignoriert Flanken-/Rücken-Boni** in `calc_melee_hit`; **blockiert Pushback/Swap** in `melee_core` (`0x0045AC90`); speichert Stufe in `D+0x0B` (**`[MT4]`**!) |
| `0x04` | `0x805` | **Keil** | Tabelle `0x004F8108` (15 von 20 Slots belegt → **`[MT10]`**) | **`+4` Nahkampf-Trefferbonus** in `calc_melee_hit` (`0x0045BF..`) |
| `0x08` | — | **Reihe 1** | `rows = 1`, `cols = max(1, n)` | Breite Linie |
| `0x10` | — | **Reihe 2** | `rows = 2`, `cols = max(1, n / 2)` | Standard-Ausweichformation in `restore_formation_after_rally` |
| `0x20` | `0x80C` | **Reihe 3** | `rows = 3`, `cols = max(1, n / 3)` | Tiefe Blockformation |
| `0x40` | `0x808` | **Plänkel** | Versetzt: `rx = (i%c)*2 + ((i/c)&1), ry = (i/c)*2`, `c = max(1, n/2)` | **Ignoriert `volley_bonus`** im Fernkampf (`0x00462E97`); kein Reformieren nach Nahkampf (`0x0045C599`); **voller `elem_count`-Zusammenhalt** (`0x00469FF9`); erzwingt `move_type = 3` (`owner==1`) bzw. `7` (`owner!=1`)! |
| `0x64` (`100`) | — | *(Zufalls-Streuung)* | Zufällig in `[-3..+3, -3..+3]`, random `dir = rand()%6` (Duplikat-Schleife) | — |
| `0x80` | `0x807` | **Kolonne** | `rel_x = 0`, `rel_y = i` (1er-Schlange) | Spezialbehandlung in Pfadsuche (`0x0049E350`, `0x0049F7DB`, `0x0049F830`) und Bewegung (`0x00444894`, `0x0044541C`) |

### 4.2 Extrahierte `.data`-Formationstabellen (`rel_x, rel_y, dir` — Stride 6 B)

- **Horde (`0x01`, `0x004F8090`, 14 belegte Slots):**  
  `(0,0,0) (0,1,0) (1,1,0) (2,1,0) (2,0,0) (3,1,0) (1,2,0) (0,2,0) (2,2,0) (-1,0,0) (3,0,0) (1,0,0) (0,-1,0) (3,-1,0)` — Slots `[14..19]` sind `(0,0,0)`!
- **Keil (`0x04`, `0x004F8108`, 15 belegte Slots):**  
  `(0,0,0) (0,1,0) (1,1,0) (0,2,0) (-1,2,0) (1,2,0) (0,3,0) (1,3,0) (-1,3,0) (2,3,0) (0,4,0) (-1,4,0) (1,4,0) (-2,4,0) (2,4,0)` — Slots `[15..19]` sind `(0,0,0)`!
- **Karree (`0x02`, `0x004F8180`, 4 Stufen à `20 × 6 = 120 B`):**
  - **Stufe 0 (`6..7` Elem., `0x004F8180`):** `(0,0,5) (1,0,0) (2,1,1) (1,2,2) (0,2,3) (0,1,4) (1,1,0)`
  - **Stufe 1 (`8..10` Elem., `0x004F81F8`):** `(0,0,5) (1,0,0) (2,0,1) (3,1,2) (2,2,2) (1,2,3) (0,2,4) (0,1,5) (1,1,0) (2,1,3)`
  - **Stufe 2 (`11..12` Elem., `0x004F8270`):** `(0,0,5) (1,0,0) (2,0,0) (3,1,1) (2,2,2) (2,3,3) (1,3,4) (0,2,4) (0,1,5) (1,1,4) (2,1,3) (1,2,0)`
  - **Stufe 3 (`13..19` Elem., `0x004F82E8`):** `(0,0,4) (1,0,3) (2,0,2) (3,1,2) (3,2,2) (3,3,1) (2,4,1) (1,4,0) (0,4,0) (0,3,5) (-1,2,5) (0,1,4)` **`(1,2,0)`** `(1,1,4)` **`(1,2,2) /* DUP [MT9]! */`** `(2,2,1) (2,3,1) (1,3,5) (0,2,4)` `(0,0,0) /* Slot 19 DUP von #0 */`

### 4.3 Formationswechsel-Kosten & Ablauf (`consume_formation_change_ap` @ `0x004B1480`)

```c
void consume_formation_change_ap(int uid) {
    if (uid < 0 || uid >= g_unit_count) return;
    if (U[uid].single_body || U[uid].elem_count <= 3) return; // kleine Einheiten kostenlos!
    if (D[uid].shots > 0) D[uid].shots--;
    if (D[uid].ap <= U[uid].bp) D[uid].ap = 0;
    else                        D[uid].ap -= U[uid].bp;       // kostet 50 % der Basis-AP (1× bp)
    if (D[uid].ap <= 3 && D[uid].shots == 0) {
        D[uid].action_flags |= 0x01;                          // Zug beendet
    }
}
```

- **`change_formation(uid, form_type)` (`0x004A5E31`):** Negative Argumente kodieren Flags (`uid < 0` → `flags |= 1` Preview/No-Check; `form_type < 0` → `flags |= 2` Temp-Klon zurückgeben). Verweigert bei `U.f30 & 0x03`, `elem_count <= 1`, `single_body != 0`, oder `!flags && (!(allowed_forms & form_type) || elem_count <= 3)`. Klont die Einheit (`0x448986`), platziert die Ziel-Koordinaten, dreht per `rotate_unit(tmp, 60)` (`0x004A8A10`) auf die alte Blickrichtung (**Endlosschleifen-Gefahr bei `'N'` → `[MT3]`!**), übergibt den Move-Befehl an `exec_formation_moves` (`0x0045D57F`), speichert `active_form` / `saved_form` / `saved_facing` und überschreibt **`D[uid].f0B` mit uninitialisiertem `[ebp-0x24]` (`[MT4]`)**!
- **`restore_formation_after_rally(uid)` (`0x004A5C39`):** Dreht per `play_unit_anim(8, uid, saved_facing)` zurück, wählt `saved_form` (falls erlaubt), sonst `0x10` (Reihe 2, falls erlaubt), sonst `0x01` (Horde), und ruft `change_formation` auf.

---

## 5. System 3: Gelände-, Brücken- & Bewegungs-System

### 5.1 Offizielle Terrain-ID-Tabelle (`0x00..0x19` aus `0x00492CB0..0x00492DAA`)

| ID | Hex | Name (`dw1.exe`) | `is_hex_passable` (`0x425FA8`) | Besonderheiten (Kampf, LOS, Bewegung) |
|---:|---:|---|:---:|---|
| 0 | `0x00` | **Offen** | Ja | Standard-Ebene |
| 1 | `0x01` | **Strasse** | Ja | Günstiger für `move_type` `0` & `4` (Kosten `2`) |
| 2 | `0x02` | **Wald** | Ja | LOS-Penetrationsbudget `2` (**Bug `[RB9]`!**); brennender Wald `3` Schaden (`4F9767 & 2`) |
| 3 | `0x03` | **Felsboden** | Ja | Unpassierbar (`99`) für `move_type` `2, 6, 8, 9` |
| 4 | `0x04` | **Sand** | Ja | Unpassierbar (`99`) für `move_type` `8` |
| 5 | `0x05` | **Felder** | Ja | Passierbar für alle |
| 6 | `0x06` | **Morast** | Ja | Unpassierbar für `2, 6, 8, 9`; teuer (`5..6`) für Infanterie |
| 7 | `0x07` | **Wasser 1** | Nein | Nahkampf **`-1`** (`[M5]`); Zusatzkosten **`+3`** (`0x49FC4D`) |
| 8 | `0x08` | **Schnee** | Ja | Niedrige Kosten (`3`) |
| 9 | `0x09` | **Unterholz** | Ja | Auch Ziel-Terrain von Zauber `0x85F`; unpassierbar für `2, 6, 8, 9` |
| 10 | `0x0A` | **Felder** | Ja | Duplikat-Name zu `0x05`, aber günstiger (`3`) für `2, 3, 6, 7, 8, 9` |
| 11 | `0x0B` | *(leer / Mauer/Hindernis)* | Nein | **LOS `+8` Höhenbonus!** (`0x4B04B2`); unpassierbar für `2` |
| 12 | `0x0C` | *(leer / Steilhang)* | Nein | Unpassierbar für `6, 8, 9` |
| 13 | `0x0D` | **Unpassierbar** | Nein | Hart auf **`99`** geblockt in `0x49F9B9` (**`[MT11]`**!) |
| 14 | `0x0E` | **Eis** | Ja | Passierbar für `0, 1, 3, 4, 5, 7, 10..14` |
| 15 | `0x0F` | **Magische Wurzeln** | Nein | `move_type 14` (Wald-Spezial): Kosten **`2`**! |
| 16 | `0x10` | **Magische Wurzeln** | Nein | `move_type 14`: Kosten **`2`**! |
| 17 | `0x11` | **Wasser 2** | Nein | Blockiert wenn `elem.height <= 2`; Nahkampf **`-1`**; Zusatzkosten **`+6`** |
| 18 | `0x12` | **Wasser 3** | Nein | Blockiert wenn `elem.height <= 3`; Nahkampf **`-1`**; Zusatzkosten **`+9`** |
| 19 | `0x13` | **Wasser X** | Nein | Blockiert `elem.f00 ∈ {0x1F, 0x20}`; Zusatzkosten **`+9`** |
| 20 | `0x14` | **Schwierig** | Ja | Blockiert für **`U.owner == 0`** (`99`); Leichen setzen Nicht-Wasser auf `0x14` (`0x4A16E3`)! |
| 21 | `0x15` | **Offen** | Nein | Zweites Offen-Tile |
| 22 | `0x16` | **Unpassierbar** | Nein | `99` für alle außer `11, 12, 13` |
| 23 | `0x17` | *(leer)* | Nein | `3` für `0, 3, 4, 7, 12`; `7` für `11`; `1` für `13`; sonst `99` |
| 24 | `0x18` | *(leer)* | Nein | wie `0x17` |
| 25 | `0x19` | **Verbrannt** | Ja | Teurer (`4..6`) für `0..9, 14` |

*(Hinweis: **Brücken** sind **keine** eigene Terrain-ID, sondern Hex-Objekte des Typs `5` in `0x00572C20` über einem `GroundTile`! Bei Zerstörung über `damage_hex_struct` (`0x004AFB4A`) wird der Bytecode in `0x005CBA44[script_id]` via `0x004B1D39` ausgeführt; Opcode @ `0x004B3440..0x004B34DF` spielt Explosion `0x46C..0x475` ab und entfernt das darauf stehende Element sofort per `remove_element(tile->elem_id)` (`0x004A05D6`).)*

### 5.2 Vollständige Bewegungskosten-Matrix `g_terrain_cost[15][26]` (`0x004F8360`, Stride `256` B)

*Werte = Basis-AP-Kosten vor Wasser-Zuschlag (`+3/+6/+9`), Gefahr (`+3`), Steigung (`dh`) und Fraktions-Multiplikator (`× 5/4`). `99` = unpassierbar.*

| MT | Profil (abgeleitet) | `00` | `01` | `02` | `03` | `04` | `05` | `06` | `07` | `08` | `09` | `0A` | `0B` | `0C` | `0D` | `0E` | `0F` | `10` | `11` | `12` | `13` | `14` | `15` | `16` | `17` | `18` | `19` |
|---:|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| **0** | Infanterie (Straße=2) | 3 | **2** | 4 | 4 | 4 | 4 | 6 | 6 | 3 | 4 | 4 | 5 | 7 | 99 | 4 | 4 | 4 | 6 | 6 | 6 | 9 | 3 | 99 | 3 | 3 | 4 |
| **1** | Wasser-nah / Schwer | 3 | 3 | 4 | 4 | 4 | 4 | 6 | **4** | 3 | 4 | 4 | 5 | 7 | 99 | 4 | 4 | 4 | **4** | **4** | **4** | 9 | 3 | 99 | 99 | 99 | 4 |
| **2** | Kavallerie (schwer) | 3 | 3 | 99 | 99 | 4 | 3 | 99 | 99 | 3 | 99 | 3 | 99 | 6 | 99 | 99 | 4 | 4 | 99 | 99 | 99 | 99 | 3 | 99 | 99 | 99 | 6 |
| **3** | Leichte Inf. / Plänkel P1 | 3 | 3 | 3 | 3 | 3 | 3 | 5 | 6 | 3 | 3 | 3 | 5 | 7 | 99 | 3 | 3 | 3 | 6 | 6 | 6 | 6 | 3 | 99 | 3 | 3 | 3 |
| **4** | Infanterie (Verbrannt=5) | 3 | **2** | 4 | 4 | 4 | 4 | 6 | 6 | 3 | 4 | 4 | 5 | 7 | 99 | 4 | 4 | 4 | 6 | 6 | 6 | 9 | 3 | 99 | 3 | 3 | 5 |
| **5** | Wasser-nah (Verbrannt=5) | 3 | 3 | 4 | 4 | 4 | 4 | 6 | **4** | 3 | 4 | 4 | 5 | 7 | 99 | 4 | 4 | 4 | **4** | **4** | **4** | 9 | 3 | 99 | 99 | 99 | 5 |
| **6** | Kavallerie (Pass `0x0B`=6) | 3 | 3 | 99 | 99 | 4 | 3 | 99 | 99 | 3 | 99 | 3 | 6 | 99 | 99 | 99 | 4 | 4 | 99 | 99 | 99 | 99 | 3 | 99 | 99 | 99 | 6 |
| **7** | Plänkel ≠P1 (Verbrannt=4) | 3 | 3 | 3 | 3 | 3 | 3 | 5 | 6 | 3 | 3 | 3 | 5 | 7 | 99 | 3 | 3 | 3 | 6 | 6 | 6 | 6 | 3 | 99 | 3 | 3 | 4 |
| **8** | Artillerie / Belagerung | 3 | 3 | 99 | 99 | 99 | 3 | 99 | 99 | 3 | 99 | 3 | 9 | 99 | 99 | 99 | 4 | 4 | 99 | 99 | 99 | 99 | 3 | 99 | 99 | 99 | 6 |
| **9** | Streitwagen / l. Art. | 3 | 3 | 99 | 99 | 3 | 3 | 99 | 99 | 3 | 99 | 3 | 6 | 99 | 99 | 99 | 4 | 4 | 99 | 99 | 99 | 99 | 3 | 99 | 99 | 99 | 6 |
| **10** | Amphibisch / Groß | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 5 | 99 | 3 | 3 | 3 | 3 | 3 | 3 | 6 | 3 | 99 | 99 | 99 | 3 |
| **11** | Kletterer / Monster | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 5 | **7** | 3 | 3 | 3 | 3 | 3 | 3 | 6 | 3 | **7** | **7** | **7** | 3 |
| **12** | Flieger (Sonderfall) | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 |
| **13** | Geist / Magisch | 1 | 1 | 1 | 1 | 1 | 1 | 1 | 1 | 1 | 1 | 1 | 1 | 1 | 1 | 1 | 1 | 1 | 1 | 1 | 1 | 3 | 1 | 1 | 1 | 1 | 1 |
| **14** | Waldläufer / Waldelf | 3 | 3 | **2** | 4 | 4 | 4 | 6 | 6 | 3 | 4 | 4 | 5 | 7 | 99 | 4 | **2** | **2** | 6 | 6 | 6 | 9 | 3 | 99 | 99 | 99 | 6 |

*(Die Einträge `move_type >= 15` ab `0x004F9260` sind Null-Bytes.)*

### 5.3 `calc_step_move_cost(to_hex, from_hex, uid, elem_id)` (`0x0049F655..0x0049FEB0`)

```c
int calc_step_move_cost(int to_hex, int from_hex, int uid, int elem_id) {
    if (uid == g_unit_count + 9) return 1;  // Sentinel
    StaticUnit *u = &U[uid];

    // 1. Flieger / move_type 13 (Luftschicht 0x5D2178)
    if (u->move_type == 13 || (E[u->elem_ids[0]].flags & 0x20)) {
        int air = g_air_map[to_hex];
        if (air != 0 && E[air].owner_uid != uid && E[air].owner_uid != g_special_uid) return 99;
        return 3;
    }
    if (u->move_type == 12) return 3;

    // 2. Boden-Kollision & Kolonne-Sperre
    int occ = ground_map[to_hex].elem_id;
    if (occ > 0) {
        int ou = E[occ].owner_uid;
        if (ou == g_kolonne_block_uid && U[g_kolonne_block_uid].active_form == 0x80) return 99;
        if ((g_path_uid != ou || ou != uid) && U[uid].active_form == 0x80 && !(g_engine_flags & 0x40)) return 99;
        if (ou != uid) {
            if (D[uid].stance == 'X' && U[ou].owner == u->owner) return 99;
            // [MT12] 0x0049F903: Leerer if-Block für (stance=='X' && gegnerisch)!
            if (g_path_uid != uid && g_path_uid != ou && U[ou].f1B >= u->f1B) return 99;
            if (U[ou].owner == u->owner) return 99;
        }
    }

    // 3. Harte Gelände-Sperren VOR Tabellennachschlag
    int t = ground_map[to_hex].terrain_id;
    if (t == 0x0D) return 99;                  // [MT11] überschreibt MT 11/12/13!
    if (u->owner == 0 && t == 0x14) return 99; // Schwierig gesperrt für owner 0

    // 4. Basis-Bewegungskosten aus g_terrain_cost[mt][t]
    int mt;
    if (u->active_form == 0x40) mt = (u->owner == 1) ? 3 : 7;
    // [MT5] 0x0049FA4F: Liest global g_last_pf_uid (0x5EF724) statt Parameter `uid`!
    else                        mt = U[g_last_pf_uid].move_type;
    int cost = g_terrain_cost[mt][t];

    // 5. Gefahren-Overlay (Feuer / Flammenwand)
    if (g_hazard_map[to_hex] != 0 && g_hazard_map[to_hex] != 0xFF) {
        if (!(u->owner == 2 && has_spell_effect(uid, 0x88F))) cost += 3;
    }

    // 6. Wasser-Regeln (0x07, 0x11, 0x12, 0x13)
    if (t == 0x07 || t == 0x11 || t == 0x12 || t == 0x13) {
        if (E[elem_id].height_offset <= 2 && t >= 0x11) return 99;
        if (E[elem_id].height_offset <= 3 && t >= 0x12) return 99;
        if ((E[elem_id].f00 == 0x1F || E[elem_id].f00 == 0x20) && t == 0x13) return 99;
        if      (t == 0x07) cost += 3;
        else if (t == 0x11) cost += 6;
        else                cost += 9;  // 0x12 & 0x13
    } else {
        // 7. Höhenunterschieds-Modifikatoren (dh = to.height - from.height)
        int dh = ground_map[to_hex].height - ground_map[from_hex].height;
        if (dh != 0) {
            if (E[elem_id].f00 == 0x1F || E[elem_id].f00 == 0x20) {
                if (abs(dh) > 1 && E[elem_id].height_offset >= abs(dh))
                    cost += dh;  // [MT6] Vorzeichenbehaftet: bergab SUBTRAHIERT Kosten!
                if (E[elem_id].height_offset < abs(dh))
                    cost = 99;
            } else if (E[elem_id].f00 == 0x1D) {
                cost += (abs(dh) == 1) ? 3 : 99;
            } else if (E[elem_id].f00 == 0x1C) {
                cost += (abs(dh) == 1) ? 5 : 99;
            } else {
                if      (dh ==  1) cost += 2;
                else if (dh ==  2) cost += 4;
                else if (dh == -1) cost += 0;
                else if (dh == -2) cost += 2;
                else               cost += 99; // |dh| >= 3
            }
        }
    }

    // 8. Fraktions-Bewegungsmodifikator (+25 %)
    if (g_owner_flags[u->owner] & 0x10) cost = (cost * 5) / 4;
    return cost;
}
```

### 5.4 Zusammenfassung Höhen-/Gelände-Effekte (Kampf, Sicht & Bewegung)

| Aspekt | Effekt | Quelle |
|---|---|---|
| **Bewegung (Standard)** | `dh = +1`: `+2`, `+2`: `+4`, `-1`: `+0`, `-2`: `+2`, `\|dh\| >= 3`: `+99` (blockiert) | `0x0049FE12..0x0049FE6D` |
| **Bewegung (Wasser)** | `Wasser 1`: `+3`, `Wasser 2`: `+6`, `Wasser 3/X`: `+9` (**zusätzlich** zu Tabelleneintrag!) | `0x0049FC32..0x0049FC7A` |
| **Nahkampf** | `Wasser 1/2/3` (`0x07`/`0x11`/`0x12`): `-1` Trefferwurf (Verteidiger im Original doppelt `att_terrain`, `[M5]` behoben) | `02a` @ `0x0045BF71` |
| **Sichtlinie (LOS)** | `cur_h = tile.height + enemy_h + (terrain == 0x0B ? 8 : 0)`; Wald `0x02` mit Budget `2` (`[RB9]`!) | `02b` @ `0x004B04B2` |

---

## 6. Bug-Register (Bereits behoben + Neu entdeckt)

### 6.1 Bereits behobene / dokumentierte Bugs aus Phase 2

| ID | VA | Beschreibung | Status |
|---|---|---|---|
| **`[M5]`** | `0x0045BF71` | `calc_melee_hit` prüfte `att_terrain` doppelt statt `def_terrain` (`0x07`/`0x11`/`0x12`). | Behoben (`dplayx.dll`) |
| **`[M6]`** | `0x00463414` | Off-by-one (`jg` statt `jge`) für Kommandanten-Index in `morale_check`. | Behoben (`dplayx.dll`) |
| **`[RB9]`** | `0x004B0E63` | Wald-LOS (`terrain == 0x02`) gibt bei Ablauf des Budgets `1` (frei!) statt `0` (blockiert!) zurück. | Offen (Phase 2B) |

### 6.2 Neu entdeckte Bugs in Phase 3 (`[MT1]..[MT12]`)

| ID | Schwere | VA | Original-Bytes | Disassembly-Nachweis & Auswirkung | Fix-Vorschlag |
|---|---|---|---|---|---|
| **`[MT1]`** | **Hoch** | `0x0046369D` | `0F 8F 77 00 00 00` | **Derselbe Kommandanten-Off-by-One wie `[M6]` in `discipline_check` (`0x00463512`)!** `cmp ecx, [0x4f8048]; jg 0x46371a` erlaubt `cmdr == g_unit_count` (Out-of-Bounds-Read auf `StaticUnit` & `UnitMod`). | 1-Byte-Patch: `0F 8F` → `0F 8D` (`jge 0x46371A`), analog zu `[M6]`. |
| **`[MT2]`** | **Hoch** | `0x00408261` & `0x0040871A` | `C6 05 98 87 5F 00 1F 0F BF 45 08 A3 9D 87 5F 00 6A 00 68 40 7D 5F 00 E8 0C 58 0B 00` *(je 28 B; `0x40871A` mit rel `53 53 0B 00`)* | **Falscher MP-Paketpuffer in `rout_unit` (2×)!** Schreibt Pakettyp `0x1F` und `uid` in **`0x005F8798`**, ruft aber `send_mp_packet(0x005F7D40, 0)` auf! Im Multiplayer wird das `0x1F`-Moralpaket nie korrekt gesendet (stattdessen veralteter Inhalt aus `0x5F7D40`). | Beide `push 0x5F7D40` (`0x408273`, `0x40872C`) ändern zu `push 0x5F8798` (`68 98 87 5F 00`). |
| **`[MT3]`** | **Hoch** | `0x004A6AFC..0x004A6B25` | `8B 45 D4 33 C9 8A 48 45 8B 45 E4 33 D2 8A 50 45 3B CA 0F 84 16 00 00 00 6A 3C 8B 85 64 FF FF FF 50 E8 EE 1E 00 00 83 C4 08 E9 D2` | **Endlosschleifen-Gefahr bei Formationswechsel im Nahkampf (`stance == 'N'`):** Dreht `tmp_uid` in einer `while (tmp.facing != orig.facing)`-Schleife via `rotate_unit(tmp, 60)` — **ohne** den Stuck-Check (`old_facing == new_facing -> break`), den die Parallel-Schleife @ `0x004A6907..0x004A6956` besitzt. | Analog zu `0x4A6907..0x4A6956` `old_facing` merken und bei `tmp.facing == old_facing` abbrechen. |
| **`[MT4]`** | **Kritisch** | `0x004A77EB..0x004A77F9` | `8A 45 DC 8B 4D 08 8D 0C 89 88 84 C9 E3 D5 5C 00` | **Uninitialisierter Stack-Müll überschreibt Speed-Trank-Überdosis (`D[uid]+0x0B`)!** `[ebp-0x24]` wird **ausschließlich** im Karree-Zweig (`0x4A606B..0x4A62A2`) gesetzt, am Ende von `change_formation` aber für **jede** Formation (`active_form != 0`) nach `DynamicUnit[uid].f0B` kopiert. Bei Wechsel in Horde/Keil/Reihe/Plänkel/Kolonne landet Zufalls-Stackinhalt im Überdosis-Zähler → **sofortiger Tod** mit Speed-Trank (`0x14`) beim nächsten Rundenbeginn! | Am Funktionsanfang `[ebp-0x24] = 0` setzen (oder Write bei `0x4A77EB` auf `form_type == 0x02` einschränken; dauerhafter Fix: eigenes Feld für Karree-Stufe). |
| **`[MT5]`** | **Hoch** | `0x0049FA4F..0x0049FA68` | `A1 24 F7 5E 00 8B C8 8D 04 40 8D 04 81 33 C9 8A 8C C0 4B C6 56 00 89 4D F8` | **`calc_step_move_cost` liest globale `0x005EF724` statt Argument `uid` (`[ebp+0x10]`)!** Nur 1 von 16 Aufrufern (`0x49F1AE`, über `0x49E7E9`) aktualisiert `0x5EF724`. Alle anderen 15 Aufrufer (u. a. `standard_wrap_after_melee` @ `0x469160`, Nachbarabfrage @ `0x4A22EF`, KI @ `0x454E00..0x458503`) nutzen den **`move_type` der zuletzt pfadgesuchten Einheit** statt `uid`! | `A1 24 F7 5E 00` ersetzen durch `8B 45 10 90 90` (`mov eax, [ebp+0x10]; nop; nop`). |
| **`[MT6]`** | **Mittel** | `0x0049FD3E..0x0049FD44` | `8B 45 FC 01 45 F4` | **Vorzeichenbehaftete Steigungsaddition bei `elem.f00 ∈ {0x1F, 0x20}`:** Bei `dh < -1` (bergab) wird ein negativer Wert auf `cost` addiert (`add [ebp-0x0C], eax`). Kann `cost` auf `<= 0` drücken → **kostenlose / unendliche Bewegung** beim Abstieg! | `abs(dh)` oder Clamp `if (cost < 1) cost = 1;` vor Rückgabe. |
| **`[MT7]`** | **Mittel** | `0x004A51BB..0x004A51CE` | `6A 00 68 8F 08 00 00 8B 45 08 50 E8 28 8E F7 FF 83 C4 0C E9` | **Falscher Parameter in `check_hex_hazard_damage`:** Übergibt Spell-ID `0x88F` als `elem_id` an `chck_effx(uid, elem_id, 0)` (korrekter Vergleichsaufruf direkt darunter @ `0x004A53AB` pusht `[ebp-0x04]`). | `68 8F 08 00 00` durch `FF 75 FC 90 90` (`push [ebp-0x04]`) ersetzen. |
| **`[MT8]`** | **Mittel** | `0x0046A1F8..0x0046A242` | `33 C9 8A 8C 02 F8 BC 54 00 83 F9 09` | **`calc_cohesion_bonus` zählt `e->f00 == 0x09 / 0x19` ohne Prüfung auf `e->hp != 0`!** Getrennte/abgeschnittene Elemente dieser Typen zählen in *jedem* Cluster voll mit — Doppel-/Fehlzählung zugunsten der Moral. | `if (e->hp != 0)` um beide Bonus-Prüfungen legen. |
| **`[MT9]`** | **Mittel** | `0x004F833C` (`0x4F82E8 + 14*6`) | `01 00 02 00 02 00` | **Doppelte Koordinate in Karree Stufe 3 (`13..19` Elemente):** Slot `[14]` liegt auf **`(1, 2)`** — identisch mit Slot `[12]` `(1, 2)`! Das fehlende Innenring-Hex ist **`(2, 1)`**. (Außerdem ist Slot `[19]` `(0,0)` ein Duplikat von `[0]`, im Normalfall unerreichbar bei `<=19`.) | Slot `[14]` ändern auf `02 00 01 00 02 00` (`(2, 1, dir=2)`). |
| **`[MT10]`** | **Niedrig** | `0x004F80E4` (`Horde`) / `0x004F8162` (`Keil`) | `00 00 00 00 00 00 00 00 00 00 00 00` | **Unvollständige Formationstabellen:** `Horde` (`0x01`) hat nur **14** belegte Slots (`[14..19]` sind `(0,0,0)`), `Keil` (`0x04`) nur **15** (`[15..19]` sind `(0,0,0)`). Größere Einheiten stapeln überzählige Elemente auf `(0, 0)`. | Fehlende Relativ-Offsets für Slots `[14..19]` bzw. `[15..19]` auffüllen. |
| **`[MT11]`** | **Niedrig** | `0x0049F9B9` | `83 FA 0D 0F 85 14 00 00 00 81 25 E0 BC 54 00 FF EF FF FF B8 63 00 00 00 E9` | **Hartcodiertes `if (terrain == 0x0D) return 99;` vor Tabellen-Lookup** überschreibt die expliziten Werte in `g_terrain_cost` für `move_type 11` (`7`), `12` (`3`) und `13` (`1`). | Nur blockieren, falls `g_terrain_cost[mt][0x0D] >= 99` (oder gezielt als Design belassen). |
| **`[MT12]`** | **Info** | `0x0049F903` | `3B CA 0F 84 00 00 00 00` | **Leerer `if`-Block in `calc_step_move_cost`:** Prüfung `stance == 'X' && U[ou].owner != u->owner` springt bei Gleichheit direkt weiter zu `0x49F90B` (Überbleibsel einer Sonderregel für Flucht durch Feinde). | Kosmetisch / Design-Prüfung. |

> [!NOTE]
> **Analysehinweis zu `discipline_check` (`0x0046373E`):** Im Vergleich zu `morale_check` (`get_morale <= roll+mod`) prüft `discipline_check` **`get_stat_14 >= roll+mod`**, addiert aber dennoch `+elem_count`, `+cmdr.leadership` und `+roll_1d6()` (mit `roll == 6` als Auto-Pass!). Damit erhöhen größere Einheiten und Kommandanten paradoxerweise `mod` und **erschweren** das Halten der Disziplin (während `stance == 'H'` `-1` korrekt erleichtert). Vermutlich ein Copy-Paste-Fehler aus `morale_check` ohne Vorzeichen-Umkehr — vor einem Patch unbedingt anhand realer `stat_14`-Tabellenwerte gegentesten!

---

## 7. Priorisierte Patch-Empfehlungen (für nächsten `combat_fixes.c`-Schritt)

1. **Sofort (Zero-Risk, hoher Impact):**
   - **`[MT4]`** (`0x004A77EB`): `[ebp-0x24] = 0` / Write nur bei Karree (`0x02`) — verhindert Speed-Trank-Soforttod durch Stack-Müll!
   - **`[MT5]`** (`0x0049FA4F`): 5-Byte-Patch `mov eax, [ebp+0x10]; nop; nop` — fixt 15 von 16 Aufrufern von `calc_step_move_cost`!
   - **`[MT1]`** (`0x0046369D`): 1-Byte-Patch `0F 8F -> 0F 8D` (identisch zu `[M6]`).
   - **`[MT2]`** (`0x00408273`, `0x0040872C`): je 4 Bytes `40 7D -> 98 87` (korrekter MP-Puffer `0x1F`).
   - **`[MT9]`** (`0x004F833C`): 6 Bytes Karree-Stufe-3 Slot `[14]` `(1,2) -> (2,1)`.
2. **Danach (kurz/sauber per Trampolin):**
   - **`[MT3]`** (Stuck-Check in `change_formation` bei `'N'`), **`[MT6]`** (Clamp bergab `cost >= 1`), **`[MT7]`** (`0x4A51BB` `elem_id`), **`[MT8]`** (`calc_cohesion_bonus` `hp != 0`).
