/*
 * Demonworld 1 (v1.31) True Widescreen Resolution Module (included by dplayx.c)
 *
 * dw1.exe natively computes viewport, camera clamping, minimap centering,
 * edge-scrolling, dirty rects, and software blitter pitch dynamically from
 * screen_w (0x004F97EC) and screen_h (0x004F97F0). For widths > 1024 it
 * bypasses the software shadow buffer and renders directly into the locked
 * DirectDraw offscreen surface (0x004F99E0) using g_offscreen_pitch (0x005F8794).
 *
 * Features:
 *   1. Overrides screen_w / screen_h from [Grafik] right after DW_AUFHEX is
 *      loaded (0x004429B5, before InitInstance creates GDI fonts) and on
 *      every display_init call (0x0049A366).
 *   2. Fixes unit info panel width comparison at 0x00477FE2 (jne -> jl) so any
 *      screen_w >= 1280 selects the 1280-tier panel metrics (14, 2) instead of
 *      leaving stack locals uninitialized.
 *   3. Eliminates BOTH visible-tile array overflows at high resolutions:
 *      - [UI10] 5 primary arrays (0x005FC080..0x00604BBF, 1500 DWORDs) -> 8192 DWORDs
 *      - 4 secondary overlay arrays (0x005FEF70..0x0060056F, 352 DWORDs) -> 8192 DWORDs
 *   4. Suppresses the hardcoded 1280x1024 ornate frame strips (0x00474DB6 / 0x00475073)
 *      when screen_w != 1280 || screen_h != 1024, keeping the corner hourglass and
 *      compass cleanly anchored (and clipping the 13 px frame stub off R1 compass).
 *   5. Clamps the minimap viewport darkening box (0x00475A87..0x00475BE6) strictly
 *      inside the minimap bounds using pixel-exact scaling (no negative-idiv jitter).
 *   6. Centers camera_on_hex (0x00414A3D) on true viewport center (screen_w/2,
 *      screen_h/2) instead of fixed (448, 368), and centers small maps symmetrically
 *      in camera clamping (0x004927EE..0x004928D5) when smaller than the viewport.
 *   7. Optional integer HUD scaling (Auto = 2x at >= 2560 px, or 1x..3x) for
 *      hourglass, compass, minimap + viewport box, bottom-left unit info panel,
 *      and bottom-right enemy unit panel — with matching scaled mouse hitboxes.
 *   8. Optional aspect-preserving 16-bit bilinear upscaling for fullscreen
 *      800x600 result/score, victory/defeat, and loading/crest screens.
 *   9. Live mouse-wheel zoom across 5 16:9 levels (1280x720 .. 3840x2160).
 */

#define WS_MIN_W      640u
#define WS_MIN_H      480u
#define WS_MAX_W      3840u
#define WS_MAX_H      2160u
#define WS_DEF_W      1280u
#define WS_DEF_H      720u
#define WS_MAX_TILES  8192u

/* Primary visible-tile arrays (replace 1500-DWORD buffers at 0x005FC080..0x00604BBF) */
static uint32_t g_ws_vis_a1[WS_MAX_TILES]; /* replaces 0x005FC080 */
static uint32_t g_ws_vis_a2[WS_MAX_TILES]; /* replaces 0x005FD7F0 */
static uint32_t g_ws_vis_a3[WS_MAX_TILES]; /* replaces 0x00600570 */
static uint32_t g_ws_vis_a4[WS_MAX_TILES]; /* replaces 0x00601CE0 */
static uint32_t g_ws_vis_a5[WS_MAX_TILES]; /* replaces 0x00603450 */

/* Secondary overlay-tile arrays (replace 352-DWORD buffers at 0x005FEF70..0x0060056F) */
static uint32_t g_ws_ovl_a1[WS_MAX_TILES]; /* replaces 0x005FEF70 */
static uint32_t g_ws_ovl_a2[WS_MAX_TILES]; /* replaces 0x005FF4F0 */
static uint32_t g_ws_ovl_a3[WS_MAX_TILES]; /* replaces 0x005FFA70 */
static uint32_t g_ws_ovl_a4[WS_MAX_TILES]; /* replaces 0x005FFFF0 */

static char g_ws_ini_path[MAX_PATH] = ".\\dw1_cheats.ini";

typedef struct {
    uint32_t w;
    uint32_t h;
} ws_res_t;

/* 5 clean 16:9 zoom levels (all multiples of 8x4, all >= 1280 for consistent 1280-tier UI) */
static const ws_res_t g_ws_zoom_levels[5] = {
    { 1280u,  720u },
    { 1600u,  900u },
    { 1920u, 1080u },
    { 2560u, 1440u },
    { 3840u, 2160u }
};

static int      g_ws_has_cur        = 0;
static uint32_t g_ws_cur_w          = WS_DEF_W;
static uint32_t g_ws_cur_h          = WS_DEF_H;
static int      g_ws_zoom_idx       = 0;
static int      g_ws_in_zoom        = 0;
static DWORD    g_ws_last_zoom_tick = 0;

/* Cached true physical desktop resolution (queried once before DirectDraw mode switches) */
static int      g_ws_has_desk       = 0;
static uint32_t g_ws_desk_w         = 0;
static uint32_t g_ws_desk_h         = 0;
static uint32_t g_ws_fit_w          = WS_DEF_W;
static uint32_t g_ws_fit_h          = WS_DEF_H;

static int      g_ws_hide_border    = 1;

static void combat_hud_draw_16bit(void);
static void combat_hud_toggle(void);
static int      g_ws_hud_scale_cfg  = 0; /* 0 = Auto (2x at >= 2560, 3x at >= 3840), 1..3 = forced */
static int      g_ws_mm_scale_cfg   = 0; /* 0 = Auto (2x @ 1080p, 3x @ 1440p, 4x @ 4K), 1..6 = forced */
static int      g_ws_fs_scale       = 1;

static uint16_t *g_ws_scratch       = NULL;
static size_t    g_ws_scratch_cap   = 0; /* in uint16_t pixels */

typedef LRESULT (CALLBACK *ws_wndproc_fn)(HWND, UINT, WPARAM, LPARAM);
static ws_wndproc_fn g_ws_orig_wndproc = NULL;
static uint8_t       g_ws_wndproc_tramp[16];

typedef void (__cdecl *ws_orig_blit_fn)(
    uint8_t *dst_fb, const uint8_t *src_hdr, const uint8_t *src_px,
    int32_t dst_x, int32_t dst_y, int32_t w, int32_t h,
    int32_t src_pitch, int32_t mode);

static int ws_nearest_zoom_idx(uint32_t w) {
    int best = 0;
    uint32_t best_diff = 0xFFFFFFFFu;
    for (int i = 0; i < 5; ++i) {
        uint32_t d = (w >= g_ws_zoom_levels[i].w) ? (w - g_ws_zoom_levels[i].w) : (g_ws_zoom_levels[i].w - w);
        if (d < best_diff) {
            best_diff = d;
            best = i;
        }
    }
    return best;
}

static uint16_t *ws_ensure_scratch(size_t pixels) {
    if (pixels == 0) return NULL;
    if (g_ws_scratch && g_ws_scratch_cap >= pixels) return g_ws_scratch;
    size_t bytes = pixels * sizeof(uint16_t);
    uint16_t *buf = (uint16_t *)VirtualAlloc(NULL, bytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!buf) return NULL;
    if (g_ws_scratch) VirtualFree(g_ws_scratch, 0, MEM_RELEASE);
    g_ws_scratch = buf;
    g_ws_scratch_cap = pixels;
    return g_ws_scratch;
}

int32_t __cdecl ws_get_hud_scale(void) {
    uint32_t sw = *(volatile uint32_t *)0x004F97ECu;
    uint32_t sh = *(volatile uint32_t *)0x004F97F0u;
    int32_t s = g_ws_hud_scale_cfg;
    if (s <= 0) {
        if (sw >= 2560u) s = 2;
        else s = 1;
    }
    if (s < 1) s = 1;
    if (s > 3) s = 3;
    int32_t max_s = (int32_t)(sh / 420u);
    if (max_s < 1) max_s = 1;
    if (s > max_s) s = max_s;
    return s;
}

int32_t __cdecl ws_get_minimap_scale(void) {
    uint32_t sw = *(volatile uint32_t *)0x004F97ECu;
    uint32_t sh = *(volatile uint32_t *)0x004F97F0u;
    int32_t s = g_ws_mm_scale_cfg;
    if (s <= 0) {
        if (sw >= 3840u) s = 4;      /* 4K: 4x (~560x560 px, 2x bigger than before) */
        else if (sw >= 2560u) s = 3; /* 1440p: 3x */
        else if (sw >= 1920u) s = 2; /* 1080p: 2x */
        else s = 1;
    }
    if (s < 1) s = 1;
    if (s > 6) s = 6;
    int32_t base_h = *(volatile int32_t *)0x005FBE78u;
    if (base_h > 0 && sh > 0) {
        int32_t max_s = (int32_t)((sh * 55u) / (100u * (uint32_t)base_h));
        if (max_s < 1) max_s = 1;
        if (s > max_s) s = max_s;
    }
    return s;
}

int32_t __cdecl ws_should_hide_border(void) {
    if (!g_ws_hide_border) return 0;
    uint32_t sw = *(volatile uint32_t *)0x004F97ECu;
    uint32_t sh = *(volatile uint32_t *)0x004F97F0u;
    return (sw != 1280u || sh != 1024u) ? 1 : 0;
}

static void ws_get_desktop_metrics(uint32_t *out_raw_w, uint32_t *out_raw_h,
                                   uint32_t *out_16x9_w, uint32_t *out_16x9_h) {
    if (!g_ws_has_desk) {
        uint32_t dw = 0, dh = 0;
        DEVMODEA dm;

        /* 1. Prefer ENUM_REGISTRY_SETTINGS (-2): always returns the real physical monitor
         *    desktop resolution even after DirectDraw / cnc-ddraw mode switches! */
        memset(&dm, 0, sizeof(dm));
        dm.dmSize = sizeof(dm);
        if (EnumDisplaySettingsA(NULL, ENUM_REGISTRY_SETTINGS, &dm) &&
            dm.dmPelsWidth >= WS_MIN_W && dm.dmPelsHeight >= WS_MIN_H) {
            dw = (uint32_t)dm.dmPelsWidth;
            dh = (uint32_t)dm.dmPelsHeight;
        }

        /* 2. Also check ENUM_CURRENT_SETTINGS (-1) and keep the larger (in case registry
         *    setting is unset or smaller than active desktop). */
        memset(&dm, 0, sizeof(dm));
        dm.dmSize = sizeof(dm);
        if (EnumDisplaySettingsA(NULL, ENUM_CURRENT_SETTINGS, &dm) &&
            dm.dmPelsWidth > dw && dm.dmPelsHeight >= WS_MIN_H) {
            dw = (uint32_t)dm.dmPelsWidth;
            dh = (uint32_t)dm.dmPelsHeight;
        }

        /* 3. Fallback to GetSystemMetrics if both failed */
        if (dw < WS_MIN_W || dh < WS_MIN_H) {
            int sx = GetSystemMetrics(SM_CXSCREEN);
            int sy = GetSystemMetrics(SM_CYSCREEN);
            dw = (sx >= (int)WS_MIN_W) ? (uint32_t)sx : WS_DEF_W;
            dh = (sy >= (int)WS_MIN_H) ? (uint32_t)sy : WS_DEF_H;
        }

        /* Fit largest 16:9 resolution inside the physical desktop */
        uint32_t fw, fh;
        if (dw * 9u >= dh * 16u) {
            fh = dh;
            fw = (dh * 16u) / 9u;
        } else {
            fw = dw;
            fh = (dw * 9u) / 16u;
        }

        if (fw < WS_MIN_W) fw = WS_MIN_W;
        if (fw > WS_MAX_W) fw = WS_MAX_W;
        if (fh < WS_MIN_H) fh = WS_MIN_H;
        if (fh > WS_MAX_H) fh = WS_MAX_H;
        fw &= ~7u;
        fh &= ~3u;

        g_ws_desk_w   = dw;
        g_ws_desk_h   = dh;
        g_ws_fit_w    = fw;
        g_ws_fit_h    = fh;
        g_ws_has_desk = 1;
    }

    if (out_raw_w)  *out_raw_w  = g_ws_desk_w;
    if (out_raw_h)  *out_raw_h  = g_ws_desk_h;
    if (out_16x9_w) *out_16x9_w = g_ws_fit_w;
    if (out_16x9_h) *out_16x9_h = g_ws_fit_h;
}

static void ws_save_resolution(uint32_t w, uint32_t h) {
    char buf_w[16], buf_h[16];
    wsprintfA(buf_w, "%lu", (unsigned long)w);
    wsprintfA(buf_h, "%lu", (unsigned long)h);
    WritePrivateProfileStringA("Grafik", "WidescreenBreite", buf_w, g_ws_ini_path);
    WritePrivateProfileStringA("Grafik", "WidescreenHoehe",  buf_h, g_ws_ini_path);
}

void __cdecl ws_apply_resolution(void) {
    if (GetPrivateProfileIntA("Grafik", "WidescreenAktiv", 0, g_ws_ini_path) == 0) {
        return;
    }

    /* Capture true physical desktop resolution early (before DirectDraw/cnc-ddraw switches modes) */
    ws_get_desktop_metrics(NULL, NULL, NULL, NULL);

    if (!g_ws_has_cur) {
        uint32_t desk_w = 0, desk_h = 0, fit_w = WS_DEF_W, fit_h = WS_DEF_H;
        ws_get_desktop_metrics(&desk_w, &desk_h, &fit_w, &fit_h);

        uint32_t w = (uint32_t)GetPrivateProfileIntA("Grafik", "WidescreenBreite", 0, g_ws_ini_path);
        uint32_t h = (uint32_t)GetPrivateProfileIntA("Grafik", "WidescreenHoehe",  0, g_ws_ini_path);
        int need_save = 0;

        if (w == 0u || h == 0u) {
            /* First launch / Auto: start at native desktop resolution (16:9) and persist */
            w = fit_w;
            h = fit_h;
            need_save = 1;
        } else if (w > desk_w || h > desk_h) {
            /* Saved resolution exceeds current monitor: clamp to current monitor in 16:9 */
            w = fit_w;
            h = fit_h;
            need_save = 1;
        }

        if (w < WS_MIN_W) w = WS_MIN_W;
        if (w > WS_MAX_W) w = WS_MAX_W;
        if (h < WS_MIN_H) h = WS_MIN_H;
        if (h > WS_MAX_H) h = WS_MAX_H;

        /* Align width to 8 px (fast_copy_screen 64-bit loop) and height to 4 px. */
        w &= ~7u;
        h &= ~3u;

        if (need_save) {
            ws_save_resolution(w, h);
        }

        g_ws_cur_w    = w;
        g_ws_cur_h    = h;
        g_ws_zoom_idx = ws_nearest_zoom_idx(w);
        g_ws_has_cur  = 1;
    }

    *(volatile uint32_t *)0x004F97ECu = g_ws_cur_w; /* screen_w */
    *(volatile uint32_t *)0x004F97F0u = g_ws_cur_h; /* screen_h */
}

/* =========================================================================
 * 16-bit Pixel Format Helpers, RLE Sprite Scaler, Bitmap Scaler & Bilinear
 * ========================================================================= */

static inline void ws_decode_sprite16_pal(const uint8_t *sprite, uint16_t lut[256]) {
    uint32_t pal_off = *(const uint32_t *)(sprite + 0);
    const uint8_t *p = sprite + pal_off;
    uint16_t pal_bytes = *(const uint16_t *)p;
    p += 2;
    uint32_t count = (uint32_t)pal_bytes >> 1;
    if (count > 224u) count = 224u;
    uint32_t fmt = (*(volatile uint32_t *)0x0050241Cu) & 3u;
    for (uint32_t i = 0; i < count; ++i) {
        uint16_t c = *(const uint16_t *)(p + i * 2);
        if (fmt == 0u) {
            lut[0x20u + i] = c;
        } else if (fmt == 2u || fmt == 3u) {
            /* BGR565 */
            lut[0x20u + i] = (uint16_t)(((c & 0x001Fu) << 11) | ((c << 1) & 0x07E0u) | ((c >> 10) & 0x001Fu));
        } else {
            /* RGB565 */
            lut[0x20u + i] = (uint16_t)(((c << 1) & 0xFFC0u) | (c & 0x001Fu));
        }
    }
}

static inline uint16_t ws_blend_px(uint16_t src, uint16_t dst, int32_t mode,
                                   uint16_t m_half, uint16_t m_quarter, uint16_t m_eighth) {
    switch (mode) {
    case 0: /* 1/8 src + 7/8 dst */
        return (uint16_t)((dst - ((dst & m_eighth) >> 3)) + ((src & m_eighth) >> 3));
    case 1: /* 3/8 src + 5/8 dst */
        return (uint16_t)(((dst & m_half) >> 1) + ((dst & m_eighth) >> 3)
                        + ((src & m_quarter) >> 2) + ((src & m_eighth) >> 3));
    case 2: /* 4/8 src + 4/8 dst */
        return (uint16_t)(((src & m_half) >> 1) + ((dst & m_half) >> 1));
    case 3: /* 5/8 src + 3/8 dst */
        return (uint16_t)(((dst & m_quarter) >> 2) + ((dst & m_eighth) >> 3)
                        + ((src & m_half) >> 1) + ((src & m_eighth) >> 3));
    case 4: /* 7/8 src + 1/8 dst */
        return (uint16_t)((src - ((src & m_eighth) >> 3)) + ((dst & m_eighth) >> 3));
    default:
        return src;
    }
}

static void ws_call_orig_std_blit(int32_t x, int32_t y, const uint8_t *sprite) {
    __asm__ __volatile__(
        "call *%%esi\n\t"
        :
        : "a"(x), "d"(y), "b"(sprite), "S"(0x004C2E99u)
        : "ecx", "edi", "cc", "memory"
    );
}

/* Integer-scaled 16-bit RLE sprite blitter (supports optional left crop for R1 compass). */
static void ws_blit_sprite16_scaled(int32_t dst_x, int32_t dst_y,
                                    const uint8_t *sprite,
                                    int32_t scale, int32_t clip_left_src) {
    if (!sprite) return;
    if (scale <= 1 && clip_left_src <= 0) {
        ws_call_orig_std_blit(dst_x, dst_y, sprite);
        return;
    }

    uint8_t *fb = (uint8_t *)(*(volatile uintptr_t *)0x0050240Cu);
    if (!fb) return;
    int32_t fb_stride = *(volatile int32_t *)0x005023E4u;
    int32_t sw = *(volatile int32_t *)0x004F97ECu;
    int32_t sh = *(volatile int32_t *)0x004F97F0u;
    if (fb_stride <= 0 || sw <= 0 || sh <= 0) return;

    uint16_t lut[256];
    memset(lut, 0, sizeof(lut));
    ws_decode_sprite16_pal(sprite, lut);

    int32_t spr_w = (int32_t)(*(const uint16_t *)(sprite + 8));
    int32_t spr_h = (int32_t)(*(const uint16_t *)(sprite + 10));
    int32_t hot_x = (int32_t)(*(const int16_t *)(sprite + 12));
    int32_t hot_y = (int32_t)(*(const int16_t *)(sprite + 14));
    dst_x -= hot_x * scale;
    dst_y -= hot_y * scale;

    uint16_t m_half = *(volatile uint16_t *)0x00516921u;
    uint32_t pal_off = *(const uint32_t *)(sprite + 0);
    const uint8_t *src = sprite + 0x10;
    const uint8_t *src_end = (pal_off > 0x10u) ? (sprite + pal_off) : src;

    for (int32_t sy = 0; sy < spr_h; ++sy) {
        int32_t dy0 = dst_y + sy * scale;
        int32_t sx = 0;
        while (sx < spr_w && src + 2 <= src_end) {
            uint16_t cmd = (uint16_t)src[0] | ((uint16_t)src[1] << 8);
            src += 2;
            int32_t cnt = (int32_t)(cmd & 0x7Fu);
            uint8_t val = (uint8_t)(cmd >> 8);

            if ((cmd & 0x80u) == 0u) {
                if (val == 0u) {
                    sx += cnt;
                } else if (val < 0x20u) {
                    for (int32_t i = 0; i < cnt; ++i, ++sx) {
                        if (sx < clip_left_src) continue;
                        int32_t dx0 = dst_x + (sx - clip_left_src) * scale;
                        for (int32_t oy = 0; oy < scale; ++oy) {
                            int32_t dy = dy0 + oy;
                            if ((uint32_t)dy >= (uint32_t)sh) continue;
                            uint16_t *row = (uint16_t *)(fb + dy * fb_stride);
                            for (int32_t ox = 0; ox < scale; ++ox) {
                                int32_t dx = dx0 + ox;
                                if ((uint32_t)dx < (uint32_t)sw) {
                                    row[dx] = (uint16_t)((row[dx] & m_half) >> 1);
                                }
                            }
                        }
                    }
                } else {
                    uint16_t col = lut[val];
                    for (int32_t i = 0; i < cnt; ++i, ++sx) {
                        if (sx < clip_left_src) continue;
                        int32_t dx0 = dst_x + (sx - clip_left_src) * scale;
                        for (int32_t oy = 0; oy < scale; ++oy) {
                            int32_t dy = dy0 + oy;
                            if ((uint32_t)dy >= (uint32_t)sh) continue;
                            uint16_t *row = (uint16_t *)(fb + dy * fb_stride);
                            for (int32_t ox = 0; ox < scale; ++ox) {
                                int32_t dx = dx0 + ox;
                                if ((uint32_t)dx < (uint32_t)sw) {
                                    row[dx] = col;
                                }
                            }
                        }
                    }
                }
            } else {
                src -= 1;
                for (int32_t i = 0; i < cnt && src < src_end; ++i, ++sx) {
                    uint8_t idx = *src++;
                    if (sx < clip_left_src) continue;
                    uint16_t col = lut[idx];
                    int32_t dx0 = dst_x + (sx - clip_left_src) * scale;
                    for (int32_t oy = 0; oy < scale; ++oy) {
                        int32_t dy = dy0 + oy;
                        if ((uint32_t)dy >= (uint32_t)sh) continue;
                        uint16_t *row = (uint16_t *)(fb + dy * fb_stride);
                        for (int32_t ox = 0; ox < scale; ++ox) {
                            int32_t dx = dx0 + ox;
                            if ((uint32_t)dx < (uint32_t)sw) {
                                row[dx] = col;
                            }
                        }
                    }
                }
            }
        }
    }
}

void __cdecl ws_draw_hourglass_scaled(int32_t x, int32_t y, const uint8_t *sprite) {
    if (!sprite) return;
    int32_t scale = ws_get_hud_scale();
    ws_blit_sprite16_scaled(x, y, sprite, scale, 0);
    combat_hud_draw_16bit();
}

void __cdecl ws_draw_compass_scaled(int32_t x, int32_t y, const uint8_t *sprite) {
    if (!sprite) return;
    int32_t scale = ws_get_hud_scale();
    int32_t spr_w = (int32_t)(*(const uint16_t *)(sprite + 8));
    int32_t spr_h = (int32_t)(*(const uint16_t *)(sprite + 10));
    int32_t crop_left = 0;
    /* R1 compass (148x137) includes a 13 px stub of the top frame bar on rows 0..50. */
    if (ws_should_hide_border() && spr_w == 148 && spr_h == 137) {
        crop_left = 13;
    }
    int32_t draw_w = (spr_w - crop_left) * scale;
    int32_t sw = *(volatile int32_t *)0x004F97ECu;
    int32_t dx = (scale > 1 || crop_left > 0) ? (sw - draw_w) : x;
    ws_blit_sprite16_scaled(dx, y, sprite, scale, crop_left);
}

/* Aspect-preserving 16-bit bilinear scaler (supports RGB555, RGB565, BGR565). */
static void ws_bilinear_scale_16(const uint16_t *src, int32_t src_w, int32_t src_h, int32_t src_stride_px,
                                 uint16_t *dst, int32_t dst_x, int32_t dst_y,
                                 int32_t dst_w, int32_t dst_h, int32_t dst_stride_px) {
    if (!src || !dst || src_w <= 0 || src_h <= 0 || dst_w <= 0 || dst_h <= 0) return;

    int32_t is_565 = ((*(volatile uint32_t *)0x0050241Cu) & 3u) != 0u;
    uint32_t x_step = (src_w > 1 && dst_w > 1) ? (((uint32_t)(src_w - 1) << 16) / (uint32_t)(dst_w - 1)) : 0u;
    uint32_t y_step = (src_h > 1 && dst_h > 1) ? (((uint32_t)(src_h - 1) << 16) / (uint32_t)(dst_h - 1)) : 0u;

    uint32_t yf = 0u;
    for (int32_t dy = 0; dy < dst_h; ++dy, yf += y_step) {
        int32_t sy0 = (int32_t)(yf >> 16);
        int32_t sy1 = (sy0 + 1 < src_h) ? (sy0 + 1) : sy0;
        uint32_t wy1 = (yf >> 8) & 0xFFu;
        uint32_t wy0 = 256u - wy1;

        const uint16_t *srow0 = src + sy0 * src_stride_px;
        const uint16_t *srow1 = src + sy1 * src_stride_px;
        uint16_t *drow = dst + (dst_y + dy) * dst_stride_px + dst_x;

        uint32_t xf = 0u;
        if (is_565) {
            for (int32_t dx = 0; dx < dst_w; ++dx, xf += x_step) {
                int32_t sx0 = (int32_t)(xf >> 16);
                int32_t sx1 = (sx0 + 1 < src_w) ? (sx0 + 1) : sx0;
                uint32_t wx1 = (xf >> 8) & 0xFFu;
                uint32_t wx0 = 256u - wx1;

                uint32_t p00 = srow0[sx0], p01 = srow0[sx1];
                uint32_t p10 = srow1[sx0], p11 = srow1[sx1];

                uint32_t w00 = wx0 * wy0, w01 = wx1 * wy0;
                uint32_t w10 = wx0 * wy1, w11 = wx1 * wy1;

                uint32_t r = ((((p00 >> 11) & 31u) * w00) + (((p01 >> 11) & 31u) * w01)
                            + (((p10 >> 11) & 31u) * w10) + (((p11 >> 11) & 31u) * w11) + 32768u) >> 16;
                uint32_t g = ((((p00 >> 5)  & 63u) * w00) + (((p01 >> 5)  & 63u) * w01)
                            + (((p10 >> 5)  & 63u) * w10) + (((p11 >> 5)  & 63u) * w11) + 32768u) >> 16;
                uint32_t b = (((p00 & 31u) * w00) + ((p01 & 31u) * w01)
                            + ((p10 & 31u) * w10) + ((p11 & 31u) * w11) + 32768u) >> 16;

                drow[dx] = (uint16_t)((r << 11) | (g << 5) | b);
            }
        } else {
            for (int32_t dx = 0; dx < dst_w; ++dx, xf += x_step) {
                int32_t sx0 = (int32_t)(xf >> 16);
                int32_t sx1 = (sx0 + 1 < src_w) ? (sx0 + 1) : sx0;
                uint32_t wx1 = (xf >> 8) & 0xFFu;
                uint32_t wx0 = 256u - wx1;

                uint32_t p00 = srow0[sx0], p01 = srow0[sx1];
                uint32_t p10 = srow1[sx0], p11 = srow1[sx1];

                uint32_t w00 = wx0 * wy0, w01 = wx1 * wy0;
                uint32_t w10 = wx0 * wy1, w11 = wx1 * wy1;

                uint32_t r = ((((p00 >> 10) & 31u) * w00) + (((p01 >> 10) & 31u) * w01)
                            + (((p10 >> 10) & 31u) * w10) + (((p11 >> 10) & 31u) * w11) + 32768u) >> 16;
                uint32_t g = ((((p00 >> 5)  & 31u) * w00) + (((p01 >> 5)  & 31u) * w01)
                            + (((p10 >> 5)  & 31u) * w10) + (((p11 >> 5)  & 31u) * w11) + 32768u) >> 16;
                uint32_t b = (((p00 & 31u) * w00) + ((p01 & 31u) * w01)
                            + ((p10 & 31u) * w10) + ((p11 & 31u) * w11) + 32768u) >> 16;

                drow[dx] = (uint16_t)((r << 10) | (g << 5) | b);
            }
        }
    }
}

/* Scales a centered (src_w x src_h) region in g_fb_ptr aspect-preserving to target box. */
static void ws_upscale_centered_fb_region(int32_t src_w, int32_t src_h, int32_t max_dst_w, int32_t max_dst_h, int32_t y_bias) {
    if (!g_ws_fs_scale) return;
    if ((*(volatile uint32_t *)0x004F97F4u) != 16u) return;

    uint8_t *fb = (uint8_t *)(*(volatile uintptr_t *)0x0050240Cu);
    int32_t fb_stride = *(volatile int32_t *)0x005023E4u;
    int32_t sw = *(volatile int32_t *)0x004F97ECu;
    int32_t sh = *(volatile int32_t *)0x004F97F0u;
    if (!fb || fb_stride <= 0 || src_w <= 0 || src_h <= 0 || sw <= 0 || sh <= 0) return;
    if (src_w > sw) src_w = sw;
    if (src_h > sh) src_h = sh;
    if (max_dst_w > sw) max_dst_w = sw;
    if (max_dst_h > sh) max_dst_h = sh;
    if (max_dst_w <= src_w && max_dst_h <= src_h) return;

    /* Aspect-preserving fit into max_dst_w x max_dst_h */
    int32_t dst_w = max_dst_w;
    int32_t dst_h = (int32_t)(((int64_t)src_h * max_dst_w) / src_w);
    if (dst_h > max_dst_h) {
        dst_h = max_dst_h;
        dst_w = (int32_t)(((int64_t)src_w * max_dst_h) / src_h);
    }
    if (dst_w <= src_w && dst_h <= src_h) return;

    uint16_t *scratch = ws_ensure_scratch((size_t)src_w * (size_t)src_h);
    if (!scratch) return;

    int32_t sx0 = (sw - src_w) / 2;
    int32_t sy0 = (sh - src_h) / 2;
    for (int32_t y = 0; y < src_h; ++y) {
        const uint16_t *srow = (const uint16_t *)(fb + (sy0 + y) * fb_stride) + sx0;
        memcpy(scratch + y * src_w, srow, (size_t)src_w * sizeof(uint16_t));
    }

    /* Clear full framebuffer to black before writing scaled image. */
    for (int32_t y = 0; y < sh; ++y) {
        memset(fb + y * fb_stride, 0, (size_t)sw * sizeof(uint16_t));
    }

    int32_t dx0 = (sw - dst_w) / 2;
    int32_t dy0 = (max_dst_h - dst_h) / 2 + y_bias;
    if (dy0 < 0) dy0 = 0;
    if (dy0 + dst_h > sh) dy0 = sh - dst_h;
    if (dx0 < 0) dx0 = 0;

    ws_bilinear_scale_16(scratch, src_w, src_h, src_w,
                         (uint16_t *)fb, dx0, dy0, dst_w, dst_h, fb_stride / 2);
}

void __cdecl ws_draw_crest_scaled(int32_t x, int32_t y, const uint8_t *sprite) {
    ws_call_orig_std_blit(x, y, sprite);
    if (!sprite || !g_ws_fs_scale) return;
    int32_t sw = *(volatile int32_t *)0x004F97ECu;
    int32_t sh = *(volatile int32_t *)0x004F97F0u;
    if (sw <= 800 && sh <= 600) return;
    int32_t spr_w = (int32_t)(*(const uint16_t *)(sprite + 8));
    int32_t spr_h = (int32_t)(*(const uint16_t *)(sprite + 10));
    /* Leave 110 px at the bottom for crisp GDI status text. */
    int32_t avail_h = (sh > 160) ? (sh - 110) : sh;
    ws_upscale_centered_fb_region(spr_w, spr_h, sw, avail_h, 20);
}

void __cdecl ws_draw_fullscreen_sprite_scaled(int32_t x, int32_t y, const uint8_t *sprite) {
    ws_call_orig_std_blit(x, y, sprite);
    if (!sprite || !g_ws_fs_scale) return;
    int32_t sw = *(volatile int32_t *)0x004F97ECu;
    int32_t sh = *(volatile int32_t *)0x004F97F0u;
    if (sw <= 800 && sh <= 600) return;
    int32_t spr_w = (int32_t)(*(const uint16_t *)(sprite + 8));
    int32_t spr_h = (int32_t)(*(const uint16_t *)(sprite + 10));
    ws_upscale_centered_fb_region(spr_w, spr_h, sw, sh, 0);
}

typedef BOOL (WINAPI *ws_stretchblt_fn)(
    HDC, int, int, int, int, HDC, int, int, int, int, DWORD);
typedef BOOL (WINAPI *ws_patblt_fn)(HDC, int, int, int, int, DWORD);

static BOOL WINAPI ws_stretchblt_aspect_hook(
    HDC hdcDest, int xDest, int yDest, int wDest, int hDest,
    HDC hdcSrc,  int xSrc,  int ySrc,  int wSrc,  int hSrc,
    DWORD rop)
{
    ws_stretchblt_fn orig_sb = *(ws_stretchblt_fn *)0x00608548u;
    if (!orig_sb) return FALSE;
    if (xDest == 0 && yDest == 0 && wDest >= 640 && hDest >= 480 && wSrc >= 320 && hSrc >= 200) {
        int fit_w = wDest;
        int fit_h = (int)(((int64_t)hSrc * wDest) / wSrc);
        if (fit_h > hDest) {
            fit_h = hDest;
            fit_w = (int)(((int64_t)wSrc * hDest) / hSrc);
        }
        if (fit_w < wDest || fit_h < hDest) {
            int nx = (wDest - fit_w) / 2;
            int ny = (hDest - fit_h) / 2;
            ws_patblt_fn orig_pb = *(ws_patblt_fn *)0x00608550u;
            if (orig_pb) {
                orig_pb(hdcDest, 0, 0, wDest, hDest, BLACKNESS);
            } else {
                PatBlt(hdcDest, 0, 0, wDest, hDest, BLACKNESS);
            }
            SetStretchBltMode(hdcDest, HALFTONE);
            return orig_sb(hdcDest, nx, ny, fit_w, fit_h,
                           hdcSrc, xSrc, ySrc, wSrc, hSrc, rop);
        }
    }
    return orig_sb(hdcDest, xDest, yDest, wDest, hDest,
                   hdcSrc, xSrc, ySrc, wSrc, hSrc, rop);
}

static void ws_install_stretchblt_call_hook(void) {
    /* Patch CALL DWORD PTR [0x00608548] at 0x004816ED directly (6 bytes -> E8 rel32 + 90)
     * so cnc-ddraw IAT hooking cannot overwrite our 4:3 pillarbox wrapper. */
    static const uint8_t exp[6] = { 0xFF, 0x15, 0x48, 0x85, 0x60, 0x00 };
    uint8_t *addr = (uint8_t *)0x004816EDu;
    MEMORY_BASIC_INFORMATION mbi;
    if (!VirtualQuery(addr, &mbi, sizeof(mbi)) || mbi.State != MEM_COMMIT) return;
    for (size_t i = 0; i < sizeof(exp); ++i) {
        if (addr[i] != exp[i]) return;
    }
    DWORD old_prot = 0, dummy = 0;
    if (VirtualProtect(addr, 6, PAGE_EXECUTE_READWRITE, &old_prot)) {
        int32_t rel = (int32_t)((uintptr_t)&ws_stretchblt_aspect_hook - ((uintptr_t)addr + 5u));
        addr[0] = 0xE8;
        addr[1] = (uint8_t)(rel & 0xFF);
        addr[2] = (uint8_t)((rel >> 8) & 0xFF);
        addr[3] = (uint8_t)((rel >> 16) & 0xFF);
        addr[4] = (uint8_t)((rel >> 24) & 0xFF);
        addr[5] = 0x90;
        VirtualProtect(addr, 6, old_prot, &dummy);
        FlushInstructionCache(GetCurrentProcess(), addr, 6);
    }
}

void __cdecl ws_upscale_result_screen_800x600(void) {
    if (!g_ws_fs_scale) return;
    int32_t sw = *(volatile int32_t *)0x004F97ECu;
    int32_t sh = *(volatile int32_t *)0x004F97F0u;
    if (sw <= 800 && sh <= 600) return;
    ws_upscale_centered_fb_region(800, 600, sw, sh, 0);
}

/* =========================================================================
 * Scaled HUD Panel / Minimap Blitters & Clamped Viewport Box
 * ========================================================================= */

static void ws_blit_bitmap_scaled_16(uint8_t *dst_fb, const uint8_t *src_px,
                                     int32_t dst_x, int32_t dst_y,
                                     int32_t w, int32_t h,
                                     int32_t src_pitch, int32_t mode,
                                     int32_t scale) {
    if (!dst_fb || !src_px || w <= 0 || h <= 0 || scale <= 0) return;
    int32_t sw = *(volatile int32_t *)0x004F97ECu;
    int32_t sh = *(volatile int32_t *)0x004F97F0u;
    int32_t dst_pitch = *(volatile int32_t *)0x005F8794u;
    if (dst_pitch <= 0 || sw <= 0 || sh <= 0) return;

    uint16_t ckey = *(volatile uint16_t *)0x005F8BC0u;
    uint16_t m_half    = *(volatile uint16_t *)0x00516921u;
    uint16_t m_quarter = *(volatile uint16_t *)0x00516925u;
    uint16_t m_eighth  = *(volatile uint16_t *)0x00516929u;
    int32_t opaque = (mode < 0 || mode > 4);

    for (int32_t sy = 0; sy < h; ++sy) {
        const uint16_t *srow = (const uint16_t *)(src_px + sy * src_pitch);
        int32_t dy0 = dst_y + sy * scale;
        if (dy0 >= sh) break;
        if (dy0 + scale <= 0) continue;

        for (int32_t oy = 0; oy < scale; ++oy) {
            int32_t dy = dy0 + oy;
            if ((uint32_t)dy >= (uint32_t)sh) continue;
            uint16_t *drow = (uint16_t *)(dst_fb + dy * dst_pitch);

            for (int32_t sx = 0; sx < w; ++sx) {
                uint16_t col = srow[sx];
                if (col == ckey) continue;
                int32_t dx0 = dst_x + sx * scale;
                for (int32_t ox = 0; ox < scale; ++ox) {
                    int32_t dx = dx0 + ox;
                    if ((uint32_t)dx < (uint32_t)sw) {
                        drow[dx] = opaque ? col : ws_blend_px(col, drow[dx], mode, m_half, m_quarter, m_eighth);
                    }
                }
            }
        }
    }
}

void __cdecl ws_blit_bottom_left_scaled(
    uint8_t *dst_fb, const uint8_t *src_hdr, const uint8_t *src_px,
    int32_t dst_x, int32_t dst_y, int32_t w, int32_t h,
    int32_t src_pitch, int32_t mode) {
    int32_t scale = ws_get_hud_scale();
    if (scale <= 1 || (*(volatile uint32_t *)0x004F97F4u) != 16u) {
        ((ws_orig_blit_fn)0x00480E45u)(dst_fb, src_hdr, src_px, dst_x, dst_y, w, h, src_pitch, mode);
        return;
    }
    int32_t sh = *(volatile int32_t *)0x004F97F0u;
    ws_blit_bitmap_scaled_16(dst_fb, src_px, 0, sh - h * scale, w, h, src_pitch, mode, scale);
}

void __cdecl ws_blit_bottom_right_scaled(
    uint8_t *dst_fb, const uint8_t *src_hdr, const uint8_t *src_px,
    int32_t dst_x, int32_t dst_y, int32_t w, int32_t h,
    int32_t src_pitch, int32_t mode) {
    int32_t scale = ws_get_hud_scale();
    if (scale <= 1 || (*(volatile uint32_t *)0x004F97F4u) != 16u) {
        ((ws_orig_blit_fn)0x00480E45u)(dst_fb, src_hdr, src_px, dst_x, dst_y, w, h, src_pitch, mode);
        return;
    }
    int32_t sw = *(volatile int32_t *)0x004F97ECu;
    int32_t sh = *(volatile int32_t *)0x004F97F0u;
    ws_blit_bitmap_scaled_16(dst_fb, src_px, sw - w * scale, sh - h * scale, w, h, src_pitch, mode, scale);
}

void __cdecl ws_blit_minimap_scaled(
    uint8_t *dst_fb, const uint8_t *src_hdr, const uint8_t *src_px,
    int32_t dst_x, int32_t dst_y, int32_t w, int32_t h,
    int32_t src_pitch, int32_t mode) {
    int32_t scale = ws_get_minimap_scale();
    if (scale <= 1 || (*(volatile uint32_t *)0x004F97F4u) != 16u) {
        ((ws_orig_blit_fn)0x00480E45u)(dst_fb, src_hdr, src_px, dst_x, dst_y, w, h, src_pitch, mode);
        return;
    }
    /* Trim outer 12 px of the 20 px top/left border when scaled >= 3x so the frame stays sleek */
    int32_t crop = (scale >= 3 && w > 32 && h > 32) ? 12 : 0;
    const uint8_t *c_src = src_px + crop * src_pitch + crop * 2;
    int32_t cw = w - crop;
    int32_t ch = h - crop;
    int32_t sw = *(volatile int32_t *)0x004F97ECu;
    int32_t sh = *(volatile int32_t *)0x004F97F0u;
    ws_blit_bitmap_scaled_16(dst_fb, c_src, sw - cw * scale, sh - ch * scale, cw, ch, src_pitch, mode, scale);
}

static void ws_clamp_view_pair(int32_t *io_vx, int32_t *io_vy) {
    int32_t sw    = *(volatile int32_t *)0x004F97ECu;
    int32_t sh    = *(volatile int32_t *)0x004F97F0u;
    int32_t map_w = *(volatile int32_t *)0x005F1ED0u;
    int32_t map_h = *(volatile int32_t *)0x005F1ED4u;
    int32_t vx    = *io_vx;
    int32_t vy    = *io_vy;

    if (map_w > 0 && sw > 0) {
        int32_t min_vx = 0x1C0;
        int32_t max_vx = (map_w + 7) * 56 + 27 - sw;
        if (max_vx < min_vx) {
            vx = (min_vx + max_vx) / 2;
        } else {
            if (vx < min_vx) vx = min_vx;
            if (vx > max_vx) vx = max_vx;
        }
    }
    if (map_h > 0 && sh > 0) {
        int32_t min_vy = 0x170;
        int32_t max_vy = (map_h + 7) * 46 + 32 - sh;
        if (max_vy < min_vy) {
            vy = (min_vy + max_vy) / 2;
        } else {
            if (vy < min_vy) vy = min_vy;
            if (vy > max_vy) vy = max_vy;
        }
    }

    *io_vx = vx;
    *io_vy = vy;
}

int32_t __cdecl ws_clamp_view(void) {
    int32_t vx = (int32_t)(*(volatile int16_t *)0x004F97E0u);
    int32_t vy = (int32_t)(*(volatile int16_t *)0x004F97E4u);
    int32_t new_vx = vx;
    int32_t new_vy = vy;
    ws_clamp_view_pair(&new_vx, &new_vy);
    int32_t changed = 0;
    if (new_vx != vx) {
        *(volatile int16_t *)0x004F97E0u = (int16_t)new_vx;
        changed = 1;
    }
    if (new_vy != vy) {
        *(volatile int16_t *)0x004F97E4u = (int16_t)new_vy;
        changed = 1;
    }
    return changed;
}

void __cdecl ws_set_centered_view(int32_t world_x, int32_t world_y) {
    int32_t vx = world_x;
    int32_t vy = world_y;
    if ((*(volatile uint8_t *)0x004FA1F4u & 2u) == 0u) {
        int32_t sw = *(volatile int32_t *)0x004F97ECu;
        int32_t sh = *(volatile int32_t *)0x004F97F0u;
        if (sw > 0 && sh > 0) {
            /* Original center_on_hex places target hex at fixed (448, 368).
             * Shift to true viewport center (screen_w/2, screen_h/2). */
            vx += 448 - sw / 2;
            vy += 368 - sh / 2;
        }
        ws_clamp_view_pair(&vx, &vy);
    }
    *(volatile int16_t *)0x004F97E0u = (int16_t)vx;
    *(volatile int16_t *)0x004F97E4u = (int16_t)vy;
}

/* Draws the minimap viewport darkening box scaled by hud_scale AND strictly clamped! */
void __cdecl ws_draw_minimap_vpbox(int32_t view_x, int32_t view_y) {
    int32_t map_w = *(volatile int32_t *)0x005F1ED0u;
    int32_t map_h = *(volatile int32_t *)0x005F1ED4u;
    if (map_w <= 0 || map_h <= 0) return;

    uint8_t *fb = (uint8_t *)(*(volatile uintptr_t *)0x004F99E0u);
    int32_t pitch = *(volatile int32_t *)0x005F8794u;
    int32_t sw = *(volatile int32_t *)0x004F97ECu;
    int32_t sh = *(volatile int32_t *)0x004F97F0u;
    if (!fb || pitch <= 0 || sw <= 0 || sh <= 0) return;

    int32_t scale = ws_get_minimap_scale();
    int32_t inner_w = (*(volatile int32_t *)0x005FBE48u
                     + *(volatile int32_t *)0x004F9A40u
                     - *(volatile int32_t *)0x004F9A48u) * scale;
    int32_t inner_h = (*(volatile int32_t *)0x005FBE78u
                     + *(volatile int32_t *)0x004F9A44u
                     - *(volatile int32_t *)0x004F9A48u) * scale;
    if (inner_w <= 0 || inner_h <= 0) return;

    int32_t mm_left = sw - inner_w;
    int32_t mm_top  = sh - inner_h;

    int32_t map_pw = map_w * 56;
    int32_t map_ph = map_h * 46;
    int32_t bx = mm_left + (int32_t)(((int64_t)(view_x - 448) * inner_w) / map_pw);
    int32_t by = mm_top  + (int32_t)(((int64_t)(view_y - 368) * inner_h) / map_ph);
    int32_t bw = (int32_t)(((int64_t)sw * inner_w) / map_pw);
    int32_t bh = (int32_t)(((int64_t)sh * inner_h) / map_ph);

    /* Strict clamping inside both minimap inner rect and screen framebuffer! */
    int32_t bx0 = bx;
    int32_t by0 = by;
    int32_t bx1 = bx + bw;
    int32_t by1 = by + bh;

    int32_t clamp_x0 = (mm_left > 0) ? mm_left : 0;
    int32_t clamp_y0 = (mm_top  > 0) ? mm_top  : 0;
    if (bx0 < clamp_x0) bx0 = clamp_x0;
    if (by0 < clamp_y0) by0 = clamp_y0;
    if (bx1 > sw) bx1 = sw;
    if (by1 > sh) by1 = sh;
    if (bx0 >= bx1 || by0 >= by1) return;

    uint16_t m_half = *(volatile uint16_t *)0x00516921u;
    for (int32_t y = by0; y < by1; ++y) {
        uint16_t *row = (uint16_t *)(fb + y * pitch);
        for (int32_t x = bx0; x < bx1; ++x) {
            row[x] = (uint16_t)((row[x] & m_half) >> 1);
        }
    }
}

/* Hitbox helpers (keep mouse clicks in sync with scaled minimap & unit info panel). */
int32_t __cdecl ws_point_in_minimap(int32_t *out_w, int32_t *out_h) {
    int32_t scale = ws_get_minimap_scale();
    int32_t w = (*(volatile int32_t *)0x005FBE48u
               + *(volatile int32_t *)0x004F9A40u
               - *(volatile int32_t *)0x004F9A48u) * scale;
    int32_t h = (*(volatile int32_t *)0x005FBE78u
               + *(volatile int32_t *)0x004F9A44u
               - *(volatile int32_t *)0x004F9A48u) * scale;
    if (w <= 0 || h <= 0) return 0;
    int32_t sw = *(volatile int32_t *)0x004F97ECu;
    int32_t sh = *(volatile int32_t *)0x004F97F0u;
    int32_t mx = *(volatile int32_t *)0x005F09F0u;
    int32_t my = *(volatile int32_t *)0x005F09F4u;
    if (sw - w < mx && sh - h < my) {
        if (out_w) *out_w = w;
        if (out_h) *out_h = h;
        return 1;
    }
    return 0;
}

int32_t __cdecl ws_point_in_panel0(void) {
    int32_t scale = ws_get_hud_scale();
    int32_t pw = (*(volatile int32_t *)0x005FBE40u) * scale;
    int32_t ph = (*(volatile int32_t *)0x005FBE70u) * scale;
    int32_t sh = *(volatile int32_t *)0x004F97F0u;
    int32_t mx = *(volatile int32_t *)0x005F09F0u;
    int32_t my = *(volatile int32_t *)0x005F09F4u;
    return (mx < pw && sh - ph < my) ? 1 : 0;
}

/* =========================================================================
 * Live Mouse-Wheel Zoom
 * ========================================================================= */

static int ws_handle_mousewheel(HWND hwnd, WPARAM wParam) {
    if (g_ws_in_zoom) return 1;
    if (GetPrivateProfileIntA("Grafik", "WidescreenAktiv", 0, g_ws_ini_path) == 0) return 0;
    if (GetPrivateProfileIntA("Grafik", "MausradZoom", 1, g_ws_ini_path) == 0) return 0;

    /* Only allow live zoom during active map gameplay (no modal dialogs or running animations) */
    if (*(volatile uint32_t *)0x00572BCCu == 0) return 0;
    if (*(volatile int16_t *)0x005D2040u != 0) return 0;
    if ((*(volatile uint32_t *)0x004F9760u & 0x17Bu) != 0) return 0;

    DWORD now = GetTickCount();
    if (now - g_ws_last_zoom_tick < 250u) return 1;

    int16_t delta = (int16_t)((wParam >> 16) & 0xFFFFu);
    if (delta == 0) return 0;

    /* Scroll UP (delta > 0) = zoom IN (smaller res); scroll DOWN (delta < 0) = zoom OUT (larger res) */
    uint32_t desk_w = 0, desk_h = 0, fit_w = WS_DEF_W, fit_h = WS_DEF_H;
    ws_get_desktop_metrics(&desk_w, &desk_h, &fit_w, &fit_h);
    int max_idx = 0;
    for (int i = 0; i < 5; ++i) {
        if (g_ws_zoom_levels[i].w <= desk_w && g_ws_zoom_levels[i].h <= desk_h) {
            max_idx = i;
        }
    }

    int new_idx = g_ws_zoom_idx + (delta > 0 ? -1 : 1);
    if (new_idx < 0) new_idx = 0;
    if (new_idx > max_idx) new_idx = max_idx;
    if (new_idx == g_ws_zoom_idx) return 1;

    g_ws_in_zoom = 1;
    g_ws_last_zoom_tick = now;

    uint32_t old_w  = *(volatile uint32_t *)0x004F97ECu;
    uint32_t old_h  = *(volatile uint32_t *)0x004F97F0u;
    int32_t  old_vx = (int32_t)(*(volatile int16_t *)0x004F97E0u);
    int32_t  old_vy = (int32_t)(*(volatile int16_t *)0x004F97E4u);

    uint32_t new_w = g_ws_zoom_levels[new_idx].w;
    uint32_t new_h = g_ws_zoom_levels[new_idx].h;

    g_ws_cur_w   = new_w;
    g_ws_cur_h   = new_h;
    g_ws_has_cur = 1;

    *(volatile uint32_t *)0x00572BCCu = 0;
    *(volatile uint16_t *)0x004F99DCu = 0;
    *(volatile uint32_t *)0x004F97ECu = new_w;
    *(volatile uint32_t *)0x004F97F0u = new_h;

    typedef int16_t (__cdecl *ws_display_init_fn)(HWND);
    int16_t ok = ((ws_display_init_fn)0x0049A366u)(hwnd);
    if (ok != 0) {
        int32_t new_vx = old_vx + ((int32_t)old_w - (int32_t)new_w) / 2;
        int32_t new_vy = old_vy + ((int32_t)old_h - (int32_t)new_h) / 2;
        ws_clamp_view_pair(&new_vx, &new_vy);
        *(volatile int16_t *)0x004F97E0u = (int16_t)new_vx;
        *(volatile int16_t *)0x004F97E4u = (int16_t)new_vy;
        g_ws_zoom_idx = new_idx;
        ws_save_resolution(new_w, new_h);
    } else {
        g_ws_cur_w = old_w;
        g_ws_cur_h = old_h;
        *(volatile uint32_t *)0x004F97ECu = old_w;
        *(volatile uint32_t *)0x004F97F0u = old_h;
        ((ws_display_init_fn)0x0049A366u)(hwnd);
    }

    *(volatile uint32_t *)0x00572BCCu = 1;
    *(volatile uint16_t *)0x004F99DCu = 1;
    *(volatile uint32_t *)0x005F09D0u = 1;
    g_ws_in_zoom = 0;
    return 1;
}

#define WS_WASD_TIMER_ID 0x4457u
static int g_ws_wasd_timer_active = 0;

static int ws_wasd_allowed(void) {
    if ((GetKeyState(VK_CONTROL) & 0x8000) || (GetKeyState(VK_MENU) & 0x8000)) return 0;
    if (*(volatile int32_t *)0x004F9A5Cu != 0) return 0; /* text input active */
    if (*(volatile int8_t *)0x004F8068u != 0) return 0;  /* modal menu active */
    return GetPrivateProfileIntA("Komfort", "WASDKamera", 1, g_ini_path) != 0;
}

static void ws_wasd_step(HWND hwnd) {
    if (!ws_wasd_allowed()) {
        if (g_ws_wasd_timer_active) {
            KillTimer(hwnd, WS_WASD_TIMER_ID);
            g_ws_wasd_timer_active = 0;
        }
        return;
    }
    int up    = (GetAsyncKeyState('W') & 0x8000) != 0;
    int down  = (GetAsyncKeyState('S') & 0x8000) != 0;
    int left  = (GetAsyncKeyState('A') & 0x8000) != 0;
    int right = (GetAsyncKeyState('D') & 0x8000) != 0;
    if (!up && !down && !left && !right) {
        if (g_ws_wasd_timer_active) {
            KillTimer(hwnd, WS_WASD_TIMER_ID);
            g_ws_wasd_timer_active = 0;
        }
        return;
    }

    int32_t sw = *(volatile int32_t *)0x004F97ECu;
    int32_t spd = (sw >= 2560) ? 42 : ((sw >= 1600) ? 30 : 21);
    int32_t old_vx = (int32_t)(*(volatile int16_t *)0x004F97E0u);
    int32_t old_vy = (int32_t)(*(volatile int16_t *)0x004F97E4u);
    int32_t vx = old_vx;
    int32_t vy = old_vy;
    if (up)    vy -= spd;
    if (down)  vy += spd;
    if (left)  vx -= spd;
    if (right) vx += spd;
    ws_clamp_view_pair(&vx, &vy);
    int32_t dvx = vx - old_vx;
    int32_t dvy = vy - old_vy;
    if (dvx != 0 || dvy != 0) {
        *(volatile int16_t *)0x004F97E0u = (int16_t)vx;
        *(volatile int16_t *)0x004F97E4u = (int16_t)vy;
        /* 0x4F97D8/DC are cursor_world_x/y; shift by (dvx,dvy) so cursor_screen stays fixed */
        *(volatile int16_t *)0x004F97D8u = (int16_t)(*(volatile int16_t *)0x004F97D8u + dvx);
        *(volatile int16_t *)0x004F97DCu = (int16_t)(*(volatile int16_t *)0x004F97DCu + dvy);
        *(volatile int32_t *)0x005F09D0u = 1;
    }
}

static LRESULT CALLBACK ws_wndproc_hook(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == 0x020Au) { /* WM_MOUSEWHEEL */
        if (ws_handle_mousewheel(hwnd, wParam)) {
            return 0;
        }
    } else if (msg == 0x0113u && wParam == WS_WASD_TIMER_ID) { /* WM_TIMER */
        ws_wasd_step(hwnd);
        return 0;
    } else if (msg == 0x0100u && wParam == 0x77u) { /* WM_KEYDOWN + VK_F8 */
        combat_hud_toggle();
        return 0;
    } else if (msg == 0x0100u &&
               (wParam == 'W' || wParam == 'A' || wParam == 'S' || wParam == 'D') &&
               ws_wasd_allowed()) {
        if (!g_ws_wasd_timer_active) {
            g_ws_wasd_timer_active = 1;
            SetTimer(hwnd, WS_WASD_TIMER_ID, 16, NULL);
            ws_wasd_step(hwnd);
        }
        return 0;
    } else if (msg == 0x0101u &&
               (wParam == 'W' || wParam == 'A' || wParam == 'S' || wParam == 'D')) {
        if (g_ws_wasd_timer_active &&
            !(GetAsyncKeyState('W') & 0x8000) &&
            !(GetAsyncKeyState('A') & 0x8000) &&
            !(GetAsyncKeyState('S') & 0x8000) &&
            !(GetAsyncKeyState('D') & 0x8000)) {
            KillTimer(hwnd, WS_WASD_TIMER_ID);
            g_ws_wasd_timer_active = 0;
        }
        return 0;
    }
    return g_ws_orig_wndproc(hwnd, msg, wParam, lParam);
}

/* =========================================================================
 * Naked Trampolines / Hooks
 * ========================================================================= */

/* Hook at 0x004429B5 (10 bytes): after DW_AUFHEX registry load, before fonts */
__attribute__((naked)) static void ws_aufhex_hook_naked(void) {
    __asm__ __volatile__(
        "pushal\n\t"
        "call _ws_apply_resolution\n\t"
        "popal\n\t"
        "movl $4, -0x210(%%ebp)\n\t"
        "pushl $0x004429BF\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

/* Hook at 0x0049A366 (9 bytes): display_init prologue */
__attribute__((naked)) static void ws_display_init_hook_naked(void) {
    __asm__ __volatile__(
        "pushal\n\t"
        "call _ws_apply_resolution\n\t"
        "popal\n\t"
        "pushl %%ebp\n\t"
        "movl %%esp, %%ebp\n\t"
        "subl $0xE4, %%esp\n\t"
        "pushl $0x0049A36F\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

/* Border frame suppression hooks (skip 4 hardcoded 1280x1024 border sprites) */
__attribute__((naked)) static void ws_border_8bit_hook(void) {
    __asm__ __volatile__(
        "pushal\n\t"
        "call _ws_should_hide_border\n\t"
        "testl %%eax, %%eax\n\t"
        "popal\n\t"
        "jz 1f\n\t"
        "pushl $0x00474EA7\n\t"
        "ret\n\t"
        "1:\n\t"
        "movswl 0x005EF728, %%eax\n\t"
        "pushl $0x00474DBD\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

__attribute__((naked)) static void ws_border_16bit_hook(void) {
    __asm__ __volatile__(
        "pushal\n\t"
        "call _ws_should_hide_border\n\t"
        "testl %%eax, %%eax\n\t"
        "popal\n\t"
        "jz 1f\n\t"
        "pushl $0x0047514B\n\t"
        "ret\n\t"
        "1:\n\t"
        "movswl 0x005EF728, %%eax\n\t"
        "pushl $0x0047507A\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

/* Hourglass & Compass scaled sprite blit stubs (eax=x, edx=y, ebx=sprite) */
#define MAKE_SPRITE_CALL_STUB(name, c_fn) \
    __attribute__((naked)) static void name(void) { \
        __asm__ __volatile__( \
            "pushl %%ebx\n\t" \
            "pushl %%edx\n\t" \
            "pushl %%eax\n\t" \
            "call _" #c_fn "\n\t" \
            "addl $12, %%esp\n\t" \
            "ret\n\t" \
            ::: "memory" \
        ); \
    }

MAKE_SPRITE_CALL_STUB(ws_hg_call_stub,     ws_draw_hourglass_scaled)
MAKE_SPRITE_CALL_STUB(ws_comp_call_stub,   ws_draw_compass_scaled)
MAKE_SPRITE_CALL_STUB(ws_crest_call_stub,  ws_draw_crest_scaled)
MAKE_SPRITE_CALL_STUB(ws_fsspr_call_stub,  ws_draw_fullscreen_sprite_scaled)

/* Result screen (800x600 + GDI text) post-draw upscale hook at 0x00427B60 */
__attribute__((naked)) static void ws_result_post_hook(void) {
    __asm__ __volatile__(
        "pushal\n\t"
        "call _ws_upscale_result_screen_800x600\n\t"
        "popal\n\t"
        "pushl $1\n\t"
        "movl $0x0046C640, %%eax\n\t"
        "call *%%eax\n\t"
        "pushl $0x00427B67\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

/* Camera centering hook at 0x00414A3D (replaces 18 bytes 0x00414A3D..0x00414A4E) */
__attribute__((naked)) static void ws_center_view_hook(void) {
    __asm__ __volatile__(
        "pushl 12(%%ebp)\n\t"
        "pushl 8(%%ebp)\n\t"
        "call _ws_set_centered_view\n\t"
        "addl $8, %%esp\n\t"
        "pushl $0x00414A4F\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

/* Camera clamp hook at 0x004927EE (replaces 0x004927EE..0x004928D5) */
__attribute__((naked)) static void ws_clamp_view_hook(void) {
    __asm__ __volatile__(
        "call _ws_clamp_view\n\t"
        "testl %%eax, %%eax\n\t"
        "jz 1f\n\t"
        "movl $1, -4(%%ebp)\n\t"
        "1:\n\t"
        "pushl $0x004928D6\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

/* Minimap viewport darkening box hook at 0x00475A87 (replaces 0x00475A87..0x00475BE5) */
__attribute__((naked)) static void ws_mm_vpbox_hook(void) {
    __asm__ __volatile__(
        "pushl 12(%%ebp)\n\t"
        "pushl 8(%%ebp)\n\t"
        "call _ws_draw_minimap_vpbox\n\t"
        "addl $8, %%esp\n\t"
        "pushl $0x00475BE6\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

/* Minimap click/hover hitbox hooks (keep clicks aligned with scaled minimap) */
#define MAKE_MM_HIT_STORE_HOOK(name, off_w, off_h, hit_va, miss_va) \
    __attribute__((naked)) static void name(void) { \
        __asm__ __volatile__( \
            "leal " #off_h "(%%ebp), %%eax\n\t" \
            "pushl %%eax\n\t" \
            "leal " #off_w "(%%ebp), %%eax\n\t" \
            "pushl %%eax\n\t" \
            "call _ws_point_in_minimap\n\t" \
            "addl $8, %%esp\n\t" \
            "testl %%eax, %%eax\n\t" \
            "jz 1f\n\t" \
            "pushl $" #hit_va "\n\t" \
            "ret\n\t" \
            "1:\n\t" \
            "pushl $" #miss_va "\n\t" \
            "ret\n\t" \
            ::: "memory" \
        ); \
    }

MAKE_MM_HIT_STORE_HOOK(ws_mm_hov_224a_hook,  -0x14,  -0x18,  0x004822BC, 0x00482325)
MAKE_MM_HIT_STORE_HOOK(ws_mm_lclk_45fa_hook, -0x24,  -0x28,  0x0048466C, 0x004846DA)
MAKE_MM_HIT_STORE_HOOK(ws_mm_lclk_785d_hook, -0x154, -0x158, 0x004878D5, 0x00487967)

#define MAKE_MM_HIT_BOOL_HOOK(name, hit_va, miss_va) \
    __attribute__((naked)) static void name(void) { \
        __asm__ __volatile__( \
            "pushl $0\n\t" \
            "pushl $0\n\t" \
            "call _ws_point_in_minimap\n\t" \
            "addl $8, %%esp\n\t" \
            "testl %%eax, %%eax\n\t" \
            "jz 1f\n\t" \
            "pushl $" #hit_va "\n\t" \
            "ret\n\t" \
            "1:\n\t" \
            "pushl $" #miss_va "\n\t" \
            "ret\n\t" \
            ::: "memory" \
        ); \
    }

MAKE_MM_HIT_BOOL_HOOK(ws_mm_rclk_3b57_hook, 0x00483BA1, 0x00483C99)
MAKE_MM_HIT_BOOL_HOOK(ws_mm_rclk_73ea_hook, 0x00487434, 0x0048752C)

/* Unit info panel #0 click hitbox hook at 0x004877AE */
__attribute__((naked)) static void ws_p0_clk_77ae_hook(void) {
    __asm__ __volatile__(
        "call _ws_point_in_panel0\n\t"
        "testl %%eax, %%eax\n\t"
        "jz 1f\n\t"
        "pushl $0x004877D6\n\t"
        "ret\n\t"
        "1:\n\t"
        "pushl $0x0048784D\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

/* Defense-in-depth hooks capping g_vis_tile_count (0x00600568) and g_ovl_tile_count (0x005FEF60) */
#define MAKE_COUNT_INC_HOOK(name, var_va, ret_va) \
    __attribute__((naked)) static void name(void) { \
        __asm__ __volatile__( \
            "pushfl\n\t" \
            "cmpl $8191, " #var_va "\n\t" \
            "jge 1f\n\t" \
            "incl " #var_va "\n\t" \
            "1:\n\t" \
            "popfl\n\t" \
            "pushl $" #ret_va "\n\t" \
            "ret\n\t" \
            ::: "memory" \
        ); \
    }

MAKE_COUNT_INC_HOOK(ws_vis_inc_428c1a, 0x00600568, 0x00428C20)
MAKE_COUNT_INC_HOOK(ws_vis_inc_4292e0, 0x00600568, 0x004292E6)
MAKE_COUNT_INC_HOOK(ws_vis_inc_46e88d, 0x00600568, 0x0046E893)
MAKE_COUNT_INC_HOOK(ws_vis_inc_46ef39, 0x00600568, 0x0046EF3F)

MAKE_COUNT_INC_HOOK(ws_ovl_inc_428412, 0x005FEF60, 0x00428418)
MAKE_COUNT_INC_HOOK(ws_ovl_inc_4287e5, 0x005FEF60, 0x004287EB)
MAKE_COUNT_INC_HOOK(ws_ovl_inc_429074, 0x005FEF60, 0x0042907A)
MAKE_COUNT_INC_HOOK(ws_ovl_inc_46e181, 0x005FEF60, 0x0046E187)
MAKE_COUNT_INC_HOOK(ws_ovl_inc_46e487, 0x005FEF60, 0x0046E48D)
MAKE_COUNT_INC_HOOK(ws_ovl_inc_46ecd8, 0x005FEF60, 0x0046ECDE)

/* =========================================================================
 * Patching Helpers
 * ========================================================================= */

static void ws_patch_opcode_nops(uintptr_t va, uint8_t opcode, const uint8_t *expected, size_t len, const void *target) {
    if (len < 5) return;
    uint8_t *addr = (uint8_t *)va;
    MEMORY_BASIC_INFORMATION mbi;
    if (!VirtualQuery(addr, &mbi, sizeof(mbi)) || mbi.State != MEM_COMMIT) return;
    for (size_t i = 0; i < len; ++i) {
        if (addr[i] != expected[i]) return;
    }
    DWORD old_prot = 0, dummy = 0;
    if (VirtualProtect(addr, len, PAGE_EXECUTE_READWRITE, &old_prot)) {
        int32_t rel = (int32_t)((uintptr_t)target - ((uintptr_t)addr + 5));
        addr[0] = opcode;
        addr[1] = (uint8_t)(rel & 0xFF);
        addr[2] = (uint8_t)((rel >> 8) & 0xFF);
        addr[3] = (uint8_t)((rel >> 16) & 0xFF);
        addr[4] = (uint8_t)((rel >> 24) & 0xFF);
        for (size_t i = 5; i < len; ++i) addr[i] = 0x90;
        VirtualProtect(addr, len, old_prot, &dummy);
        FlushInstructionCache(GetCurrentProcess(), addr, len);
    }
}

static void ws_patch_jmp_nops(uintptr_t va, const uint8_t *expected, size_t len, const void *target) {
    ws_patch_opcode_nops(va, 0xE9u, expected, len, target);
}

static void ws_patch_call(uintptr_t va, const uint8_t *expected, const void *target) {
    ws_patch_opcode_nops(va, 0xE8u, expected, 5u, target);
}

static void ws_patch_imm16(uintptr_t va, uint16_t expected, uint16_t replacement) {
    uint8_t *addr = (uint8_t *)va;
    MEMORY_BASIC_INFORMATION mbi;
    if (!VirtualQuery(addr, &mbi, sizeof(mbi)) || mbi.State != MEM_COMMIT) return;
    uint16_t cur = (uint16_t)addr[0] | ((uint16_t)addr[1] << 8);
    if (cur != expected) return;

    DWORD old_prot = 0, dummy = 0;
    if (VirtualProtect(addr, 2, PAGE_EXECUTE_READWRITE, &old_prot)) {
        addr[0] = (uint8_t)(replacement & 0xFF);
        addr[1] = (uint8_t)((replacement >> 8) & 0xFF);
        VirtualProtect(addr, 2, old_prot, &dummy);
        FlushInstructionCache(GetCurrentProcess(), addr, 2);
    }
}

static void ws_patch_imm32(uintptr_t va, uint32_t expected, uint32_t replacement) {
    uint8_t *addr = (uint8_t *)va;
    MEMORY_BASIC_INFORMATION mbi;
    if (!VirtualQuery(addr, &mbi, sizeof(mbi)) || mbi.State != MEM_COMMIT) return;
    uint32_t cur = (uint32_t)addr[0]
                 | ((uint32_t)addr[1] << 8)
                 | ((uint32_t)addr[2] << 16)
                 | ((uint32_t)addr[3] << 24);
    if (cur != expected) return;

    DWORD old_prot = 0, dummy = 0;
    if (VirtualProtect(addr, 4, PAGE_EXECUTE_READWRITE, &old_prot)) {
        addr[0] = (uint8_t)(replacement & 0xFF);
        addr[1] = (uint8_t)((replacement >> 8) & 0xFF);
        addr[2] = (uint8_t)((replacement >> 16) & 0xFF);
        addr[3] = (uint8_t)((replacement >> 24) & 0xFF);
        VirtualProtect(addr, 4, old_prot, &dummy);
        FlushInstructionCache(GetCurrentProcess(), addr, 4);
    }
}

static void ws_redirect_tile_arrays(void) {
    /* Primary visible-tile arrays (1500 -> 8192 DWORDs) */
    static const uintptr_t a1_sites[] = {
        0x00428C16u, 0x004292DCu, 0x0042A7F4u, 0x0046E889u, 0x0046EF35u, 0x00470458u
    };
    static const uintptr_t a2_sites[] = {
        0x00428C01u, 0x004292C7u, 0x004296C1u, 0x0042A557u,
        0x0042A567u, 0x0042A768u, 0x0042A7FFu, 0x0042ACC4u,
        0x0046E877u, 0x0046EF23u, 0x0046F2EDu, 0x00470192u,
        0x004701A5u, 0x004703C2u, 0x00470467u, 0x00470904u
    };
    static const uintptr_t a3_sites[] = {
        0x00428BCCu, 0x00429292u, 0x00429628u, 0x0042A4D5u,
        0x0046E848u, 0x0046EEF4u, 0x0046F261u, 0x00470115u
    };
    static const uintptr_t a4_sites[] = {
        0x00428BDCu, 0x004292A2u, 0x00429635u, 0x0042A4E2u,
        0x0046E858u, 0x0046EF04u, 0x0046F26Eu, 0x00470122u
    };
    static const uintptr_t a5_sites[] = {
        0x00428BEFu, 0x004292B5u, 0x00429642u, 0x0042A4EFu,
        0x0046E868u, 0x0046EF14u, 0x0046F27Bu, 0x0047012Fu
    };

    for (size_t i = 0; i < sizeof(a1_sites) / sizeof(a1_sites[0]); ++i)
        ws_patch_imm32(a1_sites[i], 0x005FC080u, (uint32_t)(uintptr_t)g_ws_vis_a1);
    for (size_t i = 0; i < sizeof(a2_sites) / sizeof(a2_sites[0]); ++i)
        ws_patch_imm32(a2_sites[i], 0x005FD7F0u, (uint32_t)(uintptr_t)g_ws_vis_a2);
    for (size_t i = 0; i < sizeof(a3_sites) / sizeof(a3_sites[0]); ++i)
        ws_patch_imm32(a3_sites[i], 0x00600570u, (uint32_t)(uintptr_t)g_ws_vis_a3);
    for (size_t i = 0; i < sizeof(a4_sites) / sizeof(a4_sites[0]); ++i)
        ws_patch_imm32(a4_sites[i], 0x00601CE0u, (uint32_t)(uintptr_t)g_ws_vis_a4);
    for (size_t i = 0; i < sizeof(a5_sites) / sizeof(a5_sites[0]); ++i)
        ws_patch_imm32(a5_sites[i], 0x00603450u, (uint32_t)(uintptr_t)g_ws_vis_a5);

    static const uint8_t inc_vis_expected[6] = { 0xFF, 0x05, 0x68, 0x05, 0x60, 0x00 };
    ws_patch_jmp_nops(0x00428C1Au, inc_vis_expected, sizeof(inc_vis_expected), &ws_vis_inc_428c1a);
    ws_patch_jmp_nops(0x004292E0u, inc_vis_expected, sizeof(inc_vis_expected), &ws_vis_inc_4292e0);
    ws_patch_jmp_nops(0x0046E88Du, inc_vis_expected, sizeof(inc_vis_expected), &ws_vis_inc_46e88d);
    ws_patch_jmp_nops(0x0046EF39u, inc_vis_expected, sizeof(inc_vis_expected), &ws_vis_inc_46ef39);

    /* Secondary overlay-tile arrays (352 -> 8192 DWORDs; previously overflowed at 4K!) */
    static const uintptr_t s1_sites[] = {
        0x004283EBu, 0x004287BEu, 0x0042904Du, 0x004293D4u, 0x00429493u, 0x004297CFu, 0x00429C54u,
        0x0046E15Du, 0x0046E463u, 0x0046ECB4u, 0x0046F02Au, 0x0046F0E0u, 0x0046F3FBu, 0x0046F846u
    };
    static const uintptr_t s2_sites[] = {
        0x004283FBu, 0x004287CEu, 0x0042905Du, 0x004293E1u, 0x0042942Du, 0x004294A0u, 0x00429517u,
        0x004297DFu, 0x00429C61u, 0x0046E16Du, 0x0046E473u, 0x0046ECC4u, 0x0046F037u, 0x0046F080u,
        0x0046F0EDu, 0x0046F161u, 0x0046F40Bu, 0x0046F853u
    };
    static const uintptr_t s3_sites[] = {
        0x0042840Eu, 0x004287E1u, 0x00429070u, 0x004293EEu, 0x0042943Au, 0x004294ADu, 0x00429524u,
        0x004297F2u, 0x00429C6Eu, 0x0046E17Du, 0x0046E483u, 0x0046ECD4u, 0x0046F044u, 0x0046F08Du,
        0x0046F0FAu, 0x0046F16Eu, 0x0046F41Bu, 0x0046F860u
    };
    static const uintptr_t s4_sites[] = { 0x00429802u, 0x0046F42Bu };

    for (size_t i = 0; i < sizeof(s1_sites) / sizeof(s1_sites[0]); ++i)
        ws_patch_imm32(s1_sites[i], 0x005FEF70u, (uint32_t)(uintptr_t)g_ws_ovl_a1);
    for (size_t i = 0; i < sizeof(s2_sites) / sizeof(s2_sites[0]); ++i)
        ws_patch_imm32(s2_sites[i], 0x005FF4F0u, (uint32_t)(uintptr_t)g_ws_ovl_a2);
    for (size_t i = 0; i < sizeof(s3_sites) / sizeof(s3_sites[0]); ++i)
        ws_patch_imm32(s3_sites[i], 0x005FFA70u, (uint32_t)(uintptr_t)g_ws_ovl_a3);
    for (size_t i = 0; i < sizeof(s4_sites) / sizeof(s4_sites[0]); ++i)
        ws_patch_imm32(s4_sites[i], 0x005FFFF0u, (uint32_t)(uintptr_t)g_ws_ovl_a4);

    static const uint8_t inc_ovl_expected[6] = { 0xFF, 0x05, 0x60, 0xEF, 0x5F, 0x00 };
    ws_patch_jmp_nops(0x00428412u, inc_ovl_expected, sizeof(inc_ovl_expected), &ws_ovl_inc_428412);
    ws_patch_jmp_nops(0x004287E5u, inc_ovl_expected, sizeof(inc_ovl_expected), &ws_ovl_inc_4287e5);
    ws_patch_jmp_nops(0x00429074u, inc_ovl_expected, sizeof(inc_ovl_expected), &ws_ovl_inc_429074);
    ws_patch_jmp_nops(0x0046E181u, inc_ovl_expected, sizeof(inc_ovl_expected), &ws_ovl_inc_46e181);
    ws_patch_jmp_nops(0x0046E487u, inc_ovl_expected, sizeof(inc_ovl_expected), &ws_ovl_inc_46e487);
    ws_patch_jmp_nops(0x0046ECD8u, inc_ovl_expected, sizeof(inc_ovl_expected), &ws_ovl_inc_46ecd8);
}

static void apply_dw1_widescreen(const char *ini_path) {
    if (ini_path) {
        lstrcpynA(g_ws_ini_path, ini_path, MAX_PATH);
    }

    if (GetPrivateProfileIntA("Grafik", "WidescreenAktiv", 0, g_ws_ini_path) == 0) {
        return;
    }

    /* Capture true physical desktop resolution early (before DirectDraw/cnc-ddraw switches modes) */
    ws_get_desktop_metrics(NULL, NULL, NULL, NULL);

    g_ws_hide_border   = GetPrivateProfileIntA("Grafik", "RahmenAusblenden",   1, g_ws_ini_path) != 0;
    g_ws_hud_scale_cfg = GetPrivateProfileIntA("Grafik", "HudSkalierung",      0, g_ws_ini_path);
    g_ws_mm_scale_cfg  = GetPrivateProfileIntA("Grafik", "MinimapSkalierung",  0, g_ws_ini_path);
    g_ws_fs_scale      = GetPrivateProfileIntA("Grafik", "VollbildSkalierung", 1, g_ws_ini_path) != 0;

    /* 1. Override screen_w / screen_h after DW_AUFHEX load (0x004429B5) */
    static const uint8_t aufhex_expected[10] = {
        0xC7, 0x85, 0xF0, 0xFD, 0xFF, 0xFF, 0x04, 0x00, 0x00, 0x00
    };
    ws_patch_jmp_nops(0x004429B5u, aufhex_expected, sizeof(aufhex_expected), &ws_aufhex_hook_naked);

    /* 2. Override screen_w / screen_h at display_init prologue (0x0049A366) */
    static const uint8_t dinit_expected[9] = {
        0x55, 0x8B, 0xEC, 0x81, 0xEC, 0xE4, 0x00, 0x00, 0x00
    };
    ws_patch_jmp_nops(0x0049A366u, dinit_expected, sizeof(dinit_expected), &ws_display_init_hook_naked);

    /* 3. Fix unit info panel width comparison at 0x00477FD8 (jne -> jl so >= 1280 matches) */
    static const uint8_t panel_expected[16] = {
        0x81, 0x3D, 0xEC, 0x97, 0x4F, 0x00, 0x00, 0x05, 0x00, 0x00,
        0x0F, 0x85, 0x0E, 0x00, 0x00, 0x00
    };
    uint8_t *panel_addr = (uint8_t *)0x00477FD8u;
    MEMORY_BASIC_INFORMATION mbi;
    if (VirtualQuery(panel_addr, &mbi, sizeof(mbi)) && mbi.State == MEM_COMMIT) {
        int match = 1;
        for (size_t i = 0; i < sizeof(panel_expected); ++i) {
            if (panel_addr[i] != panel_expected[i]) { match = 0; break; }
        }
        if (match) {
            DWORD old_prot = 0, dummy = 0;
            if (VirtualProtect(panel_addr + 11, 1, PAGE_EXECUTE_READWRITE, &old_prot)) {
                panel_addr[11] = 0x8C; /* 0F 8C = jl (enter 1280-tier branch for any screen_w >= 1280) */
                VirtualProtect(panel_addr + 11, 1, old_prot, &dummy);
                FlushInstructionCache(GetCurrentProcess(), panel_addr, sizeof(panel_expected));
            }
        }
    }

    /* 4. Redirect primary (1500) AND secondary (352) visible-tile arrays to 8192 DWORDs */
    ws_redirect_tile_arrays();

    /* 4b. Raise hardcoded full-frame dirty-rect upper bound 2000 (0x07D0) -> 10000 (0x2710)
     *     in both render8 (0x00427FC0/FCC) and render16 (0x0046DD44/D50). Matches the scroll
     *     branches; prevents 4K bottom/right ground hexes (x > 2000 && y > 2000) from being
     *     skipped as black while leaving the previous turn-banner text exposed underneath. */
    ws_patch_imm16(0x00427FC4u, 0x07D0u, 0x2710u);
    ws_patch_imm16(0x00427FD0u, 0x07D0u, 0x2710u);
    ws_patch_imm16(0x0046DD48u, 0x07D0u, 0x2710u);
    ws_patch_imm16(0x0046DD54u, 0x07D0u, 0x2710u);

    /* 5. Suppress floating 1280x1024 ornate border frame strips at non-1280x1024 resolutions */
    static const uint8_t border_expected[7] = { 0x0F, 0xBF, 0x05, 0x28, 0xF7, 0x5E, 0x00 };
    ws_patch_jmp_nops(0x00474DB6u, border_expected, sizeof(border_expected), &ws_border_8bit_hook);
    ws_patch_jmp_nops(0x00475073u, border_expected, sizeof(border_expected), &ws_border_16bit_hook);

    /* 5b. True viewport-centered center_on_hex (0x00414A3D) & small-map centering clamp (0x004927EE) */
    static const uint8_t center_expected[18] = {
        0x8B, 0x45, 0x08, 0x66, 0xA3, 0xE0, 0x97, 0x4F, 0x00,
        0x8B, 0x45, 0x0C, 0x66, 0xA3, 0xE4, 0x97, 0x4F, 0x00
    };
    static const uint8_t clamp_expected[7] = {
        0x0F, 0xBF, 0x05, 0xE0, 0x97, 0x4F, 0x00
    };
    ws_patch_jmp_nops(0x00414A3Du, center_expected, sizeof(center_expected), &ws_center_view_hook);
    ws_patch_jmp_nops(0x004927EEu, clamp_expected,  sizeof(clamp_expected),  &ws_clamp_view_hook);

    /* 6. Scaled corner HUD widgets (hourglass, compass, unit panels, minimap + clamped vpbox) */
    static const uint8_t hg_call_expected[5]     = { 0xE8, 0xF7, 0xDB, 0x04, 0x00 };
    static const uint8_t comp_call_expected[5]   = { 0xE8, 0xAC, 0xDB, 0x04, 0x00 };
    static const uint8_t panel0_call_expected[5] = { 0xE8, 0x99, 0xB5, 0x00, 0x00 };
    static const uint8_t mm_call_expected[5]     = { 0xE8, 0x21, 0xB5, 0x00, 0x00 };
    static const uint8_t panel9_call_expected[5] = { 0xE8, 0x6E, 0xB0, 0x00, 0x00 };
    static const uint8_t mm_vpbox_expected[6]    = { 0xA1, 0x48, 0xBE, 0x5F, 0x00, 0x03 };

    ws_patch_call(0x0047529Du, hg_call_expected,     (const void *)&ws_hg_call_stub);
    ws_patch_call(0x004752E8u, comp_call_expected,   (const void *)&ws_comp_call_stub);
    ws_patch_call(0x004758A7u, panel0_call_expected, (const void *)&ws_blit_bottom_left_scaled);
    ws_patch_call(0x0047591Fu, mm_call_expected,     (const void *)&ws_blit_minimap_scaled);
    ws_patch_call(0x00475DD2u, panel9_call_expected, (const void *)&ws_blit_bottom_right_scaled);
    ws_patch_jmp_nops(0x00475A87u, mm_vpbox_expected, sizeof(mm_vpbox_expected), &ws_mm_vpbox_hook);

    /* 7. Scaled mouse hitboxes for minimap (all 5 sites) & unit info panel #0 */
    static const uint8_t mov_sw_expected[5] = { 0xA1, 0xEC, 0x97, 0x4F, 0x00 };
    static const uint8_t mov_mx_expected[5] = { 0xA1, 0xF0, 0x09, 0x5F, 0x00 };

    ws_patch_jmp_nops(0x0048224Au, mov_sw_expected, sizeof(mov_sw_expected), &ws_mm_hov_224a_hook);
    ws_patch_jmp_nops(0x00483B57u, mov_sw_expected, sizeof(mov_sw_expected), &ws_mm_rclk_3b57_hook);
    ws_patch_jmp_nops(0x004845FAu, mov_sw_expected, sizeof(mov_sw_expected), &ws_mm_lclk_45fa_hook);
    ws_patch_jmp_nops(0x004873EAu, mov_sw_expected, sizeof(mov_sw_expected), &ws_mm_rclk_73ea_hook);
    ws_patch_jmp_nops(0x0048785Du, mov_sw_expected, sizeof(mov_sw_expected), &ws_mm_lclk_785d_hook);
    ws_patch_jmp_nops(0x004877AEu, mov_mx_expected, sizeof(mov_mx_expected), &ws_p0_clk_77ae_hook);

    /* 8. Aspect-preserving 16-bit bilinear upscaling for fullscreen 800x600 / crest screens */
    if (g_ws_fs_scale) {
        static const uint8_t b1_call_expected[5]  = { 0xE8, 0x1B, 0xC3, 0x09, 0x00 };
        static const uint8_t b2_call_expected[5]  = { 0xE8, 0xC7, 0xC0, 0x09, 0x00 };
        static const uint8_t b3a_call_expected[5] = { 0xE8, 0x27, 0xBE, 0x09, 0x00 };
        static const uint8_t b3b_post_expected[7] = { 0x6A, 0x01, 0xE8, 0xD9, 0x4A, 0x04, 0x00 };

        ws_patch_call(0x00426B79u, b1_call_expected,  (const void *)&ws_crest_call_stub);
        ws_patch_call(0x00426DCDu, b2_call_expected,  (const void *)&ws_crest_call_stub);
        ws_patch_call(0x0042706Du, b3a_call_expected, (const void *)&ws_fsspr_call_stub);
        ws_patch_jmp_nops(0x00427B60u, b3b_post_expected, sizeof(b3b_post_expected), &ws_result_post_hook);
    }

    /* 8b. Keep 4:3 aspect ratio (pillarboxed) for GDI StretchBlt loading screens (0x4816ED) */
    ws_install_stretchblt_call_hook();

    /* 9. Hook WndProc @ 0x00484FC5 (9 bytes) for live mouse-wheel zoom (WM_MOUSEWHEEL) */
    if (GetPrivateProfileIntA("Grafik", "MausradZoom", 1, g_ws_ini_path) != 0) {
        static const uint8_t wp_expected[9] = {
            0x55, 0x8B, 0xEC, 0x81, 0xEC, 0xAC, 0x02, 0x00, 0x00
        };
        uint8_t *wp_addr = (uint8_t *)0x00484FC5u;
        if (VirtualQuery(wp_addr, &mbi, sizeof(mbi)) && mbi.State == MEM_COMMIT) {
            int match = 1;
            for (size_t i = 0; i < sizeof(wp_expected); ++i) {
                if (wp_addr[i] != wp_expected[i]) { match = 0; break; }
            }
            if (match) {
                DWORD t_old = 0;
                if (VirtualProtect(g_ws_wndproc_tramp, sizeof(g_ws_wndproc_tramp), PAGE_EXECUTE_READWRITE, &t_old)) {
                    memcpy(g_ws_wndproc_tramp, wp_expected, sizeof(wp_expected));
                    g_ws_wndproc_tramp[9] = 0xE9;
                    int32_t back = (int32_t)((0x00484FC5u + 9u) - ((uintptr_t)g_ws_wndproc_tramp + 9u + 5u));
                    g_ws_wndproc_tramp[10] = (uint8_t)(back & 0xFF);
                    g_ws_wndproc_tramp[11] = (uint8_t)((back >> 8) & 0xFF);
                    g_ws_wndproc_tramp[12] = (uint8_t)((back >> 16) & 0xFF);
                    g_ws_wndproc_tramp[13] = (uint8_t)((back >> 24) & 0xFF);
                    FlushInstructionCache(GetCurrentProcess(), g_ws_wndproc_tramp, 14);
                    g_ws_orig_wndproc = (ws_wndproc_fn)(uintptr_t)g_ws_wndproc_tramp;
                    ws_patch_jmp_nops(0x00484FC5u, wp_expected, sizeof(wp_expected), (const void *)&ws_wndproc_hook);
                }
            }
        }
    }
}
