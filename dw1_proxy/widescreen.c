/*
 * Demonworld 1 (v1.31) True Widescreen Resolution Module (included by dplayx.c)
 *
 * dw1.exe natively computes viewport, camera clamping, minimap centering,
 * edge-scrolling, dirty rects, and software blitter pitch dynamically from
 * screen_w (0x004F97EC) and screen_h (0x004F97F0). For widths > 1024 it
 * bypasses the software shadow buffer and renders directly into the locked
 * DirectDraw offscreen surface (0x004F99E0) using g_offscreen_pitch (0x005F8794).
 *
 * To safely support arbitrary widescreen resolutions (e.g. 1280x720, 1360x768,
 * 1600x900, 1920x1080, 2560x1440, 3440x1440, 3840x2160) with cnc-ddraw:
 *   1. Overrides screen_w / screen_h from [Grafik] right after DW_AUFHEX is
 *      loaded (0x004429B5, before InitInstance creates GDI fonts) and on
 *      every display_init call (0x0049A366).
 *   2. Fixes unit info panel width comparison at 0x00477FE2 (jne -> jl) so any
 *      screen_w >= 1280 selects the 1280-tier panel metrics (14, 2) instead of
 *      leaving stack locals uninitialized.
 *   3. Eliminates the [UI10] visible-tile array overflow (1500-DWORD limit
 *      that would overwrite g_ai_turn_list @ 0x00604BC0 at high resolutions)
 *      by redirecting all 46 references to the 5 arrays to 8192-DWORD static
 *      buffers and clamping g_vis_tile_count (0x00600568) below 8192.
 */

#define WS_MIN_W      640u
#define WS_MIN_H      480u
#define WS_MAX_W      3840u
#define WS_MAX_H      2160u
#define WS_DEF_W      1280u
#define WS_DEF_H      720u
#define WS_MAX_TILES  8192u

static uint32_t g_ws_vis_a1[WS_MAX_TILES]; /* replaces 0x005FC080 (1500 DWORDs) */
static uint32_t g_ws_vis_a2[WS_MAX_TILES]; /* replaces 0x005FD7F0 (1500 DWORDs) */
static uint32_t g_ws_vis_a3[WS_MAX_TILES]; /* replaces 0x00600570 (1500 DWORDs) */
static uint32_t g_ws_vis_a4[WS_MAX_TILES]; /* replaces 0x00601CE0 (1500 DWORDs) */
static uint32_t g_ws_vis_a5[WS_MAX_TILES]; /* replaces 0x00603450 (1500 DWORDs) */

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

typedef LRESULT (CALLBACK *ws_wndproc_fn)(HWND, UINT, WPARAM, LPARAM);
static ws_wndproc_fn g_ws_orig_wndproc = NULL;
static uint8_t       g_ws_wndproc_tramp[16];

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

void __cdecl ws_apply_resolution(void) {
    if (GetPrivateProfileIntA("Grafik", "WidescreenAktiv", 0, g_ws_ini_path) == 0) {
        return;
    }

    if (!g_ws_has_cur) {
        uint32_t w = (uint32_t)GetPrivateProfileIntA("Grafik", "WidescreenBreite", (INT)WS_DEF_W, g_ws_ini_path);
        uint32_t h = (uint32_t)GetPrivateProfileIntA("Grafik", "WidescreenHoehe",  (INT)WS_DEF_H, g_ws_ini_path);

        if (w < WS_MIN_W) w = WS_MIN_W;
        if (w > WS_MAX_W) w = WS_MAX_W;
        if (h < WS_MIN_H) h = WS_MIN_H;
        if (h > WS_MAX_H) h = WS_MAX_H;

        /*
         * Align width to 8 px (satisfies fast_copy_screen 64-bit FPU copy loop and
         * exact screen_w / 4 quarter-res buffer geometry) and height to 4 px.
         */
        w &= ~7u;
        h &= ~3u;

        g_ws_cur_w    = w;
        g_ws_cur_h    = h;
        g_ws_zoom_idx = ws_nearest_zoom_idx(w);
        g_ws_has_cur  = 1;
    }

    *(volatile uint32_t *)0x004F97ECu = g_ws_cur_w; /* screen_w */
    *(volatile uint32_t *)0x004F97F0u = g_ws_cur_h; /* screen_h */
}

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
    int new_idx = g_ws_zoom_idx + (delta > 0 ? -1 : 1);
    if (new_idx < 0) new_idx = 0;
    if (new_idx > 4) new_idx = 4;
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
        if (new_vx < 0) new_vx = 0;
        if (new_vy < 0) new_vy = 0;
        *(volatile int16_t *)0x004F97E0u = (int16_t)new_vx;
        *(volatile int16_t *)0x004F97E4u = (int16_t)new_vy;
        g_ws_zoom_idx = new_idx;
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

static LRESULT CALLBACK ws_wndproc_hook(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == 0x020Au) { /* WM_MOUSEWHEEL */
        if (ws_handle_mousewheel(hwnd, wParam)) {
            return 0;
        }
    }
    return g_ws_orig_wndproc(hwnd, msg, wParam, lParam);
}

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

/* Defense-in-depth hooks capping g_vis_tile_count (0x00600568) at WS_MAX_TILES - 1 */
#define MAKE_VIS_INC_HOOK(name, ret_va) \
    __attribute__((naked)) static void name(void) { \
        __asm__ __volatile__( \
            "pushfl\n\t" \
            "cmpl $8191, 0x00600568\n\t" \
            "jge 1f\n\t" \
            "incl 0x00600568\n\t" \
            "1:\n\t" \
            "popfl\n\t" \
            "pushl $" #ret_va "\n\t" \
            "ret\n\t" \
            ::: "memory" \
        ); \
    }

MAKE_VIS_INC_HOOK(ws_vis_inc_428c1a, 0x00428C20)
MAKE_VIS_INC_HOOK(ws_vis_inc_4292e0, 0x004292E6)
MAKE_VIS_INC_HOOK(ws_vis_inc_46e88d, 0x0046E893)
MAKE_VIS_INC_HOOK(ws_vis_inc_46ef39, 0x0046EF3F)

static void ws_patch_jmp_nops(uintptr_t va, const uint8_t *expected, size_t len, const void *target) {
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
        addr[0] = 0xE9;
        addr[1] = (uint8_t)(rel & 0xFF);
        addr[2] = (uint8_t)((rel >> 8) & 0xFF);
        addr[3] = (uint8_t)((rel >> 16) & 0xFF);
        addr[4] = (uint8_t)((rel >> 24) & 0xFF);
        for (size_t i = 5; i < len; ++i) addr[i] = 0x90;
        VirtualProtect(addr, len, old_prot, &dummy);
        FlushInstructionCache(GetCurrentProcess(), addr, len);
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

    for (size_t i = 0; i < sizeof(a1_sites) / sizeof(a1_sites[0]); ++i) {
        ws_patch_imm32(a1_sites[i], 0x005FC080u, (uint32_t)(uintptr_t)g_ws_vis_a1);
    }
    for (size_t i = 0; i < sizeof(a2_sites) / sizeof(a2_sites[0]); ++i) {
        ws_patch_imm32(a2_sites[i], 0x005FD7F0u, (uint32_t)(uintptr_t)g_ws_vis_a2);
    }
    for (size_t i = 0; i < sizeof(a3_sites) / sizeof(a3_sites[0]); ++i) {
        ws_patch_imm32(a3_sites[i], 0x00600570u, (uint32_t)(uintptr_t)g_ws_vis_a3);
    }
    for (size_t i = 0; i < sizeof(a4_sites) / sizeof(a4_sites[0]); ++i) {
        ws_patch_imm32(a4_sites[i], 0x00601CE0u, (uint32_t)(uintptr_t)g_ws_vis_a4);
    }
    for (size_t i = 0; i < sizeof(a5_sites) / sizeof(a5_sites[0]); ++i) {
        ws_patch_imm32(a5_sites[i], 0x00603450u, (uint32_t)(uintptr_t)g_ws_vis_a5);
    }

    static const uint8_t inc_expected[6] = { 0xFF, 0x05, 0x68, 0x05, 0x60, 0x00 };
    ws_patch_jmp_nops(0x00428C1Au, inc_expected, sizeof(inc_expected), &ws_vis_inc_428c1a);
    ws_patch_jmp_nops(0x004292E0u, inc_expected, sizeof(inc_expected), &ws_vis_inc_4292e0);
    ws_patch_jmp_nops(0x0046E88Du, inc_expected, sizeof(inc_expected), &ws_vis_inc_46e88d);
    ws_patch_jmp_nops(0x0046EF39u, inc_expected, sizeof(inc_expected), &ws_vis_inc_46ef39);
}

static void apply_dw1_widescreen(const char *ini_path) {
    if (ini_path) {
        lstrcpynA(g_ws_ini_path, ini_path, MAX_PATH);
    }

    if (GetPrivateProfileIntA("Grafik", "WidescreenAktiv", 0, g_ws_ini_path) == 0) {
        return;
    }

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

    /* 4. Redirect 5 visible-tile arrays ([UI10]: 1500 -> 8192 DWORDs) + cap count */
    ws_redirect_tile_arrays();

    /* 5. Hook WndProc @ 0x00484FC5 (9 bytes) for live mouse-wheel zoom (WM_MOUSEWHEEL) */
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
