# Demonworld 1 (v1.31) — Full-REA 02C: Magie-, Zauber-, Beschwörungs- & Gegenstandssystem

> **Ziel-Binary:** `dw1.exe` (PE32 i386, ImageBase `0x00400000`, `.text` VMA `0x00401000`, File-Offset `0x00000400`)  
> **Abgedeckte Kernbereiche:** 6 zusammenhängende Blöcke = **48.656 Bytes** (`0xBE10`) + 6 zugehörige Helfer-Callbacks (`0x41FB98`, `0x422195`, `0x46433F`, `0x469FC9`, `0x46C049`, `0x46C0DB`)  
> **Calling Convention:** Durchgängig `__cdecl` (Standard-MSVC-Prolog `push ebp; mov ebp, esp; sub esp, ...; push ebx/esi/edi`).  
> **Würfel & Zufall:** `roll_1d20()` @ `0x004237B0` (liefert `1..20`, Seed `0x005F9648`), `roll_1d6()` @ `0x00423755` (liefert `1..6`, Seed `0x005F9648`), CRT `rand()` @ `0x004CAE50` / `srand(time(0))` @ `0x004CAE30`.

---

## 1. Übersicht der abgedeckten Funktionen & Blöcke

| # | VA-Bereich | Größe | Rekonstruierter Name | Signatur (`__cdecl`) | Rolle |
|---|---|---|---|---|---|
| 1 | `0x00414468..0x00414A87` | 1.567 B (`0x61F`) | `focus_camera` | `void focus_camera(int x_or_mode, int y, int uid)` | Kamera-/Viewport-Fokus mit Hex-Sichtbarkeitsprüfung (inkl. Nachbar-Scan bei `uid == -5`) |
| 2 | `0x00414A87..0x0041DBF4` | 37.229 B (`0x916D`) | `exec_magic` | `int exec_magic(int spell_id, int caster_uid, int tx_or_mode, int ty_or_uid, int flags)` | **Haupt-Magie-Engine:** Easter Eggs, MP-Empfang, Blaues Amulett, Switch 1 (Mensch `mode==-2`), Switch 2 (KI), Switch 3 (Rassen-Cast-VFX/Sound), Wurf/Rückschlag, Mana-Abzug, Switch 4 (46 Zauber-IDs), 7 Beschwörungen & Einheiten-Platzierung |
| 3 | `0x0041DBF4..0x0041DDB0` | 444 B (`0x1BC`) | `set_zauber` | `int set_zauber(int uid, int spell_id, int duration)` | Trägt Effekt `spell_id - 0x84B` in die 5 Effekt-Slots `D+0x1B`/`D+0x1C` ein (inkl. MP-Paket `0x2C`) |
| 4 | `0x0041DFF3..0x0041EA82` | 2.703 B (`0xA8F`) | `chck_effx` | `void chck_effx(int uid, int spell_id, int mode)` | Zauber-VFX/Overlay-Animationen & Sound-Dispatch (inkl. MP-Paket `0x2E`) |
| 5 | `0x0046A2CB..0x0046A48C` | 449 B (`0x1C1`) | `recursive_heal` | `void recursive_heal(int elem_id)` | Rekursive Ketten-Heilung verbundener Elemente mit `hp == 0` -> `1` |
| 6 | `0x0046A48C..0x0046BA18` | 5.516 B (`0x158C`) | `use_item` | `int use_item(int uid, int item_id)` | **Alle 14 aktiven Item-/Trank-Handler** (`0x0F..0x3E`, Switch 5 @ `0x0046B96A`) |
| 7 | `0x0046BA18..0x0046BA7F` | 103 B (`0x67`) | `replace_item` | `int replace_item(int uid, int old_id, int new_id)` | Ersetzt Item-IDs in den 5 Inventar-Slots `D+0x0C..0x10` |
| 8 | `0x004A49D0..0x004A4C55` | 645 B (`0x285`) | `turn_update_ap_items` *(Auszug aus `0x004A4946`)* | `void turn_update_unit(int16_t uid)` | Rundenbeginn: Item-Cooldown-Resets, Überdosis-Probe `0x14`, AP/Fernkampf-Reset, Effekt `0x84D` (`-18` AP) |

### 1.1 Analysierte Hilfsfunktionen & Callbacks

| VA | Rekonstruierter Name | Aufgabe |
|---|---|---|
| `0x0041FB98` | `item_radius_collect_cb` | Callback für `0x46BA7F` (u. a. Blaues Amulett `0x0D`): sammelt Einheiten mit `item_id` in sichtbaren Hexes in `0x5F6530[25]` |
| `0x00422195(uid, skip_flag)` | `magic_resist_check` | Prüft `Annakors Schutz (0x84C)` & `Godfrends Umhang (0x08)` (außer `skip_flag == 1`), dann `Schicksalsgemme (0x0F -> 0x11 -> 0x73)` |
| `0x0042240C(uid, range, flags)` | `select_target_hex` | Markiert gültige Ziel-Hexes (`tile+0x03 |= 0x80`) für Zauber/Items |
| `0x0042380B(&tx, &ty, uid, dir)` | `find_summon_anchor` | Sucht freien Ankerplatz für beschworene Einheiten |
| `0x00425E68(uid)` | `is_linked_unit` | Prüft `StaticUnit[uid].link != 0xFF` (`U+0x0D`) |
| `0x00425FA8(hex_idx)` | `is_hex_passable` | Passierbarkeitsprüfung für Teleport & Beschwörungen |
| `0x0043F62E(name, flag)` | `find_or_spawn_template` | Sucht/allokiert Einheiten-Template per Bezeichner (`"BAUM-E"`, `"SKELETTE"`, …) |
| `0x00463F96(uid, effect_id)` | `has_spell_effect` | Prüft `DynamicUnit[uid].effects[0..4]` auf `effect_id - 0x84B` |
| `0x00464065(uid, item_id)` | `has_item` | Prüft `DynamicUnit[uid].items[0..4]` auf `item_id` |
| `0x00464217(uid)` | `get_magic_cap` | Liefert Magiestufe (`U+0x15` + `Mod+0x14`) |
| `0x0046433F(uid)` | `ice_breath_aoe` | Spezial-Flächenangriff für `Eisiger Hauch (0x881)` |
| `0x00469FC9(uid)` | `get_unit_morale_penalty` | Moral-Abzug für `Xeribulos Antlitz (0x891)` |
| `0x0046A48C(uid, item_id)` | `use_item` | Verbraucht/schaltet ausgelöste Schutz-Items (`0x0F`, `0x11`, …) |
| `0x0046BA7F(x, y, radius, cb, param)` | `for_each_hex_in_radius` | Ruft `cb` für alle Hexes im Umkreis `radius` auf |
| `0x0046C049(x, y, idx, ..., dmg)` | `item_aoe_dmg_cb` | Ruft `beschuss(x, y, dmg, 2)` auf und speichert `hit_uid` in `0x5F6530[25]` |
| `0x0046C0DB(x, y, idx, ..., user_uid)` | `item_aoe_fear_cb` | Sammelt Nicht-User-Einheiten (`uid != user_uid`) in `0x5F6530[25]` (ohne Schaden) |
| `0x0046C188(x, y, type)` | `place_hex_effect` | Platziert Boden-Effekt/Feuer (`0x14` = Flammenwand, `0x07` = Feuerball-Brand) |
| `0x004A2094(hex, type, id, a, b)` | `spawn_hex_object` | Platziert Objekt auf Hex (genutzt von Item `0x3D`) |
| `0x004B0EBA(msg, 30, x, y+1)` | `show_banner` | Zeigt Statusmeldung über der Einheit |
| `0x004B1728(uid)` | `mark_unit_acted` | Setzt `StaticUnit[uid].f39 |= 0x02` |

### 1.2 Alle 6 Aufrufer von `exec_magic` (`0x00414A87`)

| Aufrufer-VA | Übergebene Parameter `(spell_id, caster, tx_or_mode, ty_or_uid, flags)` | Pfad |
|---|---|---|
| `0x004013CA` | `(-1, -1, -1, -1, -1)` | Easter Egg #1: benennt `"Kaiserlicher"` (P1) / `"Knochen"` in `"Dominique"` um |
| `0x00401418` | `(-1, -1, -1, -1, -2)` | Easter Egg #2: benennt `"Jason"` in `"Jason Klingor"` um & setzt Kampfwerte (HP=100, Angr=25, Rüst=20, BP=80) |
| `0x00404493` | `(spell_id, uid, tx, ty, flags)` | **KI-Zauber** (`mode != -2` → **Switch 2**) |
| `0x0049A017` | `(spell_id, uid, -2, -1, -1)` | **Spieler-Zauber** (`mode == -2` → **Switch 1**) |
| `0x004B331B` | `(-1, uid, -1, -1, -1)` | Sonder-Ereignis / Event-Trigger |
| `0x004BE9B6` | `(id, caster, -3, ty, flags)` | **Multiplayer-Empfang** (`mode == -3` → liest `0x5F1D01`, springt zu `0x417858`) |

---

## 2. Datenstrukturen & Globale Variablen (Ergänzung zu 02A/02B)

**`DynamicUnit` (`0x005CD5D8`, Stride `0x2D` = 45 B) — Magie-/Item-relevante Offsets:**

| Offset | Abs. (Index 0) | Typ | Bedeutung |
|---|---|---|---|
| `+0x03` | `0x5CD5DB` | `uint8_t` | Aktuelle AP (`48` mit Item `0x14`, sonst `bp * 2 + Mod+0x0C * 9`) |
| `+0x04` | `0x5CD5DC` | `uint8_t` | Kampf-/Statusflags (`& 0x02` = Moralbruch/Flucht) |
| `+0x05` | `0x5CD5DD` | `uint8_t` | Verbleibende Fernkampfsalven (`2` mit Item `0x10`, sonst `U+0x1C`, mind. `1` falls `U+0x24 != 0`) |
| `+0x06` | `0x5CD5DE` | `uint8_t` | Aktions-/Beschwörungsflag (`= 0` bei Rundenbeginn, `= 1` nach Teleport/Summon) |
| `+0x07` | `0x5CD5DF` | `uint8_t` | **Aktuelles Mana** (`mana`, max. `get_magic_cap(uid) * 10` bei Manatrank) |
| `+0x0B` | `0x5CD5E3` | `uint8_t` | **Speed-Trank-Überdosis-Zähler** (inkrementiert je Runde mit Item `0x14`) |
| `+0x0C..0x10` | `0x5CD5E4` | `uint8_t[5]` | 5 Inventar-/Item-Slots |
| `+0x11` | `0x5CD5E9` | `int16_t` | Runden-Flags (`& 0x01` = nächste Runde aussetzen / `Ring der Zeit`) |
| `+0x1B..0x24` | `0x5CD5F3` | `struct { uint8_t id; uint8_t dur; }[5]` | 5 Effekt-Slots (`id = effect_id - 0x84B`, `dur` = Dauer / `0xFF` permanent) |
| `+0x25..0x2B` | `0x5CD5FD` | `int16_t[4]` | Aktive `chck_effx`-VFX-Animation (`start`, `end`, `cur`, `frame_aux`) |

**Relevante Globale Variablen:**

| Adresse | Typ | Bedeutung |
|---|---|---|
| `0x004F9764` | `uint32_t` | Wetter-/Karten-Zauber-Bitmaske (`0x01`=`0x87F`, `0x02`=`0x885`, `0x04`=`0x886`, `0x08`=`0x887`, `0x02000000`=`0x862`) |
| `0x004F9CA0..AC` / `0x4FA0E0` | `int16_t` | Explosions-/Cast-VFX-Parameter (`type`, `x`, `y`, `sprite_start`, `sprite_end`) |
| `0x004F9F1C` | `uint32_t` | MP-Wait-Flags (`0x08` = Cast-Bestätigung, `0x10` = Client-Wait) |
| `0x004F9F30` | `int32_t` | Zuletzt beschworene `uid` (oder `-1`) |
| `0x005F0B44` | `int32_t` | Globale Ziel-Einheiten-ID (`target_uid`, auch in `magic_resist_check` genutzt!) |
| `0x005F140C` / `0x5F1410` | `int32_t` | Ziel-Hex `(tx, ty)` |
| `0x005F1CF8..0x5F1D25` | `struct` | MP-Pakete `0x29` (Zauber-Start), `0x2A` (Ergebnis/Restmana), `0x2B` (Cast-Ende) |
| `0x005F6530` | `int32_t[25]` | Treffer-/Umkreis-Einheiten-Liste (mit `-1` initialisiert) |
| `0x005F7D28` | `uint8_t[]` | MP-Paket `0x2C` (`set_zauber`: `uid`, `spell_id`, `duration`) |
| `0x005EF968` | `uint8_t[]` | MP-Paket `0x2E` (`chck_effx`: `uid`, `spell_id`, `mode`) |

---

## 3. Master-Tabelle aller Zauber-IDs (`0x84C..0x897`)

Alle **46 aktiven Zauber-IDs** (aus UI-Registrierung `0x0048A498..`, Switch 1 `0x00416DE4`, Switch 2 `0x0041770B` und Switch 4 `0x0041DAE4`).  
*Ungenutzte IDs (`0x850, 0x851, 0x860, 0x864..0x87D, 0x890`, insgesamt 30) springen sofort zum Default-No-Op (`0x41DBDB`).*

| ID | Originalname | Min-Mana (UI) | Stufe (Cap) | Kosten SW1 (Mensch) | Kosten SW2 (KI) | RW SW1 / SW2 | Switch-4-Handler | Wirkung / Formel / Dauer / Besonderheit |
|---|---|---|---|---:|---:|---|---|---|
| `0x84C` | Annakors Schutz | 3 | 1 | 2 | 2 | 15 / 15 | `0x419AED` | `set_zauber(t, 0x84C, -1)` (perm.); schützt gegen Zauber (außer `skip_flag==1`) |
| `0x84D` | Lähmung | 4 | 1 | 3 | 3 | 15 / 15 | `0x419AED` | `set_zauber(t, 0x84D, -1)` (perm.); `-18` AP bei Rundenbeginn / `-12` bei Ring der Zeit (`[G2]`) |
| `0x84E` | Magischer Schild | 4 | 1 | 3 | 3 | 15 / 15 | `0x419AED` | `set_zauber(t, 0x84E, -1)` (perm.); Defensiv-Buff (`chck_effx` mode `2`) |
| `0x84F` | Magische Parade | 4 | 1 | 3 | 3 | 15 / 15 | `0x419AED` | `set_zauber(t, 0x84F, -1)` (perm.); Nahkampf-Parade (`chck_effx` mode `1`) |
| `0x852` | Raumloser Pfad | 4 | 2 | **3** | **2** | 20 / 20 | `0x419897` | Teleport: `chck_effx`, entfernt Elemente (`0x4AF95B`), platziert neu ab `(tx, ty)` via `0x41CF27` |
| `0x853` | Heilende Hand | 2 | 1 | 1 | 1 | 5 / 5 | `0x41BDA4` | Alle Elemente von `target_uid`: `hp++` (ohne Max-HP-Clamp im Handler! Letzter Check via SW1/SW2) |
| `0x854` | Meridas Kind | 4 | 1 | 3 | 3 | 15 / 15 | `0x418F2A` | Bis zu 50 Projektile (Sprite `0x4B2/0x4E2/0x5A2`) auf `target_uid`, `set_zauber(t, 0x854, -1)` (perm.) |
| `0x855` | Meridas Strafe | 2 | 2 | 1 | 1 | 5 / 5 | `0x41AB96` | Explosions-VFX `0x46C..0x475` (`0xFA4`), **`beschuss(tx, ty, 20, 2)`** (rüstungsbrechend 20!) + Moralprobe |
| `0x856` | Fluch der Götter | 4 | 2 | 3 | 3 | 15 / 15 | `0x418E6C` | Magieresistenz (`skip=0`), dann Fallthrough in `0x883` (`set_zauber(t, 0x856, 2)`, Dauer 2!) |
| `0x857` | Heilige Stärke | 4 | 2 | 3 | 3 | 15 / 15 | `0x419AED` | `set_zauber(t, 0x857, -1)` (perm.); Kampf-Buff (`chck_effx` mode `1`) |
| `0x858` | Meridas Zorn | 4 | 2 | 3 | 3 | 15 / 15 | `0x419AED` | `set_zauber(t, 0x858, -1)` (perm.); Kampf-Buff (`chck_effx` mode `1`) |
| `0x859` | Knochenbann | 5 | 3 | **4** | **5** | 15 / 15 | `0x41A390` | Anti-Untote (blockiert durch `0x893`): je Element `1d6 >= 4` (50 %), Einzel-Elem +`1d6 >= 3` → tötet Element! (`[SM7]`, `[SM12]`) |
| `0x85A` | Sieg des Lichts | 6 | 3 | 5 | 5 | 15 / 15 | `0x41A390` | Anti-Untote: je Element **`1d6 >= 5` (33,3 %!)** — *schwächer als `0x859`!* (`[SM7]`, `[SM12]`) |
| `0x85B` | Flammenschlag | 4 | 2 | **3** | **2** | 10 / 10 | `0x41ACEC` | 50 Partikel, `dmg=7`, 7-Hex-Feuer-Splash `beschuss(..., 7, 1)` + Boden-Effekt `0x07` + Moralprobe (`+2` temp.) (`[SM5]`) |
| `0x85C` | Flammenwand | 3 | 1 | **3** | **2** | 10 / 10 | `0x41AD50` | 5-Hex-Wand (`0x46C188(..., 0x14)`, `dmg=7`) **+ Fallthrough in 7-Hex-Splash!** (`[SM1]`, `[SM5]`) |
| `0x85D` | Feuriger Meister | 11 | 2 | 10 | 10 | 5 / 5 | `0x41C637` | **Beschwörung:** `"Feuer-Ele"`, VFX `0x739..0x74A` |
| `0x85E` | Feuerball | 3 | 1 | **2** | **3** | 12 / 12 | `0x41AD1E` | Projektil `0x60E`, `dmg=7`, Zentrum `beschuss` **+ Fallthrough = 2× Zentrum + 6× Nachbar!** (`[SM5]`) |
| `0x85F` | *(Wald-/Geländezauber)* | — | — | 2 | 2 | 15 / 15 | `0x419CB0` | Setzt 2×2-Block (`(tx,ty)..(tx+1,ty+1)`) auf Terrain `0x09` (skippt `x<=0`/`y<=0`) |
| `0x861` | Herr des Waldes | — | — | 5 | 5 | 5 / 5 | `0x41C59D` | **Beschwörung:** `"BAUM-E"`, VFX `0x70A..0x713` |
| `0x862` | Kleine Freunde | 42* | — | 3 | 3 | 5 / 5 | `0x419C5E` | Setzt `0x4F9764 = 0x02000000` (überschreibt Wetter-Bits! → `[SM11]`) |
| `0x863` | Magische Wurzeln | — | — | 1 | 1 | 6 / 6 | `0x419B8E` | Setzt Ziel-Hex-Gelände auf `0x10` (ohne Bounds-Check! → `[SM17]`) |
| `0x87E` | Schnelle Kufen | 2 | 1 | **2** | **1** | 10 / 10 | `0x419AED` | `set_zauber(t, 0x87E, -1)` (perm.); Bewegungs-Buff (`chck_effx` mode `3`) |
| `0x87F` | Xeribulos Atem | 5 | 2 | **5** | **8** | — | `0x419F70` | Wetter-Bit `0x4F9764 |= 0x01`, ruft `0x456DFD(active_player)` |
| `0x880` | Shanfradas Hammer | 4 | 3 | **4** | **3** | 5 / 5 | `0x41ACE0` | `dmg=20`! VFX `0x6BE..0x6C2`, bei `1d6 > 1` `beschuss(tx,ty,20,0)` **+ Fallthrough in 7-Hex-Splash mit `dmg=20`!** (`[SM5]`) |
| `0x881` | Eisiger Hauch | 5 | 2 | **5** | **4** | — | `0x41A306` | Ruft Flächenfunktion `0x46433F(caster_uid)` auf |
| `0x882` | Purpurene Aura | 2 | 1 | 2 | 2 | 5 / 5 | `0x418F2A` | Bis zu 50 Projektile (Sprite `0x104 + (i%9)*12`), `set_zauber(t, 0x882, 3)` (Dauer 3!) |
| `0x883` | Furienwut | 2 | 1 | 2 | 2 | 7 / 7 | `0x418E89` | `set_zauber(t, 0x883, 2)` (Dauer 2!); Bonus-Gegenangriff im Nahkampf (vgl. `[M2]` in 02A) |
| `0x884` | Eisiger Meister | 10 | 3 | 10 | 10 | 5 / 5 | `0x41C9BA` | **Beschwörung:** `"EIS-ELE"`, VFX `0x3B6..0x3C4` |
| `0x885` | *(Wetter-Zauber 2)* | — | — | 3 | 2 | — | `0x419FCD` | Setzt Wetter-Bit `0x4F9764 |= 0x02` |
| `0x886` | *(Wetter-Zauber 3)* | — | — | 3 | 2 | — | `0x419FF6` | Setzt Wetter-Bit `0x4F9764 |= 0x04` |
| `0x887` | *(Winter/Eiswelt)* | — | — | 3 | 2 | — | `0x41A01F` | Setzt `0x4F9764 |= 0x08` + wandelt **gesamte Karte** in Terrain `0x08`/`0x0E` um! |
| `0x888` | Melghurs Rache | 12 | 3 | **12** | **10** | 10 / 10 | `0x419AED` | `set_zauber(t, 0x888, -1)` (perm.); `set_zauber` reduziert Zähler bei erneutem Aufruf! |
| `0x889` | Skartrak | 10 | 3 | 10 | 10 | 10 / 10 | `0x419648` | Magieresistenz (`skip=0`), Projektil `0x476`, `set_zauber(t, 0x889, -1)` (perm.) |
| `0x88A` | Darszars Unbill | 5 | 1 | 6 | 6 | 20 / 20 | `0x41CA4F` | **Beschwörung:** `"PEIND"` (Peindämon), VFX `0x3A2..0x3B5` |
| `0x88B` | Schrecken d. Abyss | 9 | 2 | 9 | 9 | 5 / 5 | `0x41C890` | **Beschwörung:** `"Schrecke"` (Khybors Schrecken), VFX `0x3C5..0x3DA` |
| `0x88C` | Xeribulos Jäger | 7 | 2 | 7 | 7 | 5 / 5 | `0x41C925` | **Beschwörung:** `"Dai Re"` (Dai Re'Coon), VFX `0x9D9..0x9EC` |
| `0x88D` | Wahnsinn | 3 | 2 | **3** | **6** | 10 / 10 | `0x41BE9B` | Magieresistenz (`skip=1`), Projektil `0x72D`; je Element `dir = rand()%7` (**OOB!** → `[SM2]`), Nahkampf-Trefferwurf `>=20` → 1 Schaden |
| `0x88E` | Todesgriff | 6 | 2 | **6** | **2** | 15 / 15 | `0x41A861` | Magieresistenz (`skip=1`), Projektil `0xA5B`; bei `1d6 >= 2` (83,3 %): heilt Caster-Elemente `+1` HP & `apply_damage(target_elem, 1)` |
| `0x88F` | Xantarts Mantel | 4 | 1 | **4** | **3** | — | `0x4195AD` | **`set_zauber(caster_uid, 0x88F, 4)`** (nicht `target_uid`! → `[SM10]`), `chck_effx` auf `target_uid` |
| `0x891` | Xeribulos Antlitz | 3 | 1 | **3** | **6** | 5 / 5 | `0x41A612` | Magieresistenz (`skip=1`), Projektil `0x6A4`; falls `0x469FC9(t) + stat_12(t) - 3 + 1d6 < morale(t)` → Flucht (`0x408026`) |
| `0x892` | Besessenheit | 12 | 3 | **12** | **8** | 15 / 15 | `0x419A0A` | `set_zauber(t, 0x892, -1)` (perm.), Explosions-VFX `0x686..0x699` |
| `0x893` | Knochenschild | 2 | 2 | **2** | **5** | 15 / 15 | `0x419AED` | `set_zauber(t, 0x893, -1)` (perm.); blockt `0x859`/`0x85A`! |
| `0x894` | Schwarze Saat | 6 | 1 | 5 | 5 | 8 / 8 | `0x41C6F7` | **Beschwörung:** je 1/3 `"SKELETTE"`, `"SKELETTR"`, `"ZOMBI"`; `elem_count = 1d6` (ungeclampt! → `[SM13]`) |
| `0x895` | Knöcherner Trutz | 3 | 1 | 3 | 3 | 15 / 15 | `0x419AED` | `set_zauber(t, 0x895, -1)` (perm.); Defensiv-Buff (`chck_effx` mode `4`) |
| `0x896` | Schnelles Gebein | 5 | 1 | 5 | 5 | 15 / 15 | `0x419AED` | `set_zauber(t, 0x896, -1)` (perm.); Bewegungs-Buff (`chck_effx` mode `1`) |
| `0x897` | Unheiliges Leben | 4 | 2 | dyn.\*\* | dyn.\*\* | 6 / 6 | `0x41C396` | Belebt **1** totes Untoten-Element wieder; setzt **HP hartcodiert auf `150` (`0x96`)**! (`[SM6]`) |

*\* `0x862` liest in der UI-Funktion einen Vergleichswert `42` (kein normaler Mana-Schwellenwert).*  
*\*\* `0x897` berechnet dynamisch `missing = max_elem_count - elem_count; cost = (missing >= 3) ? 12 : missing * 4;`.*

---

## 4. Kernlogik von `exec_magic` (`0x00414A87..0x0041DBF4`)

### 4.1 Prolog, Blaues Amulett, Rassen-VFX (Switch 3) & Zauber-Fehlschlag (`0x004183F2..0x00418855`)

```c
int exec_magic(int spell_id, int caster_uid, int tx_or_mode, int ty_or_uid, int flags) {
    // 1. Easter Eggs (-1,-1,-1,-1,-1 -> "Dominique", -1,-1,-1,-1,-2 -> "Jason Klingor")
    if (spell_id == -1 && caster_uid == -1 && tx_or_mode == -1 && ty_or_uid == -1) {
        if (flags == -1) { rename_unit("Kaiserlicher"/"Knochen", "Dominique"); goto summon_place; }
        if (flags == -2) { rename_and_buff("Jason", "Jason Klingor", hp=100, atk=25, arm=20, bp=80); goto summon_place; }
    }

    srand(time(NULL));
    if (tx_or_mode == -3) { load_mp_packet_0x5F1D01(); goto send_and_cast; }

    // Verlinkter Zauberwirker (z. B. Magier/Held in Regiment)
    int eff_caster = caster_uid;
    if (is_linked_unit(caster_uid) && U[caster_uid].magic_cap == 0 && U[U[caster_uid].link].magic_cap != 0)
        eff_caster = U[caster_uid].link;

    // 2. Blaues Amulett (Item 0x0D) im Umkreis von 6 Hexes (= "30 Schritt" in Meldung; Handbuch: "10 Schritte")
    item_radius_collect_cb(0x10000000, 0, 0, 0, 0x0D);
    if (for_each_hex_in_radius(cx, cy, 6, item_radius_collect_cb, 0)) {
        show_banner("Das Blaue Amulett verhindert\n jeden Zauber, im Umkreis\n von 30 Schritt.\n" + name(eff_caster), 30, ux, uy + 1);
        return 0;
    }

    // 3. Switch 1 (mode == -2: Mensch) vs Switch 2 (KI) -> setzt cost ([ebp-4]) & range ([ebp-0x114])
    if (tx_or_mode == -2) { /* Switch 1 @ 0x416DE4 */ }
    else                  { /* Switch 2 @ 0x41770B */ }

    if (D[eff_caster].mana < cost) return 0;
    int saved_cost = cost; // [ebp-8]
    if (spell_id != -1) mark_unit_acted(caster_uid);

send_and_cast:
    // MP-Paket 0x29 senden / auf Bestätigung warten (0x4F9F1C |= 0x08 -> BUG [SM15] bei 0x418E35!)
    // Switch 3 @ 0x4182A3: Rassen-/Typ-abhängige Cast-Animation & Sound (U+0x02):
    //   0x0B -> Sound 0x5CCF6C/0x5B837C, VFX 0x0B
    //   0x0E -> Sound 0x5CCF70/0x5B8380, VFX 0x0E
    //   0x10 -> Sound 0x5CCF64/0x5B8374, Sprites 0x00..0x46 (mode 0x10)
    //   0x14 -> Sound 0x5CCF74/0x5B8384, Sprites 0x64..0x8B (mode 0x14)
    //   0x15 -> Sound 0x5CCF78/0x5B8388, VFX 0x15
    //   0x28 -> Sound 0x5CCF68/0x5B8378, Sprites 0x00..0x0F (mode 0x28)
    //   0x29 (Druiden) -> Sound 0x5CCF60/0x5B8370, Sprites 0x00..0x46 (mode 0x0F)
    //   default -> Sprites 0xA0..0xC5 (mode 0x00)

    // 4. Zauber-Fehlschlag & Rückschlag (0x00418331..0x00418855)
    if (spell_id != -1 && (abs(rand()) % 4) + 1 == 1) {       // 25% Prüfwahrscheinlichkeit
        int fail_roll = roll_1d20() + saved_cost;
        if (fail_roll > 20) {
            int r2 = roll_1d20();                             // [SM3]: +saved_cost FEHLT! Nur 1..20!
            if (r2 >= 28) {
                // 2 Schaden (für Druiden U+0x02 == 0x29: eigene Meldung)
                apply_damage(caster_elem, 2);
                if (E[caster_elem].hp < 0) remove_element(caster_elem);
            } else if (r2 >= 25 || r2 <= 27) {                // ORIGINAL ||-BUG @ 0x418595! (behoben!)
                // 1 Schaden an Zauberwirker (traf im Original bei JEDEM Fehlschlag!)
                apply_damage(caster_elem, 1);
                if (E[caster_elem].hp < 0) remove_element(caster_elem);
            } else {
                // 0x00418745 [S1] behoben (Original: fehlende else-if + uint8-Unterlauf + >20-Hack)
                if (r2 >= 20)      D[eff_caster].mana = 0;
                else if (r2 >= 15) D[eff_caster].mana >>= 1;
                else if (r2 >= 5)  D[eff_caster].mana = max(0, D[eff_caster].mana - 5);
                else               D[eff_caster].mana = max(0, D[eff_caster].mana - get_magic_cap(eff_caster));
                show_banner("Der Zauber ist fehlgeschlagen.", 30, ux, uy + 1);
            }
            goto finish_fail;
        }
    }

    // 5. Erfolg: Mana abziehen & Score-Update
    D[eff_caster].mana -= saved_cost;
    kill_credit(eff_caster, -(cost * 4));
    // -> Switch 4 @ 0x0041DAE4 (siehe Master-Tabelle Kapitel 3)
}
```

### 4.2 Beschwörungen (`0x0041C59D..0x0041CAA6`) & Einheiten-Platzierung (`0x0041CF27..0x0041D961`)

| Zauber-ID | Name | Template-String | Explosions-/Spawn-Sprites | Wait-Frame | Besonderheit |
|---|---|---|---|---|---|
| `0x861` | Herr des Waldes | `"BAUM-E"` | `0x70A..0x713` | `0x710` | Sound `0x5CCF20/0x5B8330` |
| `0x85D` | Feuriger Meister | `"Feuer-Ele"` | `0x739..0x74A` | `0x746` | 2 Sounds (`0x5CCEA4` + `0x5CCEA8`) |
| `0x894` | Schwarze Saat | 1/3 `"SKELETTE"`, 1/3 `"SKELETTR"`, 1/3 `"ZOMBI"` | `0x44E..0x457` + `0x714..0x72C` | `0x454`/`0x724` | `elem_count = roll_1d6()` (**ungeclampt!** → `[SM13]`), ungenutzte Slots `flags = 0xC9`, Mode `0xFA4` |
| `0x88B` | Schrecken d. Abyss | `"Schrecke"` | `0x3C5..0x3DA` | `0x3D3` | Sound `0x5CCC58/0x5B8068` |
| `0x88C` | Xeribulos Jäger | `"Dai Re"` | `0x9D9..0x9EC` | `0x9E6` | Sound `0x5CCC88/0x5B8098` |
| `0x884` | Eisiger Meister | `"EIS-ELE"` | `0x3B6..0x3C4` | `0x3BE` | Sound `0x5CCF60/0x5B8370` |
| `0x88A` | Darszars Unbill | `"PEIND"` | `0x3A2..0x3B5` | `0x3AB` | Sound `0x5CCEFC/0x5B830C` |

Wenn `find_summon_anchor(&tx, &ty, uid, dir)` (`0x42380B`) `0` liefert, werden sämtliche `Element`-Structs (`0x41` B) und das `StaticUnit`-Struct (`0x75` B) mit `memset(..., 0)` gelöscht. Andernfalls platziert der Block `0x41CF27..0x41D961` jedes Element einzeln (Fallback: Ring-Suche über 6 Richtungen + bis zu 5 Schritte entlang `caster->facing`; bei Platzmangel wird `U.elem_count` gekürzt).

### 4.3 `set_zauber` (`0x0041DBF4..0x0041DDB0`)

```c
int set_zauber(int uid, int spell_id, int duration) {
    if (g_net_player == g_active_player) mp_send_0x2C(uid, spell_id, duration);
    uint8_t slot_id = (uint8_t)(spell_id - 0x84B);

    // 1. Vorhandenen Slot aktualisieren (Sonderfall 0x888: dekrementiert Zähler!)
    for (int i = 0; i < 5; i++) {
        if (D[uid].effects[i].id == slot_id) {
            if (spell_id == 0x888) D[uid].effects[i].dur--;
            else                   D[uid].effects[i].dur = (duration >= 0) ? (uint8_t)duration : 0xFF;
            return 1;
        }
    }
    // 2. Freien Slot suchen (id == 0)
    for (int i = 0; i < 5; i++) {
        if (D[uid].effects[i].id == 0) {
            D[uid].effects[i].id  = slot_id;
            D[uid].effects[i].dur = (duration >= 0) ? (uint8_t)duration : 0xFF;
            return 1;
        }
    }
    return 0; // Alle 5 Slots belegt
}
```

### 4.4 `chck_effx` (`0x0041DFF3..0x0041EA82`) — Kompakter VFX-Überblick

Sendet im MP Paket `0x2E` (außer `mode == 3`), prüft `mode` + aktiven Effekt (`has_spell_effect`) und startet über `0x420E65(0, uid, start, end, start, 0)` ein Overlay-Sprite inkl. Sound aus `0x5CCA98[snd_idx]` / `0x5B7EA8[snd_idx]`.

| `spell_id` | Trigger-`mode` | Sprite-Range | `snd_idx` |
|---|---|---|---|
| `0x852` (Raumloser Pfad) | `0` | `0x6D8..0x6F0` | `0x131` |
| `0x853` (Heilende Hand) | `0` | `0x76F..0x780` | `0x109` |
| `0x84C` (Annakors Schutz) | `0`, `5`, `6` | `0x74B..0x75C` | `0x109` |
| `0x87E` (Schnelle Kufen) | `0`, `3` | `0x2C4..0x2C9` | `0x109` |
| `0x893` (Knochenschild) | `0`, `5` | `0x32A..0x333` | `0x114` |
| `0x888` (Melghurs Rache) | `0`, `5` | `0x824..0x835` | `0x114` |
| `0x896` (Schnelles Gebein) | `0`, `1` | `0xA25..0xA30` | `0x115` |
| `0x895` (Knöcherner Trutz) | `0`, `4` | `0x33E..0x347` | `0x116` |
| `0x883` (Furienwut) | `0`, `1` | `0x6C0..0x6CB` | `0x10A` |
| `0x882` (Purpurene Aura) | `0`, `1`, `2` | `0x2BC..0x2E3` | `0x129` |
| `0x857` (Heilige Stärke) | `0`, `1` | `0xA01..0xA12` | `0x12A` |
| `0x854` (Meridas Kind) | `0`, `4` | `0x37A..0x38D` | `0x12D` |
| `0x856` (Fluch der Götter) | `0`, `4` | `0x28D..0x29E` | `0x12F` |
| `0x84F` (Magische Parade) | `0`, `1` | `0x99D..0x9AB` | `0x12B` |
| `0x84E` (Magischer Schild) | `0`, `2` | `0x961..0x96F` | `0x12C` |
| `0x84D` (Lähmung) | `0`, `3` | `0xA3D..0xA4B` | `0x121` |
| `0x88F` (Xantarts Mantel) | `0` | `0x6C0..0x6CB` | `0x10D` |
| `0x897` (Unheiliges Leben) | `0` | `0x793..0x7A1` | `0x131` |
| `0x859` (Knochenbann) | `0x859` (als `mode`!) | `0x480..0x498` | `0x121` |
| `0x858` (Meridas Zorn) | `0`, `1` | `0x7B4..0x7BD` | `0x10E` |

*(Hinweis: Bei `0x859` & `0x85A` wird `chck_effx(target, elem_ids[0], 0x859)` aufgerufen — beide zeigen dasselbe Sprite `0x480..0x498` → `[SM12]`.)*

---

## 5. Master-Tabelle aller Item-/Trank-Handler (`0x0046A48C..0x0046BA18`)

Switch 5 @ `0x0046B96A` (`item_id - 0x0F`, Bereich `0x0F..0x3E`, 14 aktive Handler).

| Item-ID | Handler-VA | State-Übergang (`replace_item`) | Rolle / Name | Exakte Wirkung & Besonderheit |
|---|---|---|---|---|
| `0x0F` | `0x46A9DA` | `0x0F -> 0x11` | **Schicksalsgemme** (Ladung 1) | Sound `0x5CCF10/0x5B8320`; von `magic_resist_check` (`0x422195`) automatisch ausgelöst |
| `0x11` | `0x46AA17` | `0x11 -> 0x73` | **Schicksalsgemme** (Ladung 2) | Sound `0x5CCF10/0x5B8320`; letzter Verbrauch → `0x73` (erschöpft) |
| `0x12` | `0x46AEDA` | `0x12 -> 0x9C` | **Schutz-Item** (3. Typ) | Sound `0x5CCF58/0x5B8368`; Rettungswurf in Fernkampf/Artillerie (vgl. 02B) |
| `0x33` | `0x46AA54` | `0x33 -> 0x97` | **Teleport-Item** | Ziel-Hex im Umkreis 30 (`0x42240C`), entfernt & setzt alle Elemente neu; Rundenreset `0x97 -> 0x33` (`0x4A49AF`) |
| `0x34` | `0x46AC7F` | *(kein!)* | **Manatrank** *(unverbraucht!)* | `r = 1d6`: bei `1..5` **`+r` Mana** (max `magic_cap * 10`); bei `6` **`-6` Mana** (min `0`). **Wird nie verbraucht!** (`[SM16]`) |
| `0x35` | `0x46AD6D` | `0x35 -> 0x00` | **Heiltrank** | `hp = min(elem[0].hp + 2, max_hp)`; **überschreibt HP *aller* Elemente**! (`[SM9]`) |
| `0x36` | `0x46AFB6` | `0x36 -> 0x9A` | **Horn der Zerstörung?** | Radius 4: `beschuss(x, y, 4, 2)` (rüstungsbrechend 4!) + `kill_credit` + `morale_check(-1)` → Flucht |
| `0x37` | `0x46AF18` | `0x37 -> 0x14` | **Geschwindigkeitstrank** | `D.f0B = 1`; falls `bp < 24`: `ap += bp * 48` (**Überlauf-Bug `[G1]` behoben!**); Rundenbeginn: `ap = 48`, Überdosis-Probe `counter > 1d6` → `0x9B` + 1 dmg |
| `0x38` | `0x46AE9C` | `0x38 -> 0x9C` | **Einmal-Verbrauchsitem** | Sound `0x5CCF58/0x5B8368`, markiert als verbraucht (`0x9C`) |
| `0x39` | `0x46B23C` | `0x39 -> 0x9D` | **Pergament des Schreckens** | VFX `0x46C..0x475` (`0xFA4`), Radius 10: `beschuss(x, y, 1, 2)` + `morale_check(-102)` → Flucht |
| `0x3A` | `0x46B554` | `0x3A -> 0x9E` | **Schreckens-Banner** | Radius 8 (überspringt User!): **kein Schaden**, `morale_check(-102)` → Flucht |
| `0x3C` | `0x46AE61` | `0x3C -> 0x13` | **Trank der Stärke / Kampf-Buff** | Sound `0x5CCF0C/0x5B831C`; aktiv bis Rundenbeginn (`0x4A49C0`: `0x13 -> 0x00`) |
| `0x3D` | `0x46A4D0` | `0x3D -> 0x00` | **Wurf-/Explosions-Item** | Range 30: 7 Projektile auf `(tx, ty)`, `(rand()%21)+12 >= 20` (62 %) → `apply_damage(ground, 1)` + `spawn_hex_object(hex, 0x36, 0x3D)` (`[SM14]`) |
| `0x3E` | `0x46B7B3` | `1..2 -> 0x15`, `6 -> 0x16` | **Ring der Zeit** | `r = 1d6`: **`1..2` (33 %)** Extra-Zug (AP/Fernkampf neu, `0x84D` `-12` AP → `[G2a]`); **`6` (17 %)** nächste Runde aussetzen (`D.f11 \|= 1`); **`3..5` (50 %)** stummer No-Op! (`[SM16]`) |

### 5.1 `recursive_heal` (`0x0046A2CB`), `replace_item` (`0x0046BA18`) & Rundenbeginn (`0x004A49D0..0x004A4C55`)

```c
void recursive_heal(int elem_id) {
    if (E[elem_id].hp != 0) return;
    E[elem_id].hp = 1;
    g_heal_counter++; // 0x5EF6AC
    int uid = E[elem_id].owner_uid;
    int ex = elem_world_x(uid, elem_id), ey = elem_world_y(uid, elem_id);
    int layer = (E[elem_id].flags & 0x20) ? 1 : 0;
    for (int d = 0; d < 6; d++) {
        // [SM17]: KEIN Bounds-Check für (ex+dx, ey+dy)!
        int n = get_hex_elem((ey + dy[d]) * g_map_w + ex + dx[ey & 1][d], layer);
        if (n > 0 && E[n].hp == 0 && E[n].owner_uid == uid)
            recursive_heal(n);
    }
}

int replace_item(int uid, int old_id, int new_id) {
    for (int i = 0; i < 5; i++)
        if (D[uid].items[i] == old_id)
            D[uid].items[i] = new_id; // [SM8]: KEIN break -> ersetzt ALLE Duplikate!
    return 0;
}

// Auszug aus turn_update_unit (0x004A49A3..0x004A4C55)
replace_item(uid, 0x97, 0x33); // Teleport-Item wieder bereit
replace_item(uid, 0x13, 0x00); // Temp-Trank (0x3C) ausgelaufen
replace_item(uid, 0x15, 0x3E); // Ring der Zeit (0x3E) wieder bereit
if (g_net_player == g_active_player && has_item(uid, 0x14)) {
    if (D[uid].speed_counter > roll_1d6()) {
        replace_item(uid, 0x14, 0x9B);
        if (apply_damage(U[uid].elem_ids[0], 1) < 0) remove_element(U[uid].elem_ids[0]);
        D[uid].speed_counter = 0;
    } else {
        D[uid].speed_counter++;
    }
    mp_send_0x20(uid);
}
D[uid].ap = has_item(uid, 0x14) ? 48 : (uint8_t)(U[uid].bp * 2);
D[uid].ap += (uint8_t)(Mod[uid].ap_bonus * 9);
D[uid].ranged_shots = has_item(uid, 0x10) ? 2 : U[uid].max_shots;
if (!D[uid].ranged_shots && U[uid].ranged_type) D[uid].ranged_shots = 1;
D[uid].flags_04 = 0; D[uid].summon_flag = 0; D[uid].turn_flags = 0;
if (has_spell_effect(uid, 0x84D))
    D[uid].ap -= 18; // [G2b] behoben: sättigend >= 0 statt uint8-Unterlauf!
// Danach: Item 0x16 (Ring-der-Zeit-Stun) setzt ranged_shots = 0 und ap = 0.
```

> **Hinweis zu Effekt-Dauern:** Im untersuchten Rundenbeginn-Block `0x004A49D0..0x004A4C55` existiert **kein** generischer Tickdown für die Effekt-Slots `D+0x1B`/`D+0x1C` (die meisten Zauber übergeben `-1` = `0xFF` permanent; nur `0x856`/`0x883` = `2`, `0x882` = `3`, `0x88F` = `4`, und `0x888` dekrementiert bei erneutem Aufruf in `set_zauber`).

---

## 6. Bug-Register (Behoben + Neu entdeckt)

### 6.1 Bereits behobene Bugs (aktiv in `dplayx.dll`)

| ID | VA | Original-Bytes | Beschreibung | Status |
|---|---|---|---|---|
| **Rückschlag `\|\|`** | `0x00418595` | `83 BD D8 FE FF FF 19 0F 8D 0D 00 00 00 83 BD D8 FE FF FF 1B 0F 8F 96 01 00 00` | `if (roll >= 25 \|\| roll <= 27)` statt `&&` → **jeder** fehlgeschlagene Zauber fügte dem Wirker 1 Schaden zu. | Behoben (`KeinZauberRueckschlag`-Hook) |
| **`[S1]`** | `0x00418745` | `83 BD D8 FE FF FF 14 ...` | Fehlende `else if` (Doppel-Abzug bei `15..19`), toter `< 0`-Check & `> 20`-Lösch-Hack beim Mana-Verlust. | Behoben (`MagieUndTrankBugsBeheben=1`) |
| **`[G1]`** | `0x0046AF76` | `8A 8C C0 3F C6 56 00 C1 E1 04 8D 04 49 ...` | Geschwindigkeitstrank (`0x37`): `ap += bp * 48` lief ab `bp >= 5` in `uint8_t` über; ersetzt durch `max(ap, 48)`. | Behoben (`MagieUndTrankBugsBeheben=1`) |
| **`[G2a]` / `[G2b]`** | `0x0046B8A5`, `0x004A4C34` | `8A 8C C0 DB D5 5C 00 83 E9 0C` / `... 12` | Effekt `0x84D` zog `12` bzw. `18` ohne Unterlauf-Clamp von `uint8_t AP` ab (`238..255`). | Behoben (`MagieUndTrankBugsBeheben=1`) |

### 6.2 Neu entdeckte Bugs in Phase 2C (noch **nicht** gepatcht)

| ID | Schwere | VA | Original-Bytes | Disassembly-Nachweis & Auswirkung | Fix-Vorschlag |
|---|---|---|---|---|---|
| **`[SM1]`** | **Kritisch** | `0x0041B43E`, `0x0041B4F1`, `0x0041B583` | `89 95 C4 FE FF FF` / `C7 85 C4 FE FF FF 00 00 00 00` / `8B 8D C4 FE FF FF 0F BF 84 88 68 97 4F 00` | **Flammenwand (`0x85C`) clobbert Richtungs-Variable `[ebp-0x13c]`!** Sobald das 1. Wand-Hex einen Gegner trifft, überschreibt die Dedup-Schleife `[ebp-0x13c]` mit dem Slot-Index `0..6`. Das 2. Wand-Hex springt dann in eine zufällige Richtung (bei `6` = OOB-Read in `0x4F9768`!). Gleiches Muster beim 2. Arm (`0x41B6B9`/`0x41B76C`/`0x41B7FE`). | Richtung in eigener freier Stack-Variable (oder über Register) retten statt `[ebp-0x13c]`. |
| **`[SM2]`** | **Kritisch** | `0x0041C12A` | `B9 07 00 00 00 99 F7 F9 0F BF C2 50` | **Wahnsinn (`0x88D`) würfelt `rand() % 7` statt `rand() % 6`!** Richtung `6` liest out-of-bounds über das Ende der 6er-Hex-Nachbartabelle `0x4F9768` hinaus; zusätzlich fehlt an `0x41C258` der Bounds-Check auf `(nx, ny)` in `0x5B903C` (Crash-Risiko am Kartenrand). | 1-Byte-Patch: `B9 07` → `B9 06` (`% 6`) + optionaler Bounds-Check vor `0x41C258`. |
| **`[SM3]`** | **Hoch** | `0x004183E7` | `E8 C4 B3 00 00 89 85 D8 FE FF FF 83 BD D8 FE FF FF` | **Rückschlag-Wurf vergisst `+ saved_cost` (`[ebp-0x08]`)!** `roll_1d20()` liefert nur `1..20`, daher sind `>= 25` (1 dmg) und `>= 28` (2 dmg) nach dem `\|\|`-Fix bei `0x418595` **unerreichbar**. Bei `KeinZauberRueckschlag=0` gibt es nie Selbstschaden, sondern nur Manaverlust (`[S1]`). | `add eax, [ebp-0x08]` vor `mov [ebp-0x128], eax` per Trampolin (oder bewusst dokumentieren, falls milderes Verhalten gewünscht). |
| **`[SM4]`** | **Hoch** | `0x00415173..0x004176E6` | *(Switch 1 vs. Switch 2)* | **Inkonsistente Mana-Kosten zwischen Mensch (`mode==-2`, SW1) und KI (SW2) bei 16 Zaubern:** u. a. `0x88E` (6 vs. 2), `0x892` (12 vs. 8), `0x88D` (3 vs. 6), `0x893` (2 vs. 5), `0x891` (3 vs. 6), `0x87F` (5 vs. 8), `0x888` (12 vs. 10), `0x87E` (2 vs. 1), `0x852` (3 vs. 2), `0x881` (5 vs. 4), `0x88F` (4 vs. 3), `0x880` (4 vs. 3), `0x85E` (2 vs. 3), `0x859` (4 vs. 5), `0x85B` (3 vs. 2), `0x85C` (3 vs. 2). | SW2-Werte an die Spieler-Kosten in SW1 (oder an die Handbuch-/UI-Werte) angleichen. |
| **`[SM5]`** | **Hoch** | `0x0041B9DB` | `81 7D 08 5B 08 00 00 0F 85 00 00 00 00` | **Leeres `if (spell == 0x85B) ;` verursacht Fallthrough aller 4 Feuer-/Schlag-Zauber in den 7-Hex-Splash!** `0x85E` (Feuerball) trifft das Zentrum **2×**, `0x85C` (Flammenwand) macht zusätzlich zur Wand 7-Hex-Splash, und `0x880` (Shanfradas Hammer) verteilt **rüstungsbrechenden Schaden `20` auf alle 7 Hexes**! | Saubere Fallunterscheidung vor `0x41B9E8`: `0x85C`/`0x85E`/`0x880` gezielt zu `0x41BBF9` springen lassen (falls kein Splash gewünscht). |
| **`[SM6]`** | **Hoch** | `0x0041C52A` | `8B 85 BC FE FF FF 8B C8 C1 E0 06 66 C7 84 08 0F BD 54 00 96 00` | **`Unheiliges Leben` (`0x897`) setzt HP hartcodiert auf `150` (`0x96`)** statt `U[target].max_hp` (`U+0x1D`)! Zudem ruft `0x41C57B` `place_element(old_id)` statt `dead_id` auf und berechnet bis zu 12 Mana für `>= 3` fehlende Elemente, belebt aber nur **1** Element. | HP auf `U[target].f1D` setzen und `dead_id` sauber auf die Karte stellen. |
| **`[SM7]`** | **Hoch** | `0x0041A4B8` | `81 7D 08 59 08 00 00 ... 83 F8 04 ... 81 7D 08 5A 08 00 00 ... 83 F8 05` | **`Sieg des Lichts` (`0x85A`, 6 Mana) schwächer als `Knochenbann` (`0x859`, 5 Mana)!** `0x859` tötet bei `1d6 >= 4` (50 %), `0x85A` nur bei `1d6 >= 5` (33,3 %). | Schwelle für `0x85A` auf `>= 3` (66,7 %) oder `>= 2` korrigieren. |
| **`[SM8]`** | **Hoch** | `0x0046BA48` | `8A 94 08 E4 D5 5C 00 3B 55 0C 0F 85 16 00 00 00 ... 88 84 11 E4 D5 5C 00` | **`replace_item` hat kein `break`/`return`:** Verbraucht eine Einheit einen Trank/Item, werden **alle identischen Duplikate** im Inventar gleichzeitig ersetzt/gelöscht! | Nach Ersetzen des ersten Treffers sofort zu `0x46BA73` springen (außer für Reset-Aufrufe wie `0x97`/`0x13`/`0x15` optional). |
| **`[SM9]`** | **Hoch** | `0x0046AE3F` | `66 89 84 0B 0F BD 54 00` | **`Heiltrank` (`0x35`) überschreibt HP *aller* Elemente mit `min(elem[0].hp + 2, max_hp)`!** Gesunde hintere Elemente werden auf den Wert eines verwundeten `elem[0]` **herabgesetzt** (bzw. verwundete sofort vollgeheilt, wenn `elem[0]` voll ist). | Jedes Element individuell mit `min(E[e].hp + 2, max_hp)` heilen. |
| **`[SM10]`** | Mittel | `0x0041961D` | `6A 04 8B 45 08 50 8B 45 0C 50 E8 C8 45 00 00 83` | **`Xantarts Mantel` (`0x88F`) setzt Buff auf `caster_uid` (`[ebp+0x0C]`) statt `target_uid` (`0x5F0B44`)**, während `chck_effx` die Animation auf `target_uid` abspielt. | Prüfen, ob Selbstbuff beabsichtigt ist; sonst `push [0x5F0B44]` statt `push [ebp+0x0C]`. |
| **`[SM11]`** | Mittel | `0x00419CA1` | `C7 05 64 97 4F 00 00 00 00 02` | **`Kleine Freunde` (`0x862`) überschreibt `0x4F9764 = 0x02000000`** statt `|=`, wodurch aktive Wetter-Effekte (`0x01`/`0x02`/`0x04`/`0x08`) gelöscht werden. | `or DWORD PTR ds:0x4F9764, 0x02000000`. |
| **`[SM12]`** | Mittel | `0x0041A40F` | `68 59 08 00 00` | **`Sieg des Lichts` (`0x85A`) übergibt fest `0x859`** an `chck_effx` (und beide übergeben `elem_ids[0]` als `spell_id` an `0x41A3E7`). | `[ebp+0x08]` statt `0x859` übergeben (kosmetisch, da VFX identisch). |
| **`[SM13]`** | Mittel | `0x0041C7D9` | `E8 77 6F 00 00 8B 8D EC FE FF FF ... 88 84 C9 2E C6 56 00` | **`Schwarze Saat` (`0x894`) setzt `elem_count = roll_1d6()` ohne Clamp auf `max_elem_count` (`U+0x05`).** Bei Einheiten mit `< 6` Max-Elementen drohen ungültige Slot-Zugriffe. | `if (cnt > U[uid].f05) cnt = U[uid].f05;`. |
| **`[SM14]`** | Mittel | `0x0046A782` | `A1 04 F9 5C 00` | **Item `0x3D` sendet im MP-Paket `0x34` `U[0x5CF904].elem_count` statt `7`**, und die Projektil-Distanzberechnung (`0x46A6CE`: `0F BF 05 C2 20 5F 00 ...`) liest 7× Slot `0`. | `mov DWORD PTR ds:0x5B904D, 7` & Slot-Index `ecx*8` bei Distanzberechnung. |
| **`[SM15]`** | Niedrig | `0x00418E35` | `83 0D 1C 9F 4F 00 08` | **MP-Wait-Flag `0x4F9F1C` wird nach Bestätigung mit `or 0x08` gesetzt statt mit `and ~0x08` gelöscht** (vgl. `0x417911` & `0x418C0B`). | `83 25 1C 9F 4F 00 F7` (`and ..., ~0x08`). |
| **`[SM16]`** | Niedrig | `0x0046ACA5`, `0x0046B7D9` | `E8 AB 8A FB FF ... 83 7D E8 06` / `E8 77 7F FB FF ... 83 7D E8 03` | **Manatrank (`0x34`) wird nie verbraucht** (kein `replace_item`-Aufruf), und **Ring der Zeit (`0x3E`) ist bei Wurf `3..5` (50 %) ein stummer No-Op**. | Design-Entscheidung vor Patching (ggf. Banner-Meldung bei `0x3E` No-Op). |
| **`[SM17]`** | Niedrig | `0x0046A3DA`, `0x00419C2E`, `0x004221BD` | *(mehrere Stellen)* | Fehlende Kartenrand-Checks in `recursive_heal` (`0x46A3DA`) & `Magische Wurzeln` (`0x419C2E`); `magic_resist_check` (`0x422195`) liest global `0x5F0B44` statt Parameter `[ebp+0x08]`. | Defensive Bounds-Checks / Parameter-Verwendung. |

---

## 7. Priorisierte Patch-Empfehlungen (für nächsten Schritt)

1. **`[SM1]` (Kritisch):** Flammenwand-Richtungs-Clobber (`0x0041B4F1`/`0x0041B76C`) — verhindert OOB-Read & falsche Wandgeometrie.
2. **`[SM2]` (Kritisch):** Wahnsinn `rand() % 7` → `% 6` (`0x0041C12A`, 1-Byte-Fix!) + Rand-Check.
3. **`[SM8]` (Hoch):** `replace_item` nach erstem Treffer beenden (verhindert gleichzeitigen Verlust doppelter Heiltränke).
4. **`[SM9]` (Hoch):** Heiltrank (`0x35`) elementweise heilen statt `elem[0]` auf alle zu kopieren.
5. **`[SM7]` (Hoch):** `Sieg des Lichts` (`0x85A`) stärker als `Knochenbann` (`0x859`) machen.
6. **`[SM6]` (Hoch):** `Unheiliges Leben` (`0x897`) HP `150` → `max_hp` & `dead_id` korrekt registrieren.
7. **`[SM5]` (Hoch) & `[SM4]` (Hoch) & `[SM3]` (Hoch):** Bewusst als Balance-Entscheidung prüfen (`dw1_cheats.ini`-Schalter!), da sie das historische Spielgefühl deutlich beeinflussen.
