# Demonworld (1997, v1.31) – Sound-ID-Katalog

Vollständiges Verzeichnis aller **1.365 aktiven Sound-IDs** in `hex_lib\SND.KEY` / `hex_lib\SND.DAT` (22.050-Hz-Basis), ermittelt durch Analyse der Archivstruktur und der Referenzen in `dw1.exe`.

## Eigene Sounds ersetzen (`sounds/<ID>.wav`)

Mit aktiviertem `[Audio]`-Upgrade in `dw1_cheats.ini` (`AudioEngineUpgrade=1`, `WavOverridesAktiv=1`) sucht `dplayx.dll` beim Laden automatisch nach einer Datei im Unterordner `sounds\` neben `dw1.exe`:

```text
<Spielordner>\sounds\<ID>.wav
```

- **Unterstütztes Format:** Unkomprimiertes RIFF/WAVE PCM (`8-Bit` unsigned oder `16-Bit` signed), **Mono oder Stereo**, beliebige Abtastrate (empfohlen: `44.100 Hz`, `16-Bit PCM`). Zusätzliche Chunks (`LIST`, `INFO`, `JUNK`, `fact`) werden sauber übersprungen.
- **Beispiel:** `sounds\441.wav` ersetzt den primären UI-Klicksound, `sounds\248.wav` den Standard-Wind-Loop (`SOUNDWIND`).
- **Fallback:** Fehlt eine Datei, wird automatisch das Original-ADPCM-Sample aus `SND.DAT` wiedergegeben (Negative-Cache verhindert erneute Festplattenzugriffe im Gefecht).

---

## 1. Gesamtstatistik & Bereichsübersicht

- **Aktive Sound-IDs:** `1365` (ID `10` bis `10099`)
- **Gesamtgröße `SND.DAT`:** `31.665.000` Bytes (0-Byte-Gaps, `sum(size) == file_size`, 0 OOB-Einträge)
- **Eindeutige MD5-Hashes:** `1351` (`13` Duplikatgruppen)
- **Gesamtdauer (bei 22.050 Hz, 4-Bit IMA-ADPCM = 2 Samples/Byte):** `2872.1 s` (`47.9 min`)
- **Einträge > 64.000 B (`0xFA00`):** `34` (alle in IDs `256..614`; `0x5B7EA8` ist `DWORD` → **nicht** betroffen! Nur Unit-Soundset-Größen in `0x5B9BB8` sind auf `0xFA00` gekappt.)
- **Vergleich `ISO_LIB\SND.KEY`:** Enthält exakt dieselben `467` IDs im Bereich `10..614` (Original 11.025 Hz).
- **Hinweis `SND_11k_backup.KEY`:** Enthielt 25 OOB-Müll-Slots (`10000` und `10051..10074`, uninitialisierter Speicher beim 1997er Packing), die im 22-kHz-Remaster bereinigt wurden.

| ID-Bereich | Anzahl | Größenbereich (Bytes) | Dauer (s @ 22.050 Hz) | Loader / Array in `dw1.exe` | Rolle |
| :--- | ---: | :--- | :--- | :--- | :--- |
| `10–99` | 74 | `1,228`–`42,752` | `0.11`–`3.88` | `0x5CCA98[id]` (`0..699`) | Basis-SFX & Einheiten-Sets (auch `ISO_LIB`) |
| `100–199` | 100 | `1,446`–`57,602` | `0.13`–`5.22` | `0x5CCA98[id]` (`0..699`) | Basis-SFX, u. a. Beschwörungen `112`, `124` (auch `ISO_LIB`) |
| `200–299` | 100 | `5,504`–`176,640` | `0.50`–`16.02` | `0x5CCA98[id]` + `0x54A560` | Ambient-Defaults (`242`, `246`, `248`, `256`), Zauber (`259`–`296`), `SCHNEE` (`262`) |
| `300–318` | 19 | `21,744`–`175,616` | `1.97`–`15.93` | `0x5CCA98[id]` (`0..699`) | Spatial-Zauber (`306`–`312`), Untoten-Beschwörung (`318`), Duplikate von `291`–`296` |
| `401–461` | 60 | `184`–`128,790` | `0.02`–`11.68` | `0x5CCA98[id]` + `0x54B504` | UI-Sounds (`441`–`443`, `448`–`449`), Rundenstart-Fanfaren (`444`–`447`) |
| `501–599` | 99 | `960`–`118,782` | `0.09`–`10.77` | `0x5CCA98[id]` + `0x54A56C` | `SOUNDFEUER` (`511`), Zauber (`523`, `526`), lange SFX |
| `600–614` | 15 | `4,974`–`1,181,694` | `0.45`–`107.18` | `0x5CCA98[id]` (`0..699`) | Sehr lange Audio-Streams (bis `107,18 s`), Musik/Atmosphäre |
| `1001–1099 … 5001–5099` | 495 | `4,628`–`52,036` | `0.42`–`4.72` | `0x54A588` / `0x54ABC8` / `0x54B208` | Categorized Banks `v=0..4`, `cat=1..99` (je 99 Sounds, 495 gesamt) |
| `1100–1127` | 28 | `9,758`–`55,678` | `0.89`–`5.05` | `0x54B6B8[cat]` | Einzel-Bank `cat=100..127` (28 Sounds) |
| `6001–6038 … 10001–10038` | 190 | `3,568`–`40,448` | `0.32`–`3.67` | `0x54A588` (nur ohne Low-RAM-Flag) | Bank `1..38`, Varianten `v=5..9` (190 Sounds) |
| `6039–6050 … 10039–10050` | 60 | `12,704`–`30,080` | `1.15`–`2.73` | *nicht geladen* | 60 Extra-Varianten in `SND.DAT` (Loader `0x43C6A4` stoppt bei `v=4`) |
| `6075–6099 … 10075–10099` | 125 | `9,664`–`58,496` | `0.88`–`5.31` | *nicht geladen* | 125 Extra-Varianten in `SND.DAT` (Loader `0x43CA41` stoppt bei `v=4`) |

## 2. Direkt in `dw1.exe` referenzierte Sound-IDs (verifiziert)

| ID | Größe (B) | Dauer (s) | Verwendung / Disassembly-Nachweis |
| ---: | ---: | ---: | :--- |
| `99` | `33,368` | `3.03` | Zauber/Aktion (ch 3, non-spatial @ `0x4196A0`) |
| `112` | `17,328` | `1.57` | Beschwörung: Schrecken (`Schrecke`, ch 3 @ `0x41C904`) |
| `124` | `14,592` | `1.32` | Beschwörung: Dai Re (`Dai Re`, ch 3 @ `0x41C999`) |
| `237` | `10,832` | `0.98` | Einheiten-Loop (ch 0, loop=1, spatial @ `0x4453EB`) |
| `242` | `11,268` | `1.02` | Ambient Default: `SOUNDTRUPPE` (ch 7B, loop=1 @ `0x43BDAD`, `0x49C0D8`) |
| `246` | `15,232` | `1.38` | Ambient Default: `SOUNDWALD` (ch 6, loop=1 @ `0x43BD77`, `0x49BE7A`) |
| `248` | `44,672` | `4.05` | Ambient Default: `SOUNDWIND` (ch 4, loop=1 @ `0x43BD41`, `0x49BCBA`) |
| `256` | `176,640` | `16.02` | Ambient Default: `SOUNDWASSER` (ch 5, loop=1 @ `0x43BD5C`, `0x49BD9A`) |
| `259` | `11,720` | `1.06` | Beschwörung: Feuerelementar A (`Feuer-Ele`, ch 3 @ `0x41C6AB`) |
| `260` | `21,282` | `1.93` | Beschwörung: Feuerelementar B (`Feuer-Ele`, ch 2 @ `0x41C6D1`) |
| `262` | `44,160` | `4.01` | Schnee/Umgebungseffekt (`SCHNEE`, ch 3, spatial @ `0x466DB6`) |
| `270` | `29,952` | `2.72` | Zauber/Ereignis (ch 3 @ `0x41A377`, `0x41AD11`, `0x41AD43`; auch dynamisch @ `0x41E94D`) |
| `274` | `33,280` | `3.02` | Zauber/Ereignis (ch 3 @ `0x41AD43`, `0x41AD75`) |
| `277` | `32,768` | `2.97` | Zauber/Ereignis (ch 3 @ `0x41AD75`) |
| `281` | `32,896` | `2.98` | Beschwörung/Zauber (bei `EIS-ELE`/`PEIND`, ch 3 @ `0x41CA9C`) |
| `283` | `29,440` | `2.67` | Zauber/Aktion (ch 3 @ `0x419C51`; ch 2 @ `0x46AB4B`) |
| `284` | `25,728` | `2.33` | Zauber/Aktion (ch 3 @ `0x41ABFF`) |
| `285` | `25,728` | `2.33` | Zauber/Aktion (ch 2 @ `0x46AD8B`, `0x46AE7F`) |
| `286` | `34,816` | `3.16` | Zauber/Aktion (ch 2 @ `0x46A9F8`, `0x46AA35`) |
| `287` | `27,138` | `2.46` | Magie-Regeneration/Aktion (ch 2 @ `0x46AC9D`, vor `0x46ACAA`) |
| `288` | `25,088` | `2.28` | Zauber/Aktion (ch 3 @ `0x419C99`) |
| `290` | `28,992` | `2.63` | Zauber/Beschwörung: u. a. Baumelementar (`BAUM-E`) & Held/Szene (`0x414BD5`, `0x414D95`, `0x41C611`) |
| `292` | `175,616` | `15.93` | Zauber/Aktion (ch 2 @ `0x46AFD4`) |
| `294` | `62,976` | `5.71` | Zauber-Fehlschlag/Schaden (ch 3 @ `0x418DB1`, `0x419FB2`; ch 2 @ `0x46B25A`) |
| `304` | `29,952` | `2.72` | Zauber/Aktion (ch 2 @ `0x46AEBA`, `0x46AEF8`, `0x46AF36`) |
| `305` | `21,744` | `1.97` | Zauber/Aktion (ch 2 @ `0x46B7D1`) |
| `306` | `44,032` | `3.99` | Zauber (spatial, ch 2 @ `0x417C05`) + Beschwörung `EIS-ELE` (`0x41CA2E`) |
| `307` | `44,032` | `3.99` | Zauber (spatial, ch 2 @ `0x417B40`) |
| `308` | `30,864` | `2.80` | Zauber (spatial, ch 2 @ `0x418186`) |
| `309` | `37,888` | `3.44` | Zauber (spatial, ch 2 @ `0x417EF8`) |
| `310` | `24,476` | `2.22` | Zauber (spatial, ch 2 @ `0x418061`) |
| `311` | `32,256` | `2.93` | Zauber (spatial, ch 2 @ `0x417CCA`) |
| `312` | `41,728` | `3.78` | Zauber (spatial, ch 2 @ `0x417D8F`) |
| `318` | `77,704` | `7.05` | Beschwörung Untote (`SKELETTE`/`SKELETTR`/`ZOMBI`, `0x41C883`); Zauber (`0x46A758`); heiliger Boden (`0x4B341F`) |
| `441` | `2,318` | `0.21` | UI-Sound A (Klick/Auswahl, ch 2 @ `0x488A17`, `0x488B07`, `0x49D1FA`) |
| `442` | `3,126` | `0.28` | UI-Sound B (Schaltfläche/Menü, ch 2 ×6 @ `0x488C70`..`0x48936A`) |
| `443` | `5,486` | `0.50` | UI-Sound C (Dialog/Save/Festung, ch 2 ×6 @ `0x48983A`..`0x48CFA9`) |
| `444` | `51,582` | `4.68` | Rundenstart Spieler 2 Variante A (ch 0 @ `0x4983D4`) |
| `445` | `56,926` | `5.16` | Rundenstart Spieler 1 Variante A (ch 0 @ `0x4983D4`) |
| `446` | `78,430` | `7.11` | Rundenstart Spieler 2 Variante B (ch 0 @ `0x4983D4`) |
| `447` | `64,046` | `5.81` | Rundenstart Spieler 1 Variante B (ch 0 @ `0x4983D4`) |
| `448` | `93,950` | `8.52` | UI/Ereignis (ch 0 @ `0x4897D7`) |
| `449` | `128,790` | `11.68` | UI/Ereignis (ch 4 @ `0x489802`) |
| `511` | `53,630` | `4.86` | Ambient Default: `SOUNDFEUER` (ch 7A, loop=1 @ `0x43BD92`, `0x49BFB6`) |
| `523` | `24,830` | `2.25` | Zauber/Aktion (ch 2 @ `0x46B572`) |
| `526` | `42,238` | `3.83` | Zauber/Aktion (ch 3 @ `0x41BF4A`) |

## 3. Identische Sound-Duplikate in `hex_lib\SND.DAT` (MD5)

| IDs | Größe (B) | Dauer (s) |
| :--- | ---: | ---: |
| `67`, `209` | `5,504` | `0.50` |
| `89`, `214` | `21,354` | `1.94` |
| `291`, `313` | `72,930` | `6.61` |
| `292`, `314` | `175,616` | `15.93` |
| `293`, `315` | `156,946` | `14.24` |
| `294`, `316` | `62,976` | `5.71` |
| `295`, `317` | `44,104` | `4.00` |
| `296`, `318` | `77,704` | `7.05` |
| `561`, `562` | `58,738` | `5.33` |
| `3079`, `3080` | `23,616` | `2.14` |
| `4021`, `4023`, `4025` | `22,270` | `2.02` |
| `4022`, `4024` | `17,860` | `1.62` |
| `5078`, `5080` | `24,256` | `2.20` |

## 4. Einheiten-Soundsets (`EIN.DAT` → `0x5C91D8`) & Hinweis zu `EIN.DAT`

- `EIN.DAT` / `EIN.KEY` liegen nicht in ``, daher konnten die pro Einheitentyp verknüpften IDs aus `0..10099` hier nicht statisch aufgelöst werden.
- `dw1.exe @ 0x440A70` liest pro verwendetem Einheitentyp (`0..99`) **15 × `int32_t` Sound-IDs** (`0x3C` B) aus `EIN.DAT` in `0x5C91D8 + type * 60` und setzt `g_unit_sound_set_used[type] = 1`.
- Verifizierte aktive Slots in `dw1.exe`:
  - **Slot 0 (`+0x00`):** Bewegung / Marsch / Hufgetrappel (`0x4474BE`, `0x45D93F`, `0x4A2715`, `0x4A3068`, teils Loop)
  - **Slot 3 (`+0x0C`):** Treffer / Tod / Kampfereignis (`0x459471`, `0x4594E6`)
  - **Slot 5 (`+0x14`):** Angriff / Fernkampf / Artillerie-Schuss (`0x4618C5`, `0x465A77`, `0x466725`)
  - **Slot 6 (`+0x18`):** Nahkampf / Einschlag (`0x461ED4`) — **Loader-Bug @ `0x43C12E` prüft fälschlich Slot 7 – behoben durch `UnitSlot6BugBeheben=1` in `dw1_cheats.ini`!**
  - **Slot 7 (`+0x1C`):** Sonderaktion / Auswahl (`0x4A13DA`)
  - Slots `1, 2, 4, 8..14`: keine direkten Referenzen gefunden.

## 5. Vollständige Tabelle aller 1.365 aktiven Sound-IDs

| ID | Offset (B) | Größe (B) | Dauer (s) | Bereich | Anmerkung / Verifikation |
| ---: | ---: | ---: | ---: | :--- | :--- |
| `10` | `0` | `3936` | `0.36` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `27` | `3936` | `42752` | `3.88` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `28` | `46688` | `8128` | `0.74` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `29` | `54816` | `3312` | `0.30` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `30` | `58128` | `12000` | `1.09` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `31` | `70128` | `1428` | `0.13` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `32` | `71556` | `2936` | `0.27` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `33` | `74492` | `10848` | `0.98` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `34` | `85340` | `10482` | `0.95` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `35` | `95822` | `9600` | `0.87` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `36` | `105422` | `1372` | `0.12` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `37` | `106794` | `3136` | `0.28` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `38` | `109930` | `7554` | `0.69` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `39` | `117484` | `15504` | `1.41` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `40` | `132988` | `15296` | `1.39` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `41` | `148284` | `4448` | `0.40` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `42` | `152732` | `11190` | `1.01` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `43` | `163922` | `6030` | `0.55` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `44` | `169952` | `11896` | `1.08` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `45` | `181848` | `19806` | `1.80` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `46` | `201654` | `14454` | `1.31` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `47` | `216108` | `7952` | `0.72` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `48` | `224060` | `9984` | `0.91` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `49` | `234044` | `5524` | `0.50` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `50` | `239568` | `10128` | `0.92` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `51` | `249696` | `7936` | `0.72` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `52` | `257632` | `18496` | `1.68` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `53` | `276128` | `8610` | `0.78` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `54` | `284738` | `14356` | `1.30` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `55` | `299094` | `10046` | `0.91` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `56` | `309140` | `16734` | `1.52` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `57` | `325874` | `3388` | `0.31` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `58` | `329262` | `5770` | `0.52` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `59` | `335032` | `19922` | `1.81` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `60` | `354954` | `18586` | `1.69` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `61` | `373540` | `10400` | `0.94` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `62` | `383940` | `11552` | `1.05` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `63` | `395492` | `10080` | `0.91` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `64` | `405572` | `1228` | `0.11` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `65` | `406800` | `1408` | `0.13` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `66` | `408208` | `3216` | `0.29` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `67` | `411424` | `5504` | `0.50` | Basis/Einheiten-SFX (10–99, ISO+HEX) | MD5 identisch mit 209 |
| `68` | `416928` | `5504` | `0.50` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `69` | `422432` | `6016` | `0.55` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `70` | `428448` | `2348` | `0.21` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `71` | `430796` | `2800` | `0.25` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `72` | `433596` | `3058` | `0.28` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `73` | `436654` | `3944` | `0.36` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `74` | `440598` | `4424` | `0.40` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `75` | `445022` | `11040` | `1.00` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `76` | `456062` | `1504` | `0.14` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `77` | `457566` | `3056` | `0.28` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `78` | `460622` | `3832` | `0.35` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `79` | `464454` | `1592` | `0.14` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `80` | `466046` | `3164` | `0.29` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `81` | `469210` | `30168` | `2.74` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `82` | `499378` | `35754` | `3.24` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `83` | `535132` | `37450` | `3.40` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `84` | `572582` | `13056` | `1.18` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `85` | `585638` | `14976` | `1.36` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `86` | `600614` | `9056` | `0.82` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `87` | `609670` | `9280` | `0.84` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `88` | `618950` | `14368` | `1.30` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `89` | `633318` | `21354` | `1.94` | Basis/Einheiten-SFX (10–99, ISO+HEX) | MD5 identisch mit 214 |
| `90` | `654672` | `13376` | `1.21` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `91` | `668048` | `11482` | `1.04` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `92` | `679530` | `11104` | `1.01` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `93` | `690634` | `28992` | `2.63` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `94` | `719626` | `17968` | `1.63` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `95` | `737594` | `21120` | `1.92` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `96` | `758714` | `12258` | `1.11` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `97` | `770972` | `18688` | `1.70` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `98` | `789660` | `15136` | `1.37` | Basis/Einheiten-SFX (10–99, ISO+HEX) |  |
| `99` | `804796` | `33368` | `3.03` | Basis/Einheiten-SFX (10–99, ISO+HEX) | Zauber/Aktion (ch 3, non-spatial @ `0x4196A0`) |
| `100` | `838164` | `49664` | `4.50` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `101` | `887828` | `20544` | `1.86` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `102` | `908372` | `12572` | `1.14` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `103` | `920944` | `9728` | `0.88` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `104` | `930672` | `36848` | `3.34` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `105` | `967520` | `57602` | `5.22` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `106` | `1025122` | `6660` | `0.60` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `107` | `1031782` | `25280` | `2.29` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `108` | `1057062` | `24384` | `2.21` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `109` | `1081446` | `4928` | `0.45` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `110` | `1086374` | `23680` | `2.15` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `111` | `1110054` | `7514` | `0.68` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `112` | `1117568` | `17328` | `1.57` | Basis/Einheiten-SFX (100–199, ISO+HEX) | Beschwörung: Schrecken (`Schrecke`, ch 3 @ `0x41C904`) |
| `113` | `1134896` | `12096` | `1.10` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `114` | `1146992` | `24576` | `2.23` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `115` | `1171568` | `10150` | `0.92` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `116` | `1181718` | `9728` | `0.88` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `117` | `1191446` | `13824` | `1.25` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `118` | `1205270` | `34176` | `3.10` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `119` | `1239446` | `29568` | `2.68` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `120` | `1269014` | `7736` | `0.70` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `121` | `1276750` | `12678` | `1.15` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `122` | `1289428` | `10784` | `0.98` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `123` | `1300212` | `8160` | `0.74` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `124` | `1308372` | `14592` | `1.32` | Basis/Einheiten-SFX (100–199, ISO+HEX) | Beschwörung: Dai Re (`Dai Re`, ch 3 @ `0x41C999`) |
| `125` | `1322964` | `25088` | `2.28` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `126` | `1348052` | `3934` | `0.36` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `127` | `1351986` | `6592` | `0.60` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `128` | `1358578` | `4496` | `0.41` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `129` | `1363074` | `3248` | `0.29` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `130` | `1366322` | `5120` | `0.46` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `131` | `1371442` | `4920` | `0.45` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `132` | `1376362` | `2418` | `0.22` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `133` | `1378780` | `1490` | `0.14` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `134` | `1380270` | `3092` | `0.28` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `135` | `1383362` | `1446` | `0.13` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `136` | `1384808` | `2636` | `0.24` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `137` | `1387444` | `1506` | `0.14` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `138` | `1388950` | `3524` | `0.32` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `139` | `1392474` | `2402` | `0.22` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `140` | `1394876` | `3260` | `0.30` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `141` | `1398136` | `4844` | `0.44` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `142` | `1402980` | `5932` | `0.54` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `143` | `1408912` | `8350` | `0.76` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `144` | `1417262` | `6288` | `0.57` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `145` | `1423550` | `3770` | `0.34` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `146` | `1427320` | `5090` | `0.46` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `147` | `1432410` | `1904` | `0.17` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `148` | `1434314` | `3304` | `0.30` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `149` | `1437618` | `14944` | `1.36` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `150` | `1452562` | `3944` | `0.36` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `151` | `1456506` | `4090` | `0.37` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `152` | `1460596` | `2976` | `0.27` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `153` | `1463572` | `1948` | `0.18` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `154` | `1465520` | `4368` | `0.40` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `155` | `1469888` | `3160` | `0.29` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `156` | `1473048` | `6976` | `0.63` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `157` | `1480024` | `6144` | `0.56` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `158` | `1486168` | `9346` | `0.85` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `159` | `1495514` | `7618` | `0.69` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `160` | `1503132` | `1848` | `0.17` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `161` | `1504980` | `2156` | `0.20` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `162` | `1507136` | `3712` | `0.34` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `163` | `1510848` | `1890` | `0.17` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `164` | `1512738` | `4584` | `0.42` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `165` | `1517322` | `10220` | `0.93` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `166` | `1527542` | `12544` | `1.14` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `167` | `1540086` | `6466` | `0.59` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `168` | `1546552` | `26496` | `2.40` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `169` | `1573048` | `26496` | `2.40` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `170` | `1599544` | `26438` | `2.40` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `171` | `1625982` | `26048` | `2.36` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `172` | `1652030` | `13216` | `1.20` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `173` | `1665246` | `13312` | `1.21` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `174` | `1678558` | `26496` | `2.40` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `175` | `1705054` | `26354` | `2.39` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `176` | `1731408` | `26496` | `2.40` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `177` | `1757904` | `26438` | `2.40` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `178` | `1784342` | `26496` | `2.40` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `179` | `1810838` | `26496` | `2.40` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `180` | `1837334` | `26112` | `2.37` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `181` | `1863446` | `13120` | `1.19` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `182` | `1876566` | `26048` | `2.36` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `183` | `1902614` | `13216` | `1.20` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `184` | `1915830` | `25984` | `2.36` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `185` | `1941814` | `37570` | `3.41` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `186` | `1979384` | `37570` | `3.41` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `187` | `2016954` | `34688` | `3.15` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `188` | `2051642` | `22400` | `2.03` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `189` | `2074042` | `45312` | `4.11` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `190` | `2119354` | `16896` | `1.53` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `191` | `2136250` | `13248` | `1.20` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `192` | `2149498` | `13248` | `1.20` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `193` | `2162746` | `13248` | `1.20` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `194` | `2175994` | `13248` | `1.20` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `195` | `2189242` | `26406` | `2.40` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `196` | `2215648` | `26354` | `2.39` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `197` | `2242002` | `13344` | `1.21` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `198` | `2255346` | `26212` | `2.38` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `199` | `2281558` | `28130` | `2.55` | Basis/Einheiten-SFX (100–199, ISO+HEX) |  |
| `200` | `2309688` | `54954` | `4.98` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `201` | `2364642` | `51968` | `4.71` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `202` | `2416610` | `35170` | `3.19` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `203` | `2451780` | `40240` | `3.65` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `204` | `2492020` | `45312` | `4.11` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `205` | `2537332` | `29250` | `2.65` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `206` | `2566582` | `45568` | `4.13` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `207` | `2612150` | `45824` | `4.16` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `208` | `2657974` | `44672` | `4.05` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `209` | `2702646` | `5504` | `0.50` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) | MD5 identisch mit 67 |
| `210` | `2708150` | `22912` | `2.08` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `211` | `2731062` | `30314` | `2.75` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `212` | `2761376` | `23552` | `2.14` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `213` | `2784928` | `25704` | `2.33` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `214` | `2810632` | `21354` | `1.94` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) | MD5 identisch mit 89 |
| `215` | `2831986` | `7602` | `0.69` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `216` | `2839588` | `6586` | `0.60` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `217` | `2846174` | `18026` | `1.64` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `218` | `2864200` | `35504` | `3.22` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `219` | `2899704` | `12104` | `1.10` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `220` | `2911808` | `32222` | `2.92` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `221` | `2944030` | `30592` | `2.77` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `222` | `2974622` | `31170` | `2.83` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `223` | `3005792` | `24576` | `2.23` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `224` | `3030368` | `12160` | `1.10` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `225` | `3042528` | `12160` | `1.10` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `226` | `3054688` | `12224` | `1.11` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `227` | `3066912` | `12594` | `1.14` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `228` | `3079506` | `41088` | `3.73` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `229` | `3120594` | `23104` | `2.10` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `230` | `3143698` | `11386` | `1.03` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `231` | `3155084` | `23488` | `2.13` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `232` | `3178572` | `23488` | `2.13` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `233` | `3202060` | `25920` | `2.35` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `234` | `3227980` | `9084` | `0.82` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `235` | `3237064` | `21680` | `1.97` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `236` | `3258744` | `23672` | `2.15` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `237` | `3282416` | `10832` | `0.98` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) | Einheiten-Loop (ch 0, loop=1, spatial @ `0x4453EB`) |
| `238` | `3293248` | `23022` | `2.09` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `239` | `3316270` | `40448` | `3.67` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `240` | `3356718` | `20188` | `1.83` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `241` | `3376906` | `10802` | `0.98` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `242` | `3387708` | `11268` | `1.02` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) | Ambient Default: `SOUNDTRUPPE` (ch 7B, loop=1 @ `0x43BDAD`, `0x49C0D8`) |
| `243` | `3398976` | `59548` | `5.40` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `244` | `3458524` | `25872` | `2.35` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `245` | `3484396` | `33192` | `3.01` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `246` | `3517588` | `15232` | `1.38` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) | Ambient Default: `SOUNDWALD` (ch 6, loop=1 @ `0x43BD77`, `0x49BE7A`) |
| `247` | `3532820` | `12490` | `1.13` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `248` | `3545310` | `44672` | `4.05` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) | Ambient Default: `SOUNDWIND` (ch 4, loop=1 @ `0x43BD41`, `0x49BCBA`) |
| `249` | `3589982` | `8912` | `0.81` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `250` | `3598894` | `11126` | `1.01` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `251` | `3610020` | `15232` | `1.38` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `252` | `3625252` | `12490` | `1.13` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `253` | `3637742` | `12490` | `1.13` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `254` | `3650232` | `14054` | `1.27` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `255` | `3664286` | `14054` | `1.27` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `256` | `3678340` | `176640` | `16.02` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) | Ambient Default: `SOUNDWASSER` (ch 5, loop=1 @ `0x43BD5C`, `0x49BD9A`); >64 KB |
| `257` | `3854980` | `95232` | `8.64` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) | >64 KB |
| `258` | `3950212` | `19712` | `1.79` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `259` | `3969924` | `11720` | `1.06` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) | Beschwörung: Feuerelementar A (`Feuer-Ele`, ch 3 @ `0x41C6AB`) |
| `260` | `3981644` | `21282` | `1.93` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) | Beschwörung: Feuerelementar B (`Feuer-Ele`, ch 2 @ `0x41C6D1`) |
| `261` | `4002926` | `12796` | `1.16` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `262` | `4015722` | `44160` | `4.01` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) | Schnee/Umgebungseffekt (`SCHNEE`, ch 3, spatial @ `0x466DB6`) |
| `263` | `4059882` | `17740` | `1.61` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `264` | `4077622` | `45580` | `4.13` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `265` | `4123202` | `35330` | `3.20` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `266` | `4158532` | `36380` | `3.30` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `267` | `4194912` | `34368` | `3.12` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `268` | `4229280` | `33878` | `3.07` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `269` | `4263158` | `30400` | `2.76` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `270` | `4293558` | `29952` | `2.72` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) | Zauber/Ereignis (ch 3 @ `0x41A377`, `0x41AD11`, `0x41AD43`; auch dynamisch @ `0x41E94D`) |
| `271` | `4323510` | `28416` | `2.58` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `272` | `4351926` | `29568` | `2.68` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `273` | `4381494` | `31488` | `2.86` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `274` | `4412982` | `33280` | `3.02` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) | Zauber/Ereignis (ch 3 @ `0x41AD43`, `0x41AD75`) |
| `275` | `4446262` | `21632` | `1.96` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `276` | `4467894` | `15744` | `1.43` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `277` | `4483638` | `32768` | `2.97` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) | Zauber/Ereignis (ch 3 @ `0x41AD75`) |
| `278` | `4516406` | `30848` | `2.80` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `279` | `4547254` | `28672` | `2.60` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `280` | `4575926` | `33536` | `3.04` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `281` | `4609462` | `32896` | `2.98` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) | Beschwörung/Zauber (bei `EIS-ELE`/`PEIND`, ch 3 @ `0x41CA9C`) |
| `282` | `4642358` | `32000` | `2.90` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `283` | `4674358` | `29440` | `2.67` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) | Zauber/Aktion (ch 3 @ `0x419C51`; ch 2 @ `0x46AB4B`) |
| `284` | `4703798` | `25728` | `2.33` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) | Zauber/Aktion (ch 3 @ `0x41ABFF`) |
| `285` | `4729526` | `25728` | `2.33` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) | Zauber/Aktion (ch 2 @ `0x46AD8B`, `0x46AE7F`) |
| `286` | `4755254` | `34816` | `3.16` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) | Zauber/Aktion (ch 2 @ `0x46A9F8`, `0x46AA35`) |
| `287` | `4790070` | `27138` | `2.46` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) | Magie-Regeneration/Aktion (ch 2 @ `0x46AC9D`, vor `0x46ACAA`) |
| `288` | `4817208` | `25088` | `2.28` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) | Zauber/Aktion (ch 3 @ `0x419C99`) |
| `289` | `4842296` | `31744` | `2.88` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `290` | `4874040` | `28992` | `2.63` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) | Zauber/Beschwörung: u. a. Baumelementar (`BAUM-E`) & Held/Szene (`0x414BD5`, `0x414D95`, `0x41C611`) |
| `291` | `4903032` | `72930` | `6.61` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) | MD5 identisch mit 313; >64 KB |
| `292` | `4975962` | `175616` | `15.93` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) | Zauber/Aktion (ch 2 @ `0x46AFD4`); MD5 identisch mit 314; >64 KB |
| `293` | `5151578` | `156946` | `14.24` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) | MD5 identisch mit 315; >64 KB |
| `294` | `5308524` | `62976` | `5.71` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) | Zauber-Fehlschlag/Schaden (ch 3 @ `0x418DB1`, `0x419FB2`; ch 2 @ `0x46B25A`); MD5 identisch mit 316 |
| `295` | `5371500` | `44104` | `4.00` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) | MD5 identisch mit 317 |
| `296` | `5415604` | `77704` | `7.05` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) | MD5 identisch mit 318; >64 KB |
| `297` | `5493308` | `25782` | `2.34` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `298` | `5519090` | `26752` | `2.43` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `299` | `5545842` | `13334` | `1.21` | Ambient, Zauber & Ereignisse (200–299, ISO+HEX) |  |
| `300` | `5559176` | `27840` | `2.53` | Zauber & Szenen-SFX (300–318, ISO+HEX) |  |
| `301` | `5587016` | `29696` | `2.69` | Zauber & Szenen-SFX (300–318, ISO+HEX) |  |
| `302` | `5616712` | `30208` | `2.74` | Zauber & Szenen-SFX (300–318, ISO+HEX) |  |
| `303` | `5646920` | `31360` | `2.84` | Zauber & Szenen-SFX (300–318, ISO+HEX) |  |
| `304` | `5678280` | `29952` | `2.72` | Zauber & Szenen-SFX (300–318, ISO+HEX) | Zauber/Aktion (ch 2 @ `0x46AEBA`, `0x46AEF8`, `0x46AF36`) |
| `305` | `5708232` | `21744` | `1.97` | Zauber & Szenen-SFX (300–318, ISO+HEX) | Zauber/Aktion (ch 2 @ `0x46B7D1`) |
| `306` | `5729976` | `44032` | `3.99` | Zauber & Szenen-SFX (300–318, ISO+HEX) | Zauber (spatial, ch 2 @ `0x417C05`) + Beschwörung `EIS-ELE` (`0x41CA2E`) |
| `307` | `5774008` | `44032` | `3.99` | Zauber & Szenen-SFX (300–318, ISO+HEX) | Zauber (spatial, ch 2 @ `0x417B40`) |
| `308` | `5818040` | `30864` | `2.80` | Zauber & Szenen-SFX (300–318, ISO+HEX) | Zauber (spatial, ch 2 @ `0x418186`) |
| `309` | `5848904` | `37888` | `3.44` | Zauber & Szenen-SFX (300–318, ISO+HEX) | Zauber (spatial, ch 2 @ `0x417EF8`) |
| `310` | `5886792` | `24476` | `2.22` | Zauber & Szenen-SFX (300–318, ISO+HEX) | Zauber (spatial, ch 2 @ `0x418061`) |
| `311` | `5911268` | `32256` | `2.93` | Zauber & Szenen-SFX (300–318, ISO+HEX) | Zauber (spatial, ch 2 @ `0x417CCA`) |
| `312` | `5943524` | `41728` | `3.78` | Zauber & Szenen-SFX (300–318, ISO+HEX) | Zauber (spatial, ch 2 @ `0x417D8F`) |
| `313` | `5985252` | `72930` | `6.61` | Zauber & Szenen-SFX (300–318, ISO+HEX) | MD5 identisch mit 291; >64 KB |
| `314` | `6058182` | `175616` | `15.93` | Zauber & Szenen-SFX (300–318, ISO+HEX) | MD5 identisch mit 292; >64 KB |
| `315` | `6233798` | `156946` | `14.24` | Zauber & Szenen-SFX (300–318, ISO+HEX) | MD5 identisch mit 293; >64 KB |
| `316` | `6390744` | `62976` | `5.71` | Zauber & Szenen-SFX (300–318, ISO+HEX) | MD5 identisch mit 294 |
| `317` | `6453720` | `44104` | `4.00` | Zauber & Szenen-SFX (300–318, ISO+HEX) | MD5 identisch mit 295 |
| `318` | `6497824` | `77704` | `7.05` | Zauber & Szenen-SFX (300–318, ISO+HEX) | Beschwörung Untote (`SKELETTE`/`SKELETTR`/`ZOMBI`, `0x41C883`); Zauber (`0x46A758`); heiliger Boden (`0x4B341F`); MD5 identisch mit 296; >64 KB |
| `401` | `6575528` | `18368` | `1.67` | UI, Fanfaren & Bank 400–462 (ISO+HEX) |  |
| `402` | `6593896` | `25792` | `2.34` | UI, Fanfaren & Bank 400–462 (ISO+HEX) |  |
| `403` | `6619688` | `22336` | `2.03` | UI, Fanfaren & Bank 400–462 (ISO+HEX) |  |
| `404` | `6642024` | `1844` | `0.17` | UI, Fanfaren & Bank 400–462 (ISO+HEX) |  |
| `405` | `6643868` | `2752` | `0.25` | UI, Fanfaren & Bank 400–462 (ISO+HEX) |  |
| `406` | `6646620` | `16576` | `1.50` | UI, Fanfaren & Bank 400–462 (ISO+HEX) |  |
| `407` | `6663196` | `10592` | `0.96` | UI, Fanfaren & Bank 400–462 (ISO+HEX) |  |
| `408` | `6673788` | `5760` | `0.52` | UI, Fanfaren & Bank 400–462 (ISO+HEX) |  |
| `409` | `6679548` | `1336` | `0.12` | UI, Fanfaren & Bank 400–462 (ISO+HEX) |  |
| `410` | `6680884` | `1344` | `0.12` | UI, Fanfaren & Bank 400–462 (ISO+HEX) |  |
| `411` | `6682228` | `2736` | `0.25` | UI, Fanfaren & Bank 400–462 (ISO+HEX) |  |
| `412` | `6684964` | `5264` | `0.48` | UI, Fanfaren & Bank 400–462 (ISO+HEX) |  |
| `413` | `6690228` | `3160` | `0.29` | UI, Fanfaren & Bank 400–462 (ISO+HEX) |  |
| `414` | `6693388` | `1336` | `0.12` | UI, Fanfaren & Bank 400–462 (ISO+HEX) |  |
| `415` | `6694724` | `1560` | `0.14` | UI, Fanfaren & Bank 400–462 (ISO+HEX) |  |
| `416` | `6696284` | `1256` | `0.11` | UI, Fanfaren & Bank 400–462 (ISO+HEX) |  |
| `417` | `6697540` | `10208` | `0.93` | UI, Fanfaren & Bank 400–462 (ISO+HEX) |  |
| `418` | `6707748` | `322` | `0.03` | UI, Fanfaren & Bank 400–462 (ISO+HEX) |  |
| `419` | `6708070` | `552` | `0.05` | UI, Fanfaren & Bank 400–462 (ISO+HEX) |  |
| `420` | `6708622` | `3392` | `0.31` | UI, Fanfaren & Bank 400–462 (ISO+HEX) |  |
| `421` | `6712014` | `10128` | `0.92` | UI, Fanfaren & Bank 400–462 (ISO+HEX) |  |
| `422` | `6722142` | `3016` | `0.27` | UI, Fanfaren & Bank 400–462 (ISO+HEX) |  |
| `423` | `6725158` | `820` | `0.07` | UI, Fanfaren & Bank 400–462 (ISO+HEX) |  |
| `424` | `6725978` | `440` | `0.04` | UI, Fanfaren & Bank 400–462 (ISO+HEX) |  |
| `425` | `6726418` | `1808` | `0.16` | UI, Fanfaren & Bank 400–462 (ISO+HEX) |  |
| `426` | `6728226` | `432` | `0.04` | UI, Fanfaren & Bank 400–462 (ISO+HEX) |  |
| `427` | `6728658` | `190` | `0.02` | UI, Fanfaren & Bank 400–462 (ISO+HEX) |  |
| `428` | `6728848` | `4960` | `0.45` | UI, Fanfaren & Bank 400–462 (ISO+HEX) |  |
| `429` | `6733808` | `1148` | `0.10` | UI, Fanfaren & Bank 400–462 (ISO+HEX) |  |
| `430` | `6734956` | `1340` | `0.12` | UI, Fanfaren & Bank 400–462 (ISO+HEX) |  |
| `432` | `6736296` | `5024` | `0.46` | UI, Fanfaren & Bank 400–462 (ISO+HEX) |  |
| `433` | `6741320` | `9632` | `0.87` | UI, Fanfaren & Bank 400–462 (ISO+HEX) |  |
| `434` | `6750952` | `2520` | `0.23` | UI, Fanfaren & Bank 400–462 (ISO+HEX) |  |
| `435` | `6753472` | `1482` | `0.13` | UI, Fanfaren & Bank 400–462 (ISO+HEX) |  |
| `436` | `6754954` | `1240` | `0.11` | UI, Fanfaren & Bank 400–462 (ISO+HEX) |  |
| `437` | `6756194` | `322` | `0.03` | UI, Fanfaren & Bank 400–462 (ISO+HEX) |  |
| `438` | `6756516` | `1340` | `0.12` | UI, Fanfaren & Bank 400–462 (ISO+HEX) |  |
| `439` | `6757856` | `184` | `0.02` | UI, Fanfaren & Bank 400–462 (ISO+HEX) |  |
| `440` | `6758040` | `2638` | `0.24` | UI, Fanfaren & Bank 400–462 (ISO+HEX) |  |
| `441` | `6760678` | `2318` | `0.21` | UI, Fanfaren & Bank 400–462 (ISO+HEX) | UI-Sound A (Klick/Auswahl, ch 2 @ `0x488A17`, `0x488B07`, `0x49D1FA`) |
| `442` | `6762996` | `3126` | `0.28` | UI, Fanfaren & Bank 400–462 (ISO+HEX) | UI-Sound B (Schaltfläche/Menü, ch 2 ×6 @ `0x488C70`..`0x48936A`) |
| `443` | `6766122` | `5486` | `0.50` | UI, Fanfaren & Bank 400–462 (ISO+HEX) | UI-Sound C (Dialog/Save/Festung, ch 2 ×6 @ `0x48983A`..`0x48CFA9`) |
| `444` | `6771608` | `51582` | `4.68` | UI, Fanfaren & Bank 400–462 (ISO+HEX) | Rundenstart Spieler 2 Variante A (ch 0 @ `0x4983D4`) |
| `445` | `6823190` | `56926` | `5.16` | UI, Fanfaren & Bank 400–462 (ISO+HEX) | Rundenstart Spieler 1 Variante A (ch 0 @ `0x4983D4`) |
| `446` | `6880116` | `78430` | `7.11` | UI, Fanfaren & Bank 400–462 (ISO+HEX) | Rundenstart Spieler 2 Variante B (ch 0 @ `0x4983D4`); >64 KB |
| `447` | `6958546` | `64046` | `5.81` | UI, Fanfaren & Bank 400–462 (ISO+HEX) | Rundenstart Spieler 1 Variante B (ch 0 @ `0x4983D4`); >64 KB |
| `448` | `7022592` | `93950` | `8.52` | UI, Fanfaren & Bank 400–462 (ISO+HEX) | UI/Ereignis (ch 0 @ `0x4897D7`); >64 KB |
| `449` | `7116542` | `128790` | `11.68` | UI, Fanfaren & Bank 400–462 (ISO+HEX) | UI/Ereignis (ch 4 @ `0x489802`); >64 KB |
| `450` | `7245332` | `49920` | `4.53` | UI, Fanfaren & Bank 400–462 (ISO+HEX) |  |
| `451` | `7295252` | `42368` | `3.84` | UI, Fanfaren & Bank 400–462 (ISO+HEX) |  |
| `452` | `7337620` | `41344` | `3.75` | UI, Fanfaren & Bank 400–462 (ISO+HEX) |  |
| `453` | `7378964` | `42752` | `3.88` | UI, Fanfaren & Bank 400–462 (ISO+HEX) |  |
| `454` | `7421716` | `28096` | `2.55` | UI, Fanfaren & Bank 400–462 (ISO+HEX) |  |
| `455` | `7449812` | `65536` | `5.94` | UI, Fanfaren & Bank 400–462 (ISO+HEX) | >64 KB |
| `456` | `7515348` | `43136` | `3.91` | UI, Fanfaren & Bank 400–462 (ISO+HEX) |  |
| `457` | `7558484` | `51968` | `4.71` | UI, Fanfaren & Bank 400–462 (ISO+HEX) |  |
| `458` | `7610452` | `39680` | `3.60` | UI, Fanfaren & Bank 400–462 (ISO+HEX) |  |
| `459` | `7650132` | `32512` | `2.95` | UI, Fanfaren & Bank 400–462 (ISO+HEX) |  |
| `460` | `7682644` | `51072` | `4.63` | UI, Fanfaren & Bank 400–462 (ISO+HEX) |  |
| `461` | `7733716` | `51584` | `4.68` | UI, Fanfaren & Bank 400–462 (ISO+HEX) |  |
| `501` | `7785300` | `72830` | `6.61` | Ambient/Sonder-SFX (501–599, ISO+HEX) | >64 KB |
| `502` | `7858130` | `65406` | `5.93` | Ambient/Sonder-SFX (501–599, ISO+HEX) | >64 KB |
| `503` | `7923536` | `118782` | `10.77` | Ambient/Sonder-SFX (501–599, ISO+HEX) | >64 KB |
| `504` | `8042318` | `12958` | `1.18` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `505` | `8055276` | `29888` | `2.71` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `506` | `8085164` | `4766` | `0.43` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `507` | `8089930` | `3246` | `0.29` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `508` | `8093176` | `14174` | `1.29` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `509` | `8107350` | `42494` | `3.85` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `510` | `8149844` | `14942` | `1.36` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `511` | `8164786` | `53630` | `4.86` | Ambient/Sonder-SFX (501–599, ISO+HEX) | Ambient Default: `SOUNDFEUER` (ch 7A, loop=1 @ `0x43BD92`, `0x49BFB6`) |
| `512` | `8218416` | `56062` | `5.08` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `513` | `8274478` | `35838` | `3.25` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `514` | `8310316` | `17918` | `1.63` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `515` | `8328234` | `14974` | `1.36` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `516` | `8343208` | `17342` | `1.57` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `517` | `8360550` | `10014` | `0.91` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `518` | `8370564` | `17662` | `1.60` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `519` | `8388226` | `17662` | `1.60` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `520` | `8405888` | `79614` | `7.22` | Ambient/Sonder-SFX (501–599, ISO+HEX) | >64 KB |
| `521` | `8485502` | `26560` | `2.41` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `522` | `8512062` | `16542` | `1.50` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `523` | `8528604` | `24830` | `2.25` | Ambient/Sonder-SFX (501–599, ISO+HEX) | Zauber/Aktion (ch 2 @ `0x46B572`) |
| `524` | `8553434` | `11742` | `1.07` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `525` | `8565176` | `21182` | `1.92` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `526` | `8586358` | `42238` | `3.83` | Ambient/Sonder-SFX (501–599, ISO+HEX) | Zauber/Aktion (ch 3 @ `0x41BF4A`) |
| `527` | `8628596` | `13344` | `1.21` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `528` | `8641940` | `16414` | `1.49` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `529` | `8658354` | `13694` | `1.24` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `530` | `8672048` | `35478` | `3.22` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `531` | `8707526` | `5198` | `0.47` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `532` | `8712724` | `13214` | `1.20` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `533` | `8725938` | `13312` | `1.21` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `534` | `8739250` | `26496` | `2.40` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `535` | `8765746` | `25984` | `2.36` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `536` | `8791730` | `28672` | `2.60` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `537` | `8820402` | `61952` | `5.62` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `538` | `8882354` | `32256` | `2.93` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `539` | `8914610` | `31744` | `2.88` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `540` | `8946354` | `31744` | `2.88` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `541` | `8978098` | `34688` | `3.15` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `542` | `9012786` | `73214` | `6.64` | Ambient/Sonder-SFX (501–599, ISO+HEX) | >64 KB |
| `543` | `9086000` | `35392` | `3.21` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `544` | `9121392` | `38592` | `3.50` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `545` | `9159984` | `75140` | `6.82` | Ambient/Sonder-SFX (501–599, ISO+HEX) | >64 KB |
| `546` | `9235124` | `21402` | `1.94` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `547` | `9256526` | `31358` | `2.84` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `548` | `9287884` | `31872` | `2.89` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `549` | `9319756` | `24256` | `2.20` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `550` | `9344012` | `11742` | `1.07` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `551` | `9355754` | `30270` | `2.75` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `552` | `9386024` | `27198` | `2.47` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `553` | `9413222` | `54270` | `4.92` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `554` | `9467492` | `91646` | `8.31` | Ambient/Sonder-SFX (501–599, ISO+HEX) | >64 KB |
| `555` | `9559138` | `24318` | `2.21` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `556` | `9583456` | `13822` | `1.25` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `557` | `9597278` | `26942` | `2.44` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `558` | `9624220` | `14974` | `1.36` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `559` | `9639194` | `65022` | `5.90` | Ambient/Sonder-SFX (501–599, ISO+HEX) | >64 KB |
| `560` | `9704216` | `44928` | `4.08` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `561` | `9749144` | `58738` | `5.33` | Ambient/Sonder-SFX (501–599, ISO+HEX) | MD5 identisch mit 562 |
| `562` | `9807882` | `58738` | `5.33` | Ambient/Sonder-SFX (501–599, ISO+HEX) | MD5 identisch mit 561 |
| `563` | `9866620` | `16894` | `1.53` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `564` | `9883514` | `58624` | `5.32` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `565` | `9942138` | `57342` | `5.20` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `566` | `9999480` | `9390` | `0.85` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `567` | `10008870` | `12576` | `1.14` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `568` | `10021446` | `16554` | `1.50` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `569` | `10038000` | `11670` | `1.06` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `570` | `10049670` | `8240` | `0.75` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `571` | `10057910` | `21118` | `1.92` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `572` | `10079028` | `14256` | `1.29` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `573` | `10093284` | `6204` | `0.56` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `574` | `10099488` | `22528` | `2.04` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `575` | `10122016` | `9920` | `0.90` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `576` | `10131936` | `16318` | `1.48` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `577` | `10148254` | `23422` | `2.12` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `578` | `10171676` | `24062` | `2.18` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `579` | `10195738` | `15358` | `1.39` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `580` | `10211096` | `9328` | `0.85` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `581` | `10220424` | `17694` | `1.60` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `582` | `10238118` | `3128` | `0.28` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `583` | `10241246` | `960` | `0.09` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `584` | `10242206` | `17932` | `1.63` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `585` | `10260138` | `4896` | `0.44` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `586` | `10265034` | `3710` | `0.34` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `587` | `10268744` | `16576` | `1.50` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `588` | `10285320` | `17344` | `1.57` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `589` | `10302664` | `7934` | `0.72` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `590` | `10310598` | `4974` | `0.45` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `591` | `10315572` | `21140` | `1.92` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `592` | `10336712` | `16324` | `1.48` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `593` | `10353036` | `4220` | `0.38` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `594` | `10357256` | `17920` | `1.63` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `595` | `10375176` | `7806` | `0.71` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `596` | `10382982` | `4094` | `0.37` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `597` | `10387076` | `4094` | `0.37` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `598` | `10391170` | `8638` | `0.78` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `599` | `10399808` | `3742` | `0.34` | Ambient/Sonder-SFX (501–599, ISO+HEX) |  |
| `600` | `10403550` | `4974` | `0.45` | Lange Streams/Atmo/Musik (600–614, ISO+HEX) |  |
| `601` | `10408524` | `8126` | `0.74` | Lange Streams/Atmo/Musik (600–614, ISO+HEX) |  |
| `602` | `10416650` | `22656` | `2.05` | Lange Streams/Atmo/Musik (600–614, ISO+HEX) |  |
| `603` | `10439306` | `175614` | `15.93` | Lange Streams/Atmo/Musik (600–614, ISO+HEX) | >64 KB |
| `604` | `10614920` | `93694` | `8.50` | Lange Streams/Atmo/Musik (600–614, ISO+HEX) | >64 KB |
| `605` | `10708614` | `62974` | `5.71` | Lange Streams/Atmo/Musik (600–614, ISO+HEX) |  |
| `606` | `10771588` | `176408` | `16.00` | Lange Streams/Atmo/Musik (600–614, ISO+HEX) | >64 KB |
| `607` | `10947996` | `124792` | `11.32` | Lange Streams/Atmo/Musik (600–614, ISO+HEX) | >64 KB |
| `608` | `11072788` | `153086` | `13.89` | Lange Streams/Atmo/Musik (600–614, ISO+HEX) | >64 KB |
| `609` | `11225874` | `107900` | `9.79` | Lange Streams/Atmo/Musik (600–614, ISO+HEX) | >64 KB |
| `610` | `11333774` | `305150` | `27.68` | Lange Streams/Atmo/Musik (600–614, ISO+HEX) | >64 KB |
| `611` | `11638924` | `208894` | `18.95` | Lange Streams/Atmo/Musik (600–614, ISO+HEX) | >64 KB |
| `612` | `11847818` | `1181694` | `107.18` | Lange Streams/Atmo/Musik (600–614, ISO+HEX) | >64 KB |
| `613` | `13029512` | `481278` | `43.65` | Lange Streams/Atmo/Musik (600–614, ISO+HEX) | >64 KB |
| `614` | `13510790` | `108004` | `9.80` | Lange Streams/Atmo/Musik (600–614, ISO+HEX) | >64 KB |
| `1001` | `13618794` | `10094` | `0.92` | Bank 1–38 (v=0, geladen in 0x54A588) |  |
| `1002` | `13628888` | `9150` | `0.83` | Bank 1–38 (v=0, geladen in 0x54A588) |  |
| `1003` | `13638038` | `9470` | `0.86` | Bank 1–38 (v=0, geladen in 0x54A588) |  |
| `1004` | `13647508` | `8798` | `0.80` | Bank 1–38 (v=0, geladen in 0x54A588) |  |
| `1005` | `13656306` | `7774` | `0.71` | Bank 1–38 (v=0, geladen in 0x54A588) |  |
| `1006` | `13664080` | `12462` | `1.13` | Bank 1–38 (v=0, geladen in 0x54A588) |  |
| `1007` | `13676542` | `15614` | `1.42` | Bank 1–38 (v=0, geladen in 0x54A588) |  |
| `1008` | `13692156` | `15678` | `1.42` | Bank 1–38 (v=0, geladen in 0x54A588) |  |
| `1009` | `13707834` | `16318` | `1.48` | Bank 1–38 (v=0, geladen in 0x54A588) |  |
| `1010` | `13724152` | `15742` | `1.43` | Bank 1–38 (v=0, geladen in 0x54A588) |  |
| `1011` | `13739894` | `17054` | `1.55` | Bank 1–38 (v=0, geladen in 0x54A588) |  |
| `1012` | `13756948` | `17822` | `1.62` | Bank 1–38 (v=0, geladen in 0x54A588) |  |
| `1013` | `13774770` | `16734` | `1.52` | Bank 1–38 (v=0, geladen in 0x54A588) |  |
| `1014` | `13791504` | `12062` | `1.09` | Bank 1–38 (v=0, geladen in 0x54A588) |  |
| `1015` | `13803566` | `17278` | `1.57` | Bank 1–38 (v=0, geladen in 0x54A588) |  |
| `1016` | `13820844` | `8526` | `0.77` | Bank 1–38 (v=0, geladen in 0x54A588) |  |
| `1017` | `13829370` | `7646` | `0.69` | Bank 1–38 (v=0, geladen in 0x54A588) |  |
| `1018` | `13837016` | `12142` | `1.10` | Bank 1–38 (v=0, geladen in 0x54A588) |  |
| `1019` | `13849158` | `12142` | `1.10` | Bank 1–38 (v=0, geladen in 0x54A588) |  |
| `1020` | `13861300` | `25662` | `2.33` | Bank 1–38 (v=0, geladen in 0x54A588) |  |
| `1021` | `13886962` | `16766` | `1.52` | Bank 1–38 (v=0, geladen in 0x54A588) |  |
| `1022` | `13903728` | `12606` | `1.14` | Bank 1–38 (v=0, geladen in 0x54A588) |  |
| `1023` | `13916334` | `11710` | `1.06` | Bank 1–38 (v=0, geladen in 0x54A588) |  |
| `1024` | `13928044` | `12830` | `1.16` | Bank 1–38 (v=0, geladen in 0x54A588) |  |
| `1025` | `13940874` | `14078` | `1.28` | Bank 1–38 (v=0, geladen in 0x54A588) |  |
| `1026` | `13954952` | `17438` | `1.58` | Bank 1–38 (v=0, geladen in 0x54A588) |  |
| `1027` | `13972390` | `14590` | `1.32` | Bank 1–38 (v=0, geladen in 0x54A588) |  |
| `1028` | `13986980` | `26430` | `2.40` | Bank 1–38 (v=0, geladen in 0x54A588) |  |
| `1029` | `14013410` | `28094` | `2.55` | Bank 1–38 (v=0, geladen in 0x54A588) |  |
| `1030` | `14041504` | `21470` | `1.95` | Bank 1–38 (v=0, geladen in 0x54A588) |  |
| `1031` | `14062974` | `30078` | `2.73` | Bank 1–38 (v=0, geladen in 0x54A588) |  |
| `1032` | `14093052` | `6910` | `0.63` | Bank 1–38 (v=0, geladen in 0x54A588) |  |
| `1033` | `14099962` | `9182` | `0.83` | Bank 1–38 (v=0, geladen in 0x54A588) |  |
| `1034` | `14109144` | `5390` | `0.49` | Bank 1–38 (v=0, geladen in 0x54A588) |  |
| `1035` | `14114534` | `20190` | `1.83` | Bank 1–38 (v=0, geladen in 0x54A588) |  |
| `1036` | `14134724` | `24062` | `2.18` | Bank 1–38 (v=0, geladen in 0x54A588) |  |
| `1037` | `14158786` | `30078` | `2.73` | Bank 1–38 (v=0, geladen in 0x54A588) |  |
| `1038` | `14188864` | `28926` | `2.62` | Bank 1–38 (v=0, geladen in 0x54A588) |  |
| `1039` | `14217790` | `27710` | `2.51` | Bank 39–74 (v=0, geladen in 0x54ABC8) |  |
| `1040` | `14245500` | `20702` | `1.88` | Bank 39–74 (v=0, geladen in 0x54ABC8) |  |
| `1041` | `14266202` | `14974` | `1.36` | Bank 39–74 (v=0, geladen in 0x54ABC8) |  |
| `1042` | `14281176` | `14654` | `1.33` | Bank 39–74 (v=0, geladen in 0x54ABC8) |  |
| `1043` | `14295830` | `17822` | `1.62` | Bank 39–74 (v=0, geladen in 0x54ABC8) |  |
| `1044` | `14313652` | `18430` | `1.67` | Bank 39–74 (v=0, geladen in 0x54ABC8) |  |
| `1045` | `14332082` | `14078` | `1.28` | Bank 39–74 (v=0, geladen in 0x54ABC8) |  |
| `1046` | `14346160` | `23934` | `2.17` | Bank 39–74 (v=0, geladen in 0x54ABC8) |  |
| `1047` | `14370094` | `22654` | `2.05` | Bank 39–74 (v=0, geladen in 0x54ABC8) |  |
| `1048` | `14392748` | `23070` | `2.09` | Bank 39–74 (v=0, geladen in 0x54ABC8) |  |
| `1049` | `14415818` | `9054` | `0.82` | Bank 39–74 (v=0, geladen in 0x54ABC8) |  |
| `1050` | `14424872` | `8206` | `0.74` | Bank 39–74 (v=0, geladen in 0x54ABC8) |  |
| `1051` | `14433078` | `8206` | `0.74` | Bank 39–74 (v=0, geladen in 0x54ABC8) |  |
| `1052` | `14441284` | `6990` | `0.63` | Bank 39–74 (v=0, geladen in 0x54ABC8) |  |
| `1053` | `14448274` | `6446` | `0.58` | Bank 39–74 (v=0, geladen in 0x54ABC8) |  |
| `1054` | `14454720` | `12510` | `1.13` | Bank 39–74 (v=0, geladen in 0x54ABC8) |  |
| `1055` | `14467230` | `10622` | `0.96` | Bank 39–74 (v=0, geladen in 0x54ABC8) |  |
| `1056` | `14477852` | `13758` | `1.25` | Bank 39–74 (v=0, geladen in 0x54ABC8) |  |
| `1057` | `14491610` | `14014` | `1.27` | Bank 39–74 (v=0, geladen in 0x54ABC8) |  |
| `1058` | `14505624` | `13246` | `1.20` | Bank 39–74 (v=0, geladen in 0x54ABC8) |  |
| `1059` | `14518870` | `15198` | `1.38` | Bank 39–74 (v=0, geladen in 0x54ABC8) |  |
| `1060` | `14534068` | `15454` | `1.40` | Bank 39–74 (v=0, geladen in 0x54ABC8) |  |
| `1061` | `14549522` | `10894` | `0.99` | Bank 39–74 (v=0, geladen in 0x54ABC8) |  |
| `1062` | `14560416` | `10910` | `0.99` | Bank 39–74 (v=0, geladen in 0x54ABC8) |  |
| `1063` | `14571326` | `14910` | `1.35` | Bank 39–74 (v=0, geladen in 0x54ABC8) |  |
| `1064` | `14586236` | `16830` | `1.53` | Bank 39–74 (v=0, geladen in 0x54ABC8) |  |
| `1065` | `14603066` | `19870` | `1.80` | Bank 39–74 (v=0, geladen in 0x54ABC8) |  |
| `1066` | `14622936` | `20094` | `1.82` | Bank 39–74 (v=0, geladen in 0x54ABC8) |  |
| `1067` | `14643030` | `13566` | `1.23` | Bank 39–74 (v=0, geladen in 0x54ABC8) |  |
| `1068` | `14656596` | `19582` | `1.78` | Bank 39–74 (v=0, geladen in 0x54ABC8) |  |
| `1069` | `14676178` | `8718` | `0.79` | Bank 39–74 (v=0, geladen in 0x54ABC8) |  |
| `1070` | `14684896` | `8814` | `0.80` | Bank 39–74 (v=0, geladen in 0x54ABC8) |  |
| `1071` | `14693710` | `8094` | `0.73` | Bank 39–74 (v=0, geladen in 0x54ABC8) |  |
| `1072` | `14701804` | `26942` | `2.44` | Bank 39–74 (v=0, geladen in 0x54ABC8) |  |
| `1073` | `14728746` | `37374` | `3.39` | Bank 39–74 (v=0, geladen in 0x54ABC8) |  |
| `1074` | `14766120` | `20894` | `1.90` | Bank 39–74 (v=0, geladen in 0x54ABC8) |  |
| `1075` | `14787014` | `27782` | `2.52` | Bank 75–99 (v=0, geladen in 0x54B208) |  |
| `1076` | `14814796` | `22654` | `2.05` | Bank 75–99 (v=0, geladen in 0x54B208) |  |
| `1077` | `14837450` | `35454` | `3.22` | Bank 75–99 (v=0, geladen in 0x54B208) |  |
| `1078` | `14872904` | `30270` | `2.75` | Bank 75–99 (v=0, geladen in 0x54B208) |  |
| `1079` | `14903174` | `27710` | `2.51` | Bank 75–99 (v=0, geladen in 0x54B208) |  |
| `1080` | `14930884` | `27006` | `2.45` | Bank 75–99 (v=0, geladen in 0x54B208) |  |
| `1081` | `14957890` | `30720` | `2.79` | Bank 75–99 (v=0, geladen in 0x54B208) |  |
| `1082` | `14988610` | `21054` | `1.91` | Bank 75–99 (v=0, geladen in 0x54B208) |  |
| `1083` | `15009664` | `29438` | `2.67` | Bank 75–99 (v=0, geladen in 0x54B208) |  |
| `1084` | `15039102` | `28542` | `2.59` | Bank 75–99 (v=0, geladen in 0x54B208) |  |
| `1085` | `15067644` | `25534` | `2.32` | Bank 75–99 (v=0, geladen in 0x54B208) |  |
| `1086` | `15093178` | `19582` | `1.78` | Bank 75–99 (v=0, geladen in 0x54B208) |  |
| `1087` | `15112760` | `29246` | `2.65` | Bank 75–99 (v=0, geladen in 0x54B208) |  |
| `1088` | `15142006` | `23934` | `2.17` | Bank 75–99 (v=0, geladen in 0x54B208) |  |
| `1089` | `15165940` | `18942` | `1.72` | Bank 75–99 (v=0, geladen in 0x54B208) |  |
| `1090` | `15184882` | `15390` | `1.40` | Bank 75–99 (v=0, geladen in 0x54B208) |  |
| `1091` | `15200272` | `24766` | `2.25` | Bank 75–99 (v=0, geladen in 0x54B208) |  |
| `1092` | `15225038` | `14366` | `1.30` | Bank 75–99 (v=0, geladen in 0x54B208) |  |
| `1093` | `15239404` | `23614` | `2.14` | Bank 75–99 (v=0, geladen in 0x54B208) |  |
| `1094` | `15263018` | `11710` | `1.06` | Bank 75–99 (v=0, geladen in 0x54B208) |  |
| `1095` | `15274728` | `9182` | `0.83` | Bank 75–99 (v=0, geladen in 0x54B208) |  |
| `1096` | `15283910` | `7902` | `0.72` | Bank 75–99 (v=0, geladen in 0x54B208) |  |
| `1097` | `15291812` | `27902` | `2.53` | Bank 75–99 (v=0, geladen in 0x54B208) |  |
| `1098` | `15319714` | `32190` | `2.92` | Bank 75–99 (v=0, geladen in 0x54B208) |  |
| `1099` | `15351904` | `20382` | `1.85` | Bank 75–99 (v=0, geladen in 0x54B208) |  |
| `1100` | `15372286` | `12348` | `1.12` | Bank 100–127 (1100–1127, geladen in 0x54B6B8) |  |
| `1101` | `15384634` | `18962` | `1.72` | Bank 100–127 (1100–1127, geladen in 0x54B6B8) |  |
| `1102` | `15403596` | `20064` | `1.82` | Bank 100–127 (1100–1127, geladen in 0x54B6B8) |  |
| `1103` | `15423660` | `9758` | `0.89` | Bank 100–127 (1100–1127, geladen in 0x54B6B8) |  |
| `1104` | `15433418` | `27070` | `2.46` | Bank 100–127 (1100–1127, geladen in 0x54B6B8) |  |
| `1105` | `15460488` | `24474` | `2.22` | Bank 100–127 (1100–1127, geladen in 0x54B6B8) |  |
| `1106` | `15484962` | `23166` | `2.10` | Bank 100–127 (1100–1127, geladen in 0x54B6B8) |  |
| `1107` | `15508128` | `27782` | `2.52` | Bank 100–127 (1100–1127, geladen in 0x54B6B8) |  |
| `1108` | `15535910` | `20064` | `1.82` | Bank 100–127 (1100–1127, geladen in 0x54B6B8) |  |
| `1109` | `15555974` | `14552` | `1.32` | Bank 100–127 (1100–1127, geladen in 0x54B6B8) |  |
| `1110` | `15570526` | `17860` | `1.62` | Bank 100–127 (1100–1127, geladen in 0x54B6B8) |  |
| `1111` | `15588386` | `24474` | `2.22` | Bank 100–127 (1100–1127, geladen in 0x54B6B8) |  |
| `1112` | `15612860` | `13450` | `1.22` | Bank 100–127 (1100–1127, geladen in 0x54B6B8) |  |
| `1113` | `15626310` | `24474` | `2.22` | Bank 100–127 (1100–1127, geladen in 0x54B6B8) |  |
| `1114` | `15650784` | `55678` | `5.05` | Bank 100–127 (1100–1127, geladen in 0x54B6B8) |  |
| `1115` | `15706462` | `26680` | `2.42` | Bank 100–127 (1100–1127, geladen in 0x54B6B8) |  |
| `1116` | `15733142` | `35500` | `3.22` | Bank 100–127 (1100–1127, geladen in 0x54B6B8) |  |
| `1117` | `15768642` | `29986` | `2.72` | Bank 100–127 (1100–1127, geladen in 0x54B6B8) |  |
| `1118` | `15798628` | `25576` | `2.32` | Bank 100–127 (1100–1127, geladen in 0x54B6B8) |  |
| `1119` | `15824204` | `28884` | `2.62` | Bank 100–127 (1100–1127, geladen in 0x54B6B8) |  |
| `1120` | `15853088` | `26680` | `2.42` | Bank 100–127 (1100–1127, geladen in 0x54B6B8) |  |
| `1121` | `15879768` | `25576` | `2.32` | Bank 100–127 (1100–1127, geladen in 0x54B6B8) |  |
| `1122` | `15905344` | `24254` | `2.20` | Bank 100–127 (1100–1127, geladen in 0x54B6B8) |  |
| `1123` | `15929598` | `18962` | `1.72` | Bank 100–127 (1100–1127, geladen in 0x54B6B8) |  |
| `1124` | `15948560` | `22270` | `2.02` | Bank 100–127 (1100–1127, geladen in 0x54B6B8) |  |
| `1125` | `15970830` | `31090` | `2.82` | Bank 100–127 (1100–1127, geladen in 0x54B6B8) |  |
| `1126` | `16001920` | `36602` | `3.32` | Bank 100–127 (1100–1127, geladen in 0x54B6B8) |  |
| `1127` | `16038522` | `26458` | `2.40` | Bank 100–127 (1100–1127, geladen in 0x54B6B8) |  |
| `2001` | `16064980` | `13502` | `1.22` | Bank 1–38 (v=1, geladen in 0x54A588) |  |
| `2002` | `16078482` | `10350` | `0.94` | Bank 1–38 (v=1, geladen in 0x54A588) |  |
| `2003` | `16088832` | `10302` | `0.93` | Bank 1–38 (v=1, geladen in 0x54A588) |  |
| `2004` | `16099134` | `9822` | `0.89` | Bank 1–38 (v=1, geladen in 0x54A588) |  |
| `2005` | `16108956` | `8446` | `0.77` | Bank 1–38 (v=1, geladen in 0x54A588) |  |
| `2006` | `16117402` | `13310` | `1.21` | Bank 1–38 (v=1, geladen in 0x54A588) |  |
| `2007` | `16130712` | `17660` | `1.60` | Bank 1–38 (v=1, geladen in 0x54A588) |  |
| `2008` | `16148372` | `17150` | `1.56` | Bank 1–38 (v=1, geladen in 0x54A588) |  |
| `2009` | `16165522` | `23372` | `2.12` | Bank 1–38 (v=1, geladen in 0x54A588) |  |
| `2010` | `16188894` | `16756` | `1.52` | Bank 1–38 (v=1, geladen in 0x54A588) |  |
| `2011` | `16205650` | `17860` | `1.62` | Bank 1–38 (v=1, geladen in 0x54A588) |  |
| `2012` | `16223510` | `20064` | `1.82` | Bank 1–38 (v=1, geladen in 0x54A588) |  |
| `2013` | `16243574` | `21166` | `1.92` | Bank 1–38 (v=1, geladen in 0x54A588) |  |
| `2014` | `16264740` | `14552` | `1.32` | Bank 1–38 (v=1, geladen in 0x54A588) |  |
| `2015` | `16279292` | `20064` | `1.82` | Bank 1–38 (v=1, geladen in 0x54A588) |  |
| `2016` | `16299356` | `9040` | `0.82` | Bank 1–38 (v=1, geladen in 0x54A588) |  |
| `2017` | `16308396` | `6834` | `0.62` | Bank 1–38 (v=1, geladen in 0x54A588) |  |
| `2018` | `16315230` | `12346` | `1.12` | Bank 1–38 (v=1, geladen in 0x54A588) |  |
| `2019` | `16327576` | `11244` | `1.02` | Bank 1–38 (v=1, geladen in 0x54A588) |  |
| `2020` | `16338820` | `25576` | `2.32` | Bank 1–38 (v=1, geladen in 0x54A588) |  |
| `2021` | `16364396` | `18962` | `1.72` | Bank 1–38 (v=1, geladen in 0x54A588) |  |
| `2022` | `16383358` | `15654` | `1.42` | Bank 1–38 (v=1, geladen in 0x54A588) |  |
| `2023` | `16399012` | `17860` | `1.62` | Bank 1–38 (v=1, geladen in 0x54A588) |  |
| `2024` | `16416872` | `16756` | `1.52` | Bank 1–38 (v=1, geladen in 0x54A588) |  |
| `2025` | `16433628` | `18962` | `1.72` | Bank 1–38 (v=1, geladen in 0x54A588) |  |
| `2026` | `16452590` | `21166` | `1.92` | Bank 1–38 (v=1, geladen in 0x54A588) |  |
| `2027` | `16473756` | `11244` | `1.02` | Bank 1–38 (v=1, geladen in 0x54A588) |  |
| `2028` | `16485000` | `18962` | `1.72` | Bank 1–38 (v=1, geladen in 0x54A588) |  |
| `2029` | `16503962` | `19276` | `1.75` | Bank 1–38 (v=1, geladen in 0x54A588) |  |
| `2030` | `16523238` | `13450` | `1.22` | Bank 1–38 (v=1, geladen in 0x54A588) |  |
| `2031` | `16536688` | `22048` | `2.00` | Bank 1–38 (v=1, geladen in 0x54A588) |  |
| `2032` | `16558736` | `10142` | `0.92` | Bank 1–38 (v=1, geladen in 0x54A588) |  |
| `2033` | `16568878` | `11934` | `1.08` | Bank 1–38 (v=1, geladen in 0x54A588) |  |
| `2034` | `16580812` | `11056` | `1.00` | Bank 1–38 (v=1, geladen in 0x54A588) |  |
| `2035` | `16591868` | `17860` | `1.62` | Bank 1–38 (v=1, geladen in 0x54A588) |  |
| `2036` | `16609728` | `20064` | `1.82` | Bank 1–38 (v=1, geladen in 0x54A588) |  |
| `2037` | `16629792` | `28884` | `2.62` | Bank 1–38 (v=1, geladen in 0x54A588) |  |
| `2038` | `16658676` | `26174` | `2.37` | Bank 1–38 (v=1, geladen in 0x54A588) |  |
| `2039` | `16684850` | `23372` | `2.12` | Bank 39–74 (v=1, geladen in 0x54ABC8) |  |
| `2040` | `16708222` | `15966` | `1.45` | Bank 39–74 (v=1, geladen in 0x54ABC8) |  |
| `2041` | `16724188` | `16756` | `1.52` | Bank 39–74 (v=1, geladen in 0x54ABC8) |  |
| `2042` | `16740944` | `20126` | `1.83` | Bank 39–74 (v=1, geladen in 0x54ABC8) |  |
| `2043` | `16761070` | `18962` | `1.72` | Bank 39–74 (v=1, geladen in 0x54ABC8) |  |
| `2044` | `16780032` | `18962` | `1.72` | Bank 39–74 (v=1, geladen in 0x54ABC8) |  |
| `2045` | `16798994` | `16756` | `1.52` | Bank 39–74 (v=1, geladen in 0x54ABC8) |  |
| `2046` | `16815750` | `21166` | `1.92` | Bank 39–74 (v=1, geladen in 0x54ABC8) |  |
| `2047` | `16836916` | `23422` | `2.12` | Bank 39–74 (v=1, geladen in 0x54ABC8) |  |
| `2048` | `16860338` | `21166` | `1.92` | Bank 39–74 (v=1, geladen in 0x54ABC8) |  |
| `2049` | `16881504` | `11244` | `1.02` | Bank 39–74 (v=1, geladen in 0x54ABC8) |  |
| `2050` | `16892748` | `16756` | `1.52` | Bank 39–74 (v=1, geladen in 0x54ABC8) |  |
| `2051` | `16909504` | `10142` | `0.92` | Bank 39–74 (v=1, geladen in 0x54ABC8) |  |
| `2052` | `16919646` | `10142` | `0.92` | Bank 39–74 (v=1, geladen in 0x54ABC8) |  |
| `2053` | `16929788` | `7936` | `0.72` | Bank 39–74 (v=1, geladen in 0x54ABC8) |  |
| `2054` | `16937724` | `12346` | `1.12` | Bank 39–74 (v=1, geladen in 0x54ABC8) |  |
| `2055` | `16950070` | `13450` | `1.22` | Bank 39–74 (v=1, geladen in 0x54ABC8) |  |
| `2056` | `16963520` | `13450` | `1.22` | Bank 39–74 (v=1, geladen in 0x54ABC8) |  |
| `2057` | `16976970` | `17860` | `1.62` | Bank 39–74 (v=1, geladen in 0x54ABC8) |  |
| `2058` | `16994830` | `17860` | `1.62` | Bank 39–74 (v=1, geladen in 0x54ABC8) |  |
| `2059` | `17012690` | `17860` | `1.62` | Bank 39–74 (v=1, geladen in 0x54ABC8) |  |
| `2060` | `17030550` | `21166` | `1.92` | Bank 39–74 (v=1, geladen in 0x54ABC8) |  |
| `2061` | `17051716` | `16756` | `1.52` | Bank 39–74 (v=1, geladen in 0x54ABC8) |  |
| `2062` | `17068472` | `18962` | `1.72` | Bank 39–74 (v=1, geladen in 0x54ABC8) |  |
| `2063` | `17087434` | `24474` | `2.22` | Bank 39–74 (v=1, geladen in 0x54ABC8) |  |
| `2064` | `17111908` | `17860` | `1.62` | Bank 39–74 (v=1, geladen in 0x54ABC8) |  |
| `2065` | `17129768` | `22270` | `2.02` | Bank 39–74 (v=1, geladen in 0x54ABC8) |  |
| `2066` | `17152038` | `23806` | `2.16` | Bank 39–74 (v=1, geladen in 0x54ABC8) |  |
| `2067` | `17175844` | `15654` | `1.42` | Bank 39–74 (v=1, geladen in 0x54ABC8) |  |
| `2068` | `17191498` | `22270` | `2.02` | Bank 39–74 (v=1, geladen in 0x54ABC8) |  |
| `2069` | `17213768` | `11244` | `1.02` | Bank 39–74 (v=1, geladen in 0x54ABC8) |  |
| `2070` | `17225012` | `11244` | `1.02` | Bank 39–74 (v=1, geladen in 0x54ABC8) |  |
| `2071` | `17236256` | `5732` | `0.52` | Bank 39–74 (v=1, geladen in 0x54ABC8) |  |
| `2072` | `17241988` | `25576` | `2.32` | Bank 39–74 (v=1, geladen in 0x54ABC8) |  |
| `2073` | `17267564` | `38806` | `3.52` | Bank 39–74 (v=1, geladen in 0x54ABC8) |  |
| `2074` | `17306370` | `28222` | `2.56` | Bank 39–74 (v=1, geladen in 0x54ABC8) |  |
| `2075` | `17334592` | `20056` | `1.82` | Bank 75–99 (v=1, geladen in 0x54B208) |  |
| `2076` | `17354648` | `28872` | `2.62` | Bank 75–99 (v=1, geladen in 0x54B208) |  |
| `2077` | `17383520` | `33280` | `3.02` | Bank 75–99 (v=1, geladen in 0x54B208) |  |
| `2078` | `17416800` | `36032` | `3.27` | Bank 75–99 (v=1, geladen in 0x54B208) |  |
| `2079` | `17452832` | `21158` | `1.92` | Bank 75–99 (v=1, geladen in 0x54B208) |  |
| `2080` | `17473990` | `21158` | `1.92` | Bank 75–99 (v=1, geladen in 0x54B208) |  |
| `2081` | `17495148` | `24464` | `2.22` | Bank 75–99 (v=1, geladen in 0x54B208) |  |
| `2082` | `17519612` | `27136` | `2.46` | Bank 75–99 (v=1, geladen in 0x54B208) |  |
| `2083` | `17546748` | `22260` | `2.02` | Bank 75–99 (v=1, geladen in 0x54B208) |  |
| `2084` | `17569008` | `25566` | `2.32` | Bank 75–99 (v=1, geladen in 0x54B208) |  |
| `2085` | `17594574` | `22260` | `2.02` | Bank 75–99 (v=1, geladen in 0x54B208) |  |
| `2086` | `17616834` | `12096` | `1.10` | Bank 75–99 (v=1, geladen in 0x54B208) |  |
| `2087` | `17628930` | `26668` | `2.42` | Bank 75–99 (v=1, geladen in 0x54B208) |  |
| `2088` | `17655598` | `18144` | `1.65` | Bank 75–99 (v=1, geladen in 0x54B208) |  |
| `2089` | `17673742` | `24640` | `2.23` | Bank 75–99 (v=1, geladen in 0x54B208) |  |
| `2090` | `17698382` | `24896` | `2.26` | Bank 75–99 (v=1, geladen in 0x54B208) |  |
| `2091` | `17723278` | `22260` | `2.02` | Bank 75–99 (v=1, geladen in 0x54B208) |  |
| `2092` | `17745538` | `26668` | `2.42` | Bank 75–99 (v=1, geladen in 0x54B208) |  |
| `2093` | `17772206` | `16750` | `1.52` | Bank 75–99 (v=1, geladen in 0x54B208) |  |
| `2094` | `17788956` | `11240` | `1.02` | Bank 75–99 (v=1, geladen in 0x54B208) |  |
| `2095` | `17800196` | `14546` | `1.32` | Bank 75–99 (v=1, geladen in 0x54B208) |  |
| `2096` | `17814742` | `4628` | `0.42` | Bank 75–99 (v=1, geladen in 0x54B208) |  |
| `2097` | `17819370` | `24000` | `2.18` | Bank 75–99 (v=1, geladen in 0x54B208) |  |
| `2098` | `17843370` | `34944` | `3.17` | Bank 75–99 (v=1, geladen in 0x54B208) |  |
| `2099` | `17878314` | `25472` | `2.31` | Bank 75–99 (v=1, geladen in 0x54B208) |  |
| `3001` | `17903786` | `12348` | `1.12` | Bank 1–38 (v=2, geladen in 0x54A588) |  |
| `3002` | `17916134` | `11244` | `1.02` | Bank 1–38 (v=2, geladen in 0x54A588) |  |
| `3003` | `17927378` | `10142` | `0.92` | Bank 1–38 (v=2, geladen in 0x54A588) |  |
| `3004` | `17937520` | `11244` | `1.02` | Bank 1–38 (v=2, geladen in 0x54A588) |  |
| `3005` | `17948764` | `11244` | `1.02` | Bank 1–38 (v=2, geladen in 0x54A588) |  |
| `3006` | `17960008` | `14552` | `1.32` | Bank 1–38 (v=2, geladen in 0x54A588) |  |
| `3007` | `17974560` | `15654` | `1.42` | Bank 1–38 (v=2, geladen in 0x54A588) |  |
| `3008` | `17990214` | `17860` | `1.62` | Bank 1–38 (v=2, geladen in 0x54A588) |  |
| `3009` | `18008074` | `17860` | `1.62` | Bank 1–38 (v=2, geladen in 0x54A588) |  |
| `3010` | `18025934` | `16756` | `1.52` | Bank 1–38 (v=2, geladen in 0x54A588) |  |
| `3011` | `18042690` | `15654` | `1.42` | Bank 1–38 (v=2, geladen in 0x54A588) |  |
| `3012` | `18058344` | `16756` | `1.52` | Bank 1–38 (v=2, geladen in 0x54A588) |  |
| `3013` | `18075100` | `18962` | `1.72` | Bank 1–38 (v=2, geladen in 0x54A588) |  |
| `3014` | `18094062` | `16756` | `1.52` | Bank 1–38 (v=2, geladen in 0x54A588) |  |
| `3015` | `18110818` | `21166` | `1.92` | Bank 1–38 (v=2, geladen in 0x54A588) |  |
| `3016` | `18131984` | `10142` | `0.92` | Bank 1–38 (v=2, geladen in 0x54A588) |  |
| `3017` | `18142126` | `9040` | `0.82` | Bank 1–38 (v=2, geladen in 0x54A588) |  |
| `3018` | `18151166` | `13450` | `1.22` | Bank 1–38 (v=2, geladen in 0x54A588) |  |
| `3019` | `18164616` | `15654` | `1.42` | Bank 1–38 (v=2, geladen in 0x54A588) |  |
| `3020` | `18180270` | `21166` | `1.92` | Bank 1–38 (v=2, geladen in 0x54A588) |  |
| `3021` | `18201436` | `18962` | `1.72` | Bank 1–38 (v=2, geladen in 0x54A588) |  |
| `3022` | `18220398` | `14552` | `1.32` | Bank 1–38 (v=2, geladen in 0x54A588) |  |
| `3023` | `18234950` | `14552` | `1.32` | Bank 1–38 (v=2, geladen in 0x54A588) |  |
| `3024` | `18249502` | `13450` | `1.22` | Bank 1–38 (v=2, geladen in 0x54A588) |  |
| `3025` | `18262952` | `14552` | `1.32` | Bank 1–38 (v=2, geladen in 0x54A588) |  |
| `3026` | `18277504` | `16756` | `1.52` | Bank 1–38 (v=2, geladen in 0x54A588) |  |
| `3027` | `18294260` | `14552` | `1.32` | Bank 1–38 (v=2, geladen in 0x54A588) |  |
| `3028` | `18308812` | `25022` | `2.27` | Bank 1–38 (v=2, geladen in 0x54A588) |  |
| `3029` | `18333834` | `24062` | `2.18` | Bank 1–38 (v=2, geladen in 0x54A588) |  |
| `3030` | `18357896` | `20094` | `1.82` | Bank 1–38 (v=2, geladen in 0x54A588) |  |
| `3031` | `18377990` | `20064` | `1.82` | Bank 1–38 (v=2, geladen in 0x54A588) |  |
| `3032` | `18398054` | `11244` | `1.02` | Bank 1–38 (v=2, geladen in 0x54A588) |  |
| `3033` | `18409298` | `10142` | `0.92` | Bank 1–38 (v=2, geladen in 0x54A588) |  |
| `3034` | `18419440` | `4630` | `0.42` | Bank 1–38 (v=2, geladen in 0x54A588) |  |
| `3035` | `18424070` | `14552` | `1.32` | Bank 1–38 (v=2, geladen in 0x54A588) |  |
| `3036` | `18438622` | `20064` | `1.82` | Bank 1–38 (v=2, geladen in 0x54A588) |  |
| `3037` | `18458686` | `26680` | `2.42` | Bank 1–38 (v=2, geladen in 0x54A588) |  |
| `3038` | `18485366` | `29182` | `2.65` | Bank 1–38 (v=2, geladen in 0x54A588) |  |
| `3039` | `18514548` | `28884` | `2.62` | Bank 39–74 (v=2, geladen in 0x54ABC8) |  |
| `3040` | `18543432` | `16756` | `1.52` | Bank 39–74 (v=2, geladen in 0x54ABC8) |  |
| `3041` | `18560188` | `16756` | `1.52` | Bank 39–74 (v=2, geladen in 0x54ABC8) |  |
| `3042` | `18576944` | `22526` | `2.04` | Bank 39–74 (v=2, geladen in 0x54ABC8) |  |
| `3043` | `18599470` | `16350` | `1.48` | Bank 39–74 (v=2, geladen in 0x54ABC8) |  |
| `3044` | `18615820` | `20064` | `1.82` | Bank 39–74 (v=2, geladen in 0x54ABC8) |  |
| `3045` | `18635884` | `16756` | `1.52` | Bank 39–74 (v=2, geladen in 0x54ABC8) |  |
| `3046` | `18652640` | `21166` | `1.92` | Bank 39–74 (v=2, geladen in 0x54ABC8) |  |
| `3047` | `18673806` | `27646` | `2.51` | Bank 39–74 (v=2, geladen in 0x54ABC8) |  |
| `3048` | `18701452` | `24474` | `2.22` | Bank 39–74 (v=2, geladen in 0x54ABC8) |  |
| `3049` | `18725926` | `12346` | `1.12` | Bank 39–74 (v=2, geladen in 0x54ABC8) |  |
| `3050` | `18738272` | `11244` | `1.02` | Bank 39–74 (v=2, geladen in 0x54ABC8) |  |
| `3051` | `18749516` | `11244` | `1.02` | Bank 39–74 (v=2, geladen in 0x54ABC8) |  |
| `3052` | `18760760` | `9040` | `0.82` | Bank 39–74 (v=2, geladen in 0x54ABC8) |  |
| `3053` | `18769800` | `10142` | `0.92` | Bank 39–74 (v=2, geladen in 0x54ABC8) |  |
| `3054` | `18779942` | `10846` | `0.98` | Bank 39–74 (v=2, geladen in 0x54ABC8) |  |
| `3055` | `18790788` | `16756` | `1.52` | Bank 39–74 (v=2, geladen in 0x54ABC8) |  |
| `3056` | `18807544` | `15654` | `1.42` | Bank 39–74 (v=2, geladen in 0x54ABC8) |  |
| `3057` | `18823198` | `17860` | `1.62` | Bank 39–74 (v=2, geladen in 0x54ABC8) |  |
| `3058` | `18841058` | `18962` | `1.72` | Bank 39–74 (v=2, geladen in 0x54ABC8) |  |
| `3059` | `18860020` | `21166` | `1.92` | Bank 39–74 (v=2, geladen in 0x54ABC8) |  |
| `3060` | `18881186` | `29822` | `2.70` | Bank 39–74 (v=2, geladen in 0x54ABC8) |  |
| `3061` | `18911008` | `15654` | `1.42` | Bank 39–74 (v=2, geladen in 0x54ABC8) |  |
| `3062` | `18926662` | `17860` | `1.62` | Bank 39–74 (v=2, geladen in 0x54ABC8) |  |
| `3063` | `18944522` | `30398` | `2.76` | Bank 39–74 (v=2, geladen in 0x54ABC8) |  |
| `3064` | `18974920` | `25214` | `2.29` | Bank 39–74 (v=2, geladen in 0x54ABC8) |  |
| `3065` | `19000134` | `26686` | `2.42` | Bank 39–74 (v=2, geladen in 0x54ABC8) |  |
| `3066` | `19026820` | `26686` | `2.42` | Bank 39–74 (v=2, geladen in 0x54ABC8) |  |
| `3067` | `19053506` | `16830` | `1.53` | Bank 39–74 (v=2, geladen in 0x54ABC8) |  |
| `3068` | `19070336` | `23614` | `2.14` | Bank 39–74 (v=2, geladen in 0x54ABC8) |  |
| `3069` | `19093950` | `11774` | `1.07` | Bank 39–74 (v=2, geladen in 0x54ABC8) |  |
| `3070` | `19105724` | `10686` | `0.97` | Bank 39–74 (v=2, geladen in 0x54ABC8) |  |
| `3071` | `19116410` | `6574` | `0.60` | Bank 39–74 (v=2, geladen in 0x54ABC8) |  |
| `3072` | `19122984` | `31486` | `2.86` | Bank 39–74 (v=2, geladen in 0x54ABC8) |  |
| `3073` | `19154470` | `42238` | `3.83` | Bank 39–74 (v=2, geladen in 0x54ABC8) |  |
| `3074` | `19196708` | `26110` | `2.37` | Bank 39–74 (v=2, geladen in 0x54ABC8) |  |
| `3075` | `19222818` | `20800` | `1.89` | Bank 75–99 (v=2, geladen in 0x54B208) |  |
| `3076` | `19243618` | `30016` | `2.72` | Bank 75–99 (v=2, geladen in 0x54B208) |  |
| `3077` | `19273634` | `36480` | `3.31` | Bank 75–99 (v=2, geladen in 0x54B208) |  |
| `3078` | `19310114` | `35456` | `3.22` | Bank 75–99 (v=2, geladen in 0x54B208) |  |
| `3079` | `19345570` | `23616` | `2.14` | Bank 75–99 (v=2, geladen in 0x54B208) | MD5 identisch mit 3080 |
| `3080` | `19369186` | `23616` | `2.14` | Bank 75–99 (v=2, geladen in 0x54B208) | MD5 identisch mit 3079 |
| `3081` | `19392802` | `23296` | `2.11` | Bank 75–99 (v=2, geladen in 0x54B208) |  |
| `3082` | `19416098` | `25728` | `2.33` | Bank 75–99 (v=2, geladen in 0x54B208) |  |
| `3083` | `19441826` | `22272` | `2.02` | Bank 75–99 (v=2, geladen in 0x54B208) |  |
| `3084` | `19464098` | `24320` | `2.21` | Bank 75–99 (v=2, geladen in 0x54B208) |  |
| `3085` | `19488418` | `20448` | `1.85` | Bank 75–99 (v=2, geladen in 0x54B208) |  |
| `3086` | `19508866` | `14784` | `1.34` | Bank 75–99 (v=2, geladen in 0x54B208) |  |
| `3087` | `19523650` | `27840` | `2.53` | Bank 75–99 (v=2, geladen in 0x54B208) |  |
| `3088` | `19551490` | `20096` | `1.82` | Bank 75–99 (v=2, geladen in 0x54B208) |  |
| `3089` | `19571586` | `24512` | `2.22` | Bank 75–99 (v=2, geladen in 0x54B208) |  |
| `3090` | `19596098` | `18432` | `1.67` | Bank 75–99 (v=2, geladen in 0x54B208) |  |
| `3091` | `19614530` | `23296` | `2.11` | Bank 75–99 (v=2, geladen in 0x54B208) |  |
| `3092` | `19637826` | `22848` | `2.07` | Bank 75–99 (v=2, geladen in 0x54B208) |  |
| `3093` | `19660674` | `11520` | `1.04` | Bank 75–99 (v=2, geladen in 0x54B208) |  |
| `3094` | `19672194` | `11200` | `1.02` | Bank 75–99 (v=2, geladen in 0x54B208) |  |
| `3095` | `19683394` | `17792` | `1.61` | Bank 75–99 (v=2, geladen in 0x54B208) |  |
| `3096` | `19701186` | `6576` | `0.60` | Bank 75–99 (v=2, geladen in 0x54B208) |  |
| `3097` | `19707762` | `22976` | `2.08` | Bank 75–99 (v=2, geladen in 0x54B208) |  |
| `3098` | `19730738` | `38784` | `3.52` | Bank 75–99 (v=2, geladen in 0x54B208) |  |
| `3099` | `19769522` | `36800` | `3.34` | Bank 75–99 (v=2, geladen in 0x54B208) |  |
| `4001` | `19806322` | `17860` | `1.62` | Bank 1–38 (v=3, geladen in 0x54A588) |  |
| `4002` | `19824182` | `9040` | `0.82` | Bank 1–38 (v=3, geladen in 0x54A588) |  |
| `4003` | `19833222` | `17860` | `1.62` | Bank 1–38 (v=3, geladen in 0x54A588) |  |
| `4004` | `19851082` | `10142` | `0.92` | Bank 1–38 (v=3, geladen in 0x54A588) |  |
| `4005` | `19861224` | `15654` | `1.42` | Bank 1–38 (v=3, geladen in 0x54A588) |  |
| `4006` | `19876878` | `17860` | `1.62` | Bank 1–38 (v=3, geladen in 0x54A588) |  |
| `4007` | `19894738` | `25576` | `2.32` | Bank 1–38 (v=3, geladen in 0x54A588) |  |
| `4008` | `19920314` | `26680` | `2.42` | Bank 1–38 (v=3, geladen in 0x54A588) |  |
| `4009` | `19946994` | `29986` | `2.72` | Bank 1–38 (v=3, geladen in 0x54A588) |  |
| `4010` | `19976980` | `26680` | `2.42` | Bank 1–38 (v=3, geladen in 0x54A588) |  |
| `4011` | `20003660` | `21166` | `1.92` | Bank 1–38 (v=3, geladen in 0x54A588) |  |
| `4012` | `20024826` | `24474` | `2.22` | Bank 1–38 (v=3, geladen in 0x54A588) |  |
| `4013` | `20049300` | `27782` | `2.52` | Bank 1–38 (v=3, geladen in 0x54A588) |  |
| `4014` | `20077082` | `18962` | `1.72` | Bank 1–38 (v=3, geladen in 0x54A588) |  |
| `4015` | `20096044` | `28884` | `2.62` | Bank 1–38 (v=3, geladen in 0x54A588) |  |
| `4016` | `20124928` | `12346` | `1.12` | Bank 1–38 (v=3, geladen in 0x54A588) |  |
| `4017` | `20137274` | `13450` | `1.22` | Bank 1–38 (v=3, geladen in 0x54A588) |  |
| `4018` | `20150724` | `14302` | `1.30` | Bank 1–38 (v=3, geladen in 0x54A588) |  |
| `4019` | `20165026` | `18962` | `1.72` | Bank 1–38 (v=3, geladen in 0x54A588) |  |
| `4020` | `20183988` | `31090` | `2.82` | Bank 1–38 (v=3, geladen in 0x54A588) |  |
| `4021` | `20215078` | `22270` | `2.02` | Bank 1–38 (v=3, geladen in 0x54A588) | MD5 identisch mit 4023, 4025 |
| `4022` | `20237348` | `17860` | `1.62` | Bank 1–38 (v=3, geladen in 0x54A588) | MD5 identisch mit 4024 |
| `4023` | `20255208` | `22270` | `2.02` | Bank 1–38 (v=3, geladen in 0x54A588) | MD5 identisch mit 4021, 4025 |
| `4024` | `20277478` | `17860` | `1.62` | Bank 1–38 (v=3, geladen in 0x54A588) | MD5 identisch mit 4022 |
| `4025` | `20295338` | `22270` | `2.02` | Bank 1–38 (v=3, geladen in 0x54A588) | MD5 identisch mit 4021, 4023 |
| `4026` | `20317608` | `33086` | `3.00` | Bank 1–38 (v=3, geladen in 0x54A588) |  |
| `4027` | `20350694` | `14552` | `1.32` | Bank 1–38 (v=3, geladen in 0x54A588) |  |
| `4028` | `20365246` | `33662` | `3.05` | Bank 1–38 (v=3, geladen in 0x54A588) |  |
| `4029` | `20398908` | `25854` | `2.35` | Bank 1–38 (v=3, geladen in 0x54A588) |  |
| `4030` | `20424762` | `15654` | `1.42` | Bank 1–38 (v=3, geladen in 0x54A588) |  |
| `4031` | `20440416` | `22270` | `2.02` | Bank 1–38 (v=3, geladen in 0x54A588) |  |
| `4032` | `20462686` | `20064` | `1.82` | Bank 1–38 (v=3, geladen in 0x54A588) |  |
| `4033` | `20482750` | `10142` | `0.92` | Bank 1–38 (v=3, geladen in 0x54A588) |  |
| `4034` | `20492892` | `9040` | `0.82` | Bank 1–38 (v=3, geladen in 0x54A588) |  |
| `4035` | `20501932` | `5120` | `0.46` | Bank 1–38 (v=3, geladen in 0x54A588) |  |
| `4036` | `20507052` | `29986` | `2.72` | Bank 1–38 (v=3, geladen in 0x54A588) |  |
| `4037` | `20537038` | `28884` | `2.62` | Bank 1–38 (v=3, geladen in 0x54A588) |  |
| `4038` | `20565922` | `43006` | `3.90` | Bank 1–38 (v=3, geladen in 0x54A588) |  |
| `4039` | `20608928` | `31090` | `2.82` | Bank 39–74 (v=3, geladen in 0x54ABC8) |  |
| `4040` | `20640018` | `17860` | `1.62` | Bank 39–74 (v=3, geladen in 0x54ABC8) |  |
| `4041` | `20657878` | `13502` | `1.22` | Bank 39–74 (v=3, geladen in 0x54ABC8) |  |
| `4042` | `20671380` | `14552` | `1.32` | Bank 39–74 (v=3, geladen in 0x54ABC8) |  |
| `4043` | `20685932` | `21534` | `1.95` | Bank 39–74 (v=3, geladen in 0x54ABC8) |  |
| `4044` | `20707466` | `17860` | `1.62` | Bank 39–74 (v=3, geladen in 0x54ABC8) |  |
| `4045` | `20725326` | `16756` | `1.52` | Bank 39–74 (v=3, geladen in 0x54ABC8) |  |
| `4046` | `20742082` | `28884` | `2.62` | Bank 39–74 (v=3, geladen in 0x54ABC8) |  |
| `4047` | `20770966` | `26680` | `2.42` | Bank 39–74 (v=3, geladen in 0x54ABC8) |  |
| `4048` | `20797646` | `28884` | `2.62` | Bank 39–74 (v=3, geladen in 0x54ABC8) |  |
| `4049` | `20826530` | `11244` | `1.02` | Bank 39–74 (v=3, geladen in 0x54ABC8) |  |
| `4050` | `20837774` | `10142` | `0.92` | Bank 39–74 (v=3, geladen in 0x54ABC8) |  |
| `4051` | `20847916` | `12346` | `1.12` | Bank 39–74 (v=3, geladen in 0x54ABC8) |  |
| `4052` | `20860262` | `16756` | `1.52` | Bank 39–74 (v=3, geladen in 0x54ABC8) |  |
| `4053` | `20877018` | `9040` | `0.82` | Bank 39–74 (v=3, geladen in 0x54ABC8) |  |
| `4054` | `20886058` | `16756` | `1.52` | Bank 39–74 (v=3, geladen in 0x54ABC8) |  |
| `4055` | `20902814` | `16254` | `1.47` | Bank 39–74 (v=3, geladen in 0x54ABC8) |  |
| `4056` | `20919068` | `19646` | `1.78` | Bank 39–74 (v=3, geladen in 0x54ABC8) |  |
| `4057` | `20938714` | `23372` | `2.12` | Bank 39–74 (v=3, geladen in 0x54ABC8) |  |
| `4058` | `20962086` | `26680` | `2.42` | Bank 39–74 (v=3, geladen in 0x54ABC8) |  |
| `4059` | `20988766` | `21166` | `1.92` | Bank 39–74 (v=3, geladen in 0x54ABC8) |  |
| `4060` | `21009932` | `22270` | `2.02` | Bank 39–74 (v=3, geladen in 0x54ABC8) |  |
| `4061` | `21032202` | `18962` | `1.72` | Bank 39–74 (v=3, geladen in 0x54ABC8) |  |
| `4062` | `21051164` | `20064` | `1.82` | Bank 39–74 (v=3, geladen in 0x54ABC8) |  |
| `4063` | `21071228` | `34942` | `3.17` | Bank 39–74 (v=3, geladen in 0x54ABC8) |  |
| `4064` | `21106170` | `22270` | `2.02` | Bank 39–74 (v=3, geladen in 0x54ABC8) |  |
| `4065` | `21128440` | `24958` | `2.26` | Bank 39–74 (v=3, geladen in 0x54ABC8) |  |
| `4066` | `21153398` | `23372` | `2.12` | Bank 39–74 (v=3, geladen in 0x54ABC8) |  |
| `4067` | `21176770` | `11244` | `1.02` | Bank 39–74 (v=3, geladen in 0x54ABC8) |  |
| `4068` | `21188014` | `29986` | `2.72` | Bank 39–74 (v=3, geladen in 0x54ABC8) |  |
| `4069` | `21218000` | `7936` | `0.72` | Bank 39–74 (v=3, geladen in 0x54ABC8) |  |
| `4070` | `21225936` | `14552` | `1.32` | Bank 39–74 (v=3, geladen in 0x54ABC8) |  |
| `4071` | `21240488` | `7936` | `0.72` | Bank 39–74 (v=3, geladen in 0x54ABC8) |  |
| `4072` | `21248424` | `31090` | `2.82` | Bank 39–74 (v=3, geladen in 0x54ABC8) |  |
| `4073` | `21279514` | `52036` | `4.72` | Bank 39–74 (v=3, geladen in 0x54ABC8) |  |
| `4074` | `21331550` | `15434` | `1.40` | Bank 39–74 (v=3, geladen in 0x54ABC8) |  |
| `4075` | `21346984` | `26688` | `2.42` | Bank 75–99 (v=3, geladen in 0x54B208) |  |
| `4076` | `21373672` | `36736` | `3.33` | Bank 75–99 (v=3, geladen in 0x54B208) |  |
| `4077` | `21410408` | `39680` | `3.60` | Bank 75–99 (v=3, geladen in 0x54B208) |  |
| `4078` | `21450088` | `32896` | `2.98` | Bank 75–99 (v=3, geladen in 0x54B208) |  |
| `4079` | `21482984` | `35392` | `3.21` | Bank 75–99 (v=3, geladen in 0x54B208) |  |
| `4080` | `21518376` | `29184` | `2.65` | Bank 75–99 (v=3, geladen in 0x54B208) |  |
| `4081` | `21547560` | `19552` | `1.77` | Bank 75–99 (v=3, geladen in 0x54B208) |  |
| `4082` | `21567112` | `23744` | `2.15` | Bank 75–99 (v=3, geladen in 0x54B208) |  |
| `4083` | `21590856` | `22848` | `2.07` | Bank 75–99 (v=3, geladen in 0x54B208) |  |
| `4084` | `21613704` | `25344` | `2.30` | Bank 75–99 (v=3, geladen in 0x54B208) |  |
| `4085` | `21639048` | `20864` | `1.89` | Bank 75–99 (v=3, geladen in 0x54B208) |  |
| `4086` | `21659912` | `17440` | `1.58` | Bank 75–99 (v=3, geladen in 0x54B208) |  |
| `4087` | `21677352` | `28032` | `2.54` | Bank 75–99 (v=3, geladen in 0x54B208) |  |
| `4088` | `21705384` | `21248` | `1.93` | Bank 75–99 (v=3, geladen in 0x54B208) |  |
| `4089` | `21726632` | `19680` | `1.79` | Bank 75–99 (v=3, geladen in 0x54B208) |  |
| `4090` | `21746312` | `20896` | `1.90` | Bank 75–99 (v=3, geladen in 0x54B208) |  |
| `4091` | `21767208` | `19200` | `1.74` | Bank 75–99 (v=3, geladen in 0x54B208) |  |
| `4092` | `21786408` | `23552` | `2.14` | Bank 75–99 (v=3, geladen in 0x54B208) |  |
| `4093` | `21809960` | `15936` | `1.45` | Bank 75–99 (v=3, geladen in 0x54B208) |  |
| `4094` | `21825896` | `17280` | `1.57` | Bank 75–99 (v=3, geladen in 0x54B208) |  |
| `4095` | `21843176` | `23360` | `2.12` | Bank 75–99 (v=3, geladen in 0x54B208) |  |
| `4096` | `21866536` | `7616` | `0.69` | Bank 75–99 (v=3, geladen in 0x54B208) |  |
| `4097` | `21874152` | `31360` | `2.84` | Bank 75–99 (v=3, geladen in 0x54B208) |  |
| `4098` | `21905512` | `39552` | `3.59` | Bank 75–99 (v=3, geladen in 0x54B208) |  |
| `4099` | `21945064` | `31936` | `2.90` | Bank 75–99 (v=3, geladen in 0x54B208) |  |
| `5001` | `21977000` | `10142` | `0.92` | Bank 1–38 (v=4, geladen in 0x54A588) |  |
| `5002` | `21987142` | `10142` | `0.92` | Bank 1–38 (v=4, geladen in 0x54A588) |  |
| `5003` | `21997284` | `9040` | `0.82` | Bank 1–38 (v=4, geladen in 0x54A588) |  |
| `5004` | `22006324` | `9040` | `0.82` | Bank 1–38 (v=4, geladen in 0x54A588) |  |
| `5005` | `22015364` | `9040` | `0.82` | Bank 1–38 (v=4, geladen in 0x54A588) |  |
| `5006` | `22024404` | `12346` | `1.12` | Bank 1–38 (v=4, geladen in 0x54A588) |  |
| `5007` | `22036750` | `14552` | `1.32` | Bank 1–38 (v=4, geladen in 0x54A588) |  |
| `5008` | `22051302` | `14552` | `1.32` | Bank 1–38 (v=4, geladen in 0x54A588) |  |
| `5009` | `22065854` | `14552` | `1.32` | Bank 1–38 (v=4, geladen in 0x54A588) |  |
| `5010` | `22080406` | `13450` | `1.22` | Bank 1–38 (v=4, geladen in 0x54A588) |  |
| `5011` | `22093856` | `15654` | `1.42` | Bank 1–38 (v=4, geladen in 0x54A588) |  |
| `5012` | `22109510` | `15654` | `1.42` | Bank 1–38 (v=4, geladen in 0x54A588) |  |
| `5013` | `22125164` | `16756` | `1.52` | Bank 1–38 (v=4, geladen in 0x54A588) |  |
| `5014` | `22141920` | `14552` | `1.32` | Bank 1–38 (v=4, geladen in 0x54A588) |  |
| `5015` | `22156472` | `16756` | `1.52` | Bank 1–38 (v=4, geladen in 0x54A588) |  |
| `5016` | `22173228` | `11244` | `1.02` | Bank 1–38 (v=4, geladen in 0x54A588) |  |
| `5017` | `22184472` | `9040` | `0.82` | Bank 1–38 (v=4, geladen in 0x54A588) |  |
| `5018` | `22193512` | `12346` | `1.12` | Bank 1–38 (v=4, geladen in 0x54A588) |  |
| `5019` | `22205858` | `12346` | `1.12` | Bank 1–38 (v=4, geladen in 0x54A588) |  |
| `5020` | `22218204` | `18962` | `1.72` | Bank 1–38 (v=4, geladen in 0x54A588) |  |
| `5021` | `22237166` | `16756` | `1.52` | Bank 1–38 (v=4, geladen in 0x54A588) |  |
| `5022` | `22253922` | `13450` | `1.22` | Bank 1–38 (v=4, geladen in 0x54A588) |  |
| `5023` | `22267372` | `13450` | `1.22` | Bank 1–38 (v=4, geladen in 0x54A588) |  |
| `5024` | `22280822` | `13450` | `1.22` | Bank 1–38 (v=4, geladen in 0x54A588) |  |
| `5025` | `22294272` | `14552` | `1.32` | Bank 1–38 (v=4, geladen in 0x54A588) |  |
| `5026` | `22308824` | `15654` | `1.42` | Bank 1–38 (v=4, geladen in 0x54A588) |  |
| `5027` | `22324478` | `15654` | `1.42` | Bank 1–38 (v=4, geladen in 0x54A588) |  |
| `5028` | `22340132` | `29246` | `2.65` | Bank 1–38 (v=4, geladen in 0x54A588) |  |
| `5029` | `22369378` | `28606` | `2.59` | Bank 1–38 (v=4, geladen in 0x54A588) |  |
| `5030` | `22397984` | `25278` | `2.29` | Bank 1–38 (v=4, geladen in 0x54A588) |  |
| `5031` | `22423262` | `28478` | `2.58` | Bank 1–38 (v=4, geladen in 0x54A588) |  |
| `5032` | `22451740` | `10142` | `0.92` | Bank 1–38 (v=4, geladen in 0x54A588) |  |
| `5033` | `22461882` | `17860` | `1.62` | Bank 1–38 (v=4, geladen in 0x54A588) |  |
| `5034` | `22479742` | `13450` | `1.22` | Bank 1–38 (v=4, geladen in 0x54A588) |  |
| `5035` | `22493192` | `18962` | `1.72` | Bank 1–38 (v=4, geladen in 0x54A588) |  |
| `5036` | `22512154` | `27782` | `2.52` | Bank 1–38 (v=4, geladen in 0x54A588) |  |
| `5037` | `22539936` | `29986` | `2.72` | Bank 1–38 (v=4, geladen in 0x54A588) |  |
| `5038` | `22569922` | `27782` | `2.52` | Bank 1–38 (v=4, geladen in 0x54A588) |  |
| `5039` | `22597704` | `22270` | `2.02` | Bank 39–74 (v=4, geladen in 0x54ABC8) |  |
| `5040` | `22619974` | `14552` | `1.32` | Bank 39–74 (v=4, geladen in 0x54ABC8) |  |
| `5041` | `22634526` | `12346` | `1.12` | Bank 39–74 (v=4, geladen in 0x54ABC8) |  |
| `5042` | `22646872` | `13450` | `1.22` | Bank 39–74 (v=4, geladen in 0x54ABC8) |  |
| `5043` | `22660322` | `12346` | `1.12` | Bank 39–74 (v=4, geladen in 0x54ABC8) |  |
| `5044` | `22672668` | `21166` | `1.92` | Bank 39–74 (v=4, geladen in 0x54ABC8) |  |
| `5045` | `22693834` | `18962` | `1.72` | Bank 39–74 (v=4, geladen in 0x54ABC8) |  |
| `5046` | `22712796` | `27646` | `2.51` | Bank 39–74 (v=4, geladen in 0x54ABC8) |  |
| `5047` | `22740442` | `25576` | `2.32` | Bank 39–74 (v=4, geladen in 0x54ABC8) |  |
| `5048` | `22766018` | `25576` | `2.32` | Bank 39–74 (v=4, geladen in 0x54ABC8) |  |
| `5049` | `22791594` | `13450` | `1.22` | Bank 39–74 (v=4, geladen in 0x54ABC8) |  |
| `5050` | `22805044` | `12346` | `1.12` | Bank 39–74 (v=4, geladen in 0x54ABC8) |  |
| `5051` | `22817390` | `11244` | `1.02` | Bank 39–74 (v=4, geladen in 0x54ABC8) |  |
| `5052` | `22828634` | `13450` | `1.22` | Bank 39–74 (v=4, geladen in 0x54ABC8) |  |
| `5053` | `22842084` | `14552` | `1.32` | Bank 39–74 (v=4, geladen in 0x54ABC8) |  |
| `5054` | `22856636` | `13450` | `1.22` | Bank 39–74 (v=4, geladen in 0x54ABC8) |  |
| `5055` | `22870086` | `15654` | `1.42` | Bank 39–74 (v=4, geladen in 0x54ABC8) |  |
| `5056` | `22885740` | `14552` | `1.32` | Bank 39–74 (v=4, geladen in 0x54ABC8) |  |
| `5057` | `22900292` | `18962` | `1.72` | Bank 39–74 (v=4, geladen in 0x54ABC8) |  |
| `5058` | `22919254` | `17860` | `1.62` | Bank 39–74 (v=4, geladen in 0x54ABC8) |  |
| `5059` | `22937114` | `20064` | `1.82` | Bank 39–74 (v=4, geladen in 0x54ABC8) |  |
| `5060` | `22957178` | `22270` | `2.02` | Bank 39–74 (v=4, geladen in 0x54ABC8) |  |
| `5061` | `22979448` | `14552` | `1.32` | Bank 39–74 (v=4, geladen in 0x54ABC8) |  |
| `5062` | `22994000` | `16756` | `1.52` | Bank 39–74 (v=4, geladen in 0x54ABC8) |  |
| `5063` | `23010756` | `24382` | `2.21` | Bank 39–74 (v=4, geladen in 0x54ABC8) |  |
| `5064` | `23035138` | `26878` | `2.44` | Bank 39–74 (v=4, geladen in 0x54ABC8) |  |
| `5065` | `23062016` | `24510` | `2.22` | Bank 39–74 (v=4, geladen in 0x54ABC8) |  |
| `5066` | `23086526` | `33022` | `3.00` | Bank 39–74 (v=4, geladen in 0x54ABC8) |  |
| `5067` | `23119548` | `20064` | `1.82` | Bank 39–74 (v=4, geladen in 0x54ABC8) |  |
| `5068` | `23139612` | `25576` | `2.32` | Bank 39–74 (v=4, geladen in 0x54ABC8) |  |
| `5069` | `23165188` | `11244` | `1.02` | Bank 39–74 (v=4, geladen in 0x54ABC8) |  |
| `5070` | `23176432` | `16756` | `1.52` | Bank 39–74 (v=4, geladen in 0x54ABC8) |  |
| `5071` | `23193188` | `14552` | `1.32` | Bank 39–74 (v=4, geladen in 0x54ABC8) |  |
| `5072` | `23207740` | `22270` | `2.02` | Bank 39–74 (v=4, geladen in 0x54ABC8) |  |
| `5073` | `23230010` | `26680` | `2.42` | Bank 39–74 (v=4, geladen in 0x54ABC8) |  |
| `5074` | `23256690` | `23102` | `2.10` | Bank 39–74 (v=4, geladen in 0x54ABC8) |  |
| `5075` | `23279792` | `12544` | `1.14` | Bank 75–99 (v=4, geladen in 0x54B208) |  |
| `5076` | `23292336` | `25600` | `2.32` | Bank 75–99 (v=4, geladen in 0x54B208) |  |
| `5077` | `23317936` | `22784` | `2.07` | Bank 75–99 (v=4, geladen in 0x54B208) |  |
| `5078` | `23340720` | `24256` | `2.20` | Bank 75–99 (v=4, geladen in 0x54B208) | MD5 identisch mit 5080 |
| `5079` | `23364976` | `16832` | `1.53` | Bank 75–99 (v=4, geladen in 0x54B208) |  |
| `5080` | `23381808` | `24256` | `2.20` | Bank 75–99 (v=4, geladen in 0x54B208) | MD5 identisch mit 5078 |
| `5081` | `23406064` | `16160` | `1.47` | Bank 75–99 (v=4, geladen in 0x54B208) |  |
| `5082` | `23422224` | `17408` | `1.58` | Bank 75–99 (v=4, geladen in 0x54B208) |  |
| `5083` | `23439632` | `19136` | `1.74` | Bank 75–99 (v=4, geladen in 0x54B208) |  |
| `5084` | `23458768` | `18016` | `1.63` | Bank 75–99 (v=4, geladen in 0x54B208) |  |
| `5085` | `23476784` | `17920` | `1.63` | Bank 75–99 (v=4, geladen in 0x54B208) |  |
| `5086` | `23494704` | `14592` | `1.32` | Bank 75–99 (v=4, geladen in 0x54B208) |  |
| `5087` | `23509296` | `21184` | `1.92` | Bank 75–99 (v=4, geladen in 0x54B208) |  |
| `5088` | `23530480` | `18432` | `1.67` | Bank 75–99 (v=4, geladen in 0x54B208) |  |
| `5089` | `23548912` | `20224` | `1.83` | Bank 75–99 (v=4, geladen in 0x54B208) |  |
| `5090` | `23569136` | `19200` | `1.74` | Bank 75–99 (v=4, geladen in 0x54B208) |  |
| `5091` | `23588336` | `25024` | `2.27` | Bank 75–99 (v=4, geladen in 0x54B208) |  |
| `5092` | `23613360` | `20864` | `1.89` | Bank 75–99 (v=4, geladen in 0x54B208) |  |
| `5093` | `23634224` | `10752` | `0.98` | Bank 75–99 (v=4, geladen in 0x54B208) |  |
| `5094` | `23644976` | `12864` | `1.17` | Bank 75–99 (v=4, geladen in 0x54B208) |  |
| `5095` | `23657840` | `11808` | `1.07` | Bank 75–99 (v=4, geladen in 0x54B208) |  |
| `5096` | `23669648` | `6560` | `0.60` | Bank 75–99 (v=4, geladen in 0x54B208) |  |
| `5097` | `23676208` | `20288` | `1.84` | Bank 75–99 (v=4, geladen in 0x54B208) |  |
| `5098` | `23696496` | `27776` | `2.52` | Bank 75–99 (v=4, geladen in 0x54B208) |  |
| `5099` | `23724272` | `24960` | `2.26` | Bank 75–99 (v=4, geladen in 0x54B208) |  |
| `6001` | `23749232` | `16128` | `1.46` | Bank 1–38 (v=5, geladen in 0x54A588) |  |
| `6002` | `23765360` | `12342` | `1.12` | Bank 1–38 (v=5, geladen in 0x54A588) |  |
| `6003` | `23777702` | `15008` | `1.36` | Bank 1–38 (v=5, geladen in 0x54A588) |  |
| `6004` | `23792710` | `16064` | `1.46` | Bank 1–38 (v=5, geladen in 0x54A588) |  |
| `6005` | `23808774` | `15552` | `1.41` | Bank 1–38 (v=5, geladen in 0x54A588) |  |
| `6006` | `23824326` | `23362` | `2.12` | Bank 1–38 (v=5, geladen in 0x54A588) |  |
| `6007` | `23847688` | `27200` | `2.47` | Bank 1–38 (v=5, geladen in 0x54A588) |  |
| `6008` | `23874888` | `16750` | `1.52` | Bank 1–38 (v=5, geladen in 0x54A588) |  |
| `6009` | `23891638` | `20704` | `1.88` | Bank 1–38 (v=5, geladen in 0x54A588) |  |
| `6010` | `23912342` | `22260` | `2.02` | Bank 1–38 (v=5, geladen in 0x54A588) |  |
| `6011` | `23934602` | `21158` | `1.92` | Bank 1–38 (v=5, geladen in 0x54A588) |  |
| `6012` | `23955760` | `20672` | `1.88` | Bank 1–38 (v=5, geladen in 0x54A588) |  |
| `6013` | `23976432` | `25566` | `2.32` | Bank 1–38 (v=5, geladen in 0x54A588) |  |
| `6014` | `24001998` | `21184` | `1.92` | Bank 1–38 (v=5, geladen in 0x54A588) |  |
| `6015` | `24023182` | `27968` | `2.54` | Bank 1–38 (v=5, geladen in 0x54A588) |  |
| `6016` | `24051150` | `15040` | `1.36` | Bank 1–38 (v=5, geladen in 0x54A588) |  |
| `6017` | `24066190` | `11904` | `1.08` | Bank 1–38 (v=5, geladen in 0x54A588) |  |
| `6018` | `24078094` | `15072` | `1.37` | Bank 1–38 (v=5, geladen in 0x54A588) |  |
| `6019` | `24093166` | `13856` | `1.26` | Bank 1–38 (v=5, geladen in 0x54A588) |  |
| `6020` | `24107022` | `31744` | `2.88` | Bank 1–38 (v=5, geladen in 0x54A588) |  |
| `6021` | `24138766` | `29376` | `2.66` | Bank 1–38 (v=5, geladen in 0x54A588) |  |
| `6022` | `24168142` | `20704` | `1.88` | Bank 1–38 (v=5, geladen in 0x54A588) |  |
| `6023` | `24188846` | `17920` | `1.63` | Bank 1–38 (v=5, geladen in 0x54A588) |  |
| `6024` | `24206766` | `28352` | `2.57` | Bank 1–38 (v=5, geladen in 0x54A588) |  |
| `6025` | `24235118` | `24128` | `2.19` | Bank 1–38 (v=5, geladen in 0x54A588) |  |
| `6026` | `24259246` | `24832` | `2.25` | Bank 1–38 (v=5, geladen in 0x54A588) |  |
| `6027` | `24284078` | `17088` | `1.55` | Bank 1–38 (v=5, geladen in 0x54A588) |  |
| `6028` | `24301166` | `19648` | `1.78` | Bank 1–38 (v=5, geladen in 0x54A588) |  |
| `6029` | `24320814` | `19328` | `1.75` | Bank 1–38 (v=5, geladen in 0x54A588) |  |
| `6030` | `24340142` | `18176` | `1.65` | Bank 1–38 (v=5, geladen in 0x54A588) |  |
| `6031` | `24358318` | `20928` | `1.90` | Bank 1–38 (v=5, geladen in 0x54A588) |  |
| `6032` | `24379246` | `12768` | `1.16` | Bank 1–38 (v=5, geladen in 0x54A588) |  |
| `6033` | `24392014` | `10656` | `0.97` | Bank 1–38 (v=5, geladen in 0x54A588) |  |
| `6034` | `24402670` | `4432` | `0.40` | Bank 1–38 (v=5, geladen in 0x54A588) |  |
| `6035` | `24407102` | `23936` | `2.17` | Bank 1–38 (v=5, geladen in 0x54A588) |  |
| `6036` | `24431038` | `31936` | `2.90` | Bank 1–38 (v=5, geladen in 0x54A588) |  |
| `6037` | `24462974` | `40448` | `3.67` | Bank 1–38 (v=5, geladen in 0x54A588) |  |
| `6038` | `24503422` | `34880` | `3.16` | Bank 1–38 (v=5, geladen in 0x54A588) |  |
| `6039` | `24538302` | `19552` | `1.77` | Bank 39–50 EXTRA (v=5, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `6040` | `24557854` | `19200` | `1.74` | Bank 39–50 EXTRA (v=5, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `6041` | `24577054` | `23936` | `2.17` | Bank 39–50 EXTRA (v=5, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `6042` | `24600990` | `13024` | `1.18` | Bank 39–50 EXTRA (v=5, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `6043` | `24614014` | `12704` | `1.15` | Bank 39–50 EXTRA (v=5, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `6044` | `24626718` | `20480` | `1.86` | Bank 39–50 EXTRA (v=5, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `6045` | `24647198` | `14720` | `1.34` | Bank 39–50 EXTRA (v=5, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `6046` | `24661918` | `17984` | `1.63` | Bank 39–50 EXTRA (v=5, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `6047` | `24679902` | `25856` | `2.35` | Bank 39–50 EXTRA (v=5, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `6048` | `24705758` | `22720` | `2.06` | Bank 39–50 EXTRA (v=5, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `6049` | `24728478` | `24128` | `2.19` | Bank 39–50 EXTRA (v=5, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `6050` | `24752606` | `14976` | `1.36` | Bank 39–50 EXTRA (v=5, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `6075` | `24767582` | `16384` | `1.49` | Bank 75–99 EXTRA (v=5, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `6076` | `24783966` | `26880` | `2.44` | Bank 75–99 EXTRA (v=5, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `6077` | `24810846` | `31872` | `2.89` | Bank 75–99 EXTRA (v=5, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `6078` | `24842718` | `34688` | `3.15` | Bank 75–99 EXTRA (v=5, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `6079` | `24877406` | `19200` | `1.74` | Bank 75–99 EXTRA (v=5, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `6080` | `24896606` | `26176` | `2.37` | Bank 75–99 EXTRA (v=5, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `6081` | `24922782` | `19744` | `1.79` | Bank 75–99 EXTRA (v=5, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `6082` | `24942526` | `26624` | `2.41` | Bank 75–99 EXTRA (v=5, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `6083` | `24969150` | `23232` | `2.11` | Bank 75–99 EXTRA (v=5, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `6084` | `24992382` | `19904` | `1.81` | Bank 75–99 EXTRA (v=5, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `6085` | `25012286` | `21312` | `1.93` | Bank 75–99 EXTRA (v=5, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `6086` | `25033598` | `15072` | `1.37` | Bank 75–99 EXTRA (v=5, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `6087` | `25048670` | `24384` | `2.21` | Bank 75–99 EXTRA (v=5, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `6088` | `25073054` | `22144` | `2.01` | Bank 75–99 EXTRA (v=5, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `6089` | `25095198` | `27712` | `2.51` | Bank 75–99 EXTRA (v=5, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `6090` | `25122910` | `23744` | `2.15` | Bank 75–99 EXTRA (v=5, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `6091` | `25146654` | `28096` | `2.55` | Bank 75–99 EXTRA (v=5, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `6092` | `25174750` | `23168` | `2.10` | Bank 75–99 EXTRA (v=5, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `6093` | `25197918` | `14240` | `1.29` | Bank 75–99 EXTRA (v=5, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `6094` | `25212158` | `11520` | `1.04` | Bank 75–99 EXTRA (v=5, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `6095` | `25223678` | `12064` | `1.09` | Bank 75–99 EXTRA (v=5, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `6096` | `25235742` | `10656` | `0.97` | Bank 75–99 EXTRA (v=5, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `6097` | `25246398` | `24512` | `2.22` | Bank 75–99 EXTRA (v=5, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `6098` | `25270910` | `34880` | `3.16` | Bank 75–99 EXTRA (v=5, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `6099` | `25305790` | `29632` | `2.69` | Bank 75–99 EXTRA (v=5, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `7001` | `25335422` | `13888` | `1.26` | Bank 1–38 (v=6, geladen in 0x54A588) |  |
| `7002` | `25349310` | `13056` | `1.18` | Bank 1–38 (v=6, geladen in 0x54A588) |  |
| `7003` | `25362366` | `12800` | `1.16` | Bank 1–38 (v=6, geladen in 0x54A588) |  |
| `7004` | `25375166` | `12544` | `1.14` | Bank 1–38 (v=6, geladen in 0x54A588) |  |
| `7005` | `25387710` | `14336` | `1.30` | Bank 1–38 (v=6, geladen in 0x54A588) |  |
| `7006` | `25402046` | `20736` | `1.88` | Bank 1–38 (v=6, geladen in 0x54A588) |  |
| `7007` | `25422782` | `21952` | `1.99` | Bank 1–38 (v=6, geladen in 0x54A588) |  |
| `7008` | `25444734` | `13472` | `1.22` | Bank 1–38 (v=6, geladen in 0x54A588) |  |
| `7009` | `25458206` | `16736` | `1.52` | Bank 1–38 (v=6, geladen in 0x54A588) |  |
| `7010` | `25474942` | `15488` | `1.40` | Bank 1–38 (v=6, geladen in 0x54A588) |  |
| `7011` | `25490430` | `18528` | `1.68` | Bank 1–38 (v=6, geladen in 0x54A588) |  |
| `7012` | `25508958` | `18816` | `1.71` | Bank 1–38 (v=6, geladen in 0x54A588) |  |
| `7013` | `25527774` | `17952` | `1.63` | Bank 1–38 (v=6, geladen in 0x54A588) |  |
| `7014` | `25545726` | `19264` | `1.75` | Bank 1–38 (v=6, geladen in 0x54A588) |  |
| `7015` | `25564990` | `21408` | `1.94` | Bank 1–38 (v=6, geladen in 0x54A588) |  |
| `7016` | `25586398` | `6640` | `0.60` | Bank 1–38 (v=6, geladen in 0x54A588) |  |
| `7017` | `25593038` | `9600` | `0.87` | Bank 1–38 (v=6, geladen in 0x54A588) |  |
| `7018` | `25602638` | `11136` | `1.01` | Bank 1–38 (v=6, geladen in 0x54A588) |  |
| `7019` | `25613774` | `13760` | `1.25` | Bank 1–38 (v=6, geladen in 0x54A588) |  |
| `7020` | `25627534` | `21696` | `1.97` | Bank 1–38 (v=6, geladen in 0x54A588) |  |
| `7021` | `25649230` | `19520` | `1.77` | Bank 1–38 (v=6, geladen in 0x54A588) |  |
| `7022` | `25668750` | `16864` | `1.53` | Bank 1–38 (v=6, geladen in 0x54A588) |  |
| `7023` | `25685614` | `16608` | `1.51` | Bank 1–38 (v=6, geladen in 0x54A588) |  |
| `7024` | `25702222` | `20480` | `1.86` | Bank 1–38 (v=6, geladen in 0x54A588) |  |
| `7025` | `25722702` | `21440` | `1.94` | Bank 1–38 (v=6, geladen in 0x54A588) |  |
| `7026` | `25744142` | `23808` | `2.16` | Bank 1–38 (v=6, geladen in 0x54A588) |  |
| `7027` | `25767950` | `15616` | `1.42` | Bank 1–38 (v=6, geladen in 0x54A588) |  |
| `7028` | `25783566` | `10752` | `0.98` | Bank 1–38 (v=6, geladen in 0x54A588) |  |
| `7029` | `25794318` | `17152` | `1.56` | Bank 1–38 (v=6, geladen in 0x54A588) |  |
| `7030` | `25811470` | `13632` | `1.24` | Bank 1–38 (v=6, geladen in 0x54A588) |  |
| `7031` | `25825102` | `14464` | `1.31` | Bank 1–38 (v=6, geladen in 0x54A588) |  |
| `7032` | `25839566` | `8512` | `0.77` | Bank 1–38 (v=6, geladen in 0x54A588) |  |
| `7033` | `25848078` | `6784` | `0.62` | Bank 1–38 (v=6, geladen in 0x54A588) |  |
| `7034` | `25854862` | `3568` | `0.32` | Bank 1–38 (v=6, geladen in 0x54A588) |  |
| `7035` | `25858430` | `14656` | `1.33` | Bank 1–38 (v=6, geladen in 0x54A588) |  |
| `7036` | `25873086` | `24320` | `2.21` | Bank 1–38 (v=6, geladen in 0x54A588) |  |
| `7037` | `25897406` | `35904` | `3.26` | Bank 1–38 (v=6, geladen in 0x54A588) |  |
| `7038` | `25933310` | `25280` | `2.29` | Bank 1–38 (v=6, geladen in 0x54A588) |  |
| `7039` | `25958590` | `24448` | `2.22` | Bank 39–50 EXTRA (v=6, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `7040` | `25983038` | `20544` | `1.86` | Bank 39–50 EXTRA (v=6, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `7041` | `26003582` | `23936` | `2.17` | Bank 39–50 EXTRA (v=6, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `7042` | `26027518` | `21856` | `1.98` | Bank 39–50 EXTRA (v=6, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `7043` | `26049374` | `22592` | `2.05` | Bank 39–50 EXTRA (v=6, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `7044` | `26071966` | `22848` | `2.07` | Bank 39–50 EXTRA (v=6, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `7045` | `26094814` | `28288` | `2.57` | Bank 39–50 EXTRA (v=6, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `7046` | `26123102` | `21696` | `1.97` | Bank 39–50 EXTRA (v=6, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `7047` | `26144798` | `27392` | `2.48` | Bank 39–50 EXTRA (v=6, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `7048` | `26172190` | `30080` | `2.73` | Bank 39–50 EXTRA (v=6, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `7049` | `26202270` | `24000` | `2.18` | Bank 39–50 EXTRA (v=6, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `7050` | `26226270` | `16288` | `1.48` | Bank 39–50 EXTRA (v=6, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `7075` | `26242558` | `26496` | `2.40` | Bank 75–99 EXTRA (v=6, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `7076` | `26269054` | `31040` | `2.82` | Bank 75–99 EXTRA (v=6, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `7077` | `26300094` | `40320` | `3.66` | Bank 75–99 EXTRA (v=6, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `7078` | `26340414` | `35328` | `3.20` | Bank 75–99 EXTRA (v=6, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `7079` | `26375742` | `27008` | `2.45` | Bank 75–99 EXTRA (v=6, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `7080` | `26402750` | `28544` | `2.59` | Bank 75–99 EXTRA (v=6, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `7081` | `26431294` | `27456` | `2.49` | Bank 75–99 EXTRA (v=6, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `7082` | `26458750` | `29568` | `2.68` | Bank 75–99 EXTRA (v=6, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `7083` | `26488318` | `28864` | `2.62` | Bank 75–99 EXTRA (v=6, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `7084` | `26517182` | `29760` | `2.70` | Bank 75–99 EXTRA (v=6, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `7085` | `26546942` | `20768` | `1.88` | Bank 75–99 EXTRA (v=6, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `7086` | `26567710` | `16224` | `1.47` | Bank 75–99 EXTRA (v=6, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `7087` | `26583934` | `30144` | `2.73` | Bank 75–99 EXTRA (v=6, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `7088` | `26614078` | `19648` | `1.78` | Bank 75–99 EXTRA (v=6, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `7089` | `26633726` | `27072` | `2.46` | Bank 75–99 EXTRA (v=6, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `7090` | `26660798` | `20704` | `1.88` | Bank 75–99 EXTRA (v=6, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `7091` | `26681502` | `18752` | `1.70` | Bank 75–99 EXTRA (v=6, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `7092` | `26700254` | `22272` | `2.02` | Bank 75–99 EXTRA (v=6, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `7093` | `26722526` | `13664` | `1.24` | Bank 75–99 EXTRA (v=6, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `7094` | `26736190` | `16128` | `1.46` | Bank 75–99 EXTRA (v=6, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `7095` | `26752318` | `15616` | `1.42` | Bank 75–99 EXTRA (v=6, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `7096` | `26767934` | `9664` | `0.88` | Bank 75–99 EXTRA (v=6, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `7097` | `26777598` | `27200` | `2.47` | Bank 75–99 EXTRA (v=6, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `7098` | `26804798` | `35392` | `3.21` | Bank 75–99 EXTRA (v=6, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `7099` | `26840190` | `37120` | `3.37` | Bank 75–99 EXTRA (v=6, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `8001` | `26877310` | `12224` | `1.11` | Bank 1–38 (v=7, geladen in 0x54A588) |  |
| `8002` | `26889534` | `11712` | `1.06` | Bank 1–38 (v=7, geladen in 0x54A588) |  |
| `8003` | `26901246` | `11072` | `1.00` | Bank 1–38 (v=7, geladen in 0x54A588) |  |
| `8004` | `26912318` | `17056` | `1.55` | Bank 1–38 (v=7, geladen in 0x54A588) |  |
| `8005` | `26929374` | `16576` | `1.50` | Bank 1–38 (v=7, geladen in 0x54A588) |  |
| `8006` | `26945950` | `23936` | `2.17` | Bank 1–38 (v=7, geladen in 0x54A588) |  |
| `8007` | `26969886` | `18784` | `1.70` | Bank 1–38 (v=7, geladen in 0x54A588) |  |
| `8008` | `26988670` | `15360` | `1.39` | Bank 1–38 (v=7, geladen in 0x54A588) |  |
| `8009` | `27004030` | `14656` | `1.33` | Bank 1–38 (v=7, geladen in 0x54A588) |  |
| `8010` | `27018686` | `21568` | `1.96` | Bank 1–38 (v=7, geladen in 0x54A588) |  |
| `8011` | `27040254` | `22528` | `2.04` | Bank 1–38 (v=7, geladen in 0x54A588) |  |
| `8012` | `27062782` | `18688` | `1.70` | Bank 1–38 (v=7, geladen in 0x54A588) |  |
| `8013` | `27081470` | `14720` | `1.34` | Bank 1–38 (v=7, geladen in 0x54A588) |  |
| `8014` | `27096190` | `18080` | `1.64` | Bank 1–38 (v=7, geladen in 0x54A588) |  |
| `8015` | `27114270` | `19648` | `1.78` | Bank 1–38 (v=7, geladen in 0x54A588) |  |
| `8016` | `27133918` | `10848` | `0.98` | Bank 1–38 (v=7, geladen in 0x54A588) |  |
| `8017` | `27144766` | `7008` | `0.64` | Bank 1–38 (v=7, geladen in 0x54A588) |  |
| `8018` | `27151774` | `9424` | `0.85` | Bank 1–38 (v=7, geladen in 0x54A588) |  |
| `8019` | `27161198` | `13056` | `1.18` | Bank 1–38 (v=7, geladen in 0x54A588) |  |
| `8020` | `27174254` | `25984` | `2.36` | Bank 1–38 (v=7, geladen in 0x54A588) |  |
| `8021` | `27200238` | `18272` | `1.66` | Bank 1–38 (v=7, geladen in 0x54A588) |  |
| `8022` | `27218510` | `19840` | `1.80` | Bank 1–38 (v=7, geladen in 0x54A588) |  |
| `8023` | `27238350` | `16128` | `1.46` | Bank 1–38 (v=7, geladen in 0x54A588) |  |
| `8024` | `27254478` | `19392` | `1.76` | Bank 1–38 (v=7, geladen in 0x54A588) |  |
| `8025` | `27273870` | `20928` | `1.90` | Bank 1–38 (v=7, geladen in 0x54A588) |  |
| `8026` | `27294798` | `18208` | `1.65` | Bank 1–38 (v=7, geladen in 0x54A588) |  |
| `8027` | `27313006` | `16352` | `1.48` | Bank 1–38 (v=7, geladen in 0x54A588) |  |
| `8028` | `27329358` | `11968` | `1.09` | Bank 1–38 (v=7, geladen in 0x54A588) |  |
| `8029` | `27341326` | `16640` | `1.51` | Bank 1–38 (v=7, geladen in 0x54A588) |  |
| `8030` | `27357966` | `16256` | `1.47` | Bank 1–38 (v=7, geladen in 0x54A588) |  |
| `8031` | `27374222` | `15872` | `1.44` | Bank 1–38 (v=7, geladen in 0x54A588) |  |
| `8032` | `27390094` | `9152` | `0.83` | Bank 1–38 (v=7, geladen in 0x54A588) |  |
| `8033` | `27399246` | `7280` | `0.66` | Bank 1–38 (v=7, geladen in 0x54A588) |  |
| `8034` | `27406526` | `4944` | `0.45` | Bank 1–38 (v=7, geladen in 0x54A588) |  |
| `8035` | `27411470` | `15552` | `1.41` | Bank 1–38 (v=7, geladen in 0x54A588) |  |
| `8036` | `27427022` | `29632` | `2.69` | Bank 1–38 (v=7, geladen in 0x54A588) |  |
| `8037` | `27456654` | `31360` | `2.84` | Bank 1–38 (v=7, geladen in 0x54A588) |  |
| `8038` | `27488014` | `27008` | `2.45` | Bank 1–38 (v=7, geladen in 0x54A588) |  |
| `8039` | `27515022` | `21440` | `1.94` | Bank 39–50 EXTRA (v=7, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `8040` | `27536462` | `21824` | `1.98` | Bank 39–50 EXTRA (v=7, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `8041` | `27558286` | `21248` | `1.93` | Bank 39–50 EXTRA (v=7, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `8042` | `27579534` | `13856` | `1.26` | Bank 39–50 EXTRA (v=7, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `8043` | `27593390` | `20096` | `1.82` | Bank 39–50 EXTRA (v=7, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `8044` | `27613486` | `22400` | `2.03` | Bank 39–50 EXTRA (v=7, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `8045` | `27635886` | `22528` | `2.04` | Bank 39–50 EXTRA (v=7, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `8046` | `27658414` | `20640` | `1.87` | Bank 39–50 EXTRA (v=7, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `8047` | `27679054` | `22240` | `2.02` | Bank 39–50 EXTRA (v=7, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `8048` | `27701294` | `22912` | `2.08` | Bank 39–50 EXTRA (v=7, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `8049` | `27724206` | `23040` | `2.09` | Bank 39–50 EXTRA (v=7, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `8050` | `27747246` | `24576` | `2.23` | Bank 39–50 EXTRA (v=7, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `8075` | `27771822` | `25664` | `2.33` | Bank 75–99 EXTRA (v=7, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `8076` | `27797486` | `16704` | `1.52` | Bank 75–99 EXTRA (v=7, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `8077` | `27814190` | `26688` | `2.42` | Bank 75–99 EXTRA (v=7, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `8078` | `27840878` | `28224` | `2.56` | Bank 75–99 EXTRA (v=7, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `8079` | `27869102` | `25472` | `2.31` | Bank 75–99 EXTRA (v=7, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `8080` | `27894574` | `23744` | `2.15` | Bank 75–99 EXTRA (v=7, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `8081` | `27918318` | `21056` | `1.91` | Bank 75–99 EXTRA (v=7, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `8082` | `27939374` | `17792` | `1.61` | Bank 75–99 EXTRA (v=7, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `8083` | `27957166` | `28352` | `2.57` | Bank 75–99 EXTRA (v=7, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `8084` | `27985518` | `25024` | `2.27` | Bank 75–99 EXTRA (v=7, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `8085` | `28010542` | `32960` | `2.99` | Bank 75–99 EXTRA (v=7, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `8086` | `28043502` | `19520` | `1.77` | Bank 75–99 EXTRA (v=7, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `8087` | `28063022` | `25344` | `2.30` | Bank 75–99 EXTRA (v=7, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `8088` | `28088366` | `24448` | `2.22` | Bank 75–99 EXTRA (v=7, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `8089` | `28112814` | `19584` | `1.78` | Bank 75–99 EXTRA (v=7, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `8090` | `28132398` | `17760` | `1.61` | Bank 75–99 EXTRA (v=7, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `8091` | `28150158` | `23808` | `2.16` | Bank 75–99 EXTRA (v=7, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `8092` | `28173966` | `13440` | `1.22` | Bank 75–99 EXTRA (v=7, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `8093` | `28187406` | `30208` | `2.74` | Bank 75–99 EXTRA (v=7, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `8094` | `28217614` | `13344` | `1.21` | Bank 75–99 EXTRA (v=7, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `8095` | `28230958` | `18304` | `1.66` | Bank 75–99 EXTRA (v=7, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `8096` | `28249262` | `12192` | `1.11` | Bank 75–99 EXTRA (v=7, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `8097` | `28261454` | `32384` | `2.94` | Bank 75–99 EXTRA (v=7, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `8098` | `28293838` | `37952` | `3.44` | Bank 75–99 EXTRA (v=7, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `8099` | `28331790` | `27904` | `2.53` | Bank 75–99 EXTRA (v=7, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `9001` | `28359694` | `16352` | `1.48` | Bank 1–38 (v=8, geladen in 0x54A588) |  |
| `9002` | `28376046` | `16544` | `1.50` | Bank 1–38 (v=8, geladen in 0x54A588) |  |
| `9003` | `28392590` | `14592` | `1.32` | Bank 1–38 (v=8, geladen in 0x54A588) |  |
| `9004` | `28407182` | `17536` | `1.59` | Bank 1–38 (v=8, geladen in 0x54A588) |  |
| `9005` | `28424718` | `18784` | `1.70` | Bank 1–38 (v=8, geladen in 0x54A588) |  |
| `9006` | `28443502` | `25728` | `2.33` | Bank 1–38 (v=8, geladen in 0x54A588) |  |
| `9007` | `28469230` | `24384` | `2.21` | Bank 1–38 (v=8, geladen in 0x54A588) |  |
| `9008` | `28493614` | `13504` | `1.22` | Bank 1–38 (v=8, geladen in 0x54A588) |  |
| `9009` | `28507118` | `15680` | `1.42` | Bank 1–38 (v=8, geladen in 0x54A588) |  |
| `9010` | `28522798` | `23424` | `2.12` | Bank 1–38 (v=8, geladen in 0x54A588) |  |
| `9011` | `28546222` | `20224` | `1.83` | Bank 1–38 (v=8, geladen in 0x54A588) |  |
| `9012` | `28566446` | `20928` | `1.90` | Bank 1–38 (v=8, geladen in 0x54A588) |  |
| `9013` | `28587374` | `21312` | `1.93` | Bank 1–38 (v=8, geladen in 0x54A588) |  |
| `9014` | `28608686` | `18848` | `1.71` | Bank 1–38 (v=8, geladen in 0x54A588) |  |
| `9015` | `28627534` | `27456` | `2.49` | Bank 1–38 (v=8, geladen in 0x54A588) |  |
| `9016` | `28654990` | `10400` | `0.94` | Bank 1–38 (v=8, geladen in 0x54A588) |  |
| `9017` | `28665390` | `11872` | `1.08` | Bank 1–38 (v=8, geladen in 0x54A588) |  |
| `9018` | `28677262` | `13184` | `1.20` | Bank 1–38 (v=8, geladen in 0x54A588) |  |
| `9019` | `28690446` | `15232` | `1.38` | Bank 1–38 (v=8, geladen in 0x54A588) |  |
| `9020` | `28705678` | `23168` | `2.10` | Bank 1–38 (v=8, geladen in 0x54A588) |  |
| `9021` | `28728846` | `17728` | `1.61` | Bank 1–38 (v=8, geladen in 0x54A588) |  |
| `9022` | `28746574` | `19008` | `1.72` | Bank 1–38 (v=8, geladen in 0x54A588) |  |
| `9023` | `28765582` | `19616` | `1.78` | Bank 1–38 (v=8, geladen in 0x54A588) |  |
| `9024` | `28785198` | `21536` | `1.95` | Bank 1–38 (v=8, geladen in 0x54A588) |  |
| `9025` | `28806734` | `22528` | `2.04` | Bank 1–38 (v=8, geladen in 0x54A588) |  |
| `9026` | `28829262` | `16800` | `1.52` | Bank 1–38 (v=8, geladen in 0x54A588) |  |
| `9027` | `28846062` | `23680` | `2.15` | Bank 1–38 (v=8, geladen in 0x54A588) |  |
| `9028` | `28869742` | `15872` | `1.44` | Bank 1–38 (v=8, geladen in 0x54A588) |  |
| `9029` | `28885614` | `15424` | `1.40` | Bank 1–38 (v=8, geladen in 0x54A588) |  |
| `9030` | `28901038` | `20992` | `1.90` | Bank 1–38 (v=8, geladen in 0x54A588) |  |
| `9031` | `28922030` | `22336` | `2.03` | Bank 1–38 (v=8, geladen in 0x54A588) |  |
| `9032` | `28944366` | `11008` | `1.00` | Bank 1–38 (v=8, geladen in 0x54A588) |  |
| `9033` | `28955374` | `14016` | `1.27` | Bank 1–38 (v=8, geladen in 0x54A588) |  |
| `9034` | `28969390` | `4880` | `0.44` | Bank 1–38 (v=8, geladen in 0x54A588) |  |
| `9035` | `28974270` | `17984` | `1.63` | Bank 1–38 (v=8, geladen in 0x54A588) |  |
| `9036` | `28992254` | `30592` | `2.77` | Bank 1–38 (v=8, geladen in 0x54A588) |  |
| `9037` | `29022846` | `30272` | `2.75` | Bank 1–38 (v=8, geladen in 0x54A588) |  |
| `9038` | `29053118` | `35520` | `3.22` | Bank 1–38 (v=8, geladen in 0x54A588) |  |
| `9039` | `29088638` | `24576` | `2.23` | Bank 39–50 EXTRA (v=8, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `9040` | `29113214` | `26112` | `2.37` | Bank 39–50 EXTRA (v=8, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `9041` | `29139326` | `24768` | `2.25` | Bank 39–50 EXTRA (v=8, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `9042` | `29164094` | `18752` | `1.70` | Bank 39–50 EXTRA (v=8, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `9043` | `29182846` | `22592` | `2.05` | Bank 39–50 EXTRA (v=8, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `9044` | `29205438` | `25088` | `2.28` | Bank 39–50 EXTRA (v=8, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `9045` | `29230526` | `25600` | `2.32` | Bank 39–50 EXTRA (v=8, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `9046` | `29256126` | `21792` | `1.98` | Bank 39–50 EXTRA (v=8, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `9047` | `29277918` | `26432` | `2.40` | Bank 39–50 EXTRA (v=8, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `9048` | `29304350` | `27840` | `2.53` | Bank 39–50 EXTRA (v=8, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `9049` | `29332190` | `28864` | `2.62` | Bank 39–50 EXTRA (v=8, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `9050` | `29361054` | `18046` | `1.64` | Bank 39–50 EXTRA (v=8, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `9075` | `29379100` | `21376` | `1.94` | Bank 75–99 EXTRA (v=8, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `9076` | `29400476` | `35776` | `3.24` | Bank 75–99 EXTRA (v=8, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `9077` | `29436252` | `43264` | `3.92` | Bank 75–99 EXTRA (v=8, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `9078` | `29479516` | `36800` | `3.34` | Bank 75–99 EXTRA (v=8, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `9079` | `29516316` | `35136` | `3.19` | Bank 75–99 EXTRA (v=8, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `9080` | `29551452` | `40576` | `3.68` | Bank 75–99 EXTRA (v=8, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `9081` | `29592028` | `26368` | `2.39` | Bank 75–99 EXTRA (v=8, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `9082` | `29618396` | `28352` | `2.57` | Bank 75–99 EXTRA (v=8, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `9083` | `29646748` | `27072` | `2.46` | Bank 75–99 EXTRA (v=8, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `9084` | `29673820` | `32896` | `2.98` | Bank 75–99 EXTRA (v=8, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `9085` | `29706716` | `23680` | `2.15` | Bank 75–99 EXTRA (v=8, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `9086` | `29730396` | `18304` | `1.66` | Bank 75–99 EXTRA (v=8, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `9087` | `29748700` | `33152` | `3.01` | Bank 75–99 EXTRA (v=8, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `9088` | `29781852` | `24384` | `2.21` | Bank 75–99 EXTRA (v=8, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `9089` | `29806236` | `33408` | `3.03` | Bank 75–99 EXTRA (v=8, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `9090` | `29839644` | `27456` | `2.49` | Bank 75–99 EXTRA (v=8, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `9091` | `29867100` | `30144` | `2.73` | Bank 75–99 EXTRA (v=8, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `9092` | `29897244` | `29248` | `2.65` | Bank 75–99 EXTRA (v=8, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `9093` | `29926492` | `19648` | `1.78` | Bank 75–99 EXTRA (v=8, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `9094` | `29946140` | `13472` | `1.22` | Bank 75–99 EXTRA (v=8, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `9095` | `29959612` | `19712` | `1.79` | Bank 75–99 EXTRA (v=8, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `9096` | `29979324` | `10272` | `0.93` | Bank 75–99 EXTRA (v=8, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `9097` | `29989596` | `35008` | `3.18` | Bank 75–99 EXTRA (v=8, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `9098` | `30024604` | `58496` | `5.31` | Bank 75–99 EXTRA (v=8, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `9099` | `30083100` | `39744` | `3.60` | Bank 75–99 EXTRA (v=8, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `10001` | `30122844` | `15360` | `1.39` | Bank 1–38 (v=9, geladen in 0x54A588) |  |
| `10002` | `30138204` | `12864` | `1.17` | Bank 1–38 (v=9, geladen in 0x54A588) |  |
| `10003` | `30151068` | `12512` | `1.13` | Bank 1–38 (v=9, geladen in 0x54A588) |  |
| `10004` | `30163580` | `16160` | `1.47` | Bank 1–38 (v=9, geladen in 0x54A588) |  |
| `10005` | `30179740` | `15520` | `1.41` | Bank 1–38 (v=9, geladen in 0x54A588) |  |
| `10006` | `30195260` | `21248` | `1.93` | Bank 1–38 (v=9, geladen in 0x54A588) |  |
| `10007` | `30216508` | `18496` | `1.68` | Bank 1–38 (v=9, geladen in 0x54A588) |  |
| `10008` | `30235004` | `13120` | `1.19` | Bank 1–38 (v=9, geladen in 0x54A588) |  |
| `10009` | `30248124` | `12928` | `1.17` | Bank 1–38 (v=9, geladen in 0x54A588) |  |
| `10010` | `30261052` | `21952` | `1.99` | Bank 1–38 (v=9, geladen in 0x54A588) |  |
| `10011` | `30283004` | `21376` | `1.94` | Bank 1–38 (v=9, geladen in 0x54A588) |  |
| `10012` | `30304380` | `16576` | `1.50` | Bank 1–38 (v=9, geladen in 0x54A588) |  |
| `10013` | `30320956` | `19328` | `1.75` | Bank 1–38 (v=9, geladen in 0x54A588) |  |
| `10014` | `30340284` | `17280` | `1.57` | Bank 1–38 (v=9, geladen in 0x54A588) |  |
| `10015` | `30357564` | `24320` | `2.21` | Bank 1–38 (v=9, geladen in 0x54A588) |  |
| `10016` | `30381884` | `10976` | `1.00` | Bank 1–38 (v=9, geladen in 0x54A588) |  |
| `10017` | `30392860` | `10976` | `1.00` | Bank 1–38 (v=9, geladen in 0x54A588) |  |
| `10018` | `30403836` | `12000` | `1.09` | Bank 1–38 (v=9, geladen in 0x54A588) |  |
| `10019` | `30415836` | `12000` | `1.09` | Bank 1–38 (v=9, geladen in 0x54A588) |  |
| `10020` | `30427836` | `22336` | `2.03` | Bank 1–38 (v=9, geladen in 0x54A588) |  |
| `10021` | `30450172` | `17152` | `1.56` | Bank 1–38 (v=9, geladen in 0x54A588) |  |
| `10022` | `30467324` | `17152` | `1.56` | Bank 1–38 (v=9, geladen in 0x54A588) |  |
| `10023` | `30484476` | `15040` | `1.36` | Bank 1–38 (v=9, geladen in 0x54A588) |  |
| `10024` | `30499516` | `20800` | `1.89` | Bank 1–38 (v=9, geladen in 0x54A588) |  |
| `10025` | `30520316` | `17088` | `1.55` | Bank 1–38 (v=9, geladen in 0x54A588) |  |
| `10026` | `30537404` | `20096` | `1.82` | Bank 1–38 (v=9, geladen in 0x54A588) |  |
| `10027` | `30557500` | `19584` | `1.78` | Bank 1–38 (v=9, geladen in 0x54A588) |  |
| `10028` | `30577084` | `20224` | `1.83` | Bank 1–38 (v=9, geladen in 0x54A588) |  |
| `10029` | `30597308` | `13408` | `1.22` | Bank 1–38 (v=9, geladen in 0x54A588) |  |
| `10030` | `30610716` | `18240` | `1.65` | Bank 1–38 (v=9, geladen in 0x54A588) |  |
| `10031` | `30628956` | `17472` | `1.58` | Bank 1–38 (v=9, geladen in 0x54A588) |  |
| `10032` | `30646428` | `8256` | `0.75` | Bank 1–38 (v=9, geladen in 0x54A588) |  |
| `10033` | `30654684` | `9120` | `0.83` | Bank 1–38 (v=9, geladen in 0x54A588) |  |
| `10034` | `30663804` | `4304` | `0.39` | Bank 1–38 (v=9, geladen in 0x54A588) |  |
| `10035` | `30668108` | `16544` | `1.50` | Bank 1–38 (v=9, geladen in 0x54A588) |  |
| `10036` | `30684652` | `28416` | `2.58` | Bank 1–38 (v=9, geladen in 0x54A588) |  |
| `10037` | `30713068` | `32320` | `2.93` | Bank 1–38 (v=9, geladen in 0x54A588) |  |
| `10038` | `30745388` | `25152` | `2.28` | Bank 1–38 (v=9, geladen in 0x54A588) |  |
| `10039` | `30770540` | `22208` | `2.01` | Bank 39–50 EXTRA (v=9, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `10040` | `30792748` | `19328` | `1.75` | Bank 39–50 EXTRA (v=9, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `10041` | `30812076` | `21760` | `1.97` | Bank 39–50 EXTRA (v=9, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `10042` | `30833836` | `15648` | `1.42` | Bank 39–50 EXTRA (v=9, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `10043` | `30849484` | `15200` | `1.38` | Bank 39–50 EXTRA (v=9, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `10044` | `30864684` | `20480` | `1.86` | Bank 39–50 EXTRA (v=9, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `10045` | `30885164` | `20992` | `1.90` | Bank 39–50 EXTRA (v=9, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `10046` | `30906156` | `18880` | `1.71` | Bank 39–50 EXTRA (v=9, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `10047` | `30925036` | `23616` | `2.14` | Bank 39–50 EXTRA (v=9, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `10048` | `30948652` | `23488` | `2.13` | Bank 39–50 EXTRA (v=9, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `10049` | `30972140` | `20670` | `1.87` | Bank 39–50 EXTRA (v=9, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `10050` | `30992810` | `15936` | `1.45` | Bank 39–50 EXTRA (v=9, in SND.DAT, nicht in 0x43C6A4 geladen) |  |
| `10075` | `31008746` | `24320` | `2.21` | Bank 75–99 EXTRA (v=9, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `10076` | `31033066` | `31808` | `2.89` | Bank 75–99 EXTRA (v=9, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `10077` | `31064874` | `41728` | `3.78` | Bank 75–99 EXTRA (v=9, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `10078` | `31106602` | `38976` | `3.54` | Bank 75–99 EXTRA (v=9, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `10079` | `31145578` | `27584` | `2.50` | Bank 75–99 EXTRA (v=9, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `10080` | `31173162` | `26688` | `2.42` | Bank 75–99 EXTRA (v=9, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `10081` | `31199850` | `22336` | `2.03` | Bank 75–99 EXTRA (v=9, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `10082` | `31222186` | `25664` | `2.33` | Bank 75–99 EXTRA (v=9, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `10083` | `31247850` | `25088` | `2.28` | Bank 75–99 EXTRA (v=9, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `10084` | `31272938` | `21184` | `1.92` | Bank 75–99 EXTRA (v=9, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `10085` | `31294122` | `27136` | `2.46` | Bank 75–99 EXTRA (v=9, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `10086` | `31321258` | `15168` | `1.38` | Bank 75–99 EXTRA (v=9, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `10087` | `31336426` | `27008` | `2.45` | Bank 75–99 EXTRA (v=9, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `10088` | `31363434` | `19648` | `1.78` | Bank 75–99 EXTRA (v=9, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `10089` | `31383082` | `22592` | `2.05` | Bank 75–99 EXTRA (v=9, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `10090` | `31405674` | `29376` | `2.66` | Bank 75–99 EXTRA (v=9, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `10091` | `31435050` | `31808` | `2.89` | Bank 75–99 EXTRA (v=9, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `10092` | `31466858` | `22528` | `2.04` | Bank 75–99 EXTRA (v=9, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `10093` | `31489386` | `19008` | `1.72` | Bank 75–99 EXTRA (v=9, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `10094` | `31508394` | `12032` | `1.09` | Bank 75–99 EXTRA (v=9, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `10095` | `31520426` | `14976` | `1.36` | Bank 75–99 EXTRA (v=9, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `10096` | `31535402` | `10112` | `0.92` | Bank 75–99 EXTRA (v=9, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `10097` | `31545514` | `31936` | `2.90` | Bank 75–99 EXTRA (v=9, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `10098` | `31577450` | `51070` | `4.63` | Bank 75–99 EXTRA (v=9, in SND.DAT, nicht in 0x43CA41 geladen) |  |
| `10099` | `31628520` | `36480` | `3.31` | Bank 75–99 EXTRA (v=9, in SND.DAT, nicht in 0x43CA41 geladen) |  |
