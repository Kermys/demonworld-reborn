# Demonworld 1 (v1.31) — Full-REA 02B: Fernkampf, Abwehrfeuer, Sichtlinie (LOS), Artillerie, `beschuss` & `apply_damage`

> **Ziel-Binary:** `dw1.exe` (PE32 i386, ImageBase `0x00400000`, `.text` VMA `0x00401000`, File-Offset `0x00000400`)  
> **Abgedeckte Bereiche:** **7 Kernfunktionen** (**18.358 Bytes** / `0x47B6`) + **5 vollständig analysierte Geometrie-/LOS-Helfer** (**4.414 Bytes** / `0x113E`) = **22.772 Bytes** (`0x58F4`)  
> **Calling Convention:** Durchgängig `__cdecl` (Caller räumt Stack per `add esp, N` auf; Standard-MSVC-Prolog `push ebp; mov ebp, esp; sub esp, ...; push ebx/esi/edi`).  
> **Würfel & Zufall:** `roll_1d20()` @ `0x004237B0` (liefert `1..20`, aktualisiert Seed `0x005F9648`), `roll_1d6()` @ `0x00423755` (liefert `1..6`, aktualisiert Seed `0x005F9648`), sowie CRT `rand()` @ `0x004CAE50` / `srand(GetTickCount())` @ `0x004CAE30`.

---

## 1. Übersicht der abgedeckten Funktionen

### 1.1 Kernfunktionen (Phase 2B)

| # | VA-Bereich | Größe | Funktionsname (rekonstruiert) | Signatur (`__cdecl`) | Aufrufer |
|---|---|---|---|---|---|
| 1 | `0x00461089..0x0046243F` | 5.046 B | `overwatch_ranged_volley` | `void overwatch_ranged_volley(int att_uid, int def_uid)` | 4 (`0x404227`, `0x4064C1`, `0x4593B4`, `0x4962D0`) |
| 2 | `0x0046243F..0x00462B16` | 1.751 B | `check_los_and_setup_proj` | `int16_t check_los_and_setup_proj(int16_t att_elem, int16_t def_elem, int16_t *out_dist)` | 1 (`0x461448`) |
| 3 | `0x00462B16..0x004630C1` | 1.451 B | `calc_ranged_hit` | `int16_t calc_ranged_hit(int16_t att_elem, int16_t def_elem, int16_t volley_bonus, int16_t los_height, int16_t dist)` | 2 (`0x461A60`, `0x461B66`) |
| 4 | `0x0046508F..0x00466ED2` | 7.747 B | `fire_artillery_or_scatter` | `void fire_artillery_or_scatter(int uid, int tx, int ty, int spread_or_flags)` | 9 (`0x404057`, `0x40420C`, `0x404403`, `0x404436`, `0x40648B`, `0x406558`, `0x496125`, `0x4962B1`, `0x4962F3`) |
| 5 | `0x00466ED2..0x004673A1` | 1.231 B | `cannon_penetration_cb` | `int cannon_penetration_cb(int x, int y, int prev_x, int prev_y, int hex_idx, int dmg)` | Callback via `0x4673A1` |
| 6 | `0x00467882..0x00467AAB` | 553 B | `apply_damage` | `int apply_damage(int elem_id_flags, int dmg)` | 13 |
| 7 | `0x0041DDB0..0x0041DFF3` | 579 B | `beschuss` | `int beschuss(int x, int y, int dmg, int layer)` | 23 |

### 1.2 Vollständig analysierte Geometrie- & LOS-Helfer

| # | VA-Bereich | Größe | Funktionsname (rekonstruiert) | Signatur (`__cdecl`) | Aufrufer |
|---|---|---|---|---|---|
| H1 | `0x004B04B2..0x004B0EBA` | 2.568 B | `los_raycast` | `int los_raycast(int att_uid, int att_elem, int tx, int ty, int target_spec)` | 4 (`0x4070A2`, `0x420B9C`, `0x46267E`, `0x4ADEDF`) |
| H2 | `0x004673A1..0x004676A2` | 769 B | `line_step_hex` | `void line_step_hex(int x0, int y0, int x1, int y1, LineCb cb, int param)` | `0x4667C8` u. a. |
| H3 | `0x004676A2..0x00467882` | 480 B | `compute_12way_angle` | `int32_t compute_12way_angle(int x0, int y0, int x1, int y1)` | 7× in Fernkampf/Artillerie |
| H4 | `0x0041EAB1..0x0041ECCD` | 540 B | `unit_dist_euclid` | `int unit_dist_euclid(int uid_a, int uid_b)` | `0x461220` |
| H5 | `0x0041ECCD..0x0041ED06` | 57 B | `xy_dist_euclid` | `int xy_dist_euclid(int x0, int y0, int x1, int y1)` | `0x4625F1`, `0x465B94` |

---

## 2. Externe Helfer & Referenzen

| VA | Rekonstruierte Bedeutung |
|---|---|
| `0x00408026(uid)` | Flucht-/Panik-Verarbeitung (`'X'`) nach fehlgeschlagener Moralprobe |
| `0x00414468(x, y, uid)` | Kamera-/UI-Fokus (`x=-1, y=0` für Einheit `uid`, sonst Hex `(x, y)`) |
| `0x0041DFF3(uid, elem_id, mode)` | Element/Einheit für Kampf-/Beschuss-Animation vorbereiten (`mode = 2`) |
| `0x00420E65(1, uid, elem, 0, frames, 6)` | Sonder-Animationssequenz starten (wenn `E+0x31 != NULL`) |
| `0x00422E3B(killer_uid, elem_id)` | Abschuss-/Kill-Gutschrift für `killer_uid` |
| `0x00423755()` / `0x004237B0()` | `roll_1d6()` / `roll_1d20()` (Seed `0x005F9648`) |
| `0x00453EEB(mode, uid)` | Einheit aktualisieren/neu zeichnen (`0x80000001` = Fernkampf-Start) |
| `0x004630C1(uid, other_uid)` | Moralprobe (`other_uid = -1` bei Fernkampf/Artillerie; `1` = bestanden, `0` = Flucht) |
| `0x004638ED(uid, mode)` | `get_armor(uid, mode)` (`mode = 2` = Fernkampf-Rüstung) |
| `0x00463E0B(uid, mode)` | `get_combat_skill(uid, mode)` (`mode = 2` = Fernkampf-Fertigkeit; Bug `[R3]` behoben) |
| `0x00464065(uid, item_id)` | `has_item(uid, item_id)` (Item `0x04` = panzerbrechend, `0x0F`/`0x11`/`0x12` = Rettungswurf) |
| `0x0046A48C(uid, item_id)` | Verbraucht/entfernt ausgelöstes Schutz-Item (`0x0F`, `0x11`, `0x12`) |
| `0x0046C188(x, y, type)` | Gebietseffekt/Rauch/Einschlag auf Hex `(x, y)` platzieren (`type = 5`) |
| `0x0047E083(slot, snd_id, sub, vol_l, vol_r, flag, x, y)` | Sound abspielen (Slot `2` = Abschuss, `0` = Treffer-Feedback, `3` = Artillerie-Explosion) |
| `0x004A05D6(elem_id)` | Element vom Spielfeld entfernen / töten |
| `0x004A80F5(uid)` | Liefert repräsentatives Element (`elem_id`) der Einheit `uid` |
| `0x004AF23E(val)` | Ganzzahl-Quadratwurzel (`isqrt(val)`) |
| `0x004AF8A3(hex_idx, layer)` | Liest belegendes Element auf Hex `hex_idx` (`layer = 2` = LOS-Abfrage) |
| `0x004AFABE(hex_idx)` | Prüft über Objekt-Kette `0x572C20` (Stride 8 B, Typ `5`), ob Hex zerstörbare Struktur besitzt; liefert Struktur-ID oder `0` |
| `0x004AFB4A(hex_idx, delta)` | Wendet Struktur-Schaden über `0x4B1D39` / `0x4AFC18` auf zerstörbares Hex-Objekt an |
| `0x004B0EBA(msg, 30, x, y+1)` | Zeigt Status-/Meldungs-Banner über der Einheit (`"Geschütz zerstört."`, `"Nasse Lunte"`, `"Bedienungsfehler"`) |
| `0x004B1728(uid)` | Setzt `StaticUnit[uid].f39 |= 0x02` (Fernkampfaktion verbraucht) |
| `0x004B18B1(uid, stance)` | Setzt Haltung `DynamicUnit[uid].stance` (`'C'`, `'R'`, …) |
| `0x004B1BD1(uid)` | Prüft, ob Einheit nach Moralprobe auf `'R'` (Rückzug/Reaktion) gesetzt werden darf |
| `0x004BDA89(pkt, 0)` | Multiplayer-Paket senden |
| `0x004CB240` / `0x004CB9C0` / `0x004CBC80` / `0x004CBCA0` / `0x004CBF80` | CRT `sprintf` / `memset` / `abs` / `memcpy` / `strcmp` |
| `0x006086F4` / `0x006086F8` / `0x00608888` | Win32 IAT `OutputDebugStringA` / `Sleep` / `GetTickCount` |

---

## 3. Datenstrukturen, Tabellen & Globale Variablen

### 3.1 Berührte Struct-Offsets (Ergänzung zu `02a_melee_combat.md`)

**`StaticUnit` (`0x0056C628`, Stride `0x75` = 117 B):**

| Offset | Abs. (Index 0) | Typ | Bedeutung |
|---|---|---|---|
| `+0x01` | `0x56C629` | `uint8_t` | Besitzer/Fraktion |
| `+0x05` | `0x56C62D` | `uint8_t` | Einheitengröße/Basis-Elementanzahl (`1` = Einzelelement-Einheit → `[R4]`) |
| `+0x06` | `0x56C62E` | `uint8_t` | Lebende Elementanzahl (`elem_count`) |
| `+0x08` | `0x56C630` | `uint8_t` | Aktive Formation (`0x40` = ignoriert `volley_bonus` in `calc_ranged_hit`) |
| `+0x10` | `0x56C638` | `uint8_t` | Basis-Fernkampffertigkeit (`ranged_skill`) |
| `+0x17` | `0x56C63F` | `uint8_t` | Bewegungspunkte (`bp`, wird in `overwatch_ranged_volley` von `D+0x03` abgezogen) |
| `+0x24` | `0x56C64C` | `uint8_t` | **Fernkampf-Typ (`ranged_type`)**: `0` = kein Fernkampf, `1..3` = Standard-Fernkampf, `4` = Artillerie (ohne `beschuss`! → `[RB7]`), `7` = Mörser/Katapult (Splash), `8` = Kanone (Durchschlag), `0x35` (53) = Spezial-/Magie-Projektil |
| `+0x25` | `0x56C64D` | `uint8_t` | Kurze Reichweite (`short_range`, Effektivgrenze = `* 2`) |
| `+0x26` | `0x56C64E` | `uint8_t` | Durchschlagskraft kurze Reichweite (`short_power`) |
| `+0x27` | `0x56C64F` | `uint8_t` | Mittlere Reichweite (`med_range`, Effektivgrenze = `* 2`) |
| `+0x28` | `0x56C650` | `uint8_t` | Durchschlagskraft mittlere Reichweite (`med_power`; `<= 0` → Fallback `short_power`) |
| `+0x29` | `0x56C651` | `uint8_t` | Artillerie-Schaden / maximale Reichweitenkategorie (`artillery_dmg` bzw. `long_range` in `overwatch_ranged_volley` @ `0x4611AB`) |
| `+0x2C` | `0x56C654` | `uint8_t` | Sound-Gruppen-ID (Tabellen `0x5B9BB8` Stride `0x1E`, `0x5C91D8` Stride `0x3C`) |
| `+0x2E` | `0x56C656` | `uint8_t` | Multi-Hex-/Einzelkörper-Flag (`!= 0` → HP-Sync in `apply_damage` & Einzelziel-Batching) |
| `+0x30` | `0x56C658` | `uint8_t` | Eigenschafts-Flags (`& 0x01` = erhöhte LOS-Augenhöhe `E.h + 8`, ignoriert Geländehöhe) |
| `+0x31` | `0x56C659` | `uint8_t` | Einheitenhöhe/-größe (für Kanonendurchschlag-Prüfung & `size == 1` Projektil-Typ) |
| `+0x39` | `0x56C661` | `uint8_t` | Status-Flags (`& 0x01` = darf nicht schießen/kämpfen, `& 0x02` = bereits geschossen, `& 0x04` = Flächen-Impakt `0x46C188(x, y, 5)` + Spezialprojektil) |
| `+0x45` | `0x56C66D` | `uint8_t` | Einheiten-Blickrichtung (`0..5`, Mündungs-Offset bei Artillerie) |
| `+0x49` / `+0x4B` | `0x56C671` / `0x56C673` | `uint16_t` | Anker-Koordinaten `(anchor_x, anchor_y)` |
| `+0x4D` | `0x56C675` | `uint16_t[20]` | Liste der `elem_id`s |

**`DynamicUnit` (`0x005CD5D8`, Stride `0x2D` = 45 B):**

| Offset | Typ | Bedeutung |
|---|---|---|
| `+0x02` | `char` | Aktuelle Haltung (`'C'`, `'H'`, `'N'`, `'R'`, `'X'`, …) |
| `+0x03` | `uint8_t` | Aktuelle Aktions-/Bewegungspunkte (`ap`) |

**`Element` (`0x0054BCF8`, Stride `0x41` = 65 B):**

| Offset | Typ | Bedeutung |
|---|---|---|
| `+0x00` | `uint8_t` | Sichtbarkeits-Flag (`0xFF` = blockiert keine LOS) |
| `+0x01` | `uint8_t` | Besitzer-`uid` |
| `+0x02` | `uint8_t` | Blickrichtung (`0..5`) |
| `+0x03` | `uint8_t` | Element-Höhenoffset (`height_offset`, genutzt in LOS & Fernkampf-Höhenabzug) |
| `+0x04` | `uint8_t` | Untere 4 Bit: Anim-Typ (`6` = Sonder-Cast); `& 0x20` = Flug-Einheit (`h = 12`); `& 0x80` = hat diese Runde geschossen |
| `+0x05` | `uint8_t` | Aktuelles Animations-Frame |
| `+0x0F` / `+0x11` | `int16_t` | Relativer Offset `(rel_x, rel_y)` zum Einheiten-Anker |
| `+0x17` | `int16_t` | Aktuelle HP (`< 0` = tot; `apply_damage` clampt auf `-1`) |
| `+0x21` | `void*` | Sekundär-Animationsdeskriptor (Flug-Idle `or 0x04` nach Overwatch) |
| `+0x31` | `int8_t*` | Sonder-Animationsdeskriptor (`[1]` = Frame-Anzahl) |

**`MapTile` (`*(MapTile**)0x005B903C`, Stride `10` B/Hex):**

| Offset | Typ | Bedeutung |
|---|---|---|
| `+0x00` | `int8_t` | Geländehöhe (`terrain_h`) |
| `+0x01` | `uint8_t` | Gelände-Typ (`0x02` = Wald/Sicht-Budget 2; `0x0B` = Mauer/Gebäude/Berg, `+8` Höhe in LOS) |
| `+0x03` | `uint8_t` | Nebel-/Sichtbarkeits-Flags (geschrieben in `los_raycast` Mode `-2`: `0x80 \| 0x60/0x20/0x40`; gelöscht nach Overwatch @ `0x461802`) |
| `+0x04` | `int16_t` | Deckungs-Wert (`== 2` → `-2` Treffer in `calc_ranged_hit`) |
| `+0x06` | `int16_t` | Boden-`elem_id` (`0` = leer) |
| `+0x08` | `int16_t` | Kopf der Objekt-Kette in `0x572C20` (zerstörbare Strukturen) |

**`UnitRecord` (`0x005A64E8`, Stride `0x168` = 360 B):**
- `+0x00`: Einheiten-Bezeichner (gegen `"Schnee"` / `"SCHNEE"` geprüft für Explosions-Sprite @ `0x466C26`!)
- `+0x50`: Anzeigetext/Name für Banner-Meldungen (`0x465F01`, `0x465FAF`, `0x465FE4`)
- `+0x140`: `UnitMod` (`0x005A6628`, siehe `02a_melee_combat.md`)

### 3.2 Relevante Globale Variablen

| Adresse | Typ | Bedeutung |
|---|---|---|
| `0x004F8048` | `int32_t` | `num_units` |
| `0x004F807C` | `uint32_t` | Animations-Tick-Zähler |
| `0x004F9764` | `uint32_t` | Engine-Zeichen-/LOS-Flags (Bit `0x04000000` während Overwatch gesetzt) |
| `0x004F9767` | `uint8_t` | UI-Flags (`& 0x04` unterdrückt Artillerie-Meldungsbanner) |
| `0x004F9768` | `int16_t[]` | Hex-Nachbartabelle (2 Paritäten × Stride `0x30`, identisch zu `02a_melee_combat.md`) |
| `0x004F99DC` | `int16_t` | Aktiv-Flag für Projektil-Animation (`!= 0` = warten via `Sleep(0)`) |
| `0x004F9C9C` | `int16_t` | Explosions-Wait-Flag (`= 2`, Polling bis `0`) |
| `0x004F9CA0..AC` / `0x4FA0E0` | `int16_t` | Explosions-Parameter (`type=8`, `x`, `y`, `sprite_start`, `sprite_end`) |
| `0x004F9CF8` | `uint32_t[4]` | Spieler-Modifikator (`& 0x01`: `-1/7` Treffer bzw. `-1/6` Kanone; `& 0x02`: `+1/7` min `+1` bzw. `+1/6` min `+1` Kanone) |
| `0x0054BCE0` | `uint32_t` | Engine-Statusflags (`0x10` = Nahkampf, `0x8000` = Overwatch aktiv) |
| `0x0054BCE4` | `uint8_t*` | Sichtbarkeits-/Aufdeck-Grid pro Hex (`& 0x01` = Ziel sichtbar für Fernkampf!) |
| `0x0054BCD4` | `int32_t` | Kanonenschuss: Geländehöhe am Ziel-Hex (`end_h`) |
| `0x0056C5E8` | `int32_t` | Kanonenschuss: Starthöhe (`ground_map[start].height + 1`) |
| `0x00572C0C/14/18` | `int32_t` | Reichweiten-Schwellen für Sicht-Bits `0x60`/`0x20`/`0x40` in `los_raycast(-2)` |
| `0x005B8E6C` | `int32_t` | `line_step_hex`: Gesamtzahl der Schritte (`max(|dx|,|dy|)`) |
| `0x005B9020` | `int32_t` | `line_step_hex`: aktueller Schritt (`1..total_steps`) |
| `0x005B99C0` | `ProjDesc[20]` | Projektil-Deskriptoren (Stride `10` B: `type, param=40, flag4, flag6, sprite_id`) |
| `0x005CF900` / `0x5CF910` | `int32_t` | Ziel-/Einschlag-Koordinate `(impact_x, impact_y)` |
| `0x005CF904` | `int32_t` | *(nur Referenz aus `[R3]`, in `02b` nicht mehr direkt gelesen)* |
| `0x005CF91C` | `int32_t` | Kartengröße (`map_w * map_h`) |
| `0x005D2178` | `int16_t*` | Luft-Hexkarte (Stride `2` B/Hex, `elem_id`) |
| `0x005EF6B0` | `int16_t[20]` | Kopie der `sprite_id` pro Element-Slot |
| `0x005F09CC` | `int32_t` | Kanonenschuss: `shooter_uid` |
| `0x005F09D0` | `uint32_t` | Flag, gesetzt auf `1` am Ende von `calc_ranged_hit` |
| `0x005F09EC` | `int32_t` | Netzwerk-Spielerindex (`-1` = Singleplayer) |
| `0x005F13A8` | `int16_t[20]` | Projektil-Aktiv-/Fortschrittsarray pro Element-Slot |
| `0x005F1ED0` / `0x5F1ED4` | `int32_t` | `map_w` / `map_h` |
| `0x005F1ED8` | `int32_t` | Aktiver Spielerindex |
| `0x005F20C0` | `int16_t[20][4]` | Start-/Ziel-Pixelkoordinaten `(sx, sy, tx, ty)` pro Element-Slot |
| `0x005F6530` | `int32_t[25]` | Liste getroffener Ziel-`uid`s (mit `-1` initialisiert) |

**Multiplayer-Pakete in diesem Subsystem:**
- `0x15` (`0x5F7E88`): Kamera-/Aktionsfokus `(x, y, uid)`
- `0x19` (`0x5B9028`): Element-Schaden `(elem_id_flags, dmg)` (bei `elem_id & 0x1000` nur bei tödlichem Treffer!)
- `0x20` (`0x5F7D40`): Einheiten-Status-Refresh `(uid)`
- `0x30` (`0x5F2060`): Projektil-/Explosions-Trigger (Artillerie)
- `0x34` (`0x5B9048`): Komplettes Fernkampf-Salvenpaket (`elem_count`, dann 48 B/Element)

---

## 4. Detaillierte Funktions-Spezifikationen & C-Pseudocode

### 4.1 `overwatch_ranged_volley` (`0x00461089..0x0046243F`)

Wird für Fernkampf-Reaktionen (u. a. bei Haltung `'H'` in `melee_core` @ `0x004593B4`) und reguläre Einheits-Fernkampfsalven aufgerufen.

**Stack-Locals (Auszug):**
- `[ebp-0x08]` `def_e`, `[ebp-0x0C]` `dist` (aus `check_los_and_setup_proj`), `[ebp-0x10]` `hit_roll`, `[ebp-0x14]` `saved_flags` (`0x4F9764`)
- `[ebp-0x18]` `att_e`, `[ebp-0x1C]` `remaining_shots`, `[ebp-0x20]` `shot_count`
- `[ebp-0x48]` `int16_t los_h[20]`, `[ebp-0x74]` `int16_t elem_active[20]`
- `[ebp-0x9C]` `int16_t prior_count[20]`, `[ebp-0xC8]` `int16_t slot_idx[20]`
- `[ebp-0xF4]` `int16_t att_elems[20]`, `[ebp-0x120]` `int16_t def_elems[20]`
- `[ebp-0x124]` `int16_t hit_count`, `[ebp-0x12C]` `int16_t kill_count`, `[ebp-0x130]` `int16_t volley_cnt`

```c
void overwatch_ranged_volley(int att_uid, int def_uid) {
    int16_t hit_count = 0, kill_count = 0, shot_count = 0;
    int16_t att_elems[20], def_elems[20], prior_count[20] = {0};
    int16_t slot_idx[20], los_h[20], elem_active[20] = {0};

    srand(GetTickCount());

    // 1. Artillerie / Spezialtypen (4, 5, 7, 8) benutzen diese Funktion nicht
    uint8_t rt = U[att_uid].ranged_type;
    if (rt == 4 || rt == 5 || rt == 7 || rt == 8) return;

    // 2. Grobe Reichweiten-Vorprüfung (max_range = U+0x29 || U+0x27 || U+0x25)
    int max_r = U[att_uid].long_range;
    if (!max_r) max_r = U[att_uid].med_range;
    if (!max_r) max_r = U[att_uid].short_range;
    if (unit_dist_euclid(att_uid, def_uid) > max_r * 2 + 5) return;

    // 3. Kamera, MP-Paket 0x15, Redraw (0x80000001 außerhalb Nahkampf)
    focus(att_uid);
    mp_send_0x15(-1, 0, att_uid);
    redraw_unit((g_engine_flags & 0x10) ? 1 : 0x80000001, att_uid);
    redraw_unit(1, def_uid);
    uint32_t saved_4f9764 = g_draw_flags;
    g_draw_flags |= 0x04000000;
    g_engine_flags |= 0x8000;
    if (def_uid == -1) goto cleanup_unit;

    // 4. Zielverteilung in 3 Pässen (pass = 2, 3, 4 -> max 3, 4, unbegrenzt Schützen pro Ziel-Element)
    for (int pass = 2; pass <= 4; pass++) {
        for (int i = 0; i < U[att_uid].elem_count; i++) {
            int16_t ae = U[att_uid].elem_ids[i];
            if (E[ae].flags & 0x80) continue; // schon zugewiesen
            for (int j = 0; j < U[def_uid].elem_count; j++) {
                int16_t de = U[def_uid].elem_ids[j];
                if (E[de].hp < 0) continue;
                int16_t lh = check_los_and_setup_proj(ae, de, &dist);
                los_h[shot_count] = lh;
                if (lh <= 0) continue;

                elem_active[i] = 1;
                int prior = 0;
                for (int k = 0; k < shot_count; k++)
                    if (def_elems[k] == de) prior++;

                if (prior <= pass || pass == 4) {
                    att_elems[shot_count]   = ae;
                    def_elems[shot_count]   = de;
                    prior_count[shot_count] = prior;
                    slot_idx[shot_count]    = i;
                    E[ae].flags |= 0x80;
                    shot_count++;
                    break;
                }
            }
        }
    }

    // 5. MP-Paket 0x34 senden — BUG [RB8]: prüft Schleifenvariable i statt shot_count!
    if (g_net_player == g_active_player && last_i > 0) mp_send_0x34(att_uid, elem_active);
    // Aktiv-Flags nach 0x5F13A8 kopieren; tile+0x03 auf ganzer Karte nullen
    for (int i = 0; i < U[att_uid].elem_count; i++) g_proj_active[i] = elem_active[i];
    for (int idx = 0; idx < g_map_tile_count; idx++) g_ground_map[idx].vis_flags = 0;
    g_draw_flags = saved_4f9764;
    if (shot_count > 0) {
        play_unit_sound(2, att_uid);
        if (D[att_uid].stance != 'N' && D[att_uid].stance != 'C') set_stance(att_uid, 'C');
    }

    // 6. Trefferwürfe berechnen
    if (U[def_uid].elem_count == 1 || U[def_uid].f2E != 0) {
        // Einzelelement- oder Multi-Hex-Ziel: 2er-/3er-Gruppenbildung
        for (int i = 0; i < shot_count; i++) {
            int16_t ae = att_elems[i], de = def_elems[i];
            int grp = 1;
            if (i + 1 < shot_count) { grp++; i++; }
            if (i + 2 < shot_count &&
                (get_armor(def_uid, 2) >= 2 || E[de].hp < 3 || E[de].height_offset > los_h[i - 1])) {
                grp++; i++;
            }
            int16_t roll = calc_ranged_hit(ae, de, grp - 1, los_h[i], dist);
            // BUG [RB4a]: löscht bei Fehlschlag NUR att_elems[i] (letztes Element der Gruppe)!
            // Die 1..2 früheren Gruppenmitglieder behalten att_elems[k] > 0 -> AUTO-TREFFER!
            if (roll < 20) att_elems[i] = 0;
        }
    } else {
        // Reguläre Mehr-Element-Einheit: konzentriertes Feuer
        for (int i = 0; i < shot_count; i++) {
            // BUG [RB4b]: Unterstützer (prior_count[i] != 0) werden übersprungen OHNE att_elems[i]=0!
            // Sie verursachen in Schritt 7 immer 1 garantierten Treffer (auch bei Miss!).
            if (prior_count[i] != 0) continue;
            int16_t ae = att_elems[i], de = def_elems[i];
            int total = 0;
            for (int k = 0; k < shot_count; k++)
                if (def_elems[k] == de) total++;
            int16_t roll = calc_ranged_hit(ae, de, total - 1, los_h[i], dist);
            if (roll < 20) att_elems[i] = 0;
        }
    }

    // 7. Warte auf Projektil-Animationen & wende Schaden an
    int16_t remaining = shot_count;
    do {
        for (int i = 0; i < shot_count; i++) {
            if (att_elems[i] > 0 && g_proj_active[slot_idx[i]] == 0) {
                // BUG [RB14]: setzt Nahkampf-Flag 0x1000 auf Fernkampf-Schaden!
                apply_damage(def_elems[i] | 0x1000, 1);
                if (E[def_elems[i]].hp < 0) {
                    kill_credit(att_uid, def_elems[i]);
                    remove_element(def_elems[i]);
                    kill_count++;
                    for (int k = i + 1; k < shot_count; k++) // Overkill-Deduplizierung
                        if (def_elems[k] == def_elems[i]) { att_elems[k] = -1; remaining--; }
                }
                hit_count++; remaining--; att_elems[i] = -1;
            } else if (att_elems[i] == 0 && g_proj_active[slot_idx[i]] == 0) {
                remaining--; att_elems[i] = -1;
            }
        }
        Sleep(0);
    } while (remaining > 0);

    // 8. Treffer-Sound, Moralprobe, Nach-Impakt-Effekte
    if (hit_count > 0) play_unit_sound(0, att_uid);
    if (remaining_shots_nonzero && U[def_uid].elem_count > 0) {
        if (!morale_check(def_uid, -1)) rout_unit(def_uid);
        else if (can_retreat_stance(def_uid)) set_stance(def_uid, 'R');
    }
    if (rt == 0x35 && def_elems[0] > 0) {
        // Impakt auf Ziel-Hex + alle 6 Nachbarn (0x46C188(x, y, 5))
        place_area_effect_hex_and_ring(def_elems[0], 5);
    } else if (U[att_uid].f39 & 0x04) {
        for (int i = 0; i < shot_count; i++) place_area_effect_hex(def_elems[i], 5);
    }

cleanup_unit:
    // 9. Anim-Nibble löschen, Flug-Idle restaurieren, f39 |= 2 wenn alle geschossen haben
    int fired = 0;
    for (int i = 0; i < U[att_uid].elem_count; i++) {
        int16_t ae = U[att_uid].elem_ids[i];
        E[ae].flags &= 0xF0;
        if (E[ae].flags & 0x80) fired++;
        if ((E[ae].flags & 0x20) && E[ae].anim21) E[ae].flags |= 0x04;
        E[ae].anim_frame = 0;
    }
    if (fired == U[att_uid].elem_count) U[att_uid].f39 |= 0x02;

    // 10. AP-Abzug (sat. auf 0), Reaktions-Haltung 'R' bei Verlusten, MP-Refresh 0x20
    int bp = U[att_uid].bp;
    D[att_uid].ap = (D[att_uid].ap > bp) ? (D[att_uid].ap - bp) : 0;
    if (kill_count > 0) { U[def_uid].formation = 0; D[def_uid].stance = 'R'; }
    if (rt == 0x35) mark_unit_fired(att_uid);
    mp_send_0x20(def_uid);
    g_engine_flags &= ~0x8000;
}
```

---

### 4.2 `check_los_and_setup_proj` (`0x0046243F..0x00462B16`)

Berechnet Welt-Hex-Koordinaten, prüft Sichtbarkeit auf `0x54BCE4`, ruft `los_raycast` auf und befüllt die Projektil-Tabellen (`0x5F20C0`, `0x5B99C0`, `0x5EF6B0`) für den Element-Slot `slot_idx`.

```c
int16_t check_los_and_setup_proj(int16_t att_elem, int16_t def_elem, int16_t *out_dist) {
    int au = E[att_elem].owner_uid, du = E[def_elem].owner_uid;
    int ax = unit_world_x(au, att_elem), ay = unit_world_y(au, att_elem);
    int dx = unit_world_x(du, def_elem), dy = unit_world_y(du, def_elem);

    // 1. Ziel-Hex muss auf Sichtbarkeits-Grid aufgedeckt sein
    if ((g_vis_grid[dy * g_map_w + dx] & 0x01) == 0) return 0;

    // 2. Euklidische Hex-Distanz & Schützen-Höhe (für los_raycast irrelevant, dort neu berechnet)
    *out_dist = (int16_t)xy_dist_euclid(ax, ay, dx, dy);
    int shooter_h = (E[U[au].elem_ids[0]].flags & 0x20)
        ? 12
        : g_ground_map[ay * g_map_w + ax].terrain_h + E[att_elem].height_offset;

    // 3. Eigentlicher LOS-Hex-Raycast (H1)
    int los_ret = los_raycast(au, att_elem, dx, dy, def_elem);
    if (los_ret == 0) return 0;

    // 4. Slot-Index des Schützen-Elements suchen (0..elem_count-1)
    int slot = 0;
    while (slot < U[au].elem_count && U[au].elem_ids[slot] != att_elem) slot++;
    g_proj_active[slot] = 0;

    // 5. Pixel-Start/Ziel-Koordinaten: ((x+8)*56 - (y&1?28:0) + 28, (y+8)*46 + 29)
    proj_xy[slot] = { hex_px(ax, ay) + 28, hex_py(ay) + 29, hex_px(dx, dy) + 28, hex_py(dy) + 29 };

    // 6. Projektil-Deskriptor (0x5B99C0, Stride 10 B)
    int ang12;
    if (U[au].ranged_type == 0x35) {
        ang12 = compute_12way_angle(ax, dy, dx, ay) >> 16; // Y getauscht!
        proj_desc[slot] = { 0x0A, 40, 1, 0, ang12 * 10 + 1550 };
    } else if (U[au].unit_height == 1) {
        proj_desc[slot] = { 0x01, 40, 0, 0, 12 };
    } else if (U[au].f39 & 0x04) {
        ang12 = compute_12way_angle(ax, dy, dx, ay) >> 16;
        proj_desc[slot] = { 0x06, 40, 0, 1, ang12 * 6 + 20 };
    } else {
        ang12 = compute_12way_angle(ax, dy, dx, ay) >> 16;
        proj_desc[slot] = { 0x01, 40, 0, 1, ang12 };
    }
    g_proj_sprite_copy[slot] = proj_desc[slot].sprite_id;

    // 7. Sonder-Animation 6 starten, falls anim31->frames > 1
    if (E[att_elem].anim31 && E[att_elem].anim31[1] > 1) {
        E[att_elem].flags = (E[att_elem].flags & 0xF0) | 0x06;
        E[att_elem].anim_frame = 0;
        start_special_anim(1, au, att_elem, 0, E[att_elem].anim31[1], 6);
    }
    return (int16_t)los_ret;
}
```

---

### 4.3 `calc_ranged_hit` (`0x00462B16..0x004630C1`)

**Jump-Table-Dispatch (`0x463058` / `0x463074`, Index `ranged_type - 1` für `1..53`):**

| `ranged_type` | Ziel-VA | Rückgabewert |
|---|---|---|
| `1, 2, 3` | `0x00462D3F` | Vollständige Fernkampf-Formel (s. u.) |
| `4, 7, 8` | `0x00463009` | Konstant **`20`** (`0x14`, Auto-Treffer) |
| `5, 6, 9..52` | `0x463014/19/2F` | Konstant **`0`** |
| `53` (`0x35`) | `0x0046301E` | **`roll_1d20() + 8`** |
| Sonst (`0`, `>53`) | `0x004630A9` | **`0`** |

**Standard-Formel (`ranged_type` `1..3`):**

```c
int16_t calc_ranged_hit(int16_t att_elem, int16_t def_elem,
                        int16_t volley_bonus, int16_t att_los_h, int16_t dist) {
    int au = E[att_elem].owner_uid, du = E[def_elem].owner_uid;
    int def_hex = world_y(du, def_elem) * g_map_w + world_x(du, def_elem);

    // 1. Richtungs-Sektor (Front / Flanke / Rücken)
    int att_dir = (E[att_elem].facing + 1) % 6;
    // BUG [RB5]: bei def_facing==0 && att_dir==5 -> (0+6-5-2)%6 = -1 (kein +2 Flankenbonus!)
    int rel = (E[def_elem].facing + 6 - att_dir - 2) % 6;
    int is_front = (rel == 0 || rel == 1);
    int is_flank = (rel == 5 || rel == 2);
    int is_rear  = (rel == 4 || rel == 3);
    if (U[du].base_elems == 1) {
        is_front = 1;
        is_rear  = 0; // Original: 1 ([R4] behoben -> verhindert +6 Bonus!)
        is_flank = is_rear;
    }

    // 2. Reichweitenband (dist wird als uint8_t gelesen!)
    int sp = U[au].short_power;
    int mp = (U[au].med_power > 0) ? U[au].med_power : sp;
    int lp = mp / 2;
    uint8_t d = (uint8_t)dist;
    int power = (d <= U[au].short_range * 2) ? sp
              : (d <= U[au].med_range   * 2) ? mp
              : lp;
    if (power == 0) return 0;

    // 3. Fertigkeit, Rüstung (Item 0x04 = panzerbrechend), Gruppenfeuer
    int hit = power + get_combat_skill(au, 2); // [R3] behoben
    if (!has_item(au, 4)) hit -= get_armor(du, 2);
    if (!(g_engine_flags & 0x10) && U[au].formation != 0x40)
        hit += volley_bonus * 2;

    // 4. Höhenabzug (Basis: Element-Offset E+0x03 vs. att_los_h)
    int def_h = E[def_elem].height_offset;
    if (def_h > att_los_h) {
        if (def_h / 2 >= att_los_h)        hit -= 4;
        else if (def_h >= 4 || att_los_h > 1) hit -= 2;
    }

    // 5. Gelände-Deckung (MapTile+0x04 == 2)
    if (g_ground_map[def_hex].cover == 2) hit -= 2;

    // 6. Spieler-Modifikator 0x4F9CF8[active]
    uint32_t pm = g_player_mods[g_active_player];
    if (pm & 1) hit -= hit / 7;
    if (pm & 2) { hit += hit / 7; if (hit < 7) hit++; }

    // 7. Sektor-Boni + 1W20
    if (is_flank) hit += 2;
    if (is_rear)  hit += 4;
    hit += roll_1d20();

    g_ranged_done_flag = 1; // 0x005F09D0
    return (int16_t)hit;
}
```

---

### 4.4 `fire_artillery_or_scatter` (`0x0046508F..0x00466ED2`)

Zwei Hauptpfade nach der Vorprüfung (`stance != 'N'` und `!(U.f39 & 0x03)`, dann `mark_unit_fired(uid)`):

#### Pfad A: Streu-/Flächen-Fernkampf (`ranged_type != 4, 7, 8`, `0x004651C9..0x00465E01`)
```c
if (rt == 0) return;
memset(g_hit_uids, -1, sizeof(int32_t) * 25); // 0x5F6530
// 1. Pro Element ein gestreutes Ziel (tx +- spread, ty +- spread) berechnen (spread meist 3)
for (int i = 0; i < U[uid].elem_count; i++) {
    scat_x[i] = tx + (rand() % (2 * spread + 1)) - spread;
    scat_y[i] = ty + (rand() % (2 * spread + 1)) - spread;
    // Projektil-Deskriptor (0x5B99C0) füllen — BUG [RB10]: inkonsistente y-Argument-Reihenfolge!
    //   rt == 0x35:        compute_12way_angle(scat_x, scat_y, ax, ay)   [180° gedreht!]
    //   unit_height == 1:  sprite = 12
    //   f39 & 4:           compute_12way_angle(ax, ay, scat_x, scat_y)   [Y nicht gespiegelt!]
    //   sonst:             compute_12way_angle(ax, ay, scat_x, scat_y)   [Y nicht gespiegelt!]
    //   active[i] = 1; stance = 'C'; falls E.anim31: Anim 6
}
// 2. MP-Paket 0x34, Sound Slot 2, warten auf g_proj_active[i] == 0
// 3. Falls (f39 & 4) || rt == 0x35: place_area_effect(scat_x[i], scat_y[i], 5)
// 4. Schaden (Entfernung = (xy_dist_euclid * 3) / 2):
int dist = (xy_dist_euclid(U[uid].anchor_x, U[uid].anchor_y, tx, ty) * 3) / 2;
int p = ((uint8_t)dist <= U[uid].short_range * 2) ? U[uid].short_power
      : ((uint8_t)dist <= U[uid].med_range   * 2) ? U[uid].med_power
      : 2; // Hardcoded Fallback!
int dmg = (p * 6) / 5 + get_combat_skill(uid, 2); // positiv = IGNORIERT Rüstung!
for (int i = 0; i < U[uid].elem_count; i++) {
    beschuss(scat_x[i], scat_y[i], dmg, -1); // layer=-1 -> Boden + Luft!
    // BUG [RB6]: Rückgabewert (hit_uid) wird NIE in g_hit_uids[25] eingetragen!
    // -> Die nachfolgende Schleife (Kill-Credits, Moral, Flucht, MP 0x20) ist komplett toter Code!
}
```

#### Pfad B: Artillerie (`ranged_type == 4, 7, 8`, `0x00465E06..0x00466ED2`)

**1. Fehlfunktions- & Streuungs-Wurf (`0x00465E06..0x00466228`):**
```c
int roll = U[uid].ranged_skill + roll_1d20();
if (roll <= 2) roll = U[uid].ranged_skill + roll_1d20(); // 1× automatischer Reroll!
if (g_player_mods[g_active_player] & 2) {
    roll += roll / 7;
    if (roll < 7) roll++;
} // Hinweis: & 1 Malus wird hier NICHT angewendet!

// [ARTILLERY HOOK @ 0x00465ED6 in dplayx.dll]
if (roll <= 2) { banner("Geschütz zerstört."); remove_element(U[uid].elem_ids[0]); return; }
if (roll == 3) { banner("Nasse Lunte — Geschütz kann nicht feuern"); return; }
if (roll == 4) { banner("Bedienungsfehler — Geschütz kann nicht feuern"); return; }

// Streuungstabelle nach flags & 0x60:
//   0x00 (nah):    immer Direkttreffer (roll >= 5)
//   0x20 (mittel): roll <= 9 -> 2 Hex zufällige Richtung; 10..17 -> 1 Hex; >= 18 -> Direkttreffer
//   0x40 (weit):   roll <= 15 -> 2 Hex zufällige Richtung; 16..19 -> 1 Hex; >= 20 -> Direkttreffer
//   (Streuung wird nur übernommen, wenn End-Hex innerhalb [0..map_w-1, 0..map_h-1] liegt.)
```

**2. Projektil-Start & Sound (`0x00466228..0x0046672D`):**
- Start-Pixel mit Mündungs-Offset `0.5` Hex in Richtung `(facing + 5) % 6`.
- Projektil-Typ: `f39 & 4` → `type=0x0A, sprite = ang12*10 + 1550`; sonst `type=1, sprite=13` (`flag6 = 2` für Mörser `7`, sonst `1`).
- Sendet MP-Paket `0x30`, spielt Sound Slot `2`, startet Sonder-Anim `6` auf allen Elementen mit `anim31 != NULL`.

**3. Einschlag-Verzweigung (`0x0046672D..0x00466BFF`):**
- **`ranged_type == 8` (Kanone):**
  ```c
  g_cannon_shooter_uid = uid;
  g_cannon_start_h = g_ground_map[start_idx].terrain_h + 1;
  g_cannon_end_h   = g_ground_map[target_idx].terrain_h;
  int dmg = U[uid].artillery_dmg + get_combat_skill(uid, 2); // BUG [RB3]: +0x10 wird im Callback NOCHMAL addiert!
  line_step_hex(sx, sy, tx, ty, cannon_penetration_cb, dmg);
  ```
- **`ranged_type == 7` (Mörser/Katapult):**
  ```c
  // Wartet auf Projektil-Ankunft, setzt ggf. 0x46C188(hex+ring, 5) bei f39 & 4
  int base = U[uid].artillery_dmg + U[uid].ranged_skill;
  if (pm & 1) base -= base / 7;
  if (pm & 2) { base += base / 7; if (base < 7) base++; }
  // Zentrum: BUG [RB3] doppeltes ranged_skill!
  record_hit(beschuss(tx, ty, base + get_combat_skill(uid, 2), 0));
  base--; // 0x00466AE0: -1 (#1)
  for (int d = 0; d < 6; d++) {
      int nx = tx + dx(ty, d), ny = ty + dy(d);
      if (in_bounds(nx, ny))
          // BUG [RB2]: nochmal -1 (0x00466B78) -> insgesamt -2 statt -1! + BUG [RB3] doppeltes skill!
          record_hit(beschuss(nx, ny, (base + get_combat_skill(uid, 2)) - 1, 0));
  }
  ```
- **`ranged_type == 4`:** **BUG [RB7]!** Kein `beschuss`-Aufruf — springt direkt zu `0x00466BFF` (reine Explosions-Animation & Sound ohne Schaden!).

**4. Explosions-Animation & Nachbearbeitung (`0x00466BFF..0x00466ECD`):**
- Prüft Einheitenname (`0x5A64E8 + uid*360`) gegen `"Schnee"`/`"SCHNEE"` → Sprite-Bereich `0x438..0x43E` (sonst `0x43F..0x44D`).
- Sendet MP-Paket `0x30`/`0x15`, spielt Explosions-Sound Slot `3` (`0x5CCEB0` / `0x5B82C0`), wartet auf `0x4F9C9C == 0`.
- Für alle `hit_uid` in `g_hit_uids[0..24]`:
  - **BUG [RB11]:** Ruft `kill_credit(uid, U[hit_uid].elem_ids[0])` bedingungslos auf (auch wenn kein Element gestorben ist!).
  - `morale_check(hit_uid, -1)`: fehlgeschlagen → `rout_unit`, sonst `formation = 0; stance = 'R'`, MP-Refresh `0x20`.

---

### 4.5 `cannon_penetration_cb` (`0x00466ED2..0x004673A1`)

Wird von `line_step_hex` (`0x004673A1`) für jedes Hex entlang der Kanonenkugel-Flugbahn aufgerufen.

```c
int cannon_penetration_cb(int x, int y, int prev_x, int prev_y, int hex_idx, int dmg) {
    if (prev_x == -1 || prev_y == -1) return dmg; // Start-Hex überspringen
    // Warte auf Animationsfortschritt: while (step <= g_proj_active[0] / 50 && active && anim_on) Sleep(0);

    // Lineare Flughöhe der Kanonenkugel
    int proj_h = g_cannon_start_h + ((g_cannon_end_h - g_cannon_start_h) * g_line_step) / g_line_total;
    int tile_h = g_ground_map[hex_idx].terrain_h;

    if (x == g_impact_x && y == g_impact_y) {
        // --- ZIEL-HEX: Einschlag + (fehlerhafter) Splash ---
        focus(x, y, 0); mp_send_0x15(x, y, 0);
        // BUG [RB3]: addiert U[shooter].ranged_skill NOCHMAL (bereits in dmg enthalten)!
        int eff = U[g_cannon_shooter_uid].ranged_skill + dmg;
        if (pm & 1) eff -= eff / 6;
        if (pm & 2) { eff += eff / 6; if (eff < 6) eff++; }
        record_hit(beschuss(x, y, eff, 0));

        eff--; // -1 (#1)
        for (int d = 0; d < 6; d++) {
            int nx = x + dx(y, d), ny = y + dy(d);
            if (in_bounds(nx, ny))
                // BUG [RB1]: übergibt (x, y) statt (nx, ny)! Trifft das ZENTRUM 6× extra!
                // BUG [RB2b]: eff - 1 nach eff-- -> insgesamt -2 statt -1!
                record_hit(beschuss(x, y, eff - 1, 0));
        }
        return 0; // Flugbahn beenden
    }

    // --- ZWISCHEN-HEX: Terrain-Aufschlag ---
    if (proj_h <= tile_h) {
        if (tile_hp(hex_idx) > 0 && is_destructible(hex_idx))
            damage_tile(hex_idx, (U[g_cannon_shooter_uid].ranged_skill + dmg) * 2);
        g_impact_x = x; g_impact_y = y;
        memset(0x5F20C0, 0, 0xA0); memset(0x5F13A8, 0, 0x28);
        return 0;
    }

    // --- ZWISCHEN-HEX: Durchschlag durch stehende Einheiten ---
    int e = g_ground_map[hex_idx].elem_id;
    if (e != 0) {
        int tu = E[e].owner_uid;
        // BUG [RB12]: überspringt NUR den Schützen selbst, NICHT andere eigene Einheiten (Friendly Fire)!
        if (tu != g_cannon_shooter_uid && (tile_h + U[tu].unit_height) >= proj_h) {
            focus(x, y, 0);
            // BUG [RB3] (doppeltes skill) + BUG [RB13] (kein 0x4F9CF8-Modifikator im Durchschlag!)
            int pass_dmg = U[g_cannon_shooter_uid].ranged_skill + dmg;
            record_hit(beschuss(x, y, pass_dmg, 0));
            return dmg - 1; // verliert 1 Durchschlagspunkt pro Einheit
        }
    }
    return dmg;
}
```

---

### 4.6 `apply_damage` (`0x00467882..0x00467AAB`)

```c
int apply_damage(int elem_id_flags, int dmg) {
    // 1. MP-Sync-Paket 0x19: bei Flag 0x1000 nur bei tödlichem Treffer (hp - dmg < 0)
    if (g_net_player == g_active_player) {
        int raw_id = elem_id_flags & 0xFFF;
        if (!(elem_id_flags & 0x1000) || (E[raw_id].hp - dmg < 0))
            mp_send_0x19(elem_id_flags, dmg);
    }

    int elem_id = elem_id_flags & 0xFFF;
    int uid = E[elem_id].owner_uid;

    // 2. Schutz-/Rettungswurf-Items (werden bei Auslösung verbraucht via 0x46A48C!)
    if (has_item(uid, 0x0F)) { consume_item(uid, 0x0F); return E[elem_id].hp; } // 100 % Save
    if (has_item(uid, 0x11)) { consume_item(uid, 0x11); return E[elem_id].hp; } // 100 % Save
    if (has_item(uid, 0x12) && roll_1d6() < 4) {                                // 50 % Save (1..3)
        consume_item(uid, 0x12);
        return E[elem_id].hp;
    }

    // 3. Schaden abziehen, Clamp auf -1 (tot)
    E[elem_id].hp -= dmg;
    if (E[elem_id].hp < -1) E[elem_id].hp = -1;

    // 4. Multi-Hex-Einheiten (U+0x2E != 0): neuen HP-Stand auf alle Elemente spiegeln
    if (U[uid].f2E != 0) {
        int16_t new_hp = E[elem_id].hp;
        for (int i = 0; i < U[uid].elem_count; i++)
            E[U[uid].elem_ids[i]].hp = new_hp;
    }
    return E[elem_id].hp;
}
```

---

### 4.7 `beschuss` (`0x0041DDB0..0x0041DFF3`)

Schaden auf ein einzelnes Hex `(x, y)` für Boden- und (bei `layer == -1`) Flug-Ebene.

```c
int beschuss(int x, int y, int dmg, int layer) {
    OutputDebugStringA((const char*)0x4F1558);
    if (x < 0 || x >= g_map_w || y < 0 || y >= g_map_h) return -1;
    int hex_idx = y * g_map_w + x;
    int orig_dmg = dmg; // [R2] behoben: wird in edi für die Flug-Ebene gerettet!

    // 1. Zerstörbare Struktur auf dem Hex (nur wenn layer < 2)
    if (layer < 2 && g_ground_map[hex_idx].obj_head > 0 && is_destructible(hex_idx)) {
        int sign = (layer == 1 || layer == 2) ? -1 : +1; // sbb ecx,ecx; and -2; inc
        damage_tile(hex_idx, sign * abs(dmg));
    }

    // 2. Boden-Einheit (0x5B903C[hex_idx].elem_id)
    int e = g_ground_map[hex_idx].elem_id;
    if (e != 0) {
        int uid = E[e].owner_uid;
        // Negatives dmg = Rüstung abziehen; positives dmg = rüstungsbrechend!
        if (dmg < 0) dmg = (-dmg) - get_armor(uid, 2);
        prep_elem(uid, e, 2);
        if (dmg + roll_1d20() >= 20) {
            redraw_unit(1, uid);
            // [R1] behoben: Original `jg` tötete bereits bei HP == 0 -> gepatcht zu `jge`!
            if (apply_damage(e, 1) < 0) {
                remove_element(e);
                return uid; // Hinweis: kehrt sofort zurück -> überspringt Flug-Ebene!
            }
        }
    }

    // 3. Flug-Ebene (0x5D2178[hex_idx]), nur wenn layer == -1 UND Boden leer oder überlebt
    if (layer == -1) {
        dmg = orig_dmg; // [R2] behoben! (Original mutierte [ebp+0x10] im Boden-Block)
        int ae = g_air_map[hex_idx];
        if (ae != 0) {
            int uid = E[ae].owner_uid;
            if (dmg < 0) dmg = (-dmg) - get_armor(uid, 2);
            prep_elem(uid, ae, 2);
            if (dmg + roll_1d20() >= 20) {
                redraw_unit(1, uid);
                if (apply_damage(ae, 1) < 0) { // [R1] behoben
                    remove_element(ae);
                    return uid;
                }
            }
        }
    }
    return -1;
}
```

---

### 4.8 Rekonstruierte LOS- & Geometrie-Helfer (H1–H3)

- **`los_raycast(att_uid, att_elem, tx, ty, target_spec)` (`0x004B04B2..0x004B0EBA`):**
  - **Bresenham-Hex-Linie** mit `sx, sy ∈ {-1, +1}`, `steps = max(|dx|, |dy|)`.
  - **Diagonal-Tie-Break (`step_flags == 3`):** Bei `sx < 0 && sy != 0 && (y & 1)` wird zusätzlich Richtung `2` (`+1, 0`), bei `sx > 0 && sy != 0 && !(y & 1)` Richtung `5` (`-1, 0`) vor dem Haupt-Hex geprüft (geclampt auf Kartenrand).
  - **Höhen-Berechnung pro Zwischen-Hex:** `cur_h = tile->terrain_h + enemy_unit_h + (tile->terrain == 0x0B ? 8 : 0)`. Eigene Einheiten sowie Elemente mit `E.f00 == 0xFF` blockieren nicht.
  - **Augenhöhe des Schützen:** `U.f30 & 0x01` → `E.height_offset + 8`, sonst `tile->terrain_h + E.height_offset`.
  - **3D-Schatten-/Steigungs-Okklusion:** Merkt sich das bisher höchste relative Hindernis `(max_block_h, max_block_step)` und interpoliert linear zwischen `(att_h, 0)` und `(cur_h, step)`.
  - **Wald-Regel (`tile->terrain == 0x02`):** Setzt Penetrations-Budget auf `2` Schritte; läuft es auf `0`, bricht die Schleife ab und liefert **`1`** (**Bug `[RB9]`!**).
  - **Modi von `target_spec`:** `-2` = Nebel/Sichtweiten-Bits (`0x80 | 0x60/0x20/0x40` in `tile+0x03`), `-1` = Spieler-Sicht (`0x54BCE4[idx] = 1`), `0` = Ziel-Hex-Check (`0`/`1`), `> 0` = Ziel-Element (liefert `E[target].height_offset` oder `0` bei Block; Flugeinheiten `& 0x20` ignorieren Okklusion!), `<= -1000` = Ziel-Einheit (`-target_spec - 1000`).
- **`line_step_hex(x0, y0, x1, y1, cb, param)` (`0x004673A1..0x004676A2`):**
  - Bresenham-Stepper, setzt `0x5B8E6C = steps`, `0x5B9020 = cur_step`, ruft `cb` auf (bei `step_flags == 3 && cur_y & 1` zusätzlich auf Nachbar `(x + 1, y)`), bricht bei Rückgabe `<= 0` ab.
- **`compute_12way_angle(x0, y0, x1, y1)` (`0x004676A2..0x00467882`):**
  - `deg = atan((-y1 - -y0) / (x1 - x0)) * 180.0 / 3.1415`; `x1 >= x0 ? 90.0 - deg : 270.0 - deg`.
  - Packt `(angle_12way << 16) | hex_dir_6way` (`hex_dir`: 60°-Sektoren ab `330°`; `angle_12way = ((deg + 15.0) mod 360.0) / 30.0`).
  - *Kantenfall:* Bei `x0 == x1 && y0 == y1` entsteht `0.0 / 0.0 = NaN`, wodurch `hex_dir` uninitialisiert bleibt.

---

## 5. Bug-Register (Behoben + Neu entdeckt)

### 5.1 Bereits behobene Bugs (aktiv in `dplayx.dll`)

| ID | VA | Original-Bytes | Beschreibung | Status |
|---|---|---|---|---|
| **`[R1]`** | `0x0041DF09`, `0x0041DFC9` | `0F 8F 15 00 00 00` | `beschuss` Off-by-one: `jg` statt `jge` tötete Boden- & Flugeinheiten bereits bei `HP == 0` (obwohl tot `< 0` ist). | Behoben (`FernkampfBugsBeheben=1`) |
| **`[R2]`** | `0x0041DE0B`, `0x0041DF5C` | `89 45 F8 ...` / `83 7D 10 00 ...` | `beschuss` mutierte `[ebp+0x10]` (`dmg`) im Boden-Block, sodass die Flug-Ebene falschen Schaden erhielt. | Behoben (`FernkampfBugsBeheben=1`) |
| **`[R3]`** | `0x00463E46` | `A1 04 F9 5C 00` | `get_combat_skill(uid, 2)` las globale `0x005CF904` statt Argument `[ebp+0x08]`. | Behoben (`FernkampfBugsBeheben=1`) |
| **`[R4]`** | `0x00462D14` | `66 C7 45 EC 01 00` | Einzelelement-Einheit (`U+0x05 == 1`) bekam `rear = 1, flank = 1` (`+6` Trefferbonus!). Gepatcht auf `0`. | Behoben (`FernkampfBugsBeheben=1`) |
| **`[ART]`** | `0x00465ED6` | `83 7D 8C 02 0F 8F 90 00 00 00` | Artillerie-Fehlfunktions-/Selbstzerstörungs-Hook (kontrolliert `roll <= 2` / `roll <= 4` per INI). | Aktiv (`KeineArtillerieSelbstzerstoerung` / `KeineArtillerieLadehemmung`) |

### 5.2 Neu entdeckte Bugs in Phase 2B (noch **nicht** gepatcht)

| ID | Schwere | VA | Original-Bytes | Disassembly-Nachweis & Auswirkung | Fix-Vorschlag |
|---|---|---|---|---|---|
| **`[RB1]`** | **Kritisch** | `0x00467122` | `8B 45 0C 50 8B 45 08 50 E8` | **Kanonen-Splash trifft Zentrum 6× statt Nachbarn!** Nach Berechnung & Bounds-Check von `nx` (`[ebp-0x24]`) und `ny` (`[ebp-0x04]`) pusht `cannon_penetration_cb` fälschlich `[ebp+0x0C]` (`y`) und `[ebp+0x08]` (`x`) an `beschuss`. Dadurch erhält das Ziel-Hex **1× Voll- + 6× Splash-Beschuss** (7 Würfe!) und kein Nachbarfeld wird getroffen. | `mov eax, [ebp-0x04]; push eax; mov eax, [ebp-0x24]; push eax` (Trampolin, 9 B). |
| **`[RB2]`** | **Hoch** | `0x00466AE0` + `0x00466B78` | `FF 4D 8C` / `49` | **Doppeltes `-1` im Mörser-Splash** (Phase-2-Verdacht bestätigt!): `0x466AE0` dekrementiert `base` (`[ebp-0x74]`) vor der Schleife, und `0x466B78` (`dec ecx`) zieht im Loop **noch einmal `1`** ab → Nachbarn erhalten `Zentrum - 2` statt `Zentrum - 1`. (Gleiches Muster bei Kanonen-Splash `0x4670A1` + `0x467120`!) | `0x466B78` (`49`) → `90` (`NOP`), sowie in `cannon_penetration_cb` `0x467120` (`48`) → `90` (`NOP`). |
| **`[RB3]`** | **Hoch** | `0x00466A4D`, `0x00466FC8`, `0x00467309` | `6A 00 6A 02 8B 45 08 50 E8 B1 D3 FF FF 83 C4 08 8B 4D 8C 03 C8` / `8A 8C C0 38 C6 56 00 03 4D 1C` | **Doppeltes `ranged_skill` (`U+0x10`) bei Mörser & Kanone:** Mörser addiert `U+0x10` bei `0x4669EC` (vor `0x4F9CF8`), dann erneut `get_combat_skill(uid, 2)` bei `0x466A60`/`0x466B76`. Kanone addiert `get_combat_skill(uid, 2)` bei `0x4667AD` und addiert `U+0x10` im Callback bei `0x466FC8` & `0x467309` **ein zweites Mal**. | Bei Mörser `0x4669EC` entfernen (oder nur `get_combat_skill` behalten); bei Kanone `0x466FC8`/`0x467309` auf `dmg` ohne zweites `+U+0x10` ändern. |
| **`[RB4]`** | **Kritisch** | `0x00461A79`, `0x00461ACB` | `0F BF 85 08 FF FF FF 66 C7 84 45 0C FF FF` / `85 C0 0F 85 BD 00` | **Gratis-Auto-Treffer bei Fehlschlag in Gruppenfeuer-Salven:** (a) Bei Einzelelement-/Multi-Hex-Zielen (`0x46194B`) löscht `roll < 20` nur `att_elems[i]` (letztes Element der 2er-/3er-Gruppe), (b) bei Mehr-Element-Zielen (`0x461A94`) überspringt `prior_count[i] != 0` den Wurf **ohne** `att_elems[i] = 0` zu setzen. In der Ausführungsschleife (`0x461C17`) landen alle übrigen Schützen als **garantierte 1-HP-Treffer ohne Wurf**! | Vor dem Überspringen bzw. für alle Gruppen-Indizes `k` bei Fehlschlag `att_elems[k] = 0` setzen (und bei Treffer Unterstützer sauber über Gruppenzähler auflösen). |
| **`[RB5]`** | **Hoch** | `0x00462C6B` | `83 C2 06` | **Analog zu `[N1]` im Fernkampf:** `(def_facing + 6 - att_dir - 2) % 6` ergibt bei `def_facing == 0 && att_dir == 5` (d. h. `att_facing == 4`) **`-1`** statt `5` → `+2`-Flankenbonus geht verloren! | 1-Byte-Patch: `83 C2 06` → `83 C2 0C` (`add edx, 12`). |
| **`[RB6]`** | **Hoch** | `0x00465C86` | `6A FF 8B 45 8C 50 ... E8 09 81 FB FF` | **Tote Nachbearbeitung bei Streu-Fernkampf (`rt != 4, 7, 8`):** Der Rückgabewert (`hit_uid`) von `beschuss` wird **nie** in `g_hit_uids[25]` (`0x5F6530`) gespeichert. Die komplette Nachschleife `0x465D0E..0x465E01` (Kill-Credits, Moralprobe, Flucht, `'R'`, MP-Refresh `0x20`) läuft nie. | Rückgabewert analog zu `0x466A73..0x466AE0` dedupliziert in `0x5F6530` eintragen. |
| **`[RB7]`** | **Hoch** | `0x004667F5` | `83 F9 07 0F 85 01 04 00 00` | **`ranged_type == 4` verursacht 0 Schaden:** Nach Fehlfunktionswurf, Projektil-Animation und Sound prüft `0x466738` nur `== 8` (Kanone) und `0x4667F5` nur `== 7` (Mörser). Typ `4` springt direkt zur Explosions-Animation `0x466BFF` ohne jeden `beschuss`-Aufruf! | Prüfen, ob Typ `4` (z. B. Katapult/Balliste) gezielt als Direkttreffer-`beschuss` ergänzt werden soll (sonst reine Platzhalter-Animation). |
| **`[RB8]`** | Mittel | `0x0046158A` | `0F BF 85 08 FF FF FF 85 C0 0F 8E D9 01 00 00` | **Falsche Variable beim Senden von MP-Paket `0x34`:** Prüft Restwert der Schleifenvariable `i` (`[ebp-0xF8]`) statt `shot_count` (`[ebp-0x20]`). Sendet `0x34` im MP selbst dann, wenn kein Element Sichtlinie hatte (`shot_count == 0`). | `movsx eax, word ptr [ebp-0x20]` (`shot_count`). |
| **`[RB9]`** | **Hoch** | `0x004B0E63` | `FF 4D EC 8B 45 9C ... 83 7D EC 00 0F 85 05 00 00 00` | **Wald-LOS gibt bei Budget-Ablauf `1` (frei!) statt `0` (blockiert!) zurück:** Nach Eintritt in ein Wald-Hex (`terrain == 0x02`) wird `budget = 2` gesetzt. Zwei Schritte später springt `budget == 0` zu `0x4B0EAB` (`return 1`), statt den Strahl als blockiert (`return 0`) abzubrechen. Man kann durch beliebig tiefe Wälder schießen/sehen! | Bei `budget == 0` `return 0` (blockiert) liefern (vorher prüfen, ob in `target_spec == -2` Aufdeck-Modus ein Sonderfall gewünscht ist). |
| **`[RB10]`** | Niedrig | `0x00465665`, `0x00465567` | `8B 45 FC 50 ...` / `8B 85 7C FE FF FF 50 ...` | **Inkonsistente Parameter-Reihenfolge an `compute_12way_angle`:** `rt == 0x35` dreht Start/Ziel um `180°`; `f39 & 4` und Standard-Streuung tauschen `y0`/`y1` **nicht** (anders als `0x46285E` & `0x466440`). Projektil-Sprites fliegen teilweise in die falsche Richtung. | Einheitlich `(ax, ty, tx, ay)` (analog `check_los_and_setup_proj`) übergeben. |
| **`[RB11]`** | Mittel | `0x00466E04` | `8B 45 88 8B 04 85 30 65 5F 00 ...` | **Falsche Kill-Credits nach Artillerie:** Ruft `kill_credit(shooter, U[hit_uid].elem_ids[0])` für **jede getroffene** Einheit auf, unabhängig davon, ob ein Element gefallen ist (und schreibt immer `elem_ids[0]` gut). | Nur bei tatsächlichem Tod innerhalb von `beschuss` / `apply_damage` gutschreiben. |
| **`[RB12]`** | Mittel | `0x004672B6` | `8B 45 F4 39 05 CC 09 5F 00 0F 84 CF 00 00 00` | **Kanone überspringt im Durchschlag nur den Schützen selbst (`tu == shooter_uid`), nicht verbündete Einheiten.** (Ebenso keine Fraktionsprüfung im Einschlag-Splash.) *Hinweis: ggf. als Friendly-Fire gewollt — vor Patching bewusst entscheiden!* | Optional Fraktionsvergleich `U[tu].owner == U[shooter].owner` ergänzen. |
| **`[RB13]`** | Niedrig | `0x00467316` | `6A 00 8B 45 EC 50 8B 45 0C 50 8B 45 08 50 E8 87 6A FB FF` | **Fehlender `0x4F9CF8`-Spieler-Modifikator im Kanonen-Durchschlag:** Nur das Ziel-Hex (`0x466FD5..0x46702A`) wendet `±1/6` (min `+1`) an, Zwischen-Treffer nicht. | Gleichen `0x4F9CF8`-Block wie bei `0x466FD5` vor `0x467316` ausführen. |
| **`[RB14]`** | Mittel | `0x00461C5E` | `0D 00 10 00 00` | **Falsches Nahkampf-Flag `0x1000` in Overwatch-Fernkampf:** Übergibt `elem_id | 0x1000` an `apply_damage`, sodass im MP nicht-tödliche Fernkampftreffer auf Multi-HP-Ziele kein Paket `0x19` senden. | `0D 00 10 00 00` durch `5× 90` (`NOP`) ersetzen. |
| **`[RB15]`** | Info | `0x004B0850` | `83 7D C8 3C ... 83 7D C0 2C ... 8B 45 DC 89 45 D4` | **Debug-Restcode in `los_raycast`:** Prüft auf hartcodierte Koordinate `(60, 44)` (`0x3C, 0x2C`) und schreibt `hex_idx` in eine später überschriebene Variable. | Keine Auswirkung (kosmetisch). |

---

## 6. Zusammenfassung der wichtigsten Erkenntnisse

1. **Kanonen-Splash `[RB1]` ist der schwerwiegendste bisher unentdeckte Fernkampf-Bug:** Durch das Pushen von `(x, y)` statt `(nx, ny)` trifft jede Kanone ihr Zentrum **7×** (1× voll + 6× Splash) und **nie** die Nachbarfelder!
2. **Gruppenfeuer-Bug `[RB4]` verzerrt jede Fernkampfsalve fundamental:** In beiden Pfaden (Einzelelement & Regiment) behalten nicht geprüfte / frühere Schützen `att_elems[k] > 0` und landen **garantierte 1-HP-Auto-Treffer**, selbst wenn der Salvenwurf `< 20` verfehlt!
3. **Mörser- & Kanonen-Schaden kumuliert zwei weitere Rechenfehler:** Doppeltes `-1` im Splash (`[RB2]`, `0x466AE0`+`0x466B78` bzw. `0x4670A1`+`0x467120`) **und** doppelt addiertes `ranged_skill` (`[RB3]`).
4. **LOS-Geometrie vollständig entschlüsselt (`0x004B04B2`):** Bresenham mit Paritäts-Tie-Break, 3D-Steigungs-Okklusion, `+8` für `terrain == 0x0B` und `U.f30 & 0x01`, Flugeinheiten ignorieren Okklusion — aber **Wald-Budget (`terrain == 0x02`) kehrt bei `0` fälschlich `1` (frei) statt `0` (blockiert) zurück (`[RB9]`)**!
5. **Priorisierte Patch-Kandidaten für Phase 2C:** `[RB1]` (Kanonen-Splash-Koordinaten), `[RB2]` (doppeltes `-1`), `[RB3]` (doppeltes `ranged_skill`), `[RB4]` (Auto-Treffer bei Gruppenfeuer-Miss), `[RB5]` (`06 -> 0C`, 1-Byte-Flanken-Fix) und `[RB9]` (Wald-LOS).
