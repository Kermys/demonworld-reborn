# Demonworld 1 (v1.31) — Full-REA 06: DirectDraw-16-Bit-Renderer, Sprites, Hex-Map, Kamera & UI/Input

> **Ziel-Binary:** `dw1.exe` (PE32 i386, ImageBase `0x00400000`, `.text` VMA `0x00401000`, File-Offset `0x00000400`)  
> **Abgedeckte Kernbereiche:**
> - **DirectDraw-Wrapper & Surface-Management (`0x004C78A0..0x004CA86F`):** Enumeration, Modusprüfung, Surface-Erzeugung (8-Bit & 16-Bit HiColor), Lock/Unlock, Flip/Blt, Palette & Systemfarben, Koordinatenskalierung, Fehlerdialog
> - **Display-Initialisierung, Frame-Präsentation & Timing (`0x00490500..0x00490F16`, `0x00492FA0..0x004932B0`, `0x0049A366..0x0049ADF0`, `0x0049C129`, `0x0049D3AD`):** Fenstererzeugung, 7 Win32-Timer, `RDTSC`-Kalibrierung, RGB555/565/BGR-Maskenerkennung
> - **Sprite-Archive, Memory-Mapping, Cache & Blitter (`0x00442200..0x00443D1A`, `0x00439930..0x00439A80`, `0x0047DCE0..0x0047E082`, `0x004C04E0..0x004C7669`):** `DW_COLDEEP`, `GRF16K.KEY`/`GRF16D.DAT`/`ADD16.KEY`/`ADD16.DAT`, custom 16-Bit-Tag-RLE (kein Standard-PackBits), 5-stufiges Alpha-Blending, Graustufen, 50%-Schatten & MMX-Fastpath
> - **Hex-Map- & Einheiten-Renderer (`0x004269F5..0x0042D5FD` [16-Bit], `0x0042D7EA..0x0042DFB0` [Minimap/FOW], Twin in `0x0046Cxxx..0x00474xxx` [8-Bit]):** `56×46`-Raster, Paritäts-Versatz, Layer-Reihenfolge, Schneesturm-Overlay
> - **Window-Procedure (`WndProc @ 0x00484FC5`), Input & `WM_COMMAND` (`0x0048942E`):** Maus-/Tastatur-/Wheel-Routing, Menü-/Kommando-IDs, Debug-Hotkeys, GDI-Fonts
>
> **Stil & Namenskonvention:** Einheitlich mit `02a_melee_combat.md` bis `05_ai_pathfinding.md`.  
> **Wichtige Vorab-Feststellung:** `dw1.exe` nutzt **keine** Standard-Apple-PackBits-Kompression, sondern ein eigenes **16-Bit-Befehlswort-RLE** mit eingebetteter RGB555-Palette (Max. 224 Farben, Indizes `0x00..0x1F` reserviert für Transparenz/50%-Schatten). Die globale Variable `0x004F9764` ist **kein** separates Wetter-Enum für Regen/Nebel/Nacht, sondern ein **32-Bit-Status-Bitfeld** (Bit 0 = Schneesturm, Bits 4..19 = Rundenzähler, Bits 20/23/24/26 = Zug-/KI-Steuerflags). Außerdem enthält das Binary noch ungenutzte DOS/DPMI-Fragmente (`int 10h` VESA `0x4F07`, `int 31h` @ `0x004C1761..0x004C17FF`).

---

## 0. Bekannte Anker (bereits behoben / bekannt — nicht als neue Bugs geführt)

Die folgenden Stellen sind bereits aus den bestehenden Patches und Vorarbeiten bekannt und werden hier nur zur Einordnung vermerkt:

| Bereich | VA / Global | Status / Hinweis |
|---|---|---|
| Win11 Display-Mode-Fix | `0x004C93F7` (`EnumDisplaySettingsA`) | Bereits auf `B8 01 00 00 00 C3` (`mov eax, 1; ret`) gepatcht |
| 96-DPI-Font-Fix | `0x0042E040`, `0x0042E096`, `0x004905FA`, `0x0049A763` | 4× `GetDeviceCaps(LOGPIXELSY)` auf `mov eax, 0x60` (`96 DPI`) + `nop`-Sled gepatcht |
| WASD-Kamera-Scrolling | `0x004836CE` | `WM_KEYDOWN` Switch-Tabelle |
| QoL-Keydown-Hook (`F5`/`F9`/`Tab`) | `0x00482B5D` | Eingehängt vor der originalen Tastaturverarbeitung (`8B 45 10 89 45 B8 E9 EE`) |
| Klick-Absturz bei Animationen | `0x00483ADD` (`WM_RBUTTONDOWN`) & `0x00483EEF` (`WM_LBUTTONDOWN`) | Überspringt bzw. blockiert Klicks bei aktiven Animations-Bits (`0x004F9760 & 0x17B`) |
| Kamera- & Viewport-Globals | `0x004F97E0` (`int16_t view_x`), `0x004F97E4` (`int16_t view_y`), `0x004F97EC` (`int32_t screen_w`), `0x004F97F0` (`int32_t screen_h`) | Ergänzt durch `0x004F97F4` (`int32_t g_bpp`, `8` oder `16`) |
| `GRF16K.KEY` → `GRF16D.DAT` | 65.536 × 8 B `[int32_t offset, int32_t size]` | Grundlagen bekannt; exaktes Sprite-Binärformat & Cache in Abschnitt 2 |

---

## 1. DirectDraw-Initialisierung, Surface-Management & Timing

### 1.1 Funktionskarte: DirectDraw-Wrapper (`0x004C78A0..0x004CA86F`)

| VA-Bereich | Rekonstruierter Name | Rolle / Besonderheiten |
|---|---|---|
| `0x004C78A0..0x004C7AF9` | `dd_check_mode_exists(w, h, bpp)` | Enumeriert Modi via `DirectDrawCreate` + `EnumDisplayModes` (`[vtable+0x20]`); bei Fehlschlag mit gewählter GUID wird `g_dd_guid @ 0x00546A44` auf `NULL` gesetzt und erneut getestet |
| `0x004C7AFA..0x004C7BC4` | `dd_enum_modes_cb` | Callback für `EnumDisplayModes`, speichert `(w, h, bpp)`-Tupel (6 B) in dynamischer Liste |
| `0x004C7BC7..0x004C7C96` | `dd_create_offscreen_surf(w, h, &hr)` | Gibt evtl. vorhandene Offscreen-Surface (`0x0060636C`) in `while (Release() != 0);`-Schleife frei und legt neue Plain-Surface an (`DDSCAPS_OFFSCREENPLAIN = 0x40`, VRAM `0x840` bzw. SysMem `0x2840`) |
| `0x004C7C97..0x004C7D38` | `dd_init_mode(...)` | Wrapper um `dd_check_mode_exists` + `dd_init_surfaces` |
| `0x004C7D39..0x004C87AB` | `dd_init_surfaces(...)` | **Kern-Initialisierung:** Fensterstil anpassen, `DirectDrawCreate`, `SetCooperativeLevel`, `SetDisplayMode`, VRAM-Prüfung, 3-stufiger `CreateSurface`-Fallback, Clipper (Windowed), Pitch-Test Primary vs. Backbuffer |
| `0x004C87AC..0x004C8B77` | `dd_set_palette(pal, hwnd, bFlag)` | Nur für `g_bpp <= 8`; baut `PALETTEENTRY[256]`, ruft `dd_toggle_sys_palette(1)` (Vollbild) / `CreatePalette` / `SetPalette` auf (**Bugs `[UI16]`, `[UI17]`**) |
| `0x004C8B78..0x004C8D49` | `dd_lock_backbuffer(&ptr, &pitch, &hr)` | Sperrt Backbuffer (`0x00605954`) bzw. Primary (`0x00606D74`), wenn `0x00605950 != 0`; `Restore()` + Retry bei `DDERR_SURFACELOST` (`0x887601C2`) |
| `0x004C8D4A..0x004C8DCE` | `dd_unlock_backbuffer(&hr)` | Entsperrt aktive Zielsurface |
| `0x004C8DCF..0x004C8EBC` | `dd_lock_primary(&ptr, &pitch, &hr)` | Sperrt Primary Surface (`0x00606D74`) mit `Restore()` + Retry |
| `0x004C8EBD..0x004C8EFE` | `dd_unlock_primary(&hr)` | Entsperrt Primary Surface |
| `0x004C8EFF..0x004C9003` | `dd_lock_offscreen(&ptr, &pitch, &hr)` | Sperrt Offscreen-Surface (`0x0060636C`) — **KRITISCHER BUG `[UI2]`**: ruft bei `DDERR_SURFACELOST` `Restore()` auf *Primary* statt *Offscreen*! |
| `0x004C9004..0x004C905C` | `dd_unlock_offscreen(&hr)` | Entsperrt Offscreen-Surface |
| `0x004C905D..0x004C92A5` | `dd_flip_or_blt(hwnd, &hr)` | Vollbild: `Flip(NULL, DDFLIP_WAIT)`; Windowed: `Blt` inkl. Skalierungsfaktor-Berechnung `g_scale_x @ 0x00606DC0` / `g_scale_y @ 0x00606DB8` (**Bug `[UI12]`**) |
| `0x004C92A6..0x004C93F6` | `dd_shutdown(release_dd)` | `RestoreDisplayMode` (`[vtable+0x4C]`) + Release aller Surfaces, Clipper, Palette und optional `IDirectDraw` |
| `0x004C93F7..0x004C946F` | `dd_enum_display_settings` | *(Bekannter Win11-Anchor: `mov eax, 1; ret`)* |
| `0x004C9470..0x004C95AD` | `dd_scale_coords_inv(&x, &y)` | Windowed-Mauskoordinaten ÷ `(g_scale_x, g_scale_y)` |
| `0x004C95AE..0x004C96EB` | `dd_scale_coords_fwd(&x, &y)` | Vorwärtsskalierung × `(g_scale_x, g_scale_y)` |
| `0x004C96EC..0x004C97D2` | `dd_blt_offscreen_to_primary()` | `BltFast` von Offscreen → Primary; Busy-Loop auf `DDERR_WASSTILLDRAWING` (`0x8876021C`, **Bug `[UI12]`**) |
| `0x004C97D3..0x004C9975` | `dd_toggle_sys_palette(enable)` | Speichert/lädt 19 Windows-Systemfarben hartcodiert in `c:\dw.pal` (`0x00546BB8`) und ruft `SetSystemPaletteUse(SYSPAL_NOSTATIC)` auf (**Bug `[UI13]`**) |
| `0x004C9976..0x004C9BD8` | `dd_enum_drivers_cb` | `DirectDrawEnumerateA`-Callback; speichert GUID, Beschreibung, Name & Caps in `0x00546A50[5]` ohne Bounds-Check (**Bug `[UI7]`**) |
| `0x004C9C3C..0x004C9DD9` | `dd_enum_drivers(max, out, w, h, bpp)` | Nullt 5 Slots (`0x00546A50..0x00546A60`), ruft `DirectDrawEnumerateA`, kopiert Treiberdaten |
| `0x004C9DDA..0x004C9E1D` | `dd_init_with_guid(...)` | Setzt `g_dd_guid` und delegiert an `dd_init_surfaces` |
| `0x004C9E20..0x004CA86F` | `dd_error_box(hr, msg, title)` | Riesen-`switch(hr)` auf `DDERR_*` (`0x00546C4D..0x005472B0`), formatiert `"DDRAW-Fehler"`-Dialog |

### 1.2 Relevante DirectDraw- & Renderer-Globals

| VA | Typ | Name / Bedeutung |
|---|---|---|
| `0x00605934` | `IDirectDraw*` | Haupt-DirectDraw-Objekt |
| `0x00606D74` | `IDirectDrawSurface*` | **Primary Surface** |
| `0x00605954` | `IDirectDrawSurface*` | **Backbuffer Surface** (bei Single-Surface-Fallback identisch mit Primary!) |
| `0x0060636C` | `IDirectDrawSurface*` | **Offscreen Plain Surface** (nur wenn `0x00606D7C != 0`) |
| `0x00605948` | `IDirectDrawPalette*` | 8-Bit-Palette |
| `0x00605940` | `IDirectDrawClipper*` | Windowed-Mode-Clipper |
| `0x00605930` | `int32_t` | `g_dd_fullscreen` (`1` = Exklusiv-Vollbild, `0` = Fenster) |
| `0x00605950` | `int32_t` | `g_dd_single_surface` (`1` = kein Flipping, direktes Primary-Lock-Fallback) |
| `0x00606368` | `int32_t` | `g_dd_use_sysmem` (`1` = Erzwinge `DDSCAPS_SYSTEMMEMORY = 0x2000`) |
| `0x00606D7C` | `int32_t` | `g_dd_has_offscreen` |
| `0x00606364` | `int16_t` | Aktueller `lPitch` der zuletzt gelockten Surface (abgeschnitten auf 16 Bit!) |
| `0x00546A44` | `GUID*` | Ausgewählte Display-Adapter-GUID (`NULL` = primäres Gerät) |
| `0x0050241C` | `uint32_t` | **`g_gfx_flags`**: Bits `0..1` = Pixelformat (`0` = RGB555, `1` = RGB565, `3` = BGR565); Bit `2` (`0x04`) = MMX **deaktiviert**; Bit `3` (`0x08`) = 16-Bit-HiColor aktiv |
| `0x00516931 / 35 / 39` | `uint32_t` | `g_rmask`, `g_gmask`, `g_bmask` aus `DDPIXELFORMAT` |
| `0x0051693D / 41 / 45` | `uint32_t` | `g_rgb_shift_magic` (`0x0421` für 555, **`0x0861` statt `0x0821` für 565 — Bug `[UI3]`!**), `×2`, `×3` |
| `0x00516921 / 25 / 29 / 2D` | `uint32_t` | Gepackte 2×16-Bit-SWAR-Masken für 1/2, 1/4, 1/8, 1/16 Alpha/Abdunkelung |

### 1.3 Initialisierungsablauf & 3-stufiger Surface-Fallback (`0x004C7D39`)

```c
int dd_init_surfaces(HWND hwnd, int w, int h, int bpp, int fullscreen,
                     int stretched, int force_offscreen, int use_sysmem, HRESULT *out_hr)
{
    g_dd_use_sysmem = use_sysmem;
    if (fullscreen) {
        SetWindowLongA(hwnd, GWL_STYLE, WS_POPUP);
        if (!g_dd) DirectDrawCreate(g_dd_guid, &g_dd, NULL);
        *out_hr = g_dd->SetCooperativeLevel(hwnd, DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN); // 0x11
        // BUG [UI6] @ 0x004C7F5C: *out_hr wird hier NICHT ausgewertet!
        *out_hr = g_dd->SetDisplayMode(w, h, bpp);
        if (*out_hr != DD_OK) { dd_error_box(*out_hr, "Modus nicht aktivierbar.", 0); return 0; }

        // VRAM-Check via GetCaps:
        int can_flip = ((bpp / 8) * w * h <= ddcaps.dwVidMemTotal);
        uint32_t mem_flag = use_sysmem ? 0x2000 : 0x0000;

        // Versuch 1: Primary + Backbuffer in VRAM (0x4218 | mem_flag)
        // Versuch 2: Primary + Backbuffer (0x0218 | mem_flag)
        // Versuch 3: Nur Primary ohne Flipping (dwFlags &= ~0x20, dwCaps &= ~0x18)
        //            -> g_dd_single_surface = 1 + dd_create_offscreen_surf(w, h)

        // Pitch-Konsistenztest: Falls Primary-Pitch != Backbuffer-Pitch,
        // wird g_dd_single_surface = 1 erzwungen (Release Backbuffer, Primary = Backbuffer)!
        if (back_pitch_16 != 0 && primary_pitch_16 != back_pitch_16)
            g_dd_single_surface = 1;
    } else {
        // Windowed: DDSCL_NORMAL (0x08), Primary + Offscreen + IDirectDrawClipper
    }
}
```

### 1.4 RGB555- vs. RGB565- vs. BGR-Erkennung (`0x0049AE0B..0x0049B054`)

Aufgerufen nach `dd_init_with_guid` in `0x0049A366` (mit Auflösungs-Fallback-Schleife `1280×1024 → 1024×768 → 800×600 → 640×480` @ `0x0049A4BB..0x0049A5C6`):

```c
if (g_bpp == 16) {
    g_gfx_flags |= 0x08;
    DDPIXELFORMAT ddpf = { sizeof(DDPIXELFORMAT) };
    g_dd_offscreen->GetPixelFormat(&ddpf);  // [vtable+0x54]

    if ((ddpf.dwFlags & DDPF_RGB) && ddpf.dwRGBBitCount == 16 && ddpf.dwRBitMask != 0x7C00) {
        if (ddpf.dwRBitMask == 0xF800) {
            g_gfx_flags |= 0x01;            // RGB565
        } else if (ddpf.dwRBitMask == 0x001F) {
            g_gfx_flags |= 0x03;            // BUG [UI4]: dwGBitMask ungeprüft (BGR555 == 565!)
        }
    } else {
        g_gfx_flags &= 0x0000FFFC;          // RGB555 (Standard)
    }

    if ((g_gfx_flags & 3) == 0)      magic = 0x0421; // RGB555: (1<<10)|(1<<5)|(1<<0) -> korrekt
    else if ((g_gfx_flags & 3) == 2) magic = 0x0861; // BUG [UI3]: 0x0861 statt 0x0821!
    else if ((g_gfx_flags & 3) == 1) magic = 0x0861; // BUG [UI3]: 0x0861 statt 0x0821!

    g_rgb_shift_magic = magic;
    g_mask_half    = pack2x16(~magic);
    g_mask_quarter = pack2x16(~(magic | (magic << 1)));
    g_mask_eighth  = pack2x16(~(magic | (magic << 1) | (magic << 2)));
}
```

### 1.5 Frame-Präsentation (`0x00492FA0..0x00493286`) — Kritischer Bug `[UI1]`

```c
if (g_dd_single_surface) {
    // Primary-Lock-Fallback (z. B. ungleiche Pitches oder zu wenig VRAM)
    if (dd_lock_primary(&fb_ptr, &pitch, &hr)) {
        if (g_bpp == 16) g_clip_right <<= 1;        // Pixel -> Bytes
        fast_copy_screen(fb_ptr, pitch, g_buf_sz);  // 0x004C4659
        if (g_bpp == 16) g_clip_right <<= 1;        // <--- BUG [UI1] @ 0x004930C4!
                                                    // Müsste `sar eax, 1` (>>= 1) sein!
        dd_unlock_primary(&hr);
    }
} else {
    // Normaler Backbuffer-Pfad
    if (dd_lock_backbuffer(&fb_ptr, &pitch, &hr)) {
        if (g_bpp == 16) g_clip_right <<= 1;        // Pixel -> Bytes
        fast_copy_screen(fb_ptr, pitch, g_buf_sz);  // 0x004C4659
        if (g_bpp == 16) g_clip_right >>= 1;        // Korrekt restauriert (0x00493208)
        dd_unlock_backbuffer(&hr);
    }
}
if (!g_dd_single_surface && lock_errors == 0)
    dd_flip_or_blt(hwnd, &hr);                      // 0x004C905D
```

### 1.6 Frame-Schleife, Timer & Warum `cnc-ddraw` + `singlecpu = true` nötig sind

`dw1.exe` installiert **7 Win32-Timer** in `InitInstance` (`0x00490E6E..0x00490EE4`):

| Timer-ID | Intervall | Frequenz | Callback / Ziel | Zweck |
|---|---|---|---|---|
| `0x0B` (11) | `1000 ms` | 1 Hz | `WM_TIMER` | Rundenzeit-/Netzwerk-Heartbeat (sendet alle 15 s Paket `0x32`) |
| `0x0C` (12) | `125 ms` | 8 Hz | `WM_TIMER` | Zähler-Array `0x00572BE8[1..14]` modulo `i` (Sprites/Terrain-Animation) |
| `0x46` (70) | `125 ms` | 8 Hz | `WM_TIMER` | Zweites Animations-Array `0x0056C5F8[1..14]` + `0x004F807C` |
| `0x0E` (14) | `100 ms` | 10 Hz | `WM_TIMER` | Video/COM-Objekt-TTL (`0x004F33C0[0..4]`) + `0x004F8080` |
| `0x0F` (15) | `2000 ms` | 0.5 Hz | `WM_TIMER` | Timeout-Zähler `0x004F9E08` (setzt Bit `0x100000` in `0x004F9764`) |
| `0x10` (16) | `50 ms` | **20 Hz** | `TimerProc @ 0x0049C129` | Anim-Counter `0x005F9648`, Overlay-Slide `0x004F9A64`, triggert `0x0042109C` |
| `0x11` (17) | `1000 ms` | 1 Hz | `WM_TIMER` | Runden-Timer / Zugende-Prüfung (`0x004AA43E(1)`) |

`timeGetTime()` (`0x00608888`) wird im Spiel nicht für Frame-Pacing genutzt, sondern primär als **RNG-Re-Seed** (`srand(timeGetTime())` z. B. `@ 0x00458DEF`).

**Technische Gründe für `cnc-ddraw` und `singlecpu = true`:**
1. **`RDTSC`-Multi-Core-Drift:** `0x0049D3AD..0x0049D45F` misst die CPU-Taktfrequenz über `rdtsc` gepaart mit `QueryPerformanceCounter`/`QueryPerformanceFrequency`. Ohne Kern-Pinning können zwei `rdtsc`-Aufrufe auf verschiedenen Kernen auseinanderlaufen.
2. **Thread-unsichere Renderer-Globals & `Sleep(1)`-Spin-Wait:** `dw1.exe` nutzt `CreateThread` (u. a. Sound-/Hintergrund-Worker) und synchronisiert gegen den Renderer nur über rohe Bitflags (`test byte [0x0054BCE3], 4` → `Sleep(1)`-Schleife `@ 0x00427FD2`). Alle Blitter teilen sich **ohne Mutex** dieselbe globale Palette (`g_sprite_lut @ 0x00516620`), Framebuffer-Zeiger (`0x0050240C`) und Clip-Globals (`0x005023DC..0x00502408`).
3. **DirectDraw 1/2 Direct-Surface-Locking & 8-Bit-Systempalette:** Auf Windows 10/11 emuliert DirectDraw Legacy-Surface-Locks extrem langsam/fehlerhaft, `SetSystemPaletteUse(SYSPAL_NOSTATIC)` + `c:\dw.pal` scheitern ohne Admin-Rechte, und `DDERR_SURFACELOST` führt zu engen Busy-Spins (`[UI12]`) oder dem tödlichen Offscreen-Restore-Bug (`[UI2]`). `cnc-ddraw` übersetzt DD1/2-Locks in eine GDI/OpenGL/D3D9-Backbuffer-Textur und pinnt den Prozess per `singlecpu = true`.

---

## 2. Sprite-Formate (`GRF16K`/`GRF16D`, `ADD16`, `GRF`), Cache & Blitter

### 2.1 Konfiguration & Registry/INI-Lader (`0x00442200..0x00443B8F`)

Beim Start liest `dw1.exe` Registry-Schlüssel (inkl. `DW_COLDEEP @ 0x004F37DC` → `0x004F97F4`, Standard `8`, HiColor `16`). Das Pfad-Array `g_path_table[13][256] @ 0x005CAD40` wird dynamisch befüllt:
- Slot `0` (`0x005CAD40`): `grf.key` bzw. `grf16k.key`
- Slot `1` (`0x005CAE40`): `grf.dat` bzw. `grf16d.dat`
- Slot `8` (`0x005CB540`): `add16.key`
- Slot `9` (`0x005CB640`): `add16.dat`

Fehlt `grf16k.key` im 16-Bit-Modus, fällt `dw1.exe` mit MessageBox zurück auf 8-Bit (`0x00443402..0x00443423`); umgekehrt schaltet es automatisch auf 16-Bit um, wenn nur `grf16k.key` existiert (`0x004436CB..0x0044373A`).

### 2.2 Archiv-Zugriff via Win32 File-Mapping

- **`GRF16D.DAT`** (`0x00439930..0x00439A57`): `CreateFileA` (`0x005721B8`) → `CreateFileMappingA` (`0x005B8D98`) → `MapViewOfFile` (`0x004FA11C`, Kopie `0x005CBA40`). `GRF16K.KEY` wird separat als `0x004FA124` (bzw. in den Speicher unter `0x004FA118`) geöffnet.
- **`ADD16.DAT`** (`0x0043ABBA..0x0043ACB2`): `CreateFileA` (`0x005CF918`) → `CreateFileMappingA` (`0x0054BCE8`) → `MapViewOfFile` (`0x005EF744`). `ADD16.KEY` ist ein `FILE*` (`0x0054BCEC`).
- **`get_add16_sprite(int id) @ 0x0047DFE9`:** `fseek(fp, id * 8, SEEK_SET)`, liest `{offset, size}`, prüft `offset >= 0 && size > 8 && size < 1000000 (0xF4240)`, liefert `g_add16_map_base + offset`. Keine Prüfung gegen Dateigröße oder maximale `id`.

### 2.3 Exaktes Binärformat der 16-Bit-HiColor-Sprites (`GRF16D` / `ADD16`)

Verifiziert aus `alpha_blit @ 0x004C12D1`, `gray_blit @ 0x004C4D2D` und `std_blit @ 0x004C2E99`:

```c
// Header: 16 Bytes @ sprite + 0x00
typedef struct DwSprite16Header {
    uint32_t pal_offset;   // +0x00: Byte-Offset ab Sprite-Start zur eingebetteten Palette
    uint32_t reserved;     // +0x04: ungenutzt vom Blitter (immer übersprungen via add esi, 8)
    uint16_t width;        // +0x08: Breite in Pixeln
    uint16_t height;       // +0x0A: Höhe in Pixeln
    int16_t  hotspot_x;    // +0x0C: Anchor-X (wird von draw_x subtrahiert!)
    int16_t  hotspot_y;    // +0x0E: Anchor-Y (wird von draw_y subtrahiert!)
} DwSprite16Header;

// Eingebettete Palette @ sprite + header.pal_offset
typedef struct DwSprite16Palette {
    uint16_t size_bytes;   // +0x00: Anzahl Farben * 2 (max. 224 Farben = Indizes 0x20..0xFF)
    uint16_t rgb555[];     // +0x02: 15-Bit-Farben 0RRRRRGGGGGBBBBB
} DwSprite16Palette;
```

**Paletten-Konvertierung in `g_sprite_lut[256] @ 0x00516620` (geladen ab Offset `+0x40` = Index `0x20`):**
- **RGB555 (`g_gfx_flags & 3 == 0`):** 1:1 kopiert *(Bug `[UI5]`: `jge` statt `jg` in `alpha_blit` @ `0x004C132B`!)*.
- **RGB565 (`g_gfx_flags & 3 == 1`):** `((c << 1) & 0xFFC0) | (c & 0x001F)` (Grün-LSB bleibt `0`).
- **BGR565 (`g_gfx_flags & 3 == 3`):** `((c << 1) & 0x03E0) | swap_rb_shift(c & 0x7C1F)`.

**Pixel-Stream (@ `sprite + 0x10`, zeilenweise oben → unten) — Custom 16-Bit-Tag-RLE:**

```c
// Pro Scanline bis x >= width:
uint16_t cmd = *(uint16_t *)src;   // BUG [UI14]: liest teils als uint32_t `mov ecx, [esi]`!
src += 2;
int count = cmd & 0x7F;            // Lauflänge (1..127 Pixel)
uint8_t val = (cmd >> 8) & 0xFF;   // High-Byte

if ((cmd & 0x80) == 0) {
    // Run / Skip / Schatten
    if (val == 0x00) {
        dst += count;                          // Transparent überspringen
    } else if (val < 0x20) {
        // Im Normal-Blitter (0x004C50E8): 50%-Schatten abdunkeln!
        // Im Alpha-Blitter  (0x004C166A): überspringen!
        for (int i = 0; i < count; i++)
            dst[i] = (dst[i] & g_mask_half) >> 1;
    } else {
        uint16_t col = g_sprite_lut[val];      // Feste Farbe (Indizes 0x20..0xFF)
        for (int i = 0; i < count; i++) dst[i] = col;
    }
} else {
    // Literal-Run: High-Byte `val` IST das erste Pixel!
    src -= 1;
    // MMX-Fastpath ab count >= 15 (wenn !(g_gfx_flags & 4)):
    //   8 Pixel/Iteration via movd mm0..mm7 + punpcklwd + punpckldq + movq + emms
    for (int i = 0; i < count; i++)
        dst[i] = g_sprite_lut[*src++];
}
```

### 2.4 Blitter-Bibliothek (`0x004C04E0..0x004C7669`)

Alle Blitter verwenden eine **custom Register-Calling-Convention** (Watcom-Erbe): `eax = x`, `edx = y`, `ebx = sprite_ptr`, `ecx = color/alpha`.

| VA | Caller | Modus | Funktion |
|---|---|---|---|
| `0x004C12D1` | 8 | 16-Bit | **`alpha_blit`**: 5-stufige Transparenz über `g_alpha_pal_jmptbl @ 0x0050237C` (`1/8, 3/8, 1/2, 5/8, 7/8`) & `g_alpha_blit_jmptbl @ 0x00502390` (**Bugs `[UI5]`, `[UI11]`, `[UI15]`**) |
| `0x004C28F9` | 49 | 16-Bit | **`tint_blit`**: 50%-Farbüberlagerung (`ecx = (ecx & g_mask_half) >> 1`) |
| `0x004C2E99` | 100 | 16-Bit | **`std_blit`**: Standard-RLE-Blitter mit MMX-Fastpath & Schatten (`0x01..0x1F`) |
| `0x004C366D` | 10 | 16-Bit | **Spezial-Blitter** (Spiegelung/Alternative Clipping-Variante) |
| `0x004C3E2D` | 21 | 16-Bit | **Marker-/Overlay-Blitter** |
| `0x004C4659` | 4 | 16/8-Bit | **`fast_copy_screen`**: Kopiert Offscreen-Framebuffer → gelockte DD-Surface |
| `0x004C4D2D` | 14 | 16-Bit | **`gray_blit`**: Graustufen-Konvertierung (`(r + g + b + 14) >> 2`) inkl. MMX-Fastpath (**Bugs `[UI11]`, `[UI14]`**) |
| `0x004C5881` | 4 | 16-Bit | **`tint2_blit`**: Zweiter 50%-Tint-/Highlight-Blitter |
| `0x004C5EBD..0x004C7669` | ~225 | **8-Bit** | 8-Bit-Paletten-Gegenstücke (`0x004C63CD` mit 124 Callern, `0x004C67C5` mit 50 Callern) |

### 2.5 Sprite-Cache (`0x0047DCE0..0x0047DFE8`) — Kein LRU!

- **Tabellen:** `g_sprite_cache_ids[30000] @ 0x005BA770` (`uint16_t`), `g_sprite_cache_ptrs[30000] @ 0x005D2180` (`void*`), `g_sprite_cache_base @ 0x004F8040`, `g_sprite_cache_top @ 0x004F8044`, Fallback-Sprite `@ 0x004F7D90`.
- **Fast-Path:** Wenn `mode == 0` und `g_grf16d_map_base != NULL` (`0x004FA11C`), liest direkt aus `g_grf16k_ptr[id & 0xFFFF]`, prüft `offset >= 0 && 8 <= size <= 0xA00000` (10 MB) und liefert `map_base + offset`.
- **Cache-Path (`mode != 0` oder kein Mapping):** **O(N) linearer Scan** über bis zu `30.000` Einträge (**Bug `[UI9]`**: `cmp eax, 0x7530; jg` liest Index `30000`!). **Keinerlei LRU-Eviction** — wenn voll, wird dauerhaft `g_fallback_sprite` geliefert; `mode == 2` erzeugt Duplikat-Einträge und leckt Speicher auf Private-Heap `0x004F9D04` (nur Bulk-`HeapDestroy` beim Cleanup `@ 0x00443C55`). Außerdem wird `g_sprite_cache_ids[slot]` **vor** der `offset`/`size`-Validierung geschrieben (**Bug `[UI8]`**).

---

## 3. Hex-Map- & Einheiten-Renderer, Kamera, Projektion & Wetter

### 3.1 Exakte Hex ↔ Screen-Pixel-Formeln

Verifiziert aus `render16` (`0x0042800A..0x00428075`, `0x0042B545..0x0042B58B`) und `0x00443EA8..0x00443F32`:

```c
// Raster: 56 x 46 Pixel (0x38 x 0x2E)
// Paritäts-Versatz für ungerade Zeilen (hex_y & 1): -28 px (-0x1C)
int screen_x = hex_x * 56 - view_x - ((hex_y & 1) ? 28 : 0) + origin_x;
int screen_y = (hex_y - 4) * 46 - view_y + origin_y;

// Schleifen-Start (mit 10-Tile-Overdraw-Rand für große Sprites/Bäume/Einheiten):
int start_row = view_y / 46 - 10;
int start_col = view_x / 56 - 10;
int draw_x0   = -(view_x % 56) - 2;
int parity_dx = ((view_y / 46) & 1) * 28;
int draw_y0   = -(view_y % 46) - 0x68;   // -104 px vertikaler Vorlauf

// Minimap-Projektion (0x0042D7EA): 8 x 7 px pro Hex-Feld
// Kamera-Clamping (0x004922C0): view_x/view_y begrenzt gegen Kartenbounds (0x004F97D8/DC)
```

### 3.2 Architektur der 16-Bit-Render-Pipeline (`0x004269F5..0x0042D5FD`)

Die gesamte 16-Bit-Szene wird in einer einzigen ~27 KB großen Funktion (`render16`) gerendert (mit spiegelbildlicher 8-Bit-Version in `0x0046Cxxx..0x00474xxx`):

1. **Farb-LUT / Beleuchtung (`0x00426A59` → `0x0042D5FE`):** Initialisiert Masken-abhängige UI-/Farbwerte (`0x004F9E5C..0x004F9E68`) aus `g_rmask/g_gmask/g_bmask`.
2. **Hintergrund / Framebuffer-Clear & Status-Banner (`0x00426A5E..0x00427D6F`):** Prüft `0x004F9763 & 0x40`, setzt `g_fb_ptr = 0x004F99EC` und `g_fb_pitch = screen_w * 2`.
3. **Dirty-Rect / Thread-Sync (`0x00427D6F..0x00427FF6`):** Wartet per `Sleep(1)`-Schleife auf `!(0x0054BCE3 & 4)`, setzt `g_vis_tile_count @ 0x00600568 = 0`.
4. **Terrain- & Objekt-Pass + Sammeln sichtbarer Felder (`0x0042800A..0x004292E6`):**
   - Läuft zeilenweise mit `+0x2E` (`46 px`) über den Viewport + Overdraw (`+0xF0`).
   - Liest `GroundTile` (`10 B/Tile` @ `0x005B903C`), prüft Gelände-/Sichtflags (`0x00586800` / `0x00586801`).
   - Sammelt sichtbare Felder in **5 parallelen Arrays à 1.500 DWORDs** (`0x00600570`, `0x00601CE0`, `0x00603450`, `0x005FD7F0`, `0x005FC080`) — **OHNE Bounds-Check `< 1500` (Bug `[UI10]` → überläuft ab Index 1500 in `g_ai_turn_list @ 0x00604BC0`!)**.
5. **Bodeneinheiten, Schatten, Auswahl- & Moral-/Status-Overlays (`0x004292E6..0x0042B3BA`):** `std_blit`, `tint_blit`, `gray_blit` (versteinerte/inaktive Einheiten), `alpha_blit` (Transparenz/Geister/FOW).
6. **Wetter-Effekt: Schneesturm-Overlay (`0x0042B3BB..0x0042B42E`):**
   - Wenn `0x004F9764 & 0x01` aktiv und Tile-Flag `([tile+2] & 1) == 0 && ([tile+2] & 2) != 0`:
   - `idx = (tile_y + tile_x + g_anim_frame) % 6` → `std_blit(g_snow_sprites[idx] @ 0x004FA0A0)` (**Bug `[UI18]`** bei negativem Wert!).
7. **Effekte, Projektile & Flugeinheiten (`0x0042B433..0x0042CF9D`):** Zeichnet Animations-Queue (`0x005F22A8[3000]` bis `0x004FA0E0`) und aktive Projektillinien/Pfade (`0x005F20C0[50]`).
8. **Einheiten-Markierungen, Rahmen & UI-Overlays (`0x0042CF9E..0x0042D5FD`):** Zeichnet abschließende Auswahlrahmen (`alpha_blit` Stufe `2` = 50% über `0x005F14FC`) mit per-Element-Offset (`+0x54BD0B / +0x54BD0D`).

### 3.3 `0x004F9764` Bitfeld (Wetter & Rundenstatus)

| Bitmaske | Bedeutung | Beobachtete Stellen |
|---|---|---|
| `0x00000001` | **Schneesturm aktiv** (begrenzt LOS & Fliegen, aktiviert Schneesprite-Overlay) | `0x004282D2`, `0x00429223`, `0x0042B3BD`, `0x0046E04A` |
| `0x000FFFF0` | **Rundenzähler** (16 Bit, Shift 4; +/-1, +/-10, +/-100 via Debug-Hotkeys) | `0x00475426`, `0x00486A48`, `0x00486ADF` |
| `0x00100000` | Timeout-/Warte-Flag (gesetzt von Timer `0x0F`) | `0x00482AC2`, `0x004854D5`, `0x00485508` |
| `0x00800000` | Zugwechsel-/Sync-Sperre | `0x00485508`, `0x00488B8A`, `0x0049811C` |
| `0x01000000` | Phasen-/KI-Pause-Flag | `0x00485508`, `0x004901E2`, `0x0049812F` |
| `0x04000000` | KI-Ausführungs-Flag | `0x00402537`, `0x00405B71`, `0x004612EB` |

---

## 4. Window-Procedure (`WndProc @ 0x00484FC5`), Input & UI-Dispatcher

### 4.1 `WM_*`-Dispatch-Übersicht (`0x0048866F..0x00488928`)

| Nachricht | Handler-VA | Funktion |
|---|---|---|
| `WM_CREATE` (`0x0001`) | `0x004888F9` | `DefWindowProcA` |
| `WM_DESTROY` (`0x0002`) | `0x004885BA` | Cleanup & `PostQuitMessage` |
| `WM_PAINT` / `WM_ERASEBKGND` (`0x000F` / `0x0014`) | `0x004882E7` | DirectDraw-Redraw wenn `g_dd != NULL` |
| `WM_CLOSE` (`0x0010`) | `0x00488464` | Beenden-Bestätigung |
| `WM_ACTIVATEAPP` (`0x001C`) | `0x00485084` | Setzt `g_app_active @ 0x00572BCC`, schaltet Systempalette & 8-Bit-Palette um |
| `WM_SETCURSOR` (`0x0020`) | `0x0048521D` | Versteckt Windows-Cursor (`SetCursor(NULL)`) im Spielmodus |
| `WM_KEYDOWN` (`0x0100`) | `0x00485683` | Tastatur-Dispatcher (inkl. `0x004856D1` Eingabefeld, `0x00488B19` Dialoge, Debug-Hotkeys `'1'..'4'` `@ 0x004868C7`: RGB555 / RGB565 / BGR565 / MMX-Toggle; bekannter WASD-/QoL-Anker) |
| `WM_KEYUP` (`0x0101`) | `0x00486E6B` | Tasten-Release |
| `WM_CHAR` (`0x0102`) | `0x00486DC7` | Texteingabe |
| `WM_COMMAND` (`0x0111`) | `0x0048826D` → `0x0048942E` | Menü-/Button-Dispatcher |
| `WM_TIMER` (`0x0113`) | `0x00485255` | Timer `0x0B`, `0x0C`, `0x46`, `0x0E`, `0x0F`, `0x11` |
| `WM_MOUSEMOVE` (`0x0200`) | `0x00487E0F` | Mausposition + `dd_scale_coords_inv` (`0x004C9470`) + Hover/Cursor |
| `WM_LBUTTONDOWN` (`0x0201`) | `0x0048760F` | Linksklick (bekannter Crash-Anchor `@ 0x00483EEF`) |
| `WM_LBUTTONUP` (`0x0202`) | `0x00487103` | Linksklick-Release |
| `WM_LBUTTONDBLCLK` (`0x0203`) | `0x00486FB8` | Doppelklick |
| `WM_RBUTTONDOWN` (`0x0204`) | `0x0048735C` | Rechtsklick (bekannter Crash-Anchor `@ 0x00483ADD`) |
| `WM_RBUTTONUP` (`0x0205`) | `0x004871A5` | Rechtsklick-Release |
| `WM_MBUTTONDOWN` / `UP` (`0x0207`/`0x0208`) | `0x00487265` / `0x00487205` | Mittlere Maustaste |
| `WM_QUERYNEWPALETTE` (`0x030F`) / `WM_PALETTECHANGED` (`0x0311`) | `0x0048829B` / `0x0048828A` | 8-Bit-Palette neu realisieren |
| `WM_USER+` / `0x03B9` | `0x004885D5` | MCI-Notify / Audio |
| Registrierte Wheel-Msg (`0x005A64D0`) | `0x00485004` → `0x00488B19` | Mausrad-Scrolling (Fallback: `PostMessageA(WM_COMMAND, 0x80D/0x80E)`) |

### 4.2 `WM_COMMAND`-ID-Bereiche (`0x0048942E..0x00490473`)

| ID-Bereich | Typ / Funktion |
|---|---|
| `0x07E8..0x0829` (66 Slots, Table `@ 0x00490276`) | Haupt-UI- & Spielmenü-Befehle (inkl. `0x0804` Sonderflag `0x004FA238`, `0x080D`/`0x080E` Scroll up/down, `0x0816..0x0818` Spezialmodi) |
| `0x084C..0x08B0` | Fraktions-/Einheiten-/Dialog-Buttons (öffnet modalen Dialog `0x2800` via `DialogBoxParamA` @ `0x00499F92` wenn `!(0x004F9761 & 1)`) |
| `0x0BFD..0x0C20` (35 Slots, Table `@ 0x004903C2`) | Erweiterte Spiel-/Optionsbefehle |
| `0x0C67..0x0C72` | Sekundäre Befehlsgruppe (`0x00490200`) |

### 4.3 GDI-Font-Rendering

Alle Schriftarten werden über `CreateFontIndirectA` (`0x00608518`) erzeugt (14 Aufrufstellen in `0x0042E07B/0CD`, `0x0049069B..0x004908AA`, `0x0049A8E5..0x0049ABB6`) und in den globalen `HFONT`-Variablen (z. B. `0x004F9814`) gespeichert. Die 4 `GetDeviceCaps(LOGPIXELSY)`-Aufrufe sind durch den bekannten 96-DPI-Fix neutralisiert.

---

## 5. Bug-Register (`[UI1]` – `[UI18]`)

| ID | Schweregrad | VA | Original-Bytes | Beschreibung & Auswirkung | Fix-Vorschlag |
|---|---|---|---|---|---|
| **`[UI1]`** | **Kritisch** | `0x004930C4` | `D1 25 F4 23 50 00` | **Doppelter Left-Shift auf `g_clip_right` (`0x005023F4`) im 16-Bit-Single-Surface-Fallback:** Statt `>>= 1` nach `fast_copy_screen` wird erneut `<<= 1` ausgeführt (Vergleich Normalpfad `@ 0x00493208`: `sar eax, 1`). Multipliziert `g_clip_right` jedes Frame × 4 → Overflow auf `0` nach ~15 Frames (Black Screen / Absturz). | `D1 25 F4 23 50 00` ersetzen durch `D1 3D F4 23 50 00` (`sar dword [0x5023F4], 1`). |
| **`[UI2]`** | **Kritisch** | `0x004C8F99` | `A1 74 6D 60 00 50 A1 74 6D 60 00 8B 00 FF 50 6C` | **`dd_lock_offscreen` restauriert falsche Surface:** Bei `DDERR_SURFACELOST` auf der Offscreen-Surface (`0x0060636C`) wird `Restore()` auf der **Primary** (`0x00606D74`) statt auf der Offscreen-Surface aufgerufen → Offscreen bleibt nach Alt+Tab dauerhaft verloren! | Beide `0x00606D74` (`74 6D 60 00`) auf `0x0060636C` (`6C 63 60 00`) patchen. |
| **`[UI3]`** | **Hoch** | `0x0049AF0B` / `0x0049AF4D` | `C7 45 FC 61 08 00 00` | **Falsche RGB565-LSB-Maske (`0x0861` statt `0x0821`):** Löscht zusätzlich Bit 6 (2. LSB von Grün!) in `g_mask_half/quarter/eighth`. Verursacht Grünstich/Banding in 16-Bit-Alpha-Blitting (der Debug-Hotkey `@ 0x00486942`/`0x0048695E` nutzt korrekt `~0x0821 = 0xFFFFF7DE`). | Beide Immediates `61 08` → `21 08` patchen. |
| **`[UI4]`** | **Hoch** | `0x0049AE99` | `83 BD 30 FF FF FF 1F 0F 85 07 00 00 00 83 0D 1C` | **BGR555 wird fälschlich als 565 erkannt:** Prüft nur `dwRBitMask == 0x1F`, **nicht** `dwGBitMask` (`0x03E0` vs. `0x07E0`). | Hook: `dwGBitMask == 0x03E0` separat abfangen. |
| **`[UI5]`** | **Hoch** | `0x004C132B` | `49 7D F1` | **Off-by-One in RGB555-Palettenkopie (`alpha_blit`):** `dec ecx; jge` kopiert `N + 1` Einträge (2 Bytes über Palettenende hinaus). Alle anderen Kopierschleifen (`0x004C135F`, `0x004C1390`, `0x004C4D8B`) nutzen `jg`. | `7D F1` → `7F F1` (`jg`). |
| **`[UI6]`** | **Hoch** | `0x004C7F5C` | `83 38 00 0F 84 00` | **`SetCooperativeLevel`-Fehler ignoriert:** Springt bei Fehler (`je +0`) direkt weiter in `SetDisplayMode`. | Bei `*out_hr != 0` Fehlerdialog auslösen und `0` zurückgeben. |
| **`[UI7]`** | **Hoch** | `0x004C9B5B` | `89 04 8D 90 6D 60 00 FF 05 48 6A 54 00` | **Buffer-Overflow im `DirectDrawEnumerateA`-Callback:** `g_dd_driver_count` (`0x00546A48`) wird inkrementiert, ohne gegen die Array-Größe `5` (`0x00546A50..0x00546A60`) zu prüfen. Überläuft auf Multi-GPU/Monitor-Setups benachbarte Globals. | Vor Schreibzugriff `if (g_dd_driver_count >= 5) return DDENUMRET_CANCEL;`. |
| **`[UI8]`** | **Hoch** | `0x0047DE1D` | `66 8B 45 08 8B 4D F8 81 E1 FF FF 00 00 66 89 04 4D 70 A7 5B` | **Sprite-Cache schreibt `id` vor Validierung:** Bei ungültigem `offset`/`size` kehrt `get_sprite` mit Fallback zurück, lässt aber `cache_ids[slot] = id` mit `cache_ptrs[slot] == NULL` zurück → jeder weitere Aufruf liefert `NULL` (Crash beim Blit). | `cache_ids[slot]` erst nach erfolgreicher Validierung & `ReadFile` setzen. |
| **`[UI9]`** | **Mittel** | `0x0047DD90` | `3D 30 75 00 00 0F 8F 6F 00 00 00` | **Off-by-One + fehlende LRU-Eviction + Leak im Sprite-Cache:** Suchschleife testet `<= 30000` (statt `< 30000`). Kein Verdrängen bei vollem Cache; `mode == 2` hängt Duplikate an und leckt Heap-Speicher. | `0F 8F` (`jg`) → `0F 8D` (`jge`); optional LRU/Ringpuffer. |
| **`[UI10]`** | **Hoch** | `0x004292E0` | `FF 05 68 05 60 00` | **Kein Bounds-Check für `g_vis_tile_count` (`< 1500`):** Die 5 parallelen Tile-Arrays (`0x005FC080..0x00604BBF`) fassen exakt 1.500 DWORDs. Ein Überlauf ab 1.500 sichtbaren Tiles überschreibt direkt `g_ai_turn_list @ 0x00604BC0`! | Vor Inkrement prüfen `if (count >= 1500) break;`. |
| **`[UI11]`** | **Mittel** | `0x004C1527` | `83 7D E0 00 0F 85 F7 01 00 00` | **Blitter verwirft beidseitig geclippte Sprites:** Schneidet ein Sprite gleichzeitig linken und rechten Viewport-Rand (`x < clip_left && x + w >= clip_right`), wird es gar nicht gezeichnet (auch in `gray_blit @ 0x004C4F6A`). | Rechts-Clipping unabhängig von `left_clip` berechnen. |
| **`[UI12]`** | **Mittel** | `0x004C90B2` | `81 38 C2 01 76 88 0F 85 2D 00 00 00` | **Unendlicher Busy-Spin bei `DDERR_SURFACELOST` / `DDERR_WASSTILLDRAWING`:** `dd_flip_or_blt` (`0x004C908A`, `0x004C9226`) und `dd_blt_offscreen_to_primary` (`0x004C9771`) drehen ohne `Sleep`/Abbruchzähler. | `Sleep(1)` + Retry-Limit (z. B. 10 Versuche). |
| **`[UI13]`** | **Mittel** | `0x004C9878` | `FF 15 E8 86 60 00` | **Hartcodierter Schreibzugriff auf `c:\dw.pal` + `SYSPAL_NOSTATIC`:** Scheitert unter Windows Vista+ ohne Admin-Rechte. | Überspringen (in 16-Bit- & `cnc-ddraw`-Betrieb obsolet). |
| **`[UI14]`** | **Mittel** | `0x004C506C` | `8B 0E 83 C6 02` | **32-Bit-Überlesefehler im RLE-Decoder:** Liest 4 Bytes (`mov ecx, [esi]`), rückt aber nur 2 Bytes vor (auch `@ 0x004C1634`). Kann am Ende einer Page-ausgerichteten Mapping-Datei eine Access Violation auslösen. | `movzx ecx, word ptr [esi]` (`0F B7 0E`). |
| **`[UI15]`** | **Mittel** | `0x004C139E` | `FF 24 8D 7C 23 50 00` | **Ungeprüfter Jump-Table-Index in `alpha_blit`:** Prüft `ecx` (Alpha-Stufe `0..4`) nicht vor Sprung über `0x0050237C` / `0x00502390`. | Clamp `ecx` auf `0..4` (bzw. `ja return`). |
| **`[UI16]`** | **Niedrig** | `0x0049ABBF` / `0x0049AC1C` | `83 3D F4 97 4F 00 08 0F 85 50 00 00 00` | **Doppelter `dd_set_palette`-Aufruf:** Im 8-Bit-Initialisierungspfad zweimal identisch hintereinander aufgerufen (Copy-Paste-Fehler). | Zweiten Block entfernen/überspringen. |
| **`[UI17]`** | **Niedrig** | `0x004C8974` | `80 C9 40` | **Ungültiges Win32-`PALETTEENTRY.peFlags`-Bit `0x40`:** Kein dokumentierter Flag-Wert (`PC_RESERVED=1`, `PC_EXPLICIT=2`, `PC_NOCOLLAPSE=4`). | Auf `nop` setzen oder `0x04` (`PC_NOCOLLAPSE`) nutzen. |
| **`[UI18]`** | **Niedrig** | `0x0042B40E` | `03 C1 99 F7 FB 8B 04 95 A0 A0 4F 00` | **Vorzeichenbehaftete `idiv 6` für Schneesturm-Sprites:** Negatives `(anim_frame + tile_x + tile_y)` liefert negativen Index für `g_snow_sprites[6] @ 0x004FA0A0` (OOB-Read). | Vorzeichenlose Division (`xor edx, edx; div ebx`) oder `abs`. |
