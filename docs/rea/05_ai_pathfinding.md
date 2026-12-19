# Demonworld 1 (v1.31) — Full-REA 05: KI-Engine & Pfadfindung

> **Ziel-Binary:** `dw1.exe` (PE32 i386, ImageBase `0x00400000`, `.text` VMA `0x00401000`, File-Offset `0x00000400`)  
> **Abgedeckte Kernbereiche:**
> - **KI-Engine (`0x004020EF..0x00414467`):** **15 Funktionen**, **74.616 Bytes** (`0x12378`) Maschinencode (inkl. `copmi`, `get_next_geg`, `test_nah_ok`, `was_soll_ich_tun`, `instans_2`, `microcode`)
> - **Pfadfindung & Bewegungsplanung (`0x00454A30..0x00458B4F` & `0x0049E240..0x0049F655`):** **11 Funktionen**, **~21.7 KB** Maschinencode (zzgl. `pf_single_element` @ `0x004AB780` & `pf_horde` @ `0x004AC23E` als Einstiegspunkte)
>
> **Calling Convention:** Durchgängig `__cdecl` (Standard-MSVC-4.20-Prolog).  
> **Namenskonvention:** Einheitlich mit `02a_melee_combat.md`, `02b_ranged_artillery_los.md`, `02c_magic_spells_items.md`, `03_morale_formation_terrain.md` und `04_campaign_saveload_exes.md` (`StaticUnit`, `DynamicUnit`, `Element`, `UnitMod`, `GroundTile`, `g_ground_map @ 0x005B903C`).  
> **Wichtige Vorab-Feststellung:** `dw1.exe` enthält **keinerlei Schwierigkeitsgrad-Modifikatoren** für die KI (der Treffer `"Schwierig"` @ `0x004FB168` ist lediglich der Geländename für schwieriges Terrain). Das im Kopf von `copmi` berechnete Strategie-Flag (`0x004F9F28` / `0x0056BBAC`) wird im gesamten Binary **nirgends gelesen** (`[AI12]`).

---

## 1. Funktionskarte & Call-Graph

### 1.1 KI-Zug-Orchestrator & Taktik-Engine (`0x004020EF..0x00414467`)

| # | VA-Bereich | Größe | Rekonstruierter Name | Signatur (`__cdecl`) | Rolle / Aufrufer |
|---|---|---|---|---|---|
| 1 | `0x004020EF..0x00402173` | 132 B (`0x84`) | `xor_decrypt_line` | `void xor_decrypt_line(char *buf)` | XOR-`0xFF`-Dekoder (ohne `\r`, `\n`, `\0`) für Skript-/Textzeilen |
| 2 | `0x00402180..0x004024D7` | 855 B (`0x357`) | `is_unit_blocking_corridor` | `int is_unit_blocking_corridor(int u1, int u2)` | Prüft, ob Einheit `u2` im Marschkorridor vor `u1` steht (Sortier-Pass 2 in `copmi`; Bug `[AI9]`) |
| 3 | `0x004024D7..0x00405B34` | 13.917 B (`0x365D`) | `copmi` | `void copmi(int16_t side)` | **Haupt-KI-Zug-Orchestrator** & 19-Opcode-Befehlsinterpreter (`DO_NIX..DO_MERGE`); 1 Caller (`0x004989BB`) |
| 4 | `0x00405B34..0x0040673D` | 3.081 B (`0xC09`) | `ai_microcode_turn` | `void ai_microcode_turn(int16_t side_or_neg_uid)` | Führt `microcode` für eine einzelne Einheit (`arg <= 0`, `uid = -arg`) oder alle Fraktions-Einheiten (`arg > 0`) aus; 2 Caller (`0x00498B5F`, `0x00499432`) |
| 5 | `0x0040673D..0x004068CD` | 400 B (`0x190`) | `unit_script_append_waypoint` | `void unit_script_append_waypoint(int uid, int type, int x, int y)` | Hängt 5-Byte-Wegpunkt `{0x01, u16 x, u16 y}` in `0x005CBA44[0x100 + script_id]` an (Bug `[AI16]`) |
| 6 | `0x004068CD..0x00407C9C` | 5.071 B (`0x13CF`) | `get_next_geg` | `int get_next_geg(int16_t uid)` | **Zielbewertung & Fokus-Auswahl** (`g_ai_targets[10] @ 0x00604D50`); 1 Caller (`0x00408EAE`) |
| 7 | `0x00407C9C..0x00408026` | 906 B (`0x38A`) | `test_nah_ok` | `int test_nah_ok(int target_uid)` | Prüft, ob freie Nachbarfelder für Nahkampf um `target_uid` existieren (`"test_nah_ok Fehler\n"`) |
| 8 | `0x00408026..0x00408748` | 1.826 B (`0x722`) | `rout_unit` | `void rout_unit(int16_t uid)` | Flucht- & Kartenrand-Logik *(vollständig in `03_morale_formation_terrain.md`)* |
| 9 | `0x00408748..0x004088D7` | 399 B (`0x18F`) | `calc_dominant_facing` | `int calc_dominant_facing(int uid)` | Dominante Fluchtrichtung *(vollständig in `03_morale_formation_terrain.md`)* |
| 10 | `0x004088D7..0x0040AD31` | 9.306 B (`0x245A`) | `was_soll_ich_tun` | `int was_soll_ich_tun(int uid, AICommand *cmds, int *cmd_count)` | **Taktik-Entscheider pro Einheit**; 1 Caller (`0x00402EB1`) |
| 11 | `0x0040AD31..0x0040AD55` | 36 B (`0x24`) | *(zwei 18-B-Stubs)* | — | Kleine Hilfs-Getter/Setter |
| 12 | `0x0040AD55..0x00410E08` | 24.755 B (`0x60B3`) | `instans_2` | `int instans_2(int uid, AICommand *cmds, int *cmd_count)` | **KI-Magie-, Spezial- & Verschmelzungs-Logik** (33× `DO_MAGIE`, 23× `DO_GO_OWN`, 2× `DO_MERGE`); 3 Caller (`0x004089AF`, `0x0040A91A`, `0x00411DC8`) |
| 13 | `0x00410E08..0x0041425A` | 13.394 B (`0x3452`) | `microcode` | `int microcode(int uid, AICommand *cmds, int *cmd_count)` | **Skript-/Fernkampf-/Artillerie-Mikro-KI**; 3 Caller (`0x00406019`, `0x0040896A`, `0x004089F4`) |
| 14 | `0x0041425A..0x00414467` | 525 B (`0x20D`) | `check_hex_ring_around_unit` | `int check_hex_ring_around_unit(int uid, int tx, int ty)` | 3-Bit-Ringmaske (`1`=Treffer, `2`=Distanz 1, `4`=Distanz 2); Bug `[AI8]` |

### 1.2 Pfadfindung & Bewegungsplanung (`0x00454A30..0x00458B4F` & `0x0049E240..0x0049F655`)

| # | VA-Bereich | Größe | Rekonstruierter Name | Rolle / Aufrufer |
|---|---|---|---|---|
| 1 | `0x00454A30..0x00455A60` | 4.144 B (`0x1030`) | `dijkstra_wave_path` | **Iterativer Bucketed-Cost-Wavefront-BFS** (Ping-Pong-Queue `2 × 1024` DWORDs); 14 Caller (u. a. 12× in `copmi`) |
| 2 | `0x00455A60..0x00456DFD` | 5.021 B (`0x139D`) | `build_area_threat_wave` | Zweiter doppelgepufferter Wavefront-BFS (`0x2088`-B-Stackframe); allokiert `0x004F406C[map_tiles]`; 2 Caller (`0x00496EDE`, `0x00497144`) |
| 3 | `0x00456DFD..0x004577A7` | 2.474 B (`0x9AA`) | `update_zoc_visibility_map` | Aktualisiert Nebel-/Sicht-/ZOC-Bitmaskenkarte `0x0054BCE4`; 16 Caller (u. a. `copmi` @ `0x00405AF7` zwischen KI-Durchläufen) |
| 4 | `0x004577A7..0x00457B7D` | 982 B (`0x3D6`) | `check_unit_los_samples` | Spiral-/Ring-Abtastung (`{0,5,7,2,9,1,3,8,4,6}`) pro Einheit |
| 5 | `0x00457B7D..0x00458618` | 2.715 B (`0xA9B`) | `trace_formation_step` | Schrittweise Bewegung/Sichtprüfung mit `calc_step_move_cost` (2×) & `0x004AF23E` (2×) |
| 6 | `0x00458618..0x004587DB` | 451 B (`0x1C3`) | `init_hex_edge_offsets` | 6-Richtungs-Offsets für `0x0054BCE4` |
| 7 | `0x004587DB..0x004588EF` | 276 B (`0x114`) | `set_hex_edge_bits` | Setzt Richtungs-Bits `0x04..0x80` in `0x0054BCE4` |
| 8 | `0x004588EF..0x00458B4F` | 608 B (`0x260`) | `update_hex_neighbor_flags` | Aktualisiert Bits `0x03` in `0x0054BCE4` |
| 9 | `0x0049E240..0x0049EAF3` | 2.227 B (`0x8B3`) | `pathfind_reachable_hexes` | **Zentraler Reichweiten- & Zielhex-Dispatcher** (20 Caller, 9× in `copmi`); verzweigt auf Single (`0x004AB780`), Horde (`0x004AC23E`) oder Multi-Element-DFS (`0x0049EAF3`) |
| 10 | `0x0049EAF3..0x0049EF51` | 1.118 B (`0x45E`) | `pf_expand_hex` | **Rekursiver DFS-Knoten** (2 Richtungen für Formationen `> 3` Elem., 6 Richtungen sonst); bewertet Zielhexes |
| 11 | `0x0049EF51..0x0049F655` | 1.796 B (`0x704`) | `pf_try_step` | **Rekursiver DFS-Schrittprüfer** für alle Elemente einer Formation; ruft `calc_step_move_cost` (`0x0049F655`) und rekursiv `pf_expand_hex` auf |
| — | `0x004AB780` / `0x004AC23E` | — | `pf_single_element` / `pf_horde` | Spezialisierte Pfadfinder für Einzel-Element-Einheiten (`elem_count == 1`) bzw. Horde-Formation (`active_form == 0x80`) |

### 1.2b Gesamt-Architektur-Diagramm

```text
0x004989BB ──► copmi(side) [0x004024D7]
                │  1. Einheiten sammeln -> g_ai_turn_list[0x604BC0], reset done[]/acted[]
                │  2. Strategie-Flags berechnen (ai_pts/enemy_pts -> UNGENUTZT [AI4]/[AI12])
                │  3. 4 Sortier-Pässe (BP/Dist, Corridor, Mage/Single, Mage-Front) + Hook KIFernkampfZuerst
                │  4. Bis zu 6 Gesamt-Durchläufe (g_ai_pass @ 0x5F1EE0 < 6):
                │       └─ was_soll_ich_tun(uid, cmds[15], &cmd_count) [0x004088D7]
                │            ├─ microcode(uid, cmds, &cmd_count)  [0x00410E08] (1. Aufruf)
                │            ├─ instans_2(uid, cmds, &cmd_count)  [0x0040AD55] (Magie/Merge)
                │            ├─ microcode(uid, cmds, &cmd_count)  [0x00410E08] (2. Aufruf! [AI13])
                │            └─ get_next_geg(uid)                 [0x004068CD]
                │                 └─ test_nah_ok(target)          [0x00407C9C]
                │       └─ if (cmd_count >= 15) MessageBox("Befehlsüberlauf") + exit(0)  [AI1]
                │       └─ switch (cmds[i].opcode)  // 19 Opcodes: DO_NIX..DO_MERGE
                │            ├─ DO_GO/ATTAK/GO_NE/GO_OWN/GO_FRONT ──► dijkstra_wave_path [0x454A30]
                │            │                                     └─► pathfind_reachable [0x49E240]
                │            ├─ DO_MAGIE ──► ai_cast_spell [0x414A87]
                │            └─ DO_MERGE ──► merge_units   [0x44D2B8]
                └─ Zwischen Durchläufen: update_zoc_visibility_map [0x456DFD]
```

---

## 2. Datenstrukturen & Globale KI-/Pfadsuch-Variablen

### 2.1 `AICommand` (`24 B = 0x18`, Stack-Array `cmds[15]` @ `copmi [ebp-0x168]`)

```c
typedef struct AICommand {   // 0x18 Bytes; Array-Größe im Stack von copmi: 15 (0x168 B)
    int32_t x;               // +0x00  Ziel-X (oder Zauber-Arg0)
    int32_t y;               // +0x04  Ziel-Y (oder Zauber-Arg1)
    int32_t elem_id;         // +0x08  Ziel-Element-ID (oder Zauber-Arg2)
    int32_t param;           // +0x0C  Formations-Bitmaske / spell_id (DO_MAGIE) / Richtung (DO_DIR)
    int32_t target_uid;      // +0x10  Ziel-Einheiten-ID (-1 = keins)
    int32_t opcode;          // +0x14  Befehls-Opcode 0..18 (DO_*)
} AICommand;
```

### 2.2 `TargetCandidate` (`24 B = 0x18`, `g_ai_targets[10]` @ `0x00604D50`)

```c
typedef struct TargetCandidate {  // 0x18 Bytes; 10 Slots = 0xF0 Bytes (0x604D50..0x604E3F)
    int32_t target_uid;           // +0x00  -1 = leer
    int32_t score;                // +0x04  Ziel-Score (höher = bevorzugt; s. [AI10])
    int32_t elem_id;              // +0x08  Anvisiertes Element des Gegners
    int32_t dist;                 // +0x0C  Hex-Distanz zum Ziel
    int32_t target_x;             // +0x10  Ziel-Hex X
    int32_t target_y;             // +0x14  Ziel-Hex Y
} TargetCandidate;
```

### 2.3 Relevante KI- & Pfadsuch-Globals

| Adresse | Typ | Name / Bedeutung |
|---|---|---|
| `0x004EB1A1` | `uint8_t[...]` | Fraktions-Steuerflag (`[side*4 + 0x4EB1A1] & 0x02` → menschlich/überspringe `copmi`) |
| `0x004F9763` | `uint8_t` | Debug-Pause-Flag (`& 0x40` → `Sleep(1)`-Schleife nach `was_soll_ich_tun`) |
| `0x004F9766` | `uint8_t` | KI-Abbruchflag (`& 0x10` → sofortiger Ausstieg aus `copmi`) |
| `0x004F9EC8` | `int16_t` | **`g_pf_target_uid`** (`>= 0` = Einheit, `-2` = nächstes Ziel, `-3` = Spezial, `-1` = frei) |
| `0x004F9ECC` | `int16_t` | **`g_pf_busy`** (Re-Entranz-Sperre für `pathfind_reachable_hexes`) |
| `0x004F9ED0` | `int16_t` | **`g_pf_best_cost`** (niedrigster `g_pf_cost_map`-Wert im Modus `target == -2`) |
| `0x004F9ED4` | `int16_t` | **`g_pf_best_score`** (bester Angriffs-Hex-Score im Modus `target >= 0`; Bug `[AI14]`) |
| `0x004F9F28` | `int32_t` | `ai_posture` (0=Ausgeglichen, 1=Überlegen, 2=Unterlegen) — **UNGENUTZT `[AI12]`!** |
| `0x004F9F30` | `int32_t` | Zuletzt neu erzeugte/gesplittete `uid` (für `DO_UNIT_NEW` / `DO_C_UNIT_NEW`) |
| `0x0054BCE0` | `uint32_t` | Re-Entranz-/Debug-Bitmaske (`0x04` pf, `0x08` expand, `0x20` copmi, `0x800` step, `0x10000000` instans_2, `0x20000000` microcode, `0x40000000` was_soll) |
| `0x0054BCE4` | `uint8_t*` | Sicht-/ZOC-/Hex-Kanten-Bitmaskenkarte (aktualisiert von `0x00456DFD`) |
| `0x0056BBAC` | `int32_t` | `ai_outnumbered_flag` — **UNGENUTZT `[AI12]`!** |
| `0x0056C5E0`/`E4` | `int16_t` | Ziel-Koordinaten `(g_pf_goal_x, g_pf_goal_y)` |
| `0x005721B4` | `uint8_t*` | **Geteilter Pfadsuch-Puffer** (`map_tiles` B): `best_ap[]` in DFS **und** `dist_lo[]` in `dijkstra_wave_path` |
| `0x00572BE0`/`E4` | `int16_t` | **`(g_pf_best_x, g_pf_best_y)`** (Ergebnis-Zielhex der Pfadsuche; Bug `[AI5]`) |
| `0x00572C08` | `int32_t` | Spezialmodus-Flag (`1`, wenn `uid < 0` an `pathfind_reachable_hexes` übergeben) |
| `0x005864A0` | `int32_t` | **Globaler Element-Schleifenindex** in `pf_expand_hex` / `pf_try_step` |
| `0x005867F8` | `int32_t` | Globaler Zähler passierbarer/verbesserter Elemente in `pf_try_step` (Bug `[AI6]`) |
| `0x005CAC40` | `int32_t` | `ai_army_points` — **UNGENUTZT `[AI12]`!** |
| `0x005EF658` | `int32_t[]` | Ziel-Hex-Indizes der Formationselemente für den aktuellen DFS-Schritt |
| `0x005EF724` | `int32_t` | Globaler aktiver Pfadsuch-`uid` (verursacht `[MT5]` in `calc_step_move_cost`, in `combat_fixes.c` behoben) |
| `0x005F09E4` | `uint8_t*` | `dist_hi[]` (High-Byte der 16-Bit-Distanz in `dijkstra_wave_path`, `map_tiles` B) |
| `0x005F09F8` | `uint8_t*` | `cost_map[]` / `parent_dir[]` (`0xFF` = unbesucht, `map_tiles` B) |
| `0x005F1414` | `int32_t` | Minimale Rest-AP für Formationen (`(bp - base_cost) * 2` falls `StaticUnit+0x18 != 0`) |
| `0x005F1490` | `int32_t` | `g_pf_best_dist2` (Initialwert `100.000.000 = 0x05F5E100`) |
| `0x005F1DB0` | `uint8_t[200]` | `ai_target_assignment[uid]` (`0xFF` = kein Ziel; Grenze 200 `[AI15]`) |
| `0x005F1EE0` | `int32_t` | Aktueller `copmi`-Durchlauf (`0..5`, max. 6 Durchläufe) |
| `0x005F20B0` | `int32_t` | `enemy_army_points` — **fehlerhaft `[AI4]` & UNGENUTZT `[AI12]`!** |
| `0x005F87D0` | `uint8_t*` | Belegungskarte pro Hex (`owner_uid`, `0xFF` = frei) |
| `0x005FA148` | `StaticUnit*` | Zeiger auf aktuelle Einheit im Pathfinder |
| `0x00604BC0` | `int16_t[992]` | `g_ai_turn_list[]` (`0x7C0` B bis `0x00605380`) |
| `0x00605380` | `int16_t[200]` | `g_ai_acted[uid]` (`0x190` B bis `0x00605510`; `[AI15]`) |
| `0x00605510` | `int16_t` | `g_ai_turn_list_len` (Anzahl Einträge in `0x00604BC0`) |
| `0x00605520` | `int16_t[200]` | `g_ai_done[uid]` (`0x190` B bis `0x006056B0`; `[AI15]`) |
| `0x006056B0` | `int16_t` | Aktueller Schleifenindex `i` in `copmi` (direkt hinter `g_ai_done[199]`!) |

---

## 3. KI-Zug-Orchestrator `copmi` (`0x004024D7..0x00405B34`)

### 3.1 Ablauf & Sortier-Pässe

```c
void copmi(int16_t side) {
    if (g_faction_flags[side] & 0x02) return;   // Menschliche Seite
    memset(g_ai_target_assignment, 0xFF, 200);
    g_ai_army_pts = g_enemy_army_pts = 0;
    g_ai_turn_list_len = 0;

    // 1. Einheiten sammeln & Armeestärke summieren (Bug [AI4]!)
    for (int uid = 0; uid < g_unit_count; uid++) {
        if ((U[uid].owner == side && U[uid].elem_count > 0 && !D[uid].dead && D[uid].ap > 6)
         || (U[uid].owner == 0    && U[uid].elem_count > 0 && !D[uid].dead)) {
            g_ai_turn_list[g_ai_turn_list_len++] = uid;
            g_ai_acted[uid] = g_ai_done[uid] = 0;
            g_ai_army_pts += U[uid].points;     // uint16 @ +0x47 (0x56C66F)
        } else if (U[uid].elem_count > 0) {
            // [AI4] Eigene Einheiten mit ap <= 6 oder dead != 0 landen HIER als Gegner!
            g_enemy_army_pts += U[uid].points;
        }
    }

    // 2. Strategie-Modus (komplett UNGENUTZT [AI12]!)
    if (abs(g_enemy_army_pts - g_ai_army_pts) < g_ai_army_pts / 5)
        g_ai_posture = 0;                       // ±20% ausgeglichen
    else if (g_enemy_army_pts - g_enemy_army_pts / 10 <= g_ai_army_pts)
        g_ai_posture = 1;                       // KI überlegen
    else if (g_ai_army_pts - g_ai_army_pts / 10 <= g_enemy_army_pts)
        g_ai_posture = 2;                       // KI unterlegen
    g_ai_outnumbered = (g_ai_army_pts - g_ai_army_pts / 10 > g_enemy_army_pts) ? 1 : 0;

    // 3. Vier verschachtelte O(N³)/O(N²)-Sortier-Pässe (vor Hook KIFernkampfZuerst @ 0x00402D23)
    //    Pass 1 (0x40280A): tauscht (i, j<i) falls u1.bp >= u2.bp && u1.bp/2 > dist(u1, u2) && u2.owner != 0
    //                       (keine strenge schwache Ordnung! Tauscht gleichschnelle Nachbarn hin & her)
    //    Pass 2 (0x4029BC): tauscht (i, j<i) falls !is_unit_blocking_corridor(u1, u2)  [AI9]
    //    Pass 3 (0x402AAF): zieht Magier (+0x15!=0), Einzel-Elem. (+0x06==1), Multi-Hex (+0x2E>0) nach vorn
    //    Pass 4 (0x402C38): zieht Magier (+0x15!=0) explizit vor Nicht-Magier

    // [dplayx.c Hook @ 0x00402D23]: KIFernkampfZuerst (Artillerie -> Magier -> Fernkampf -> Inf. -> Kav.)
    g_ai_pass = 0;                              // 0x005F1EE0
    do {
        for (int i = 0; i < g_ai_turn_list_len; i++) {
            int uid = g_ai_turn_list[i];
            if (g_ai_done[uid] != 0) continue;
            if (!is_enemy(uid) && U[uid].owner != 0) continue;
            if (U[uid].elem_count <= 0) continue;
            if (g_ai_abort_flag & 0x10) return;

            AICommand cmds[15];                 // [ebp-0x168], 360 B
            int cmd_count = 0;
            memset(cmds, 0, sizeof(cmds));
            if (was_soll_ich_tun(uid, cmds, &cmd_count) == -1)
                goto next_unit;
            if (cmd_count >= 15) {              // [AI1] ZU SPÄT! Stack ist bereits überschrieben!
                MessageBoxA(0, "Befehlsüberlauf", "Fehler", 0);
                exit(0);
            }
            if (g_ai_pass > 3) g_ai_done[uid]++;
            if (cmd_count > 0) g_ai_done[uid]++;
            for (int k = 0; k < cmd_count; k++)
                exec_ai_command(uid, &cmds[k]);
        next_unit:
            if (g_show_mode != 1) ui_refresh(-1);
        }
        if (any_undone_units() && g_ai_pass++ < 5) {
            update_zoc_visibility_map(side);    // 0x00456DFD
            ui_refresh(-1);
            continue;
        }
        break;
    } while (1);
}
```

### 3.2 Vollständige `DO_*`-Befehlstabelle (`0x00402F6A..0x00403057`, Jump-Table `0x004059F8`)

| Opcode | Name (Original-String) | Handler-VA | Größe | Verhalten / aufgerufene Kernfunktionen |
|---|---|---|---|---|
| `0` | `DO_NIX` | `0x00403175` | 5 B | No-Op |
| `1` | `DO_GO` | `0x00403190` | 2.824 B | Bewegung/Formation/Anmarsch (`dijkstra_wave_path`, `pathfind_reachable_hexes`, `change_formation`, `consume_ap`) |
| `2` | `DO_ATTAK` | `0x00403190` | *(geteilt)* | Nahkampf-Anmarsch & Angriff (selber Block wie `DO_GO` / `DO_GO_SLOW`) |
| `3` | `DO_SHOOT` | `0x00403C98` | 1.451 B | Fernkampf/Artillerie auf Ziel (`0x46433F`, `0x460F89`, `0x46508F`, `0x461089`, `0x4B18B1`, `0x4B1480`) |
| `4` | `DO_FORM` | `0x004044AF` | 71 B | Formationswechsel (`0x414468`, `change_formation @ 0x4A5E31`, `0x4B1480`) |
| `5` | `DO_DIR` | `0x004044F6` | 56 B | Ausrichtung drehen (`0x414468`, `0x421A73`) |
| `6` | `DO_HALTEN` | `0x0040317A` | 22 B | Haltung auf `'H'` (`0x48`) setzen (`0x4B18B1`) |
| `7` | `DO_FIRE` | `0x0040452E` | 56 B | Spezieller Feuer-/Salven-Befehl (`0x414468`, `0x41ED06`, `0x4B1480`) |
| `8` | `DO_SHOOT2` | `0x00404243` | 527 B | Sekundär-/Nachschuss (`0x4A80F5`, `0x46508F` ×2, `0x4B1480`) |
| `9` | `DO_MAGIE` | `0x00404452` | 93 B | `ai_cast_spell(cmd.param, uid, cmd.target_uid, cmd.x, cmd.y)` @ `0x00414A87`, dann `consume_ap` |
| `10` | `DO_GO_NE` | `0x00404566` | 2.140 B | Marsch zum nächsten Feind (`0x41EE74(100)`, `0x46BA7F(..., 0x4205BE)`, `dijkstra_wave_path`, `pathfind_reachable_hexes`) |
| `11` | `DO_C_UNIT` | `0x00405773` | 120 B | Aktive Einheit auf `cmd.target_uid` umschalten (Bugs `[AI7]`!) |
| `12` | `DO_C_UNIT_NEW` | `0x00405957` | 135 B | Aktive Einheit auf `0x004F9F30` umschalten (Bug `[AI7]`!) |
| `13` | `DO_INS_UNIT` | `0x00405719` | 90 B | Fügt `cmd.target_uid` hinter Index `i` in `0x604BC0` ein und erhöht `0x605510` |
| `14` | `DO_GO_FRONT` | `0x00405622` | 247 B | Kurzer Vorstoß über `pathfind_reachable_hexes` (`0x49E240`, `0x44465B`, `0x4B15C9`) |
| `15` | `DO_GO_SLOW` | `0x00403190` | *(geteilt)* | Langsamer Marsch (selber Block wie `DO_GO`) |
| `16` | `DO_GO_OWN` | `0x00404DC2` | 2.144 B | Fast identische Copy-Paste-Variante von `DO_GO_NE`: Marsch zu eigener Einheit (`0x41EE74(300)`, `0x46BA7F(..., 0x4204B9)`) |
| `17` | `DO_UNIT_NEW` | `0x004057EB` | 364 B | Fügt `0x004F9F30` in `0x604BC0` ein — **ohne `0x605510++` & falscher Index in `0x605520`/`0x605380`!** (`[AI2]`, `[AI7]`) |
| `18` | `DO_MERGE` *(ohne String)* | `0x004030A9` | 204 B | Falls `hex_dist(uid, target) <= 7`: verschmilzt kleinere in größere Einheit (`0x0044D2B8`), `consume_ap`, `restore_formation_after_rally` (`0x004A5C39`) |

---

## 4. Zielbewertung (`get_next_geg`), Taktik (`was_soll_ich_tun`) & Magie (`instans_2`)

### 4.1 `get_next_geg(int16_t self_uid)` (`0x004068CD..0x00407C9C`)

1. **Reichweiten-Bestimmung (`0x00406913..0x004069C0`):**
   - Artillerie (`ranged_type == 7 || 8`): `min_range = U+0x26`, `max_range = U+0x28` (Fallback `U+0x27`, dann `U+0x26`).
   - Fernkampf (`ranged_type == 1..3`): `min_range = U+0x25`, `max_range = U+0x29` (Fallback-Kette).
2. **Basis-Score (`0x00407201..0x00407323`) — Bugs `[AI10]`, `[AI15]`:**
   ```c
   // [ebp-0x1C] = int16_t score (HOEHER = BESSER in 0x004078A9!)
   if (target->initial_elems > 1)
       score = (target->elem_count * 100) / target->initial_elems;   // [AI10]: 100% HP = 100, 10% HP = 10!
   else if (target->max_hp > 0)
       score = (target->elem[0].hp * 100) / target->max_hp;
   if (!is_enemy(target_uid))
       score /= 2;

   // [dplayx.c Hook @ 0x004072A4]: KIFernkampfZielPrioritaet (+45 Art., +35 Mag., +25 FK, +15 angeschlagen, clamp 300)

   int assigned_to_target = 1;
   for (int j = 0; j < 200; j++)                 // [AI15]: harte Grenze 200
       if (g_ai_target_assignment[j] == target_uid)
           assigned_to_target++;
   score = (score * 100) / assigned_to_target;   // Fokus-Dämpfung: 2. KI teilt Score durch 2, 3. durch 3!
   ```
3. **Einfüge-/Vergleichs-Kriterien in `g_ai_targets[10]` (`0x00407323..0x0040795A`):**
   - Leerer Slot (`target_uid == -1`) → direkt einsetzen.
   - Fernkämpfer bevorzugen aktive Gegner gegenüber `'N'` (`0x4E`) innerhalb `4/3 * max_range`.
   - **`0x00407839..0x004078B0` (Bug `[AI3]`!):**
     ```c
     // Original liest fälschlich target->bp ([ebp-0x48]) statt self->bp ([ebp+0x08])!
     if (dist < best.dist && target->bp / 2 > dist)
         insert_at(slot);
     else if (abs(best.dist - dist) < target->bp / 3 && best.score < score) // Hook @ 0x40788D: /3 -> /1
         insert_at(slot);
     ```
4. **Gemerktes Prioritätsziel (`0x004079D0..0x00407B00`):**
   - Falls `StaticUnit[self_uid]+0x36 != 0xFF` (gespeichertes Ziel / letzter Angreifer), sichtbar (`0x00423A44`), `elem_count > 3` (oder Boss `+0x05 == 1`), in Reichweite (`1.5 * self.bp` oder `2 * max_range`), nicht `'X'` und `test_nah_ok(target) != 0` → wird an **`g_ai_targets[0]`** erzwungen.

### 4.2 `was_soll_ich_tun` (`0x004088D7..0x0040AD31`) — Vorrücken & Formation

- Ruft nacheinander `microcode()` → `instans_2()` → *(redundant erneut)* `microcode()` (`[AI13]`) → `get_next_geg()` auf.
- **Formationswechsel & Angriff (`0x0040A210..0x0040A47A`):**
  - `0x0040A224`: Wenn `bp / 2 > hex_dist(uid, target)` und Einheit in Formation `0` oder `0x80` und `allowed_forms & 0x10`, wird `pathfind_reachable_hexes(uid)` testweise mit `active_form = 0x10` ausgeführt. Bei Erfolg wird `DO_FORM(0x10)` emittiert.
  - `0x0040A433`: Wenn `bp / 2 < hex_dist(uid, target)` → `DO_GO (1)`, sonst → `DO_ATTAK (2)`.
  - **`dplayx.c`-Hooks (`KIAggressivesVorruecken`, `KIFernkampfSchutz`):** ersetzen `sar ebx, 1` durch `bp` für Nahkämpfer (behalten `bp / 2` für Fernkämpfer/Magier).

### 4.3 `instans_2` (`0x0040AD55..0x00410E08`) — KI-Magie & Einheiten-Verschmelzung

- **Unterstärke-Merge:** Wenn `initial_elems >= 6 && elem_count <= (initial_elems * 2) / 3` (`0x0040ADDB..0x0040AE39`), sucht die KI befreundete Einheiten zum Zusammenführen (`DO_GO_OWN` 23×, `DO_MERGE` 2×).
- **Hardcodierter Spezialfall `"schlitten"` / `"SCHLITTEN"` (`0x0040BCB4..0x0040BD58`):** castet bei Distanz `< 7` automatisch `0x87E` (*Schnelle Kufen*).
- **Vollständige Liste aller 32 `DO_MAGIE`-Zauberaufrufe (`0x09`) in `instans_2`:**

| Schule / Kontext | Zauber-IDs (mit Referenz zu `02c_magic_spells_items.md`) |
|---|---|
| **Eis / Ork / Chaos** | `0x87E` (Schnelle Kufen), `0x87F`, `0x880`, `0x881`, `0x882` (Purpurene Aura), `0x883` (Furienwut), `0x884`, `0x889` (2×), `0x88C` (2×) |
| **Nekromantie / Untote** | `0x893` (Knochenschild), `0x894` (2×), `0x896` (Schnelles Gebein, 2×; prüft im Wechsel `0x895` Knöcherner Trutz) |
| **Licht / Kleriker / Anti-Untote** | `0x859` (Knochenbann), `0x85A` (2×), `0x85C`, `0x85D` (2×), `0x85E`, `0x861` (2×), `0x862`, `0x863` |
| **Imperium / Schutz-Buffs** | `0x84C` (Annakors Schutz), `0x84D`, `0x84E` (Magischer Schild), `0x84F` (Magische Parade, 2×; Kontext prüft auch `0x854` Meridas Kind & `0x857` Heilige Stärke) |

*(Hinweis: Beim KI-Zaubern gilt die abweichende Switch-2-Mana-Kosten-Tabelle — siehe `[SM4]` in `02c_magic_spells_items.md`.)*

---

## 5. Pfadfindung im Detail

`dw1.exe` nutzt **kein A\***, sondern **zwei grundverschiedene Algorithmen** (plus zwei Spezial-Einstiege für Einzel-Element & Horde):

### 5.1 Iterativer Bucketed-Cost-Wavefront-BFS: `dijkstra_wave_path` (`0x00454A30..0x00455A60`)

- **Datenstrukturen:**
  - Zwei alternierende Stack-Queues à **1.024 `uint32_t`-Einträge** (`[ebp-0x1044]` und `[ebp-0x2048]`, Stack-Frame `0x20AC` B).
  - Jedes Element kodiert `(delay << 16) | hex_idx`.
  - 16-Bit-Restbudget aufgeteilt auf `g_pf_dist_hi[hex]` (`0x5F09E4`) und `g_pf_dist_lo[hex]` (`0x5721B4`), **Startwert `20.000` (`0x4E20`)** abwärts zählend.
  - `0x5F09F8[hex]`: Vorgänger-Richtung / besucht (`0xFF` = unbesucht).
- **Kosten-Quantisierung (`0x00455232..0x004552A4`):**
  - `cost = calc_step_move_cost(to, from, uid, elem0)`; feindliche Hexes erhalten `cost = 99` (`0x63`); `cost > 24` (`0x18`) wird verworfen.
  - `delay = (cost <= 3) ? 0 : (cost <= 6) ? 1 : (cost <= 9) ? 2 : 3`.
  - In jeder Welle wird `delay > 0` um `1` dekrementiert und in `next_q` zurückgestellt.
- **Formations-Breitenprüfung (`0x00454ECD..0x004551D3`):** Für Einheiten mit `> 1` Element (nicht Horde `0x80`, nicht fliegend) werden zusätzlich die Flankenhexes (`(dir + 5) % 6` bzw. `(dir + 1) % 6`) geprüft und Terrain `0x0D` gemieden.
- **Abbruch- & Schwachstellen (`[AI11]`):**
  - `next_count >= 1024` verwirft weitere Frontier-Hexes lautlos (Stuck-/Umweg-Gefahr auf großen offenen Karten!).
  - `0x00454EB9`: auf sehr kleinen Karten (`map_tiles <= 1024`) bricht `next_count >= map_tiles` die Suche komplett ab.
  - `0x004552B6`: bricht sofort beim ersten Treffen von `(goal_x, goal_y)` ab, auch wenn günstigere verzögerte Pfade noch in der Queue warten.

### 5.2 Rekursiver Multi-Element-DFS: `pathfind_reachable_hexes` (`0x0049E240..0x0049F655`)

- **Drei Pfade im Dispatcher (`0x0049E824..0x0049E900`):**
  1. `elem_count == 1` → `pf_single_element(uid, ap, 0)` @ `0x004AB780`
  2. `active_form == 0x80` (Horde) → `pf_horde(uid, ap)` @ `0x004AC23E`
  3. Sonst (Multi-Element-Formation) → `pf_expand_hex(ap, anchor_x, anchor_y)` @ `0x0049EAF3` ↔ `pf_try_step(ap, x, y, dir)` @ `0x0049EF51`
- **Verzweigungsfaktor (`0x0049EE4F..0x0049EF45`):**
  - Formation mit `> 3` Elementen (und `+0x2E == 0`): expandiert **nur 2 Vorwärtsrichtungen** (`facing`, `(facing + 1) % 6`).
  - Kleine Einheiten (`<= 3` Elem.) oder Multi-Hex-Kreaturen (`+0x2E != 0`): expandieren **alle 6 Richtungen**.
- **Pruning (`0x0049F14D..0x0049F1FD`):**
  - Keine Open-/Closed-List, sondern `uint8_t best_ap[map_tiles]` (`0x5721B4`).
  - Wenn `best_ap[new_hex] > best_ap[old_hex] && best_ap[old_hex] != 0`, wird `step_cost = 0` gesetzt (erlaubt das Nachrücken hinterer Formationselemente auf eben geräumte eigene Hexes ohne doppelte Geländekosten).
- **Distanz-Heuristik (`0x0049EBBB..0x0049EC1C`):**
  ```c
  int dx = (x - target_x) * 6 - (((y - target_y) & 1) ? 3 : 0); // asymmetrisch [AI14]
  int dy = (y - target_y) * 5;
  int dist2 = dx * dx + dy * dy;
  ```
- **Entstehung des `Befehlsüberlauf` (`0x00402ECF`):**
  - `copmi` reserviert exakt **15 Slots (`0x168` B)** auf dem Stack (`[ebp-0x168]`).
  - Weder `was_soll_ich_tun` (23× `(*cmd_count)++`), noch `instans_2` (82×), noch `microcode` (19×) prüfen `*cmd_count < 15` (**124 ungeschützte Inkremente**).
  - Durch das Aneinanderhängen von Befehlen aus `microcode` → `instans_2` → *(2×)* `microcode` → `was_soll_ich_tun` kann `*cmd_count >= 15` werden → **Stack-Corruption in `copmi`**, *bevor* `0x00402EC2` überhaupt prüft!

---

## 6. Bug-Register

### 6.1 Bereits behobene / erweiterte KI-Punkte (`dplayx.c` / `combat_fixes.c`)

| ID / Modul | VA | Status | Kurzbeschreibung |
|---|---|---|---|
| `KIFernkampfZuerst` | `0x00402D23` | **Erledigt** (`dplayx.c`) | Sortiert `0x604BC0` (Artillerie → Magier → Fernkampf → langsame Inf. → schnelle Kav.). |
| `KIBefehlsueberlaufBeheben` | `0x00402ECF` | **Workaround aktiv** (`dplayx.c`) | Verhindert `MessageBoxA` + `exit(0)` durch Sprung nach `0x00405A54` — *Ursache `[AI1]` (Stack-Overflow vor der Prüfung) bleibt offen!* |
| `KIFernkampfZielPrioritaet` | `0x004072A4` | **Erledigt** (`dplayx.c`) | Vergibt Konfigurations-Boni (`+45` Geschütz, `+35` Magier, `+25` FK, `+15` angeschlagen), clamped auf `300`. |
| `KIKoordinierterFokus` | `0x0040788D` | **Erledigt** (`dplayx.c`) | Erweitert Fokus-Auswahlradius in `get_next_geg` von `bp / 3` auf `bp / 1` (`mov ebx, 3` → `1`). |
| `KIAggressivesVorruecken` / `KIFernkampfSchutz` | `0x0040A224`, `0x0040A433` | **Erledigt** (`dplayx.c`) | Nutzt `bp` statt `bp / 2` für Nahkampf-Vormarsch/Formationswechsel `0x10`; behält `bp / 2` für FK/Magier. |
| `[MT2]` / `[MT5]` | `0x00408273`, `0x0040872C`, `0x0049FA4F` | **Erledigt** (`combat_fixes.c`) | Korrigierte MP-Paketpuffer in `rout_unit` & `uid`-Parameter in `calc_step_move_cost` (s. `03_morale_formation_terrain.md`). |

### 6.2 Neu entdeckte Bugs (`[AI1]..[AI16]`)

| ID | Schweregrad | VA | Original-Bytes | Befund / Disassembly-Nachweis | Auswirkung & Fix-Vorschlag |
|---|---|---|---|---|---|
| **`[AI1]`** | **Kritisch** | `0x00402EC2..0x00402EE5` (+ 124 Sites) | `83 bd 7c fe ff ff 0f 0f 8c 1e 00 00 00` | **Stack-Buffer-Overflow bei `AICommand cmds[15]`:** `copmi` prüft `cmd_count >= 15` erst *nach* `was_soll_ich_tun()`. In `was_soll_ich_tun` (23×), `instans_2` (82×) und `microcode` (19×) fehlt jede Grenze gegen `15` (`inc dword ptr [eax]`). | Überschreibt `copmi`-Stackframe bei komplexen Zügen (z. B. Magier/Skript-Kombos). **Fix:** Hook/Guard vor `cmd`-Writes (`if (*cmd_count >= 15) return`) oder `cmds[64]` in `copmi` (Heap/Static) allokieren. |
| **`[AI2]`** | **Kritisch** | `0x00405858..0x00405948` | `0f bf 05 10 55 60 00 0f bf 0d b0 56 60 00 2b c1 ...` (`0x4058AE`: `8d 04 45 22 55 60 00`) | **Turn-Listen-Korruption in `DO_UNIT_NEW`:** `memmove` schiebt `0x604BC0` nach rechts, **inkrementiert `0x605510` (`list_len`) aber nicht** — außerdem werden `g_ai_done` (`0x605520`) und `g_ai_acted` (`0x605380`) per **Listen-Index `0x6056B0` statt `uid`** verschoben! | Letzte KI-Einheit im Zug fällt lautlos weg; `done`/`acted`-Flags völlig unbeteiligter Einheiten werden korrumpiert. **Fix:** `inc word [0x605510]` ergänzen und `0x605520[new_uid] = 0; 0x605380[new_uid] = 0;` setzen (statt `memmove`). |
| **`[AI3]`** | **Hoch** | `0x00407839..0x00407895` | `8b 45 b8 8b c8 8d 04 40 8d 04 81 33 c9 8a 8c c0 3f c6 56 00` | **Falsche Einheit in `get_next_geg`:** An `0x407839` und `0x407879` wird `[ebp-0x48]` (**`target_uid`**) statt `[ebp+0x08]` (**`self_uid`**) geladen, um `bp/2 > dist` und `abs(best_dist - dist) < bp/3` zu prüfen. | Langsame KI-Truppen jagen schnelle Kavallerie quer über die Karte; schnelle KI-Kavallerie unterschätzt eigene Reichweite gegen langsame Magier. **Fix:** Beide `mov eax, [ebp-0x48]` auf `movsx eax, word ptr [ebp+0x08]` patchen (verträgt sich mit `KIKoordinierterFokus` @ `0x40788D`). |
| **`[AI4]`** | **Hoch** | `0x004025F4..0x00402736` | `0f 8f 58 00 00 00` (`jg 0x402652`) | **Eigene Einheiten als Gegnerstärke gezählt:** Eigene KI-Einheiten mit `ap <= 6` oder `dead != 0` fallen an `0x4025F4` durch `0x4025FA` (`owner == 0` falsch) in `0x4026F9` und addieren ihre Punkte zu `enemy_army_points` (`0x5F20B0`). | Verfälscht das Stärkeverhältnis `ai_pts` vs. `enemy_pts` (relevant, sobald `[AI12]` aktiviert wird). **Fix:** In `0x4026F9` zusätzlich `owner != side` prüfen. |
| **`[AI5]`** | **Hoch** | `0x0049F5A9..0x0049F5B5` | `8b 45 0c 66 a3 e0 2b 57 00 8b 45 10 66 a3 e4 2b 57 00` | **Vorgänger- statt Ziel-Hex gespeichert (`pf_try_step`):** Bei besserem Treffer in `g_pf_cost_map[new_hex]` schreibt `pf_try_step` die Parameter `(x, y)` (`[ebp+0x0C]`, `[ebp+0x10]`) statt `(new_x, new_y)` (`0x5CAC48`, `0x5CAC4C`) in `g_pf_best_x/y`. | KI-Einheiten bleiben beim Annähern an das Ziel ein Feld zu früh stehen bzw. wählen das Vorgängerfeld. **Fix:** `0x5CAC48`/`0x5CAC4C` (bzw. Anker-Koordinate nach Schritt) nach `0x572BE0`/`0x572BE4` schreiben. |
| **`[AI6]`** | **Hoch** *(latent)* | `0x0049F5E0..0x0049F5F0` | `a1 48 a1 5f 00 33 c9 8a 48 06 3b 0d f8 67 58 00 0f 84 50 00 00 00` | **Horde-Mismatch im Rekursions-Abbruch (`pf_try_step`):** Prüft `unit->elem_count == g_pf_blocked_count` statt `n_elems` (`1` für Horde `0x80`, wie an `0x49EF97`/`0x49F389`/`0x49F3DC`). | Derzeit durch Dispatcher `0x49E8AB` (`call pf_horde @ 0x4AC23E`) abgefangen; bei direktem Aufruf mit Horde (`elem_count > 1`) wäre das `best_ap`-Pruning deaktiviert → exponentielle Rekursion / Stack-Overflow. **Fix:** `[ebp-0x14]` (`n_elems`) statt `unit->elem_count` vergleichen. |
| **`[AI7]`** | **Mittel** | `0x00405773`, `0x00405818`, `0x00405984` | `8a 8c c0 2a c6 56 00 85 c9 0f 8e ...` | **Falsches Struct-Feld (`race` statt `elem_count`) & fehlender `< 0`-Check:** `DO_C_UNIT`, `DO_UNIT_NEW` und `DO_C_UNIT_NEW` prüfen `StaticUnit+0x02` (`race` @ `0x56C62A`) `> 0` statt `+0x06` (`elem_count` @ `0x56C62E`). `DO_C_UNIT` (`0x405773`) prüft zudem nicht `target_uid >= 0`. | Tote Einheiten mit `race > 0` werden als aktiv geschaltet; negatives `target_uid` in `DO_C_UNIT` liest vor `0x56C628`. **Fix:** Offset `0x2A` → `0x2E` patchen (`0x56C62E`) und `target_uid >= 0` prüfen. |
| **`[AI8]`** | **Mittel** | `0x004142D2..0x004142EA` | `85 c0 0f 84 0c 00 00 00` | **Odd-Row-Hex-Paritäts-Bug (`check_hex_ring_around_unit`):** Prüft `elem.dy != 0` (`test eax, eax`) statt `elem.dy & 1` (`test al, 0x1`). | Bei ungeraden Anker-Zeilen und Elementen mit geradem `dy != 0` (`±2, ±4`) ist `x` um 1 Hex nach links verschoben → falsche Ring-Treffer in `microcode`. **Fix:** `85 c0` → `a8 01` (`test al, 0x1`). |
| **`[AI9]`** | **Mittel** | `0x0040220E..0x004024BF` | `8b 45 f0 b9 06 00 00 00 83 c0 02 99 f7 f9 89 55 f0` | **Zustandsverschleppung in `is_unit_blocking_corridor`:** `dir` (`[ebp-0x10]`) wird pro Element dauerhaft um `+2 mod 6` gedreht und `(ex, ey)` zwischen 1. und 2. Strahl nicht zurückgesetzt. | Jedes Element prüft ein anderes, rotiertes Richtungspaar; der 2. Strahl startet an der Spitze des 1. Strahls statt am Element → chaotische Sortier-Ergebnisse in `copmi` Pass 2. **Fix:** `dir` & `(ex, ey)` innerhalb der Element-Schleife zurücksetzen. |
| **`[AI10]`** | **Mittel** | `0x00407201..0x0040726C` | `c1 e0 02 8d 04 80 8d 04 80 ... f7 fb` | **Invertierte HP-Heuristik in `get_next_geg`:** Basis-Score ist `alive * 100 / initial` bzw. `hp * 100 / max_hp`, aber `0x4078A9` bevorzugt den *höheren* Score. | Ungemoddete KI fokussiert voll gesunde Gegner statt fast besiegte Einheiten abzuräumen (von `KIFernkampfZielPrioritaet` teilweise kompensiert). **Fix:** Optional `score = 100 - score` (oder Konfigurations-Flag). |
| **`[AI11]`** | **Mittel** | `0x00454CD0`, `0x00454EB9`, `0x00455285`, `0x004552B6` | `81 7d e0 00 04 00 00` | **Feste 1.024-Frontier-Grenze & Early-Exit (`dijkstra_wave_path`):** Überschreitet `next_count` 1.024, werden Hexes lautlos verworfen; auf kleinen Maps (`map_tiles <= 1024`) bricht `0x454EB9` komplett ab; `0x4552B6` stoppt bei erstem Zielkontakt vor verzögerten günstigeren Wellen. | KI findet auf großen offenen Maps mitunter keinen Pfad oder läuft Umwege. **Fix:** Dynamische Heap-Queue (oder Ringpuffer) + Zielkosten-Relaxation bis Wave-Ende. |
| **`[AI12]`** | **Mittel** | `0x00402766..0x00402807` | — | **Unvollendetes Strategie-System:** `ai_posture` (`0x4F9F28`), `ai_outnumbered` (`0x56BBAC`), `ai_pts` (`0x5CAC40`), `enemy_pts` (`0x5F20B0`) werden in `copmi` berechnet, haben aber im gesamten Binary **0 Lese-Referenzen**. | KI passt Aggressivität nie an Über-/Unterlegenheit an. **Fix:** Optional nach Korrektur von `[AI4]` in `was_soll_ich_tun` / `get_next_geg` auswerten. |
| **`[AI13]`** | **Niedrig** | `0x004089EA..0x004089F9` | `8b 45 10 50 8b 45 0c 50 8b 45 08 50 e8 0f 84 00 00` | **Redundanter Doppelaufruf:** `was_soll_ich_tun` ruft `microcode()` vor und *erneut* nach `instans_2()` auf, falls beide `<= 0` liefern. | Doppelte CPU-Zeit & erhöhtes Risiko für `[AI1]`, falls `microcode` Teilbefehle schreibt und `0` liefert. **Fix:** Zweiten Aufruf entfernen (zu `0x408A2D` springen). |
| **`[AI14]`** | **Niedrig** | `0x0049EB6C..0x0049EB85`, `0x0049EBE7`, `0x0049ECDD`, `0x0049F2E5..0x0049F2F8` | `a0 d4 9e 4f 00` / `33 c9 8a c8` | **`uint8_t`-Trunkierung & asymmetrische Hex-Distanz:** `0x4F9ED4`/`0x4F9ED0` als `int16_t` geprüft, aber als `uint8_t` verglichen; `ap_left - step_cost` in `pf_try_step` für Sekundär-Elemente (`1..n-1`) per `mov cl, al` auf `0..255` gewrappt; `((y - ty) & 1) ? 3 : 0` ignoriert Vorzeichen/Parität der Zielzeile. | Suboptimale Zielhex-Wahl bzw. leicht verzerrte Diagonal-Heuristik im DFS. **Fix:** `movsx`/signed 32-Bit-Vergleiche und exakte Hex-Abstandsformel (`0x0041EAB1`). |
| **`[AI15]`** | **Niedrig** | `0x004026A4..0x004026CF`, `0x004072C1` | `81 7d f4 c8 00 00 00` | **Harte 200-Einheiten-Grenze:** `g_ai_target_assignment` (`0x5F1DB0`), `g_ai_acted` (`0x605380`) und `g_ai_done` (`0x605520`) sind nur 200 Einträge groß — `g_ai_done[200]` überschreibt direkt `0x6056B0` (den `copmi`-Schleifenindex!). | Bei Szenarien mit `>= 200` Einheiten (inkl. Beschwörungen) sofortiger OOB-Zugriff & Endlosschleife. **Fix:** Arrays in eigenen 512-Einträge-Puffer verlegen. |
| **`[AI16]`** | **Niedrig** | `0x0040673D..0x004068CC` | `83 04 85 7e c2 5c 00 05` | **Fehlende Pufferlängen-Prüfung (`unit_script_append_waypoint`):** Hängt 5-Byte-Wegpunkte ohne Test gegen `1000` (`0x3E8`) an den Heap-Block `0x5CBA44[0x100 + script_id]` an. | Bei > 199 Wegpunkten Heap-Corruption. **Fix:** `if (len + 6 > 0x3E8) return;`. |

---

## 7. Priorisierte Empfehlung für kommende `combat_fixes.c`-Erweiterungen

1. **Sofort (Sicherheit / Stabilität):** **`[AI1]`** (echter `cmd_count < 15`-Guard oder größeres `cmds`-Array), **`[AI2]`** (`DO_UNIT_NEW` `list_len` & Index-Fix), **`[AI7]`** (`race` → `elem_count` + `target_uid >= 0`).
2. **Spürbare KI-Verbesserung (Taktik & Bewegung):** **`[AI3]`** (`target.bp` → `self.bp` in `get_next_geg`), **`[AI5]`** (`(new_x, new_y)` statt `(x, y)` in `pf_try_step`), **`[AI8]`** (`elem.dy & 1` in `check_hex_ring_around_unit`), **`[AI9]`** (`dir`/Startkoordinate in `is_unit_blocking_corridor`), **`[AI10]`** (optionale HP-Score-Inversion).
3. **Skalierung & Sauberkeit:** **`[AI4]`** + optional **`[AI12]`** (Strategie-Modus wirklich anbinden), **`[AI11]`** (größere Queue in `dijkstra_wave_path`), **`[AI6]`**, **`[AI13]`–`[AI16]`**.
