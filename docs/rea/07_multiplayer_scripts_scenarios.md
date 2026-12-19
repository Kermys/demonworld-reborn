# Demonworld 1 (v1.31) — Full-REA 07: Szenario-Script-Interpreter, Sieg-/Niederlagen-Logik & DirectPlay-Multiplayer

> **Ziel-Binary:** `dw1.exe` (PE32 i386, ImageBase `0x00400000`, `.text` VMA `0x00401000`, File-Offset `0x00000400`)  
> **Abgedeckte Kernbereiche:**
> - **Szenario-/Event-Bytecode-Interpreter (`0x004B1D39..0x004B3BD9`, `0x004AFBD9`, `0x004BA08E`, `0x004BA7C6`):** Binärformat der `0x005CBA44[]`-Tabelle, komplette Opcode-Tabelle (**67 aktive Opcodes** + `0x00 = END`), Switch-System (`0x004F9CD0`), Self-Modifying-Bytecode & C-Pseudocode. Abgrenzung zum Einheiten-KI-Script-Interpreter (`0x00411000..0x004141C3`, Slots `0x100+`).
> - **Einheiten-Ereignis-/Bark-Dispatcher (`0x004B5D23..0x004B6DD2`):** `report_unit_event(event_type, uid, enemy_uid, stance)` — keine Trigger-Engine, sondern Stance-/Meldungs-/Zufalls-Auswertung.
> - **Sieg-, Niederlagen- & Punkte-/Highscore-Logik (`0x004B6DD2..0x004B9C78`, `0x00401700..0x00401EF7`, `0x0048E488`):** Alle **14 Bedingungs-Bits (`0x0001..0x2000`)**, `WM_COMMAND` `0x816`/`0x817`/`0x818`, Entwickler-Cheatstrings (`"SiegSiegSieg"`, `"SSS"`, `"kickki"`), Highscore-Format (`highscore.001` / `hi.t`), Einordnung des bekannten Isthak-Niederlage-Bugs.
> - **DirectPlay-Multiplayer-, Datei-Transfer- & Hotseat-Subsystem (`0x00452B90..0x00454972`, `0x0042EB60..0x0042ECE0`, `0x004BABA0..0x004BEE54`):** DirectPlay-Ordinal-Imports (`DirectPlayCreate`, `DirectPlayEnumerateA`, `DirectPlayLobbyCreateA`), `IDirectPlay3`-Wrapper, `dp_receive_loop`, `handle_dp_sys` (`DPSYS_*`), `handle_dp_user` (**39 RX-Paket-IDs**), `send_mp_packet` (**38 TX-Paket-IDs**, `185` Aufrufer), `0x32`-Sub-Kommandos (**29 Sub-Opcodes `0x00..0x2A`**), `mp_deferred_worker` (`0x004BE75F`, Jobs `1..7`), Fortschrittsbalken (`0x004BEE55`).
>
> **Stil & Namenskonvention:** Einheitlich mit `02a_melee_combat.md` bis `06_rendering_sprites_ui.md`.  
> **Wichtige Vorab-Feststellungen:**
> 1. `dw1.exe` trennt **zwei Bytecode-Typen** in derselben Pointer-Tabelle `0x005CBA44[]`: Indizes `< 0x100` sind **Szenario-/Hex-Event-Scripts** (`exec_script @ 0x004B1D39`), Indizes `>= 0x100` sind **Einheiten-KI-Scripts** (`0x00411000..0x004141C3`).
> 2. **4 massive Copy-Paste-Bugs** in `eval_victory_defeat` (`0x004B6DD2`) machen die Sieg-/Niederlagen-Bedingungen **`0x80`** (Zweites Hex-Ziel) und **`0x200`** (Zielbereich/Radius) für *beide* Fraktionen wirkungslos bzw. lesen falsche Struct-Felder!
> 3. Im Multiplayer-Datei-Transfer (`0x32` Sub-Cmd `0x21` @ `0x004BD06C`) fehlt jegliche **Path-Traversal- und Längen-Prüfung** auf Dateinamen und `fwrite`-Chunk-Größe (`[MP8]`, `[MP9]`), und Dateien mit exakter Vielfachen-Größe von 256 Bytes werden beim Empfänger nie geschlossen (`[MP13]`).

---

## 0. Bekannte Anker (bereits behoben / bekannt — nicht als neue Bugs geführt)

| Bereich | VA / Global | Status / Hinweis |
|---|---|---|
| Isthak-Niederlage-Bug | `0x004B9AF5`, `0x004B9B35` | Bereits gefixt via `IsthakNiederlageBugBeheben=1` (Copy-Paste aus Imperium-Niederlage `0x004B9B75`: schreibt `g_win_met[2] = g_win_cond[2]; g_win_met[1] = 1; g_win_cond[1] = 0;` statt umgekehrt) |
| Hardcodierter Highscore-Temp-Pfad & NULL-Check | `0x00401B79`, `0x00401EE9`, `[SL2] @ 0x00401B8B` | Bereits dokumentiert (`04_campaign_saveload_exes.md`) & umgeleitet (`TempUndHighscorePfadeKorrigieren`, `SaveLoadBugsBeheben`) |
| Falscher MP-Puffer in `rout_unit` | `[MT2] @ 0x00408261`, `0x0040871A` | Bereits dokumentiert (`03_morale_formation_terrain.md`): schreibt `0x1F` in `0x5F8798`, sendet aber `0x5F7D40` |
| Invertiertes Wait-Flag in Magie | `[SM15] @ 0x00418E35` | Bereits dokumentiert (`02c_magic_spells_items.md`): `0x4F9F1C |= 0x08` statt `&= ~0x08` |
| Wegpunkt-Puffer ohne Bounds-Check | `[AI16] @ 0x0040673D..0x004068CD` | Bereits dokumentiert (`05_ai_pathfinding.md`): hängt 5-Byte-Wegpunkte in `0x5CBA44[0x100 + script_id]` an |
| Brücken-Explosion & Ambient-Overrides | `0x004B3440`, `0x004B3540..0x004B3623`, `load_ambient_slot @ 0x004BA7C6` | Aus `01_sound_engine.md` / `03_morale_formation_terrain.md` bekannt; hier im Gesamtkontext eingeordnet |
| DirectPlay-Wrapper / MP-Send & Sync | `0x004BDA89` (`send_mp_packet`), `0x004BE9B6` (Aufruf in `mp_deferred_worker`), `0x004F9F1C` (Wait-Flags) | Grundlagen bekannt; vollständige Protokoll-Spezifikation in Abschnitt 3 |

---

## 1. Szenario-Script- & Event-Bytecode-Interpreter (`0x004B1D39..0x004B3BD9`)

### 1.1 Funktionskarte & Einbindung

| VA-Bereich | Größe | Rekonstruierter Name | Signatur / Rolle |
|---|---|---|---|
| `0x004AFBD9` *(in `damage_hex_struct`)* | — | *(Einziger direkter Aufrufer)* | Ruft `exec_script(x, y, tile_idx, struct.script_id, dmg_param)` für Hex-Objekte vom Typ `5` (`0x572C20[i].type == 5`) auf; bei Rückgabewert `0` folgt `0x004AFC18(tile_idx, script_id)` (Objekt/Script löschen) |
| `0x004B1D39..0x004B3BD9` | 7.840 B | `exec_script` | `int __cdecl exec_script(int x, int y, int tile_idx, int script_id, int param)` — Führt Bytecode-Stream `0x005CBA44[script_id]` aus |
| `0x004B3D23..0x004B5D23` | 8.192 B | `format_unit_info_table` | UI-/Einheiten-Statistik-Renderer (`"Magier"`, `"Drachen"`, `"Riesen"`, `"Festung"`, `"Altar"`, `"ORDEN"`, `"ADLIG"`, `"%3.0f%%"`), 22 Aufrufer |
| `0x004B5D23..0x004B6DD2` | 4.271 B | `report_unit_event` | `void __cdecl (int event_type, int uid, int enemy_uid, int stance)` — Stance-/Bark-/Ereignis-Meldungen (2 interne Switch-Tabellen @ `0x004B647B`, `0x004B6CD3`), 12 Aufrufer |
| `0x004B9C78..0x004B9CBF` | 72 B | `trigger_ui_mode_816_817` | Sendet `WM_COMMAND` `0x816` & `0x817` an Hauptfenster `0x4F8054` |
| `0x004B9CC0..0x004B9CE1` | 34 B | `show_intro_script_text` | Gibt `0x004F9E90` (gesetzt durch Script-Opcode `0x32`) via `0x004B0EBA` aus (Dauer `0x12C` = 300) |
| `0x004BA08E..0x004BA7C5` | 1.848 B | `teleport_unit_to_hex` | `int __cdecl (int uid, int tx, int ty)` — Von Opcode `0x47` genutzt; prüft Zielterrain `0x15` & `g_occ_map[tile] == 0` (`0x5D2178`), sonst Meldung `"Kein Platz"` |
| `0x004BA7C6..0x004BA93E` | 377 B | `load_ambient_slot` | `void __cdecl (int slot, int sound_id)` — Von Opcodes `0x48..0x4C` für Slots `0..4` aufgerufen |
| `0x004BA93F..0x004BABA0` | 609 B | `get_item_name` | Lookup-Tabelle für 34 magische Gegenstände (`"Artors Axt"` bis `"Ring der Zeit"`, inkl. `"(benutzt)"`-Varianten); von Opcode `0x36` genutzt |

### 1.2 Binärformat der Script-Tabelle (`0x005CBA44`)

`0x005CBA44` ist ein globales Array aus `uint8_t*`-Zeigern auf variable Bytecode-Blöcke:
- **Indizes `0x000..0x0FF`:** Szenario-, Karten- und Struktur-Event-Scripts (u. a. Brücken, Heiliger Boden, Schätze, Sieg-/Niederlagen-Definitionen). Aufruf über `exec_script`.
- **Indizes `0x100..`:** Einheiten-KI-Scripts (`0x100 + D[uid].ai_script_id`, Offset `+0x35` in `0x56C628`). Paralleles Längen-Array: `0x005CC27E[]` (bekannter Anker `[AI16]`). Ausgeführt in `0x00411000..0x004141C3` (z. B. `0x01` = Wegpunkt `{u8 op, u16 x, u16 y}`).
- **Szenario-Bytecode-Encoding:** Jeder Befehl beginnt mit einem `uint8_t opcode` (`0x00` = Script-Ende), gefolgt von Little-Endian-`int16_t`-Parametern oder längenpräfixierten Strings (`int16_t len` + Daten). Es gibt **keinen Header** und **keine Prüfsumme** innerhalb eines `0x5CBA44[id]`-Blocks.
- **Hinweis zur Kampagnen-Datei (`kampagne_original.scr`):** Externe Kampagnen-Textskripte sind separat byteweise invertiert (`~byte`, d. h. `0xD0 0xD5` → `"/*"`), nicht Teil von `exec_script` (vgl. `04_campaign_saveload_exes.md`).

### 1.3 Interne Interpreter-Register & globale Script-Zustände

| Lokal / Global | Typ | Bedeutung |
|---|---|---|
| `[ebp-0x2C]` | `int32_t` | `pc` — Byte-Offset im aktuellen Script-Block |
| `[ebp-0x0C]` | `int32_t` | `op_count` — Anzahl ausgeführter Instruktionen (Rückgabewert im Normalfall) |
| `[ebp-0x10]` | `int32_t` | `destroyed` — Wird `1`, wenn Struktur-HP (Opcodes `0x20`/`0x21`) auf `<= 0` fallen |
| `[ebp-0x20]` | `int32_t` | `cond_flag` — Ergebnis der letzten Switch-Abfrage (Opcode `0x53`), für bedingte Sprünge `0xFB`/`0xFC` |
| `[ebp-0x30]` | `int32_t` | `cur_win_side` — Ziel-Fraktion für Sieg-Bedingungs-Opcodes (`0` = aus, `1` = Imperium, `2` = Isthak) |
| `[ebp-0x18]` | `int32_t` | `cur_lose_side` — Ziel-Fraktion für Niederlagen-Bedingungs-Opcodes (`0` / `2`) |
| `[ebp-0x1C/-0x24/-0x28/-0x38]` | `int32_t` | Zwischengespeicherte Koordinaten `(x, y, z, eff_id)` aus Opcode `0x1F` für Opcode `0x22` |
| `0x0054BCE0` Bit 29 (`0x20000000`) | `uint32_t` | Flag „Script läuft gerade“ (wird im Prolog `@ 0x004B1D92` gesetzt) |
| `0x004F9CD0[]` | `int32_t[130]` | **Script-Switch-Array** (ca. 128 nutzbare Slots vor `0x004F9ED8`, **kein Bounds-Check — `[SC7]`**) |
| `0x004F9E90` | `char*` | Zeiger auf Szenario-Einleitungstext (gesetzt durch Opcode `0x32`, angezeigt von `0x004B9CC0`) |
| `0x004F9ED8..0x004F9EF0` | `int32_t[7]` | Globale Script-Register / Quest- bzw. Zählervariablen (gesetzt durch `0x3F..0x41`, `0x57..0x5B`) |

### 1.4 Vollständige Opcode-Tabelle (`exec_script` Jump-Table @ `0x004B381A`, Index-Table @ `0x004B392A`)

**67 aktive Opcodes** (`0x03..0xFF`, plus `0x00 = END`):

| Opcode | Handler-VA | Größe (B) | Mnemonic / Operanden | Wirkung |
|---|---|---|---|---|
| `0x00` | *(Schleife)* | 1 | `END` | Beendet Script-Ausführung; startet Epilog (`0x004B3A2C`) |
| `0x03` | `0x004B1DD3` | 3 | `DAMAGE_TILE(i16 val)` | Wenn `param == 0`: ruft `0x0041DDB0(x, y, val, 2)` (Flächen-/Hex-Schaden) |
| `0x1A` | `0x004B1E14` | 7 | `SET_GLOBAL_PAIR(i16 a, i16 b, i16 c)` | `0x572BD4 = a; 0x5D0074 = b; local = c;` |
| `0x1F` | `0x004B1E63` | 9 | `SET_EFFECT_ARGS(i16 x, i16 y, i16 z, i16 id)` | Speichert Zielkoordinaten & Effekt-ID für nachfolgendes `0x22` |
| `0x20` | `0x004B1EC3` | 3 | `SUB_HP_NEG(i16 hp)` | Self-Modifying: Wenn `param < 0`, addiert `param` auf `hp`; bei `<= 0`: `destroyed = 1` |
| `0x21` | `0x004B1F1F` | 3 | `SUB_HP_POS(i16 hp)` | Self-Modifying: Wenn `param > 0`, subtrahiert `param` von `hp`; bei `<= 0`: `destroyed = 1` |
| `0x22` | `0x004B1F7F` | 3 | `TRIGGER_EFFECT(i16 type)` | Wenn `eff_id && destroyed`: ruft `0x004AB236(tile, 8, eff_id)` (`type==0`) bzw. `0x0044EDA9(tile, type, eff_id)` (Brücken-/Gelände-Umbau) |
| `0x23` | `0x004B211D` | 1 | `SEL_WIN_IMP` | `cur_win_side = 1` (Imperium) |
| `0x24` | `0x004B212F` | 1 | `SEL_WIN_ISTHAK` | `cur_win_side = 2` (Isthak) |
| `0x25` | `0x004B2141` | 1 | `SEL_WIN_NONE` | `cur_win_side = 0` |
| `0x26` | `0x004B2153` | 3 | `COND_TURN_LIMIT(i16 n)` | Setzt `win_cond[side].field_00 = n` (Bit `0x0001`) und/oder `lose_cond[side].field_00 = n` |
| `0x27` | `0x004B21BE` | 3 | `COND_MARK_UNIT_ID(i16 id)` | Markiert Einheit `0x5F6148[id]` mit Flag `0x01` (Win) bzw. `0x04` (Lose); setzt Bit `0x0002` |
| `0x28` | `0x004B2277` | `3 + len` | `COND_MARK_UNIT_NAME(i16 len, str)` | Sucht Einheit per Namen (`strlen > 5`, `stricmp`); setzt Flag `0x01`/`0x04` & Bit `0x0002` (**BUG `[SC1]`: nutzt hartcodiert Index `1` statt `i`!**) |
| `0x29` | `0x004B23DB` | 5 | `COND_HEX_OCCUPY(i16 a, i16 b)` | Packt `(b << 16) \| a` in `field_04`; setzt Bit `0x0004` |
| `0x2A` | `0x004B2467` | 3 | `COND_KILL_COUNT(i16 n)` | Setzt `field_08 = n`; Bit `0x0008` |
| `0x2B` | `0x004B24D2` | 7 | `COND_UNIT_TO_HEX(i16 x, i16 y, i16 r)` | Packt `(r << 16) \| (y << 8) \| x` in `field_0C`; Bit `0x0010` |
| `0x2C` | `0x004B2583` | `9 + len` | `COND_NAMED_UNIT_TO_HEX(i16 x, i16 y, i16 r, i16 len, str)` | Wie `0x2B`, plus Namenssuche (`uid << 24`) in `field_10` & Bit `0x0020 \| 0x0800` (**BUG `[SC2]`: invertierter `strcmp`!**) |
| `0x2D` | `0x004B27B1` | 5 | `COND_STRUCT_HEX_1(i16 x, i16 y)` | Sucht Struktur (Typ `0`/`3`/`4`) auf `(x,y)`, speichert `(id << 16) \| (y << 8) \| x` in `field_14`; Bit `0x0040` |
| `0x2E` | `0x004B291F` | 5 | `COND_STRUCT_HEX_2(i16 x, i16 y)` | Wie `0x2D`, speichert in `field_18`; Bit `0x0080` (**in `eval_vd` defekt durch `[SC10]`/`[SC11]`!**) |
| `0x2F` | `0x004B2A93` | 3 | `COND_SCORE_OR_COUNT(i16 n)` | Setzt `field_1C = n`; Bit `0x0100` |
| `0x30` | `0x004B2B04` | 7 | `COND_AREA_REACH(i16 x, i16 y, i16 r)` | Packt `(r << 16) \| (y << 8) \| x` in `field_20`; Bit `0x0200` (**in `eval_vd` defekt durch `[SC12]`/`[SC13]`!**) |
| `0x31` | `0x004B2BBB` | 3 | `COND_FLAGS_VAL(i16 n)` | Setzt `field_24 = n`; Bit `0x0400` |
| `0x32` | `0x004B2C2C` | `3 + len` | `SET_INTRO_TEXT(i16 len, str)` | Wenn `x == 0 && y == 0 && tile_idx == 0`: `0x4F9E90 = &str` |
| `0x33` | `0x004B2C85` | 1 | `NOP_33` | Inkrementiert nur `op_count` & `pc` |
| `0x34` | `0x004B2C90` | 1 | `SEL_LOSE_ISTHAK` | `cur_lose_side = 2`; `0x4F9C88 &= ~0x02` |
| `0x35` | `0x004B2CA9` | 1 | `SEL_LOSE_NONE` | `cur_lose_side = 0` |
| `0x36` | `0x004B2CBB` | 3 | `GIVE_ITEM(i16 item_id)` | Gibt Einheit auf `tile_idx` ersten freien Slot (`0..4`) in `0x5CD5E4[uid*45]`, meldet `"Magischer Gegenstand gefunden:\n%s"`, **nullt alle 3 Bytes** (`[SC3]`) |
| `0x37` | `0x004B2E50` | 3 | `SET_GLOBAL_4F9CC4(i16 v)` | `0x4F9CC4 = v` |
| `0x38` | `0x004B2E73` | 3 | `SET_GLOBAL_AND_CALL(i16 v)` | `0x4F9CC4 = v`; ruft `0x0044AF51(0x3FC999999999999A /* 0.2 */, 0, 0)` (Sound/Wetter/Timer-Faktor) |
| `0x39` | `0x004B2EAC` | 3 | `SET_FLAG_4F9C84(i16 unused)` | `0x4F9C84 |= 0x10` |
| `0x3A` | `0x004B2EBF` | 3 | `COND_BIT_2000(i16 v)` | Setzt `field_28 = v` (`0x4F9840`/`0x4F98C8`); Bit `0x2000` |
| `0x3B..0x3E` | `0x004B2F39..0x004B2F6F` | 1 | `SET_SCEN_FLAG_{1,2,4,8}` | `0x4F9CC8 |= 0x01 / 0x02 / 0x04 / 0x08` |
| `0x3F..0x41` | `0x004B2F81..0x004B2FC7` | 3 | `SET_REG_{E0,D8,DC}(i16 v)` | Schreibt `0x4F9EE0 / 0x4F9ED8 / 0x4F9EDC = v` |
| `0x42` | `0x004B2FEA` | `byte_len` | `MARK_UNIT_GROUP(i16 byte_len, i16 ids[])` | `(byte_len - 3) / 2` Einheiten: `D[0x5F6148[id]].flags |= 0x10`; setzt Bit `0x1000` |
| `0x43` | `0x004B30CE` | 3 | `MARK_UNIT_FLAG_2_8(i16 id)` | Wenn `id >= 0`: `D[0x5F6148[id]].flags |= 0x02` (Win) / `0x08` (Lose); setzt Bit `0x0800` |
| `0x44` | `0x004B31A1` | `3 + len` | `SKIP_STRING(i16 len, data)` | Überspringt Kommentar-/Editor-Block |
| `0x45` | `0x004B31C1` | 3 | `LEVEL_UP_UNIT(i16 unused)` | Erhöht Stufe `D[uid].level++` (nur wenn `> 0`), Meldung `"steigt um eine Stufe."`, **nullt alle 3 Bytes (`[SC4]`)**, ruft im SP `0x00414A87(-1, uid, -1, -1, -1)` |
| `0x46` | `0x004B332C` | 1 | `HOLY_GROUND_EXPLODE` | Bei `D[uid].level == 0`: Meldung `"betrat heiligen Boden."`, `0x00414468(-1, 0, uid)`, Explosion `0x46C..0x475` (**`Sleep(0)` Busy-Spin `[SC16]`**), `remove_element` (`0x004A05D6`) |
| `0x47` | `0x004B34E3` | 5 | `TELEPORT_UNIT(i16 tx, i16 ty)` | Ruft `teleport_unit_to_hex(uid, tx, ty)` (`0x004BA08E`) |
| `0x48..0x4C` | `0x004B353D..0x004B35F9` | 3 | `SET_AMBIENT_SLOT_{0..4}(i16 snd_id)` | Ruft `load_ambient_slot(0..4, snd_id)` (`0x004BA7C6`) *(bekannter Anker)* |
| `0x4D` | `0x004B3628` | `3 + len` | `SKIP_BLOCK_4D(i16 len, data)` | Überspringt Block der Länge `len + 3` |
| `0x4E, 0x4F, 0x51` | `0x004B364E..0x004B3664` | 1 | `NOP_{4E,4F,51}` | Nur `op_count++`, `pc++` |
| `0x52` | `0x004B366F` | 3 | `TOGGLE_SWITCH(i16 id)` | `g_script_switch[id] ^= 1` (`0x004F9CD0`, **kein Bounds-Check `[SC7]`**) |
| `0x53` | `0x004B3695` | 3 | `TEST_SWITCH(i16 id)` | `cond_flag = (g_script_switch[id] != 0)`; `last_res = -1` (**`[SC7]`**) |
| `0x54` | `0x004B36DB` | 7 | `SET_TERRAIN(i16 tx, i16 ty, u8 t)` | Schreibt `ground_map[ty * map_w + tx].terrain = t` (**kein Bounds-Check `[SC8]`**) |
| `0x57..0x5A` | `0x004B373C..0x004B37A5` | 3 | `SET_REG_{E4,E8,F0,EC}(i16 v)` | Schreibt `0x4F9EE4 / E8 / F0 / EC = v` |
| `0x5B` | `0x004B37C8` | 1 | `SET_REG_E0_NEG2` | `0x4F9EE0 = -2` |
| `0xF9` | `0x004B20E5` | 1 | `EVAL_AND_RET_0` | Ruft `eval_victory_defeat` für beide Seiten, löscht `0x54BCE0` Bit 29, `return 0` |
| `0xFA` | `0x004B20AA` | 1 | `EVAL_AND_RET_1` | Wie `0xF9`, aber `return 1` |
| `0xFB` | `0x004B206F` | 3 | `JZ(i16 target_pc)` | `if (cond_flag == 0) pc = target_pc; else pc += 3;` |
| `0xFC` | `0x004B203F` | 3 | `JNZ(i16 target_pc)` | `if (cond_flag != 0) pc = target_pc; else pc += 3;` |
| `0xFD` | `0x004B2022` | 3 | `JMP(i16 target_pc)` | `pc = target_pc` (unbedingter Sprung — **kein Loop-Limit!**) |
| `0xFE` | `0x004B2016` | 2 | `SKIP_2` | `pc += 2` |
| `0xFF` | `0x004B209F` | 1 | `NOP` | `pc += 1` |
| *(sonst)* | `0x004B37DD` | — | `UNKNOWN` | `return 0` **ohne `0x54BCE0` Bit 29 zu löschen (`[SC5]`)** |

### 1.5 Rekonstruierter C-Pseudocode von `exec_script` (`0x004B1D39`)

```c
int exec_script(int x, int y, int tile_idx, int script_id, int param) {
    int pc = 0, op_count = 0, destroyed = 0, cond_flag = 0;
    int win_side = 0, lose_side = 0;
    g_game_flags_54bce0 |= 0x20000000;

    uint8_t *code = g_script_table[script_id];
    while (code[pc] != 0x00) {
        uint8_t op = code[pc];
        op_count++;
        switch (op) {
            case 0x20: /* SUB_HP_NEG */ {
                int16_t hp = *(int16_t *)&code[pc + 1];
                if (param < 0) { hp += param; if (hp <= 0) destroyed = 1; else *(int16_t *)&code[pc + 1] = hp; }
                pc += 3; break;
            }
            case 0x21: /* SUB_HP_POS */ {
                int16_t hp = *(int16_t *)&code[pc + 1];
                if (param > 0) { hp -= param; if (hp <= 0) destroyed = 1; else *(int16_t *)&code[pc + 1] = hp; }
                pc += 3; break;
            }
            case 0x52: g_script_switch[*(int16_t *)&code[pc + 1]] ^= 1; pc += 3; break;
            case 0x53: cond_flag = (g_script_switch[*(int16_t *)&code[pc + 1]] != 0); pc += 3; break;
            case 0xFB: pc = (cond_flag == 0) ? *(int16_t *)&code[pc + 1] : pc + 3; break;
            case 0xFC: pc = (cond_flag != 0) ? *(int16_t *)&code[pc + 1] : pc + 3; break;
            case 0xFD: pc = *(int16_t *)&code[pc + 1]; break;
            case 0xF9: case 0xFA:
                eval_victory_defeat(1, 1, 0);
                eval_victory_defeat(2, 1, 0);
                g_game_flags_54bce0 &= ~0x20000000;
                return (op == 0xFA) ? 1 : 0;
            default:
                return 0; /* [SC5]: g_game_flags_54bce0 Bit 29 bleibt gesetzt! */
        }
    }
    if (destroyed) {
        /* Alle Strukturen mit script_id auf der Karte entfernen (0x004AFC18) + stehendes Element löschen */
        eval_victory_defeat(1, 1, 0); eval_victory_defeat(2, 1, 0);
        g_game_flags_54bce0 &= ~0x20000000;
        return 0;
    }
    if (tile_idx == 0) {
        /* [SC6]: Exakter Vergleich == 0x800 statt (flags & 0x800)! */
        for (int s = 1; s <= 2; s++) {
            if (g_win_cond_mask[s] == 0x800)  { g_win_cond[s].field_4C = 12;  g_win_cond_mask[s] |= 0x400; }
            if (g_lose_cond_mask[s] == 0x800) { g_lose_cond[s].field_4C = 12; g_lose_cond_mask[s] |= 0x400; }
        }
    } else {
        eval_victory_defeat(1, 1, 0); eval_victory_defeat(2, 1, 0);
    }
    g_game_flags_54bce0 &= ~0x20000000;
    return op_count;
}
```

---

## 2. Sieg-, Niederlagen- & Punkte-/Highscore-Logik (`0x004B6DD2..0x004B9C78`)

### 2.1 Aufbau der Bedingungs-Structs (`stride = 0x28 = 40 B`, Index `1 = Imperium`, `2 = Isthak`)

| Maske | Feld-Offset (Win `0x4F9818` / Lose `0x4F98A0`) | Met-Bitmaske (`0x4F9948` / `0x4F9958`) | Bedingung / Bedeutung |
|---|---|---|---|
| `0x0001` | `+0x00` (`4F9818` / `4F98A0`) | `0x0001` | Rundenzahl-Limit / Mindestrundenzahl |
| `0x0002` | *(Unit-Flags `0x01`/`0x04`)* | `0x0002` | Alle markierten Einheiten zerstören / schützen |
| `0x0004` | `+0x04` (`4F981C` / `4F98A4`) | `0x0004` | Ziel-Hex besetzen (`(y << 16) \| x`) |
| `0x0008` | `+0x08` (`4F9820` / `4F98A8`) | `0x0008` | Gefallene / Verlust-Schwellwert |
| `0x0010` | `+0x10` (`4F9828` / `4F98B0`) | `0x0010` | Beliebige Einheit in Zielbereich `(x, y, r)` |
| `0x0020` | `+0x10` (`4F9828` / `4F98B0`) | `0x0020` | Benannte Einheit (`uid << 24`) in `(x, y, r)` |
| `0x0040` | `+0x14` (`4F982C` / `4F98B4`) | `0x0040` | Struktur #1 auf Hex `(x, y)` zerstört / eingenommen |
| `0x0080` | `+0x18` (`4F9830` / `4F98B8`) | `0x0080` | Struktur #2 auf Hex `(x, y)` — **BUG `[SC10]`/`[SC11]`: liest `+0x14`!** |
| `0x0100` | `+0x1C` (`4F9834` / `4F98BC`) | `0x0100` | Punkte-/Stärkewert-Schwelle |
| `0x0200` | `+0x20` (`4F9838` / `4F98C0`) | `0x0200` | Zielbereich `(x, y, r)` — **BUG `[SC12]`/`[SC13]`: liest `+0x10` (`0x4F9828`/`0x4F98B0`)!** |
| `0x0400` | `+0x24` (`4F983C` / `4F98C4`) | `0x0400` | Spezial-/Runden-Flag (`field_24`) |
| `0x0800` | *(Unit-Flags `0x02`/`0x08`)* | `0x0800` | Alle `0x0800`-markierten Einheiten (z. B. über Opcode `0x2C`/`0x43`) |
| `0x1000` | *(Unit-Flags `0x10`)* | `0x1000` | Einheiten-Gruppe (Opcode `0x42`) |
| `0x2000` | `+0x28` (`4F9840` / `4F98C8`) | `0x2000` | Zusatz-Bedingung (`0x3A`) |

### 2.2 Auswertung, UI-Modi (`0x816`/`0x817`/`0x818`) & Ende-Ablauf (`0x004B9792..0x004B9C77`)

- **Prolog-Guard (`0x004B6E6A..0x004B6EAD`):** Bricht mit `0` ab, wenn `g_ui_mode (0x5D2040)` gleich `0x816`, **`0x816` *(Duplikat! `0x817` fehlt → `[SC9]`)* ** oder `0x818` ist, oder `g_gameover_shown (0x4FC020) != 0`. (Zum Vergleich: `WM_COMMAND @ 0x0048E488..0x0048E4B8` prüft korrekt `0x816`, `0x817` und `0x818`.)
- **Aktive Einheiten-Zähler (`0x004B6F03..0x004B7738`):**
  - `0x0056BAD0` (`imp_hp_sum`), `0x005EF6A8` (`isthak_hp_sum`) — wenn einer `0` ist, sofort `return 0`!
  - `[ebp-0x04]` (`imp_active_units`), `[ebp-0x64]` (`isthak_active_units`) — zählt lebende, nicht-`'X'`, nicht-geflohene Einheiten.
- **Totalvernichtung (`0x004B97DB..0x004B9865`):**
  - Falls `isthak_active_units == 0`: setzt `g_win_met[1] = g_win_cond[1]; g_win_met[2] = 1; g_win_cond[2] = 0;`.
  - Falls `imp_active_units == 0`: setzt `g_win_met[2] = g_win_cond[2]; g_win_met[1] = 1; g_win_cond[1] = 0;` (**überschreibt bei beiderseitiger Vernichtung Imperiums Sieg → `[SC15]`!**).
- **Text-Ausgabe (`0x004B9908..0x004B9B93`):**
  - Bei Sieg (`result == 1`): Zufallstext aus je 3 Varianten (`"Das Imperium hat den Sieg errungen."` / `"bleibt siegreich."` / `"trägt den Sieg davon."` bzw. Isthak-Gegenstücke). **BUG `[SC14]`:** `if (side == 1 || isthak_active == 0)` gefolgt von `if (side == 2 || imp_active == 0)` (kein `else if`).
  - Bei Niederlage (`result == -1`): `"Das Imperium hat verloren."` (`0x4B9AA8`, `0x4B9B68`) bzw. `"Die Isthak haben verloren."` (`0x4B9AE8`, `0x4B9B28` — **bekannter Anker `IsthakNiederlageBugBeheben`**).
  - Danach `SendMessageA(hwnd, WM_COMMAND, 0x7E8, 0x818)` und `g_gameover_shown = 1`.
- **Highscore- & Gewinnspiel-Format (`0x00401700..0x00401EF7`):**
  - Datei: `DW_SAVEGAME_PATH\highscore.001` (über temporäres `c:\hi.t` + `CopyFileA`; bekannter Anker `[SL2]`).
  - Format-String (`0x004F0DC4`): `"JokerGewinnspiel:%s Punkte:%d Cheats0:%u Cheats1:%u Cheats2:%u"`.
  - Enthält außerdem Entwickler-/Debug-Cheatstrings (`0x004F0D6C..0x004F0DA0`): `"SiegSiegSieg"`, `"SSS"`, `"Sieg Sieg Sieg"`, `"kickki"`.

---

## 3. DirectPlay-Multiplayer- & Hotseat-Subsystem

### 3.1 DirectPlay-Ordinal-Imports & COM-Wrapper (`0x00452B90..0x00454972`)

| Thunk-VA | IAT-VA | `DPLAYX.dll` Ordinal | API | Aufrufer |
|---|---|---|---|---|
| `0x004C04B6` | `0x006084E8` | `@1` | `DirectPlayCreate` | `0x0042EB74`, `0x00452BAE` |
| `0x004C04BC` | `0x006084E4` | `@2` | `DirectPlayEnumerateA` | `0x0042ECC8` |
| `0x004C04C2` | `0x006084EC` | `@4` | `DirectPlayLobbyCreateA` | `0x0045487D` |

`IDirectPlay3`-Objekt: `0x004F99A8`; `IDirectPlayLobby`-Objekt: `0x0054A148`; Lokale Player-ID: `0x005F9F20`.

| Wrapper-VA | Vtable-Offset | `IDirectPlay3` / `Lobby` Methode |
|---|---|---|
| `0x00452BFB` | `+0x18` | `CreatePlayer` |
| `0x00452C6B` | `+0x60` | `Open` |
| `0x00452CFD` | `+0x24` | `DestroyPlayer` |
| `0x00452D3E` | `+0x30` | `EnumSessions` |
| `0x00452E2C` | `+0x50` | `GetSessionDesc` |
| `0x00452E79` | `+0x58` | `InitializeConnection` |
| `0x00453009` | `+0x64` | `Receive` |
| `0x0045305A` | `+0x08` | `Release` |
| `0x004530EB` | `+0x68` | `Send` *(reicht `0x8877010E` als `0` durch)* |
| `0x004531D2` | `+0x74` | `SetSessionDesc` |
| `0x00454892` | `+0x0C` | `IDirectPlayLobby::Connect` |
| `0x004548CB` | `+0x20` | `IDirectPlayLobby::GetConnectionSettings` |

Spielmodus-Erweiterungen (`.hot` = Hotseat, `.net` = Netzwerk, `.kpd` = Kampagnen-Datei) werden im Menü-/Session-Code rund um `0x004318A0` (`.net`), `0x004347B8` (`.hot`) und `0x004385EF` (`"Hotseat"`) verwaltet; `g_game_flags_4f9c98 & 0x08` signalisiert aktives Netzwerk-MP.

### 3.2 Paket-Header, Sequenz-/ACK-Mechanik & Debug-Log

Jedes MP-Nutzerpaket beginnt mit einem **5-Byte-Header**:
```c
typedef struct {
    uint8_t  type;      // +0x00: Paket-ID (0x10..0x36, 0xFF)
    uint32_t seq;       // +0x01: Laufende Sequenznummer (g_mp_tx_seq @ 0x004F9994)
    uint8_t  payload[]; // +0x05: Paketabhängige Daten
} MpPacketHeader;
```

- **Sendepfad (`send_mp_packet(pkt, dest_dpid)` @ `0x004BDA89..0x004BE753`, 185 Aufrufer):**
  - Busy-Spin-Lock auf `0x004FC7B4` (**nicht atomar — `[MP3]`**).
  - Wenn `g_mp_wait_ack (0x004F9A6C) == 1` und Remotespieler aktiv: bis zu **6×** `Sleep(100)` + Resend aus `g_mp_last_pkt (0x004FC7B8)` (**ohne NULL-Check — `[MP1]`**); danach stiller Drop (`[MP4]`).
  - Für alle Typen außer `0x2F`, `0x26`, `0x12` (und `0x18` mit Flag `0x04`): setzt `g_mp_wait_ack = 1`, kopiert Paket in `0x004FC7B8` (**ohne Längen-Check — `[MP2]`**), inkrementiert `0x004F9994`.
  - Schreibt Debug-String `"  S:%d"` in `0x005F87D8 + 0x3B6` (`0x005F8B8E`, **unbegrenztes `strcat`/`sprintf` — `[MP12]`**).
- **Empfangspfad (`dp_receive_loop` @ `0x004BAE75..0x004BB088`):**
  - Initialpuffer: `1.024 B` (`0x400`) in `0x004F9984` (Kapazität `0x004F9988`), dynamisch via `GlobalReAlloc` vergrößert bei `DPERR_BUFFERTOOSMALL (0x8877001E)`.
  - Fehlerhafte Mindestgrößen-Prüfung (`>= 1` statt `>= 4` — `[MP5]`) und toter `DPERR_BUFFERTOOSMALL`-Zweig (`[MP6]`).
  - `from_dpid == 0` → `handle_dp_sys` (`0x004BB089`); sonst → `handle_dp_user` (`0x004BB4CD`).
- **ACK-Paket `0x2F` (14 B, direkt via `dp_send` @ `0x004BDA20`):**
  - `{ u8 type=0x2F, u32 unused, u8 orig_type, u32 orig_size, u32 orig_seq }`.
  - Empfänger (`0x004BC5E0`) löscht `g_mp_wait_ack = 0`, wenn `orig_seq` gleich `tx_seq - 1`, `tx_seq - 2` **oder** `g_mp_last_tx_seq (0x004F999C)` ist.

### 3.3 Vollständige MP-Paket-Tabelle (`0x10..0x36`, `0xFF`)

| ID | TX-Länge (B) | TX-VA (`send_mp_packet`) | RX-VA (`handle_dp_user`) | Funktion / Hinweise |
|---|---|---|---|---|
| `0x10` | `13` (`0x0D`) | `0x004BDC93` | `0x004BB654` | Spiel-/Einheiten-Aktion (`call 0x4AEF80`) |
| `0x11` | `13` (`0x0D`) | `0x004BDC9F` | `0x004BB689` | Spielzustand / Bestätigung |
| `0x12` | `strlen+1` | `0x004BDCAB` | `0x004BB6B0` | Chat-/Text-Nachricht (**`[MP11]`**: `strlen` ohne Limit, kein ACK!) |
| `0x13` | `9` (`0x09`) | `0x004BDCC0` | `0x004BB8C8` | Rundenende / Spieler-Zugwechsel (resettet `0x4FC7A0`) |
| `0x14` | `425` (`0x1A9`) | `0x004BDCEC` | `0x004BB931` | Große Einheiten-/Bewegungs-/Pfad-Synchronisation |
| `0x15` | `17` (`0x11`) | `0x004BDD23` | `0x004BB9E5` | Einheiten-Tod / Entfernung (`call 0x414468`) |
| `0x16` | `5` (`0x05`) | `0x004BDD2F` | `0x004BBA30` | Zug-Sync / Ping (`0x4F999C = seq`) |
| `0x17` | `13` (`0x0D`) | `0x004BDD45` | `0x004BBA49` | Kampagnen-/Einheiten-Sync (teilt TX-Handler mit `0x21`) |
| `0x18` | `17` (`0x11`) | `0x004BDD67` | `0x004BBAC2` | Aktion/Schaden (`call 0x4AE4AA`; Bit `0x04` in `+0x05` unterdrückt ACK) |
| `0x19` | `13` (`0x0D`) | `0x004BDD91` | `0x004BBB0B` | Nahkampf-/Angriffsergebnis (`call 0x467882`) |
| `0x1A` | `9` (`0x09`) | `0x004BDD9D` | `0x004BBB32` | Einheiten-Status / Log `":%d"` |
| `0x1B` | `13` (`0x0D`) | `0x004BDDF0` | `0x004BBBA0` | Bewegung / Facing (`call 0x4A2456`) |
| `0x1C` | `167` (`0xA7`) | `0x004BDDFC` | `0x004BBBC7` | Formations-/Einheiten-Block-Update |
| `0x1D` | `126` (`0x7E`) | `0x004BDE1E` | `0x004BBC27` | Großes Update-Paket (`0x75`-B-Struktur) |
| `0x1E` | *(Block)* | `0x004BDE5E` | `0x004BBCD6` | Kampf-/Projektileffekt (`call 0x4AF95B`, `0x4AF2C1`) |
| `0x1F` | *(Block)* | `0x004BDE9A` | `0x004BBC96` | Moral-/Flucht-Sync (**bekannter Bug `[MT2]`** in `rout_unit`) |
| `0x20` | *(Block)* | `0x004BDEE1` | `0x004BBDCC` | Magie-/Zauber-/Gegenstands-Sync (856 B RX, `call 0x4BEC73`, `0x4BED32`) |
| `0x21` | `13` (`0x0D`) | `0x004BDD45` | `0x004BBA70` | Teilt TX-Handler mit `0x17` |
| `0x22` | `13` (`0x0D`) | `0x004BE382` | `0x004BC3DD` | Gelände-/Brücken-Sync (`call 0x44E597`, `0x44E2FF`, `0x4B1728`) |
| `0x23` | *(Block)* | `0x004BE20B` | `0x004BC124` | Artillerie-/Fernkampf-Sync (`" A E:%d"`, `" B E:%d"`) |
| `0x24` | `7` (`0x07`) | `0x004BDE12` | `0x004BBC0C` | Kompaktes Flag-/Zustandspaket |
| `0x25` | `9` (`0x09`) | `0x004BDCE0` | `0x004BB922` | Einheiten-Befehl (9 B) |
| `0x26` | `*(u16/u32+1)` | `0x004BE368` | `0x004BC302` | Dynamisch langes Paket, **kein ACK** (`call 0x47E083`) |
| `0x27` | `19` (`0x13`) | `0x004BE376` | `0x004BC34F` | Schaden / Treffer (`" D:%d"`) |
| `0x28` | `13` (`0x0D`) | `0x004BDD51` | `0x004BBA87` | UI-/Befehls-Sync |
| `0x29` | `49` (`0x31`) | `0x004BE398` | `0x004BC4D0` | Einheiten-/Befehls-Sync mit ACK-Seq |
| `0x2A` | `49` (`0x31`) | `0x004BE3AE` | `0x004BC506` | Einheiten-/Befehls-Sync (ohne Seq-Reset) |
| `0x2B` | `3` (`0x03`) | `0x004BE3BA` | `0x004BC532` | Mini-Signal (3 B — kürzer als 5-B-Header!) |
| `0x2C` | `17` (`0x11`) | `0x004BE3D2` | `0x004BC571` | Zustand-/Einheitensync (`call 0x41DBF4`) |
| `0x2D` | `128` (`0x80`) | `0x004BE3DE` | `0x004BC5A1` | Szenario-/Einheiten-Block (`call 0x43F62E`) |
| `0x2E` | `17` (`0x11`) | `0x004BE3C6` | `0x004BC541` | Zustand-/Einheitensync (`call 0x41DFF3`) |
| `0x2F` | `14` *(direkt)* | *(kein TX-Case)* | `0x004BC5E0` | **ACK-Paket** (umgeht `send_mp_packet` via `dp_send @ 0x004BDA20`) |
| `0x30` | `45` (`0x2D`) | `0x004BE3EA` | `0x004BC67C` | Umfangreiche Formations-/Spiel-Sync (`call 0x4AAB1C`) |
| `0x31` | `13` (`0x0D`) | `0x004BE3F6` | `0x004BC930` | Kurzer Sync-Befehl |
| `0x32` | `281` (`0x119`) | `0x004BE402` | `0x004BC96D` | **Sub-Kommando-Multiplexer** (29 Sub-Opcodes `0x00..0x2A`, siehe 3.4!) |
| `0x33` | `9` (`0x09`) | `0x004BE440` | `0x004BC956` | Kurzes Sync-Paket |
| `0x34` | `dyn.` | `0x004BE44C` | `0x004BD416` | `len = 0x969 - (50 - *(0x5B904D))*12 + 4` (**`[MP10]`**: ungeclampt!) |
| `0x36` | `1827` (`0x723`) | `0x004BE46F` | `0x004BD5A1` | Großes Karten-/Status-Snapshot-Paket |
| `0xFF` | `5` (`0x05`) | `0x004BDC87` | `0x004BB628` | Host-Probe / Heartbeat (setzt `0x4FC760 = 1`, `0x4FC764 = 1`) |

### 3.4 `0x32`-Sub-Kommandos (`0x004BC993..0x004BD34C`, **29 Sub-Opcodes**)

| Sub-ID | Handler-VA | Bedeutung / Interaktion |
|---|---|---|
| `0x00..0x08` | `0x004BC993..0x004BCC25` | Lobby-, Szenario- & Spieler-Handshakes (`0x4362C8`, `0x4DA810`) |
| `0x0A`, `0x0C` | `0x004BCC79`, `0x004BCCD1` | Host-/Client-Sync-ACKs (setzen/löschen Wait-Bits in **`0x004F9F1C`** & starten `0x4F9A70`) |
| `0x0B`, `0x0D..0x13` | `0x004BCD73..0x004BCFC4` | Spielstart-/Bereitschafts-/Runden-Syncs |
| `0x1E`, `0x1F` | `0x004BCFC9`, `0x004BCFD9` | Status-Flags |
| `0x20` | `0x004BD037` | Datei-Transfer-Init / Anzeige |
| `0x21` | `0x004BD06C` | **Savegame-Chunk-Transfer** nach `DW_SAVEGAME_PATH`: `state=0` öffnet Datei `"wb"`, `state=1` schreibt Chunk via `fwrite`, `state=2` schließt (**BUGS `[MP8]`, `[MP9]`, `[MP13]`!**) |
| `0x22` | `0x004BD20B` | Transfer-Abschluss / Savegame laden (`0x44B7F9`) |
| `0x23`, `0x24` | `0x004BD2A5`, `0x004BD2D4` | Transfer-Status / Abbruch |
| `0x28` | `0x004BD2E3` | Entfernten Sound abspielen (`channel_play @ 0x004BFC31`) |
| `0x29`, `0x2A` | `0x004BD32B`, `0x004BD342` | Abschluss-/Cleanup-Signale |

### 3.5 DirectPlay-Systemmeldungen (`handle_dp_sys @ 0x004BB089..0x004BB4CC`)

| `dwMessageType` | Handler-VA | Name / Wirkung |
|---|---|---|
| `0x0002` | `0x004BB146` | `DPSYS_CREATEPLAYERORGROUP` — übernimmt `0x4FC758` nach `0x5F09EC` |
| `0x0003` | `0x004BB173` | `DPSYS_DESTROYPLAYERORGROUP` — Meldung `"Verbindung getrennt"`, `Sleep(2000)`, `WM_COMMAND 0x7EC` |
| `0x0005` | `0x004BB0BA` | `DPSYS_ADDPLAYERTOGROUP` — Log |
| `0x0007` | `0x004BB0DD` | `DPSYS_DELETEPLAYERFROMGROUP` — Log |
| `0x0031` | `0x004BB265` | `DPSYS_SESSIONLOST` — setzt `0x4F998C = 1`, `0x4F9970 = 6/7`, `0x004BADF9(0x2C)` |
| `0x0101` | `0x004BB23E` | `DPSYS_HOST` — setzt `0x4FC75C = 1` (Host-Migration) |
| `0x0102` | `0x004BB100` | `DPSYS_SETPLAYERORGROUPDATA` — Log |
| `0x0103` | `0x004BB123` | `DPSYS_SETPLAYERORGROUPNAME` — Log |
| `0x0032..0x0100` | `0x004BB33E` | Generischer Fallback-Zweig |

### 3.6 Hintergrund-Worker (`mp_deferred_worker @ 0x004BE75F..0x004BEC72`)

Serialisiert langlaufende Aufgaben aus dem Empfangs-Thread über Bitflags in `0x004F9A70`:
- **Job `1`** (`Bit 0x02`): `0x0044465B` + `0x004BFB00(0)`
- **Job `2`** (`Bit 0x04`): UI-/Status-Aktion
- **Job `3`** (`Bit 0x04`): `0x0045D57F` + `0x004BFB00(0)`
- **Job `4`** (`Bit 0x10`, `@ 0x004BE9B6`): `0x00414A87` (Einheiten-/Pfad-Update)
- **Job `5`** (`Bit 0x20`): `0x004A05D6` (`remove_element`)
- **Job `6`** (`Bit 0x01`): `0x004BED95(1)`
- **Job `7`** (`Bit 0x200`): Öffnet Savegame aus `DW_SAVEGAME_PATH` + Dateiname (`0x004FC7B8 + 0xC350`) und sendet es in **256-Byte-Chunks** via `0x32` Sub `0x21` + Fortschrittsbalken (`0x004BEE55`) (**BUG `[MP13]`!**).

---

## 4. Bug-Register (`[SC1]`–`[SC16]`, `[MP1]`–`[MP13]`)

### 4.1 Szenario-Script-Interpreter & Sieg-/Niederlagen-Logik

| ID | Schweregrad | VA | Original-Bytes | Beschreibung & Auswirkung | Fix-Vorschlag |
|---|---|---|---|---|---|
| **`[SC1]`** | **Hoch** | `0x004B232C` | `C7 45 F8 01 00 00 00` | **Opcode `0x28` setzt `found_uid = 1` statt `i`:** Nach erfolgreichem Namensvergleich wird hartcodiert Einheit `1` statt der gefundenen Einheit `[ebp-0x14]` markiert. | `mov [ebp-0x08], [ebp-0x14]` (`8B 45 EC 89 45 F8 90`). |
| **`[SC2]`** | **Kritisch** | `0x004B26AA` | `85 C0 0F 84 0B 00 00 00` | **Opcode `0x2C` hat invertierten `strcmp`:** Springt bei *Gleichheit* (`eax == 0`) weiter und wählt die **erste nicht-passende** Einheit als Missionsziel. | `0F 84` (`je`) → `0F 85` (`jne`). |
| **`[SC3]`** | **Mittel** | `0x004B2DF5` | `C6 44 08 02 00` | **Opcode `0x36` (Gegenstand finden) nullt alle 3 Bytes:** Verhindert Zweitfund, verwandelt den Opcode aber in `0x00` (`END`) und schneidet den gesamten Rest des Scripts ab. | Durch `NOP` (`0xFF`) ersetzen statt `0x00`. |
| **`[SC4]`** | **Mittel** | `0x004B32BA` | `C6 44 08 02 00` | **Opcode `0x45` (Level-Up) nullt alle 3 Bytes:** Identisch zu `[SC3]` — terminiert das Script vorzeitig statt NOP einzusetzen. | Durch `NOP` (`0xFF`) ersetzen statt `0x00`. |
| **`[SC5]`** | **Mittel** | `0x004B37DD` | `33 C0 E9 F0 03 00 00` | **Unbekannter Opcode lässt `0x54BCE0` Bit 29 gesetzt:** Springt direkt zum Epilog und überspringt `and [0x54BCE0], ~0x20000000`. | Bit 29 vor `return 0` löschen. |
| **`[SC6]`** | **Niedrig** | `0x004B3B11` | `81 3D 2C 99 4F 00 00 08 00 00` | **Epilog testet `== 0x800` exakt:** Sobald eine zweite Bedingung aktiv ist (z. B. `0x801`), wird der Standard-12-Runden-Timer nie gesetzt (4× in `0x4B3B11..0x4B3B7D`). | Auf Bit-Test (`test ..., 0x800`) umstellen. |
| **`[SC7]`** | **Hoch** | `0x004B3684` | `83 34 85 D0 9C 4F 00 01` | **Fehlender Bounds-Check für `g_script_switch[id]` (`0x4F9CD0`):** Opcodes `0x52` und `0x53` (`0x4B36AA`) indizieren ohne Limit → OOB-Read/Write in benachbarte Globals. | `if ((unsigned)id >= 128) skip;`. |
| **`[SC8]`** | **Hoch** | `0x004B372F` | `88 44 4A 01` | **Fehlender Bounds-Check in Opcode `0x54` (`SET_TERRAIN`):** Schreibt direkt in `ground_map[ty * map_w + tx]` ohne Prüfung auf `0 <= tx < map_w`, `0 <= ty < map_h`. | Koordinaten gegen `map_w`/`map_h` prüfen. |
| **`[SC9]`** | **Mittel** | `0x004B6E7C` | `0F BF 05 40 20 5D 00 3D 16 08 00 00` | **`eval_victory_defeat` testet `0x816` doppelt statt `0x817`:** Copy-Paste-Fehler (Vergleich `WM_COMMAND @ 0x0048E4A1` prüft `0x817`). | Immediate `16 08` → `17 08`. |
| **`[SC10]`** | **Kritisch** | `0x004B88D8` | `8B 04 C5 2C 98 4F 00` | **Sieg-Bedingung `0x80` liest `field_14` (`0x4F982C`) statt `field_18` (`0x4F9830`):** 3× in `0x4B88D8`, `0x4B88F0`, `0x4B890B`. Zweites Struktur-Ziel ist komplett kaputt. | Alle 3× `2C 98 4F 00` → `30 98 4F 00`. |
| **`[SC11]`** | **Kritisch** | `0x004B8A4B` | `8B 04 C5 B4 98 4F 00` | **Niederlagen-Bedingung `0x80` liest `0x4F98B4` statt `0x4F98B8`:** 3× in `0x4B8A4B`, `0x4B8A63`, `0x4B8A7E`. | Alle 3× `B4 98 4F 00` → `B8 98 4F 00`. |
| **`[SC12]`** | **Kritisch** | `0x004B8D80` | `83 3C C5 28 98 4F 00 00` | **Sieg-Bedingung `0x200` liest `0x4F9828` statt `0x4F9838`:** 5× in `0x4B8D80`, `0x4B8D94`, `0x4B8DAC`, `0x4B8DC7`, `0x4B8DE2`. Zielbereichs-Siegbedingung (`0x30`) ist völlig unbrauchbar. | Alle 5× `28 98 4F 00` → `38 98 4F 00`. |
| **`[SC13]`** | **Kritisch** | `0x004B8F60` | `83 3C C5 B0 98 4F 00 00` | **Niederlagen-Bedingung `0x200` liest `0x4F98B0` statt `0x4F98C0`:** 5× in `0x4B8F60`, `0x4B8F74`, `0x4B8F8C`, `0x4B8FA7`, `0x4B8FC2`. | Alle 5× `B0 98 4F 00` → `C0 98 4F 00`. |
| **`[SC14]`** | **Hoch** | `0x004B9912` | `83 7D 08 01 0F 84 0A 00 00 00 83 7D 9C 00 0F 85` | **Sieg-Text-Fallthrough (`if` / `if` statt `if` / `else if`):** Nach dem Imperium-Sieg-Block (`0x4B9912`) läuft das Programm in den Isthak-Sieg-Block (`0x4B99BB`) weiter; bei gleichzeitigem `side==2` oder `imp_active==0` wird der Sieger überschrieben. | `jmp 0x4B9A64` am Ende des Imperium-Blocks (`0x4B99B8`). |
| **`[SC15]`** | **Mittel** | `0x004B9820` | `83 7D FC 00 0F 85 3B 00 00 00` | **Beiderseitige Totalvernichtung gibt Sieg immer an Isthak:** `0x4B9820` überschreibt das Ergebnis von `0x4B97DB` ohne `else if` (kein Unentschieden). | Bei beiden `== 0` Unentschieden oder aktive Seite bewerten. |
| **`[SC16]`** | **Niedrig** | `0x004B3486` | `0F BF 05 AC 9C 4F 00 0F BF 8D 50 FE FF FF 3B C1 0F 8D` | **Unbegrenzter `Sleep(0)`-Spin-Wait in Opcode `0x46`:** Wartet auf `0x4F9CAC >= 0x472`; hängt den Hauptthread, falls der Animationstimer pausiert ist. | `Sleep(1)` + Timeout (z. B. 3 s). |

### 4.2 DirectPlay-Multiplayer & Datei-Transfer

| ID | Schweregrad | VA | Original-Bytes | Beschreibung & Auswirkung | Fix-Vorschlag |
|---|---|---|---|---|---|
| **`[MP1]`** | **Kritisch** | `0x004BDB57` | `A1 B8 C7 4F 00 8B 00` | **NULL-Pointer-Dereferenz im Resend-Pfad von `send_mp_packet`:** Dereferenziert `g_mp_last_pkt` (`0x4FC7B8`) ohne Prüfung (obwohl `0x4BE6D1` vorher korrekt prüft). | `if (!g_mp_last_pkt) break;` einfügen. |
| **`[MP2]`** | **Hoch** | `0x004BE6E9` | `8B 45 F4 50 8B 45 08 50 A1 B8 C7 4F` | **`memcpy` in Resend-Puffer `0x4FC7B8` ohne Längenprüfung:** Nutzdaten bis `+0xC350` (50.000 B) werden nicht gegen die Puffergröße geprüft (z. B. bei kaputtem `0x12`/`0x34`). | Clamp `if (len > 0xC34C) return;`. |
| **`[MP3]`** | **Mittel** | `0x004BDAD4` | `83 3D B4 C7 4F 00 00 0F 84 0D 00 00 00 6A 01` | **Nicht-atomarer Spinlock auf `0x4FC7B4`:** Prüft `lock == 0`, ruft `Sleep(0)`, prüft erneut und setzt `|= 1` — Race-Condition zwischen UI- und MP-Thread. | `EnterCriticalSection` oder `InterlockedExchange`. |
| **`[MP4]`** | **Hoch** | `0x004BDB88` | `FF 45 F8 83 7D E8 05 0F 8E 62 00 00 00` | **Stiller Paketverlust nach 6 Resends (`600 ms`):** Setzt `g_mp_wait_ack = 0`, loggt `"Message faild !!!"` nur wenn der Puffer exakt `"TOHOT"` ist, und verwirft das Paket → garantierter MP-Desync. | Fehlerdialog/Reconnect oder höheres Retry-Limit + korrekten Log-Check. |
| **`[MP5]`** | **Hoch** | `0x004BAFA2` | `83 7D FC 01 0F 83 0A 00 00 00 83 7D FC 04 0F 82` | **Defekte Mindestlängen-Prüfung in `dp_receive_loop`:** `if (size >= 1) accept;` macht `cmp size, 4; jb skip` zu totem Code; Pakete mit `1..3 B` verursachen OOB-Read in `handle_dp_sys`/`handle_dp_user`. | `cmp [ebp-0x4], 5; jb 0x4baffa` (`83 7D FC 05 0F 82 ...`). |
| **`[MP6]`** | **Niedrig** | `0x004BAFFA` | `81 7D F4 1E 00 77 88 0F 85 07 00 00 00` | **Toter `DPERR_BUFFERTOOSMALL`-Zweig:** Bereits bei `0x4BAEB9` vollständig abgefangen und nach `0x4BB077` gesprungen. | Entfernen / ignorieren. |
| **`[MP7]`** | **Mittel** | `0x004BDA77` | `8B 45 08 33 C9 8A 08 89 0D D4 C8 4F 00` | **NULL-Pointer-Dereferenz am Ende von `handle_dp_user`:** `0x4BD98F` prüft `pkt != NULL`, `0x4BDA77` liest jedoch bedingungslos `pkt[0]`. | Guard `if (pkt) g_last_rx_type = pkt[0];`. |
| **`[MP8]`** | **Kritisch** | `0x004BD0B5` | `50 8D 85 F0 FD FF FF 50 E8 7E E2 00 00` | **Path Traversal & Stack-Buffer-Overflow in `0x32` Sub `0x21`:** Dateiname aus dem Netzwerkpaket wird ungeprüft per `strcat` an `DW_SAVEGAME_PATH` (`[ebp-0x210]`) angehängt und mit `"wb"` geöffnet (beliebiger Dateischreibzugriff). | Dateinamen auf Basename filtern (`strrchr('\\'/'/')`, `..` ablehnen) & Länge gegen `MAX_PATH` begrenzen. |
| **`[MP9]`** | **Hoch** | `0x004BD119` | `A1 3D 0A 5F 00 50 B8 28 0A 5F 00 83 C0 19 50` | **Ungeprüfte `fwrite`-Länge in `0x32` Sub `0x21`:** `chunk_len` (`0x5F0A3D`) wird nicht gegen die Payload-Größe (`0x100` = 256 B) geprüft → OOB-Heap-Read / Crash. | `if ((unsigned)chunk_len > 0x100) return;`. |
| **`[MP10]`** | **Hoch** | `0x004BE44C` | `B8 69 09 00 00 B9 32 00 00 00 2B 0D 4D 90 5B 00` | **Ungeclampte dynamische Paketlänge in `0x34`:** `0x969 - (50 - *(0x5B904D)) * 12 + 4` kann bei `count > 50` oder `< 0` über die Puffergröße hinauswachsen bzw. negativ werden. | `count` auf `0..50` clampen. |
| **`[MP11]`** | **Mittel** | `0x004BDCAB` | `8B 45 08 50 E8 AC D8 00 00 83 C4 04 40 89` | **`strlen`-basierte Paketlänge für `0x12`:** Fehlende Null-Terminierung führt zu OOB-Read und übergroßem Send-Puffer; zudem ohne ACK. | `strnlen` mit festem Maximum nutzen. |
| **`[MP12]`** | **Mittel** | `0x004BE63B` | `68 CC CD 4F 00 B8 D8 87 5F 00 05 B6 03 00 00 50` | **Unbegrenztes `strcat`/`sprintf` auf Debug-Log `0x5F8B8E`:** Schiebt zwar gelegentlich `0x32` B per `memcpy`, prüft aber nie die Gesamtlänge vor `"  S"`, `"  R"` oder `":%d"` → Buffer-Overflow. | Ringpuffer oder `strncat`/`_snprintf` mit Restlänge. |
| **`[MP13]`** | **Hoch** | `0x004BEBEE` | `81 BD F0 FE FF FF 00 01 00 00 0F 85 0F 00 00 00 C7 05` | **Savegame-Transfer hängt bei Dateigröße ≡ 0 (mod 256):** `mp_deferred_worker` (Job 7) sendet `state=2` (Schließen/Abschluss) nur bei `bytes_read < 256`; ist die Datei ein exaktes Vielfaches von 256 B, bleibt das Datei-Handle (`0x4FC8D8`) beim Empfänger offen und der Transfer endet nie. | Nach der `fread`-Schleife immer ein abschließendes `state=2`-Paket mit `chunk_len = 0` senden, falls der letzte Chunk `== 256` B war. |
