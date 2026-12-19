# Demonworld 1 (`dw1.exe` v1.31) — Phase 1: Sound-Engine Full-REA

- **Target:** `dw1.exe` (32-Bit x86 PE, ImageBase `0x00400000`, `.text` `0x00401000..0x004E8A3C`, File-Offset `0x400`), sowie `hex_lib\SND.KEY`/`SND.DAT`, `ISO_LIB\SND.KEY`/`SND.DAT` und `kam_lib\KA_SND.KEY`/`KA_SND.DAT`.
- **Zugehöriger Katalog:** [SOUND_CATALOG.md](../SOUND_CATALOG.md) (alle 1.365 Sound-IDs aus `hex_lib\SND.KEY`).

---

## 1. Audio-Backend (`WINMM.dll`, kein DirectSound)

- Weder `dw1.exe`, `Isog.exe` noch `Kampagne.exe` importieren oder laden `dsound.dll`.
- Alle Soundeffekte und `.ADP`-Streams laufen über einen eigenen **20-Kanal-16-Bit-Stereo-Software-Mixer** auf **`WINMM.dll` (`waveOut*`)**.
- Relevante IAT-Einträge in `dw1.exe`:
  - `0x0060885C`: `waveOutWrite`
  - `0x00608860`: `waveOutPrepareHeader`
  - `0x00608864`: `waveOutOpen`
  - `0x00608868`: `waveOutClose`
  - `0x0060886C`: `waveOutReset`
  - `0x00608888`: `timeGetTime`
- **Ausgabeformat (`audio_init @ 0x004BF84A`):**
  - `WAVEFORMATEX`: `wFormatTag = 1 (WAVE_FORMAT_PCM)`, `nChannels = 2 (Stereo)`, `nSamplesPerSec ∈ {44100, 22050, 11025, 8000}`, `wBitsPerSample = 16`, `nBlockAlign = 4`, `nAvgBytesPerSec = sample_rate * 4`.
  - **Ringbuffer:** 8 `WAVEHDR`-Blöcke ab `0x006056E0` (Stride `0x20` B), max. `0x800` (2.048 Stereo-Frames = 8.192 B/Buffer; 32-Bit-Akkumulator `0x004FE358` fasst `0x1000` DWORDs).
  - **Callback (`0x004BF6C6`, `CALLBACK_FUNCTION`):** `WOM_OPEN` setzt `THREAD_PRIORITY_TIME_CRITICAL`, `WOM_DONE` ruft `mixer_mix_buffer(whdr->lpData)` (`0x004C012C`), `waveOutPrepareHeader` & `waveOutWrite`.

---

## 2. Low-Level-Mixer & Kanal-Tabelle (`0x004BF84A..0x004C04B5`)

### Funktionskarte (alle `__cdecl`)
| VA | Name | Signatur & Rolle |
|---|---|---|
| `0x004BF84A` | `audio_init` | `int audio_init(int sample_rate, int frames_per_buf)` — alloziert 8 Buffer, öffnet `waveOutOpen`, setzt `g_audio_state (0x4FCDE8) = 1`. |
| `0x004BF9B0` | `audio_close` | `int audio_close(void)` — schließt `hWaveOut (0x6058F4)`, gibt 8 Buffer frei. |
| `0x004BFA38` | `audio_start` | `int audio_start(void)` — mischt & schreibt 8 initiale Buffer, setzt `g_audio_state = 2`. |
| `0x004BFB00` | `channel_stop` | `int channel_stop(int ch)` — `ch < 0`: `waveOutReset`; `0 <= ch < 20`: leert Kanal `ch`. |
| `0x004BFB84` | `channel_get_remaining` | `uint32_t channel_get_remaining(int ch)` — liefert `ch_rem_bytes[ch]`. |
| `0x004BFBB9` | `channel_get_loop_flag` | `int channel_get_loop_flag(int ch)` — 0 Aufrufer in `dw1.exe`. |
| `0x004BFBEE` | `channel_set_volume` | `int channel_set_volume(int ch, int vol_l, int vol_r)` — setzt L/R-Gain (`0..256`). |
| `0x004BFC31` | `channel_play` | `int channel_play(int ch, void *data, uint32_t len, int vol_l, int vol_r, int loop, int dbl)` — `ch == -1`: Kanal mit kleinstem `ch_rem_bytes`. |
| `0x004BFD11` | `channel_queue_next` | `int channel_queue_next(int ch, void *data, uint32_t len)` — setzt `loop_flag = 2`. |
| `0x004C012C` | `mixer_mix_buffer` | Mischt alle 20 Kanäle in `int32_t accum[4096]` (`0x4FE358`), clippt auf `[-0x800000, +0x7FFFFF]`, schreibt `int16_t` Stereo. |
| `0x004C0266` | `mixer_decode_channel` | Decodiert 1 Kanal (Ikarion-4-Bit-IMA-ADPCM, High-Nibble zuerst, 1× oder 2× Sample-Doubling). |

### 20-Kanal-SoA-Layout (`0x004FE038..0x004FE308`, jeweils `uint32_t[20]`)
| Basis-VA | Feld | Bedeutung |
|---|---|---|
| `0x004FE038` | `ch_loop_len[20]` | Loop-/Startlänge in ADPCM-Bytes |
| `0x004FE088` | `ch_adpcm_step[20]` | IMA-ADPCM Step-Index (`0..88`) |
| `0x004FE0D8` | `ch_adpcm_pred[20]` | IMA-ADPCM Predictor (`int32_t`, kein Per-Sample-Clamping) |
| `0x004FE128` | `ch_cur_ptr[20]` | Aktueller Lesezeiger |
| `0x004FE178` | `ch_loop_ptr[20]` | Start-/Loop-Zeiger |
| `0x004FE1C8` | `ch_double_mode[20]` | `0` = natives 1×-Tempo, `!= 0` = 2× Sample-Doubling |
| `0x004FE218` | `ch_rem_bytes[20]` | Verbleibende Bytes (`0` = frei) |
| `0x004FE268` | `ch_vol_left[20]` | Linke Lautstärke (`0..256`) |
| `0x004FE2B8` | `ch_vol_right[20]` | Rechte Lautstärke (`0..256`) |
| `0x004FE308` | `ch_loop_flag[20]` | `0` = One-Shot, `1` = Loop, `2` = Queue |

### Tatsächliche Kanalbelegung in `dw1.exe`
- **Kanäle `0..3` (4 Stimmen):** Sämtliche Gameplay-/Zauber-/Einheiten-/UI-SFX über `play_sound_spatial` (`0x0047E083`).
- **Kanäle `4..7`:** Permanente Ambient-Loops (`4`=Wind `248`, `5`=Wasser `256`, `6`=Wald `246`, `7`=Feuer `511` / Truppe `242`).
- **Kanal `10` (`0x0A`):** `.ADP`-Musikstreaming (`vol=80`, `loop=1`).
- **Kanäle `8, 9, 11..19`:** Komplett ungenutzt.

### Ikarion-4-Bit-IMA-ADPCM-Tabellen
- `0x004FCF94`: `int32_t ima_index_table[16]` = `{-1, -1, -1, -1, 2, 4, 6, 8, -1, -1, -1, -1, 2, 4, 6, 8}`
- `0x004FCFD4`: `int32_t ima_step_mul_table[8][128]` = `floor(step[i] * nib / 4)` (ohne `+0.5`-Term; High-Nibble zuerst).

---

## 3. Loader, High-Level-Playback & Archivvergleich

- **`load_sound_by_id @ 0x0047DBDA`:** `void *__cdecl (int16_t sound_id, uint32_t *out_size)` — liest `{int32_t offset; int32_t size;}` aus `SND.KEY` (`0x4FA124`) und lädt aus `SND.DAT` (`0x4FA120`) in `HeapAlloc`.
- **`load_ambient_slot @ 0x004BA7C6`:** `void __cdecl (int slot, int sound_id)` — Script-Override für Ambient-Slots `0..4` (`0x54A560`).
- **`play_sound_spatial @ 0x0047E083` (83 Aufrufer):** `void __cdecl (int ch, void *data, uint32_t size, int vol_l, int vol_r, int loop, int hex_x, int hex_y)` — Kameramitte aus `0x4F97E0/0x4F97EC/0x4F97E4/0x4F97F0`; Realtime-Update-Schleife @ `0x0049B5C2..0x0049BA98`.
- **Archive:**
  - `hex_lib\SND.KEY` (80.800 B, 10.100 Slots): `1.365` aktive IDs (`10..10099`).
  - `ISO_LIB\SND.KEY` (80.000 B, 10.000 Slots): `467` aktive IDs (`10..614`, exakt identische ID-Menge wie `hex_lib < 1000`).
  - `kam_lib\KA_SND.KEY` (80.000 B, 10.000 Slots): `210` aktive IDs (`1..8125`, bis `3,6 MB`).

---

## 4. Gefundene & behobene Original-Bugs (aktiv in `dw1_proxy/audio_engine.c`)

1. **Nicht-atomarer Spinlock @ `0x00502358`** → ersetzt durch `CRITICAL_SECTION`.
2. **Copy-Paste-Loader-Bug @ `0x0043C12E`** (prüfte Unit-Sound-Slot `7` statt `6` vor Laden von Slot `6`) → 1-Byte-Fix `0xF4 → 0xF0`.
3. **Verwaschenes/buggy Spatial-Panning @ `0x0047E083` & `0x0049B5C2`** + **OOB-Write @ `0x0047E0B7`** auf `0x5FA700` → ersetzt durch Per-Voice Constant-Power-Stereo-Panning.
4. **4-Stimmen-Gameplay-Flaschenhals** → erweitert auf 64 Stimmen (Pool `16..63` für One-Shot-SFX) + `sounds\<ID>.wav`-Override-System (nativ 44,1 kHz 16-Bit Stereo).
