/*
 * Demonworld 1 (v1.31) — Live Combat Log, Hit-Chance Bar & Animated d20 Dice HUD
 *
 * Hooks the exact combat & morale dice functions in dw1.exe:
 *   - roll_1d20       (0x004237B0)
 *   - roll_1d6        (0x00423755)
 *   - calc_melee_hit  (0x0045B75B) -> total >= 20 hits, >= 25 crit
 *   - calc_ranged_hit (0x00462B16) -> total >= 20 hits
 *   - morale_check    (0x004630C1) -> 1 = pass, 0 = rout
 *
 * Renders an authentic 1997 dark-fantasy bronze/gold semi-transparent overlay
 * directly onto the 16-bit software backbuffer (RGB555 / RGB565 / BGR565),
 * scaled automatically with ws_get_hud_scale() up to 4K, with an 8-frame
 * tumbling d20 sprite animation. Toggle anytime with F9.
 */

#ifndef DW1_COMBAT_HUD_C
#define DW1_COMBAT_HUD_C

#include <windows.h>
#include <stdint.h>
#include <string.h>
#include "dice_sprite.h"

#define CHUD_LOG_CAP        5
#define CHUD_LINE_LEN       64
#define CHUD_ROLL_ANIM_MS   420u
#define CHUD_AUTO_HIDE_MS   14000u

enum {
    CHUD_KIND_MELEE  = 1,
    CHUD_KIND_RANGED = 2,
    CHUD_KIND_MORALE = 3
};

typedef struct {
    uint8_t  kind;       /* CHUD_KIND_* */
    uint8_t  roll;       /* 1..20 or 1..6 */
    uint8_t  die_sides;  /* 20 or 6 */
    uint8_t  chance_pct; /* 0..100 (melee/ranged), 255 for morale */
    uint8_t  outcome;    /* 0 = miss/fail, 1 = hit/pass, 2 = crit */
    char     text[CHUD_LINE_LEN];
} chud_entry_t;

static int           g_chud_enabled       = 1;
static int           g_chud_visible       = 1;
static int           g_chud_installed     = 0;
static chud_entry_t  g_chud_log[CHUD_LOG_CAP];
static int           g_chud_log_count     = 0;
static DWORD         g_chud_last_tick     = 0;
static uint8_t       g_chud_cur_roll      = 0;
static uint8_t       g_chud_cur_sides     = 20;
static uint8_t       g_chud_cur_chance    = 0;
static uint8_t       g_chud_cur_outcome   = 0;
static uint8_t       g_chud_cur_kind      = 0;

/* Captured dice rolls from roll_1d20 / roll_1d6 */
static volatile int32_t  g_chud_last_d20  = 0;
static volatile uint32_t g_chud_d20_seq   = 0;
static volatile int32_t  g_chud_last_d6   = 0;
static volatile uint32_t g_chud_d6_seq    = 0;

/* =========================================================================
 * Minimal 5x7 ASCII Bitmap Font (0x20..0x5F, uppercase + digits + punct)
 * ========================================================================= */

static const uint8_t g_chud_font5x7[64][5] = {
    /* 0x20 ' ' */ {0x00,0x00,0x00,0x00,0x00},
    /* 0x21 '!' */ {0x00,0x00,0x5F,0x00,0x00},
    /* 0x22 '"' */ {0x00,0x07,0x00,0x07,0x00},
    /* 0x23 '#' */ {0x14,0x7F,0x14,0x7F,0x14},
    /* 0x24 '$' */ {0x24,0x2A,0x7F,0x2A,0x12},
    /* 0x25 '%' */ {0x23,0x13,0x08,0x64,0x62},
    /* 0x26 '&' */ {0x36,0x49,0x55,0x22,0x50},
    /* 0x27 ''' */ {0x00,0x05,0x03,0x00,0x00},
    /* 0x28 '(' */ {0x00,0x1C,0x22,0x41,0x00},
    /* 0x29 ')' */ {0x00,0x41,0x22,0x1C,0x00},
    /* 0x2A '*' */ {0x14,0x08,0x3E,0x08,0x14},
    /* 0x2B '+' */ {0x08,0x08,0x3E,0x08,0x08},
    /* 0x2C ',' */ {0x00,0x50,0x30,0x00,0x00},
    /* 0x2D '-' */ {0x08,0x08,0x08,0x08,0x08},
    /* 0x2E '.' */ {0x00,0x60,0x60,0x00,0x00},
    /* 0x2F '/' */ {0x20,0x10,0x08,0x04,0x02},
    /* 0x30 '0' */ {0x3E,0x51,0x49,0x45,0x3E},
    /* 0x31 '1' */ {0x00,0x42,0x7F,0x40,0x00},
    /* 0x32 '2' */ {0x42,0x61,0x51,0x49,0x46},
    /* 0x33 '3' */ {0x21,0x41,0x45,0x4B,0x31},
    /* 0x34 '4' */ {0x18,0x14,0x12,0x7F,0x10},
    /* 0x35 '5' */ {0x27,0x45,0x45,0x45,0x39},
    /* 0x36 '6' */ {0x3C,0x4A,0x49,0x49,0x30},
    /* 0x37 '7' */ {0x01,0x71,0x09,0x05,0x03},
    /* 0x38 '8' */ {0x36,0x49,0x49,0x49,0x36},
    /* 0x39 '9' */ {0x06,0x49,0x49,0x29,0x1E},
    /* 0x3A ':' */ {0x00,0x36,0x36,0x00,0x00},
    /* 0x3B ';' */ {0x00,0x56,0x36,0x00,0x00},
    /* 0x3C '<' */ {0x08,0x14,0x22,0x41,0x00},
    /* 0x3D '=' */ {0x14,0x14,0x14,0x14,0x14},
    /* 0x3E '>' */ {0x00,0x41,0x22,0x14,0x08},
    /* 0x3F '?' */ {0x02,0x01,0x51,0x09,0x06},
    /* 0x40 '@' */ {0x32,0x49,0x79,0x41,0x3E},
    /* 0x41 'A' */ {0x7E,0x11,0x11,0x11,0x7E},
    /* 0x42 'B' */ {0x7F,0x49,0x49,0x49,0x36},
    /* 0x43 'C' */ {0x3E,0x41,0x41,0x41,0x22},
    /* 0x44 'D' */ {0x7F,0x41,0x41,0x22,0x1C},
    /* 0x45 'E' */ {0x7F,0x49,0x49,0x49,0x41},
    /* 0x46 'F' */ {0x7F,0x09,0x09,0x09,0x01},
    /* 0x47 'G' */ {0x3E,0x41,0x49,0x49,0x7A},
    /* 0x48 'H' */ {0x7F,0x08,0x08,0x08,0x7F},
    /* 0x49 'I' */ {0x00,0x41,0x7F,0x41,0x00},
    /* 0x4A 'J' */ {0x20,0x40,0x41,0x3F,0x01},
    /* 0x4B 'K' */ {0x7F,0x08,0x14,0x22,0x41},
    /* 0x4C 'L' */ {0x7F,0x40,0x40,0x40,0x40},
    /* 0x4D 'M' */ {0x7F,0x02,0x0C,0x02,0x7F},
    /* 0x4E 'N' */ {0x7F,0x04,0x08,0x10,0x7F},
    /* 0x4F 'O' */ {0x3E,0x41,0x41,0x41,0x3E},
    /* 0x50 'P' */ {0x7F,0x09,0x09,0x09,0x06},
    /* 0x51 'Q' */ {0x3E,0x41,0x51,0x21,0x5E},
    /* 0x52 'R' */ {0x7F,0x09,0x19,0x29,0x46},
    /* 0x53 'S' */ {0x46,0x49,0x49,0x49,0x31},
    /* 0x54 'T' */ {0x01,0x01,0x7F,0x01,0x01},
    /* 0x55 'U' */ {0x3F,0x40,0x40,0x40,0x3F},
    /* 0x56 'V' */ {0x1F,0x20,0x40,0x20,0x1F},
    /* 0x57 'W' */ {0x3F,0x40,0x38,0x40,0x3F},
    /* 0x58 'X' */ {0x63,0x14,0x08,0x14,0x63},
    /* 0x59 'Y' */ {0x07,0x08,0x70,0x08,0x07},
    /* 0x5A 'Z' */ {0x61,0x51,0x49,0x45,0x43},
    /* 0x5B '[' */ {0x00,0x7F,0x41,0x41,0x00},
    /* 0x5C '\' */ {0x02,0x04,0x08,0x10,0x20},
    /* 0x5D ']' */ {0x00,0x41,0x41,0x7F,0x00},
    /* 0x5E '^' */ {0x04,0x02,0x01,0x02,0x04},
    /* 0x5F '_' */ {0x40,0x40,0x40,0x40,0x40}
};

/* =========================================================================
 * Pixel Format Helpers (RGB555 / RGB565 / BGR565)
 * ========================================================================= */

static inline uint16_t chud_pack_rgb(uint32_t r, uint32_t g, uint32_t b, uint32_t fmt) {
    if (fmt == 0u) {
        return (uint16_t)(((r >> 3) << 10) | ((g >> 3) << 5) | (b >> 3));
    } else if (fmt == 2u || fmt == 3u) {
        return (uint16_t)(((b >> 3) << 11) | ((g >> 2) << 5) | (r >> 3));
    }
    return (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
}

static inline uint16_t chud_from_rgb565(uint16_t c, uint32_t fmt) {
    if (fmt == 1u) return c;
    uint32_t r = (c >> 11) & 0x1Fu;
    uint32_t g = (c >> 5)  & 0x3Fu;
    uint32_t b =  c        & 0x1Fu;
    if (fmt == 0u) {
        return (uint16_t)((r << 10) | ((g >> 1) << 5) | b);
    }
    return (uint16_t)((b << 11) | (g << 5) | r);
}

static inline uint16_t chud_blend50(uint16_t a, uint16_t b, uint16_t m_half) {
    return (uint16_t)(((a & m_half) >> 1) + ((b & m_half) >> 1));
}

/* =========================================================================
 * Unit Name Lookup & Log Ring Buffer
 * ========================================================================= */

static void chud_get_unit_name(int uid, char *out, int max_chars) {
    if (uid < 0 || uid >= 256 || max_chars < 4) {
        lstrcpynA(out, "EINHEIT", max_chars);
        return;
    }
    const char *raw = (const char *)(0x005A64E8u + (uint32_t)uid * 0x168u);
    int n = 0;
    while (n < max_chars - 1 && raw[n] != '\0') {
        unsigned char c = (unsigned char)raw[n];
        /* Map German Umlauts / lowercase to clean ASCII uppercase for 5x7 font */
        if (c >= 'a' && c <= 'z') c = (unsigned char)(c - 'a' + 'A');
        else if (c == 0xC4 || c == 0xE4) c = 'A'; /* Ae */
        else if (c == 0xD6 || c == 0xF6) c = 'O'; /* Oe */
        else if (c == 0xDC || c == 0xFC) c = 'U'; /* Ue */
        else if (c == 0xDF)              c = 'S'; /* ss */
        else if (c < 0x20 || c > 0x5F)   c = ' ';
        out[n++] = (char)c;
    }
    out[n] = '\0';
    if (n == 0) lstrcpynA(out, "EINHEIT", max_chars);
}

static int chud_elem_to_uid(int elem_id) {
    if (elem_id < 0 || elem_id >= 2000) return -1;
    return (int)(*(const uint8_t *)(0x0054BCF8u + (uint32_t)elem_id * 0x41u + 0x01u));
}

static void chud_push_entry(uint8_t kind, uint8_t roll, uint8_t sides,
                            uint8_t chance_pct, uint8_t outcome, const char *text) {
    for (int i = CHUD_LOG_CAP - 1; i > 0; --i) {
        g_chud_log[i] = g_chud_log[i - 1];
    }
    g_chud_log[0].kind       = kind;
    g_chud_log[0].roll       = roll;
    g_chud_log[0].die_sides  = sides;
    g_chud_log[0].chance_pct = chance_pct;
    g_chud_log[0].outcome    = outcome;
    lstrcpynA(g_chud_log[0].text, text, CHUD_LINE_LEN);
    if (g_chud_log_count < CHUD_LOG_CAP) g_chud_log_count++;

    g_chud_cur_kind    = kind;
    g_chud_cur_roll    = roll;
    g_chud_cur_sides   = sides;
    g_chud_cur_chance  = chance_pct;
    g_chud_cur_outcome = outcome;
    g_chud_last_tick   = GetTickCount();
}

/* =========================================================================
 * Trampolines & Hooks for Combat / Morale Dice Rolls
 * ========================================================================= */

/* Original 6-byte prologues: push ebp; mov ebp, esp; sub esp, imm8 -> jmp va+6 */
__attribute__((naked)) static int __cdecl chud_orig_roll_1d20(void) {
    __asm__ __volatile__(
        "pushl %%ebp\n\t"
        "movl %%esp, %%ebp\n\t"
        "subl $0x04, %%esp\n\t"
        "pushl $0x004237B6\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

__attribute__((naked)) static int __cdecl chud_orig_roll_1d6(void) {
    __asm__ __volatile__(
        "pushl %%ebp\n\t"
        "movl %%esp, %%ebp\n\t"
        "subl $0x04, %%esp\n\t"
        "pushl $0x0042375B\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

__attribute__((naked)) static int __cdecl chud_orig_calc_melee_hit(int att_e, int def_e, int mode, int dir) {
    (void)att_e; (void)def_e; (void)mode; (void)dir;
    __asm__ __volatile__(
        "pushl %%ebp\n\t"
        "movl %%esp, %%ebp\n\t"
        "subl $0x64, %%esp\n\t"
        "pushl $0x0045B761\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

__attribute__((naked)) static int16_t __cdecl chud_orig_calc_ranged_hit(
    int16_t att_e, int16_t def_e, int16_t vbonus, int16_t los_h, int16_t dist
) {
    (void)att_e; (void)def_e; (void)vbonus; (void)los_h; (void)dist;
    __asm__ __volatile__(
        "pushl %%ebp\n\t"
        "movl %%esp, %%ebp\n\t"
        "subl $0x40, %%esp\n\t"
        "pushl $0x00462B1C\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

__attribute__((naked)) static int __cdecl chud_orig_morale_check(int uid, int other_uid) {
    (void)uid; (void)other_uid;
    __asm__ __volatile__(
        "pushl %%ebp\n\t"
        "movl %%esp, %%ebp\n\t"
        "subl $0x08, %%esp\n\t"
        "pushl $0x004630C7\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

static int __cdecl chud_hook_roll_1d20(void) {
    int r = chud_orig_roll_1d20();
    g_chud_last_d20 = r;
    g_chud_d20_seq++;
    return r;
}

static int __cdecl chud_hook_roll_1d6(void) {
    int r = chud_orig_roll_1d6();
    g_chud_last_d6 = r;
    g_chud_d6_seq++;
    return r;
}

static uint8_t chud_calc_d20_chance(int total, int d20) {
    int mod  = total - d20;
    int need = 20 - mod;
    int ways = 21 - need;
    if (ways < 0)  ways = 0;
    if (ways > 20) ways = 20;
    return (uint8_t)(ways * 5);
}

static int __cdecl chud_hook_calc_melee_hit(int att_e, int def_e, int mode, int dir) {
    uint32_t seq_before = g_chud_d20_seq;
    int total = chud_orig_calc_melee_hit(att_e, def_e, mode, dir);

    if (g_chud_enabled && def_e >= 0 && g_chud_d20_seq != seq_before) {
        int d20 = g_chud_last_d20;
        if (d20 >= 1 && d20 <= 20) {
            uint8_t pct = chud_calc_d20_chance(total, d20);
            uint8_t out = (total >= 25) ? 2u : ((total >= 20) ? 1u : 0u);
            char a_name[12], d_name[12], line[CHUD_LINE_LEN];
            chud_get_unit_name(chud_elem_to_uid(att_e), a_name, sizeof(a_name));
            chud_get_unit_name(chud_elem_to_uid(def_e), d_name, sizeof(d_name));
            wsprintfA(line, "[NK] %s>%s W20=%d (%u%%) %s",
                      a_name, d_name, d20, (unsigned)pct,
                      out == 2u ? "KRIT!" : (out == 1u ? "HIT" : "MISS"));
            chud_push_entry(CHUD_KIND_MELEE, (uint8_t)d20, 20u, pct, out, line);
        }
    }
    return total;
}

static int16_t __cdecl chud_hook_calc_ranged_hit(
    int16_t att_e, int16_t def_e, int16_t vbonus, int16_t los_h, int16_t dist
) {
    uint32_t seq_before = g_chud_d20_seq;
    int16_t total = chud_orig_calc_ranged_hit(att_e, def_e, vbonus, los_h, dist);

    if (g_chud_enabled && g_chud_d20_seq != seq_before) {
        int d20 = g_chud_last_d20;
        if (d20 >= 1 && d20 <= 20) {
            uint8_t pct = chud_calc_d20_chance((int)total, d20);
            uint8_t out = (total >= 20) ? 1u : 0u;
            char a_name[12], d_name[12], line[CHUD_LINE_LEN];
            chud_get_unit_name(chud_elem_to_uid((int)att_e), a_name, sizeof(a_name));
            chud_get_unit_name(chud_elem_to_uid((int)def_e), d_name, sizeof(d_name));
            wsprintfA(line, "[FK] %s>%s W20=%d (%u%%) %s",
                      a_name, d_name, d20, (unsigned)pct,
                      out ? "HIT" : "MISS");
            chud_push_entry(CHUD_KIND_RANGED, (uint8_t)d20, 20u, pct, out, line);
        }
    }
    return total;
}

static int __cdecl chud_hook_morale_check(int uid, int other_uid) {
    uint32_t seq_before = g_chud_d6_seq;
    int passed = chud_orig_morale_check(uid, other_uid);

    if (g_chud_enabled && g_chud_d6_seq != seq_before) {
        int d6 = g_chud_last_d6;
        if (d6 >= 1 && d6 <= 6) {
            char u_name[14], line[CHUD_LINE_LEN];
            chud_get_unit_name(uid, u_name, sizeof(u_name));
            wsprintfA(line, "[MOR] %s W6=%d -> %s",
                      u_name, d6, passed ? "OK" : "FLUCHT!");
            chud_push_entry(CHUD_KIND_MORALE, (uint8_t)d6, 6u, 255u, passed ? 1u : 0u, line);
        }
    }
    return passed;
}

/* =========================================================================
 * 16-Bit Direct Backbuffer Drawing Primitives
 * ========================================================================= */

static void chud_fill_rect_blend(uint8_t *fb, int32_t stride, int32_t sw, int32_t sh,
                                 int32_t x0, int32_t y0, int32_t w, int32_t h,
                                 uint16_t col, uint16_t m_half, int blend) {
    int32_t x1 = x0 + w;
    int32_t y1 = y0 + h;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > sw) x1 = sw;
    if (y1 > sh) y1 = sh;
    if (x0 >= x1 || y0 >= y1) return;

    for (int32_t y = y0; y < y1; ++y) {
        uint16_t *row = (uint16_t *)(fb + y * stride);
        if (blend) {
            for (int32_t x = x0; x < x1; ++x) {
                row[x] = chud_blend50(col, row[x], m_half);
            }
        } else {
            for (int32_t x = x0; x < x1; ++x) {
                row[x] = col;
            }
        }
    }
}

static void chud_draw_char(uint8_t *fb, int32_t stride, int32_t sw, int32_t sh,
                           int32_t x0, int32_t y0, char ch, int32_t sc,
                           uint16_t fg, uint16_t shadow) {
    unsigned char uc = (unsigned char)ch;
    if (uc >= 'a' && uc <= 'z') uc = (unsigned char)(uc - 'a' + 'A');
    if (uc < 0x20 || uc > 0x5F) uc = ' ';
    const uint8_t *glyph = g_chud_font5x7[uc - 0x20];

    for (int32_t col = 0; col < 5; ++col) {
        uint8_t bits = glyph[col];
        if (!bits) continue;
        for (int32_t row = 0; row < 7; ++row) {
            if (!(bits & (1u << row))) continue;
            int32_t px = x0 + col * sc;
            int32_t py = y0 + row * sc;
            /* 1-unit drop shadow */
            for (int32_t dy = 0; dy < sc; ++dy) {
                int32_t sy = py + sc + dy;
                if (sy < 0 || sy >= sh) continue;
                uint16_t *dst = (uint16_t *)(fb + sy * stride);
                for (int32_t dx = 0; dx < sc; ++dx) {
                    int32_t sx = px + sc + dx;
                    if (sx >= 0 && sx < sw) dst[sx] = shadow;
                }
            }
            /* Foreground glyph pixel */
            for (int32_t dy = 0; dy < sc; ++dy) {
                int32_t fy = py + dy;
                if (fy < 0 || fy >= sh) continue;
                uint16_t *dst = (uint16_t *)(fb + fy * stride);
                for (int32_t dx = 0; dx < sc; ++dx) {
                    int32_t fx = px + dx;
                    if (fx >= 0 && fx < sw) dst[fx] = fg;
                }
            }
        }
    }
}

static void chud_draw_text(uint8_t *fb, int32_t stride, int32_t sw, int32_t sh,
                           int32_t x, int32_t y, const char *s, int32_t sc,
                           uint16_t fg, uint16_t shadow) {
    int32_t step = 6 * sc;
    while (*s) {
        chud_draw_char(fb, stride, sw, sh, x, y, *s, sc, fg, shadow);
        x += step;
        s++;
    }
}

static void chud_blit_dice_frame(uint8_t *fb, int32_t stride, int32_t sw, int32_t sh,
                                 int32_t dst_x, int32_t dst_y, int frame_idx,
                                 int32_t sc, uint32_t fmt) {
    if (frame_idx < 0 || frame_idx >= DW_DICE_FRAMES) frame_idx = DW_DICE_FRAMES - 1;
    const uint16_t *spr = g_dw_dice_sprites[frame_idx];

    for (int32_t sy = 0; sy < DW_DICE_SIZE; ++sy) {
        const uint16_t *srow = spr + sy * DW_DICE_SIZE;
        for (int32_t sx = 0; sx < DW_DICE_SIZE; ++sx) {
            uint16_t raw = srow[sx];
            if (raw == DW_DICE_KEY565) continue;
            uint16_t c = chud_from_rgb565(raw, fmt);
            int32_t bx = dst_x + sx * sc;
            int32_t by = dst_y + sy * sc;
            for (int32_t dy = 0; dy < sc; ++dy) {
                int32_t fy = by + dy;
                if (fy < 0 || fy >= sh) continue;
                uint16_t *drow = (uint16_t *)(fb + fy * stride);
                for (int32_t dx = 0; dx < sc; ++dx) {
                    int32_t fx = bx + dx;
                    if (fx >= 0 && fx < sw) drow[fx] = c;
                }
            }
        }
    }
}

/* =========================================================================
 * Main 16-Bit Overlay Entry Point (called from widescreen.c HUD pass)
 * ========================================================================= */

static void combat_hud_draw_16bit(void) {
    if (!g_chud_enabled || !g_chud_visible || g_chud_log_count <= 0) return;

    DWORD now = GetTickCount();
    DWORD elapsed = now - g_chud_last_tick;
    if (elapsed > CHUD_AUTO_HIDE_MS) return;

    uint8_t *fb = (uint8_t *)(*(volatile uintptr_t *)0x0050240Cu);
    if (!fb) return;
    int32_t stride = *(volatile int32_t *)0x005023E4u;
    int32_t sw     = *(volatile int32_t *)0x004F97ECu;
    int32_t sh     = *(volatile int32_t *)0x004F97F0u;
    if (stride <= 0 || sw < 640 || sh < 480) return;

    uint32_t fmt    = (*(volatile uint32_t *)0x0050241Cu) & 3u;
    uint16_t m_half = *(volatile uint16_t *)0x00516921u;
    if (m_half == 0) m_half = (fmt == 0u) ? 0x7BDEu : 0xF7DEu;

    int32_t sc = ws_get_hud_scale();
    if (sc < 1) sc = 1;
    if (sc > 3) sc = 3;

    /* Demonworld 1997 dark-fantasy bronze/gold/parchment palette */
    uint16_t c_bg      = chud_pack_rgb(20,  16,  12,  fmt);
    uint16_t c_border1 = chud_pack_rgb(188, 148, 86,  fmt); /* antique gold highlight */
    uint16_t c_border2 = chud_pack_rgb(88,  62,  34,  fmt); /* dark weathered bronze */
    uint16_t c_shadow  = chud_pack_rgb(10,  8,   6,   fmt);
    uint16_t c_gold    = chud_pack_rgb(245, 208, 108, fmt);
    uint16_t c_parch   = chud_pack_rgb(218, 202, 168, fmt);
    uint16_t c_dim     = chud_pack_rgb(156, 144, 122, fmt);
    uint16_t c_green   = chud_pack_rgb(108, 224, 128, fmt);
    uint16_t c_red     = chud_pack_rgb(236, 92,  84,  fmt);
    uint16_t c_bar_bg  = chud_pack_rgb(44,  34,  24,  fmt);

    /* Position top-left right beside the hourglass (~140 px wide) so it never overlaps corners */
    int32_t pad     = 6 * sc;
    int32_t dice_px = DW_DICE_SIZE * sc;
    int32_t box_w   = 296 * sc;
    int32_t hdr_h   = dice_px + 6 * sc;
    int32_t line_h  = 10 * sc;
    int32_t box_h   = pad + hdr_h + 4 * sc + g_chud_log_count * line_h + pad;
    int32_t box_x   = 152 * sc;
    int32_t box_y   = 8 * sc;

    if (box_x + box_w > sw - 152 * sc) {
        box_x = 8 * sc;
        box_y = 144 * sc;
    }

    /* Semi-transparent dark parchment panel + 2-tone bronze beveled border */
    chud_fill_rect_blend(fb, stride, sw, sh, box_x, box_y, box_w, box_h, c_bg, m_half, 1);
    int32_t bw = sc;
    chud_fill_rect_blend(fb, stride, sw, sh, box_x, box_y, box_w, bw, c_border1, m_half, 0);
    chud_fill_rect_blend(fb, stride, sw, sh, box_x, box_y, bw, box_h, c_border1, m_half, 0);
    chud_fill_rect_blend(fb, stride, sw, sh, box_x, box_y + box_h - bw, box_w, bw, c_border2, m_half, 0);
    chud_fill_rect_blend(fb, stride, sw, sh, box_x + box_w - bw, box_y, bw, box_h, c_border2, m_half, 0);
    chud_fill_rect_blend(fb, stride, sw, sh, box_x + bw, box_y + bw, box_w - 2 * bw, bw, c_border2, m_half, 0);
    chud_fill_rect_blend(fb, stride, sw, sh, box_x + bw, box_y + hdr_h + pad, box_w - 2 * bw, bw, c_border2, m_half, 0);

    /* Animated 8-frame d20 sprite (tumbles 0..6 over 420 ms, then settles on Frame 7) */
    int frame = DW_DICE_FRAMES - 1;
    int rolling = (elapsed < CHUD_ROLL_ANIM_MS);
    if (rolling) {
        /* Decelerating curve: fast spin at start, settling cleanly into Frame 7 */
        uint32_t step = (elapsed * 11u) / CHUD_ROLL_ANIM_MS;
        frame = (int)(step % 7u);
    }
    int32_t dice_x = box_x + pad;
    int32_t dice_y = box_y + pad;
    chud_blit_dice_frame(fb, stride, sw, sh, dice_x, dice_y, frame, sc, fmt);

    /* Draw rolled number right inside Frame 7's center triangle once settled */
    if (!rolling && g_chud_cur_roll > 0) {
        char num_buf[8];
        wsprintfA(num_buf, "%u", (unsigned)g_chud_cur_roll);
        int32_t nlen  = lstrlenA(num_buf);
        int32_t nsc   = (sc >= 2) ? (sc + 1) : 2;
        int32_t nw    = nlen * 6 * nsc - nsc;
        int32_t nh    = 7 * nsc;
        int32_t nx    = dice_x + (dice_px - nw) / 2;
        int32_t ny    = dice_y + (dice_px - nh) / 2 + 2 * sc;
        uint16_t ncol = (g_chud_cur_outcome == 2u) ? c_gold
                      : (g_chud_cur_outcome == 1u) ? c_green : c_red;
        chud_draw_text(fb, stride, sw, sh, nx, ny, num_buf, nsc, ncol, c_shadow);
    }

    /* Header text + Hit-Chance probability bar to the right of the d20 */
    int32_t tx = dice_x + dice_px + 8 * sc;
    int32_t ty = box_y + pad + 2 * sc;
    const char *title = (g_chud_cur_kind == CHUD_KIND_MELEE)  ? "NAHKAMPF-WURF"
                      : (g_chud_cur_kind == CHUD_KIND_RANGED) ? "FERNKAMPF-WURF"
                                                              : "MORALPROBE";
    chud_draw_text(fb, stride, sw, sh, tx, ty, title, sc, c_gold, c_shadow);

    char sub[48];
    if (rolling) {
        lstrcpyA(sub, "WUERFELT...");
        chud_draw_text(fb, stride, sw, sh, tx, ty + 12 * sc, sub, sc, c_parch, c_shadow);
    } else if (g_chud_cur_kind == CHUD_KIND_MORALE) {
        wsprintfA(sub, "W6: %u  ->  %s",
                  (unsigned)g_chud_cur_roll,
                  g_chud_cur_outcome ? "BESTANDEN" : "FLUCHT!");
        chud_draw_text(fb, stride, sw, sh, tx, ty + 12 * sc, sub, sc,
                       g_chud_cur_outcome ? c_green : c_red, c_shadow);
    } else {
        wsprintfA(sub, "W20: %u   %s",
                  (unsigned)g_chud_cur_roll,
                  g_chud_cur_outcome == 2u ? "KRITISCH!"
                : (g_chud_cur_outcome == 1u ? "TREFFER!" : "DANEBEN"));
        uint16_t scol = (g_chud_cur_outcome == 2u) ? c_gold
                      : (g_chud_cur_outcome == 1u) ? c_green : c_red;
        chud_draw_text(fb, stride, sw, sh, tx, ty + 12 * sc, sub, sc, scol, c_shadow);

        /* Hit-chance label + visual bar */
        char pct_buf[32];
        wsprintfA(pct_buf, "TREFFERCHANCE: %u%%", (unsigned)g_chud_cur_chance);
        chud_draw_text(fb, stride, sw, sh, tx, ty + 24 * sc, pct_buf, sc, c_parch, c_shadow);

        int32_t bar_w = box_w - (tx - box_x) - pad;
        int32_t bar_h = 6 * sc;
        int32_t bar_y = ty + 35 * sc;
        chud_fill_rect_blend(fb, stride, sw, sh, tx, bar_y, bar_w, bar_h, c_bar_bg, m_half, 0);
        int32_t fill_w = (bar_w * (int32_t)g_chud_cur_chance) / 100;
        uint16_t bcol = (g_chud_cur_chance >= 60u) ? c_green
                      : (g_chud_cur_chance >= 35u) ? c_gold : c_red;
        if (fill_w > 0) {
            chud_fill_rect_blend(fb, stride, sw, sh, tx, bar_y, fill_w, bar_h, bcol, m_half, 0);
        }
    }

    /* Live combat log lines (newest first) */
    int32_t ly = box_y + pad + hdr_h + 4 * sc;
    for (int i = 0; i < g_chud_log_count; ++i) {
        uint16_t lcol = (i == 0)
            ? ((g_chud_log[i].outcome == 2u) ? c_gold
             : (g_chud_log[i].outcome == 1u) ? c_green : c_red)
            : c_dim;
        chud_draw_text(fb, stride, sw, sh, box_x + pad, ly + i * line_h,
                       g_chud_log[i].text, sc, lcol, c_shadow);
    }
}

static void combat_hud_toggle(void) {
    g_chud_visible = !g_chud_visible;
    if (g_chud_visible && g_chud_log_count > 0) {
        g_chud_last_tick = GetTickCount();
    }
}

/* =========================================================================
 * Patch Installer
 * ========================================================================= */

static int chud_patch_6b_jmp(uint32_t va, const uint8_t expected[6], const void *target) {
    uint8_t *p = (uint8_t *)(uintptr_t)va;
    MEMORY_BASIC_INFORMATION mbi;
    if (!VirtualQuery(p, &mbi, sizeof(mbi)) || mbi.State != MEM_COMMIT) return 0;
    for (int i = 0; i < 6; ++i) {
        if (p[i] != expected[i]) return 0;
    }
    DWORD old_prot = 0, dummy = 0;
    if (!VirtualProtect(p, 6, PAGE_EXECUTE_READWRITE, &old_prot)) return 0;
    int32_t rel = (int32_t)((uintptr_t)target - ((uintptr_t)va + 5u));
    p[0] = 0xE9;
    memcpy(p + 1, &rel, 4);
    p[5] = 0x90;
    VirtualProtect(p, 6, old_prot, &dummy);
    FlushInstructionCache(GetCurrentProcess(), p, 6);
    return 1;
}

static void apply_dw1_combat_hud(const char *ini_path) {
    if (g_chud_installed) return;
    g_chud_enabled = GetPrivateProfileIntA("Grafik", "KampflogAktiv", 1, ini_path) != 0;
    if (!g_chud_enabled) return;

    static const uint8_t exp_d20[6]    = { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x04 };
    static const uint8_t exp_d6[6]     = { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x04 };
    static const uint8_t exp_melee[6]  = { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x64 };
    static const uint8_t exp_ranged[6] = { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x40 };
    static const uint8_t exp_morale[6] = { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x08 };

    chud_patch_6b_jmp(0x004237B0u, exp_d20,    (const void *)&chud_hook_roll_1d20);
    chud_patch_6b_jmp(0x00423755u, exp_d6,     (const void *)&chud_hook_roll_1d6);
    chud_patch_6b_jmp(0x0045B75Bu, exp_melee,  (const void *)&chud_hook_calc_melee_hit);
    chud_patch_6b_jmp(0x00462B16u, exp_ranged, (const void *)&chud_hook_calc_ranged_hit);
    chud_patch_6b_jmp(0x004630C1u, exp_morale, (const void *)&chud_hook_morale_check);

    g_chud_installed = 1;
}

#endif /* DW1_COMBAT_HUD_C */
