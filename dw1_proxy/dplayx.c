#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>

/*
 * Demonworld 1 (v1.31) Proxy-DLL (dplayx.dll)
 *
 * - Forwards all DirectPlay exports to the real system dplayx.dll (SysWOW64 / System32)
 * - Patches dw1.exe in memory at runtime (leaves dw1.exe untouched on disk)
 * - Reads live settings from dw1_cheats.ini next to dw1.exe:
 *     [Cheats]
 *     NoArtillerySelfDestruct=1   ; prevents cannons/catapults/mortars from self-destructing
 *     NoArtilleryMisfire=0        ; optional: also prevents jams ("Nasse Lunte" / "Bedienungsfehler")
 */

static HMODULE g_real_dplayx = NULL;
static char g_ini_path[MAX_PATH]  = ".\\dw1_cheats.ini";
static char g_undo_path[MAX_PATH] = ".\\undo.hex";
static char g_temp_path[MAX_PATH] = ".\\temp.000";
static char g_hi_path[MAX_PATH]   = ".\\hi.t";

#include "../common/portable_reg.h"
#include "audio_engine.c"
#include "combat_fixes.c"
#include "widescreen.c"
#include "combat_hud.c"

/* Real dplayx.dll function pointers (loaded lazily or at DllMain) */
void *g_fn_ord1 = NULL; /* DirectPlayCreate */
void *g_fn_ord2 = NULL; /* DirectPlayEnumerateA */
void *g_fn_ord3 = NULL; /* DirectPlayEnumerateW */
void *g_fn_ord4 = NULL; /* DirectPlayLobbyCreateA */
void *g_fn_ord5 = NULL; /* DirectPlayLobbyCreateW */
void *g_fn_ord6 = NULL;
void *g_fn_ord7 = NULL;
void *g_fn_ord8 = NULL;
void *g_fn_ord9 = NULL; /* DirectPlayEnumerate */

void __cdecl load_real_dplayx(void) {
    if (g_real_dplayx) return;
    char sysdir[MAX_PATH];
    UINT n = GetSystemDirectoryA(sysdir, MAX_PATH - 16);
    if (n > 0 && n < MAX_PATH - 16) {
        if (sysdir[n - 1] != '\\') sysdir[n++] = '\\';
        lstrcpyA(sysdir + n, "dplayx.dll");
        g_real_dplayx = LoadLibraryA(sysdir);
    }
    if (!g_real_dplayx) return;

    g_fn_ord1 = (void *)GetProcAddress(g_real_dplayx, (LPCSTR)1);
    g_fn_ord2 = (void *)GetProcAddress(g_real_dplayx, (LPCSTR)2);
    g_fn_ord3 = (void *)GetProcAddress(g_real_dplayx, (LPCSTR)3);
    g_fn_ord4 = (void *)GetProcAddress(g_real_dplayx, (LPCSTR)4);
    g_fn_ord5 = (void *)GetProcAddress(g_real_dplayx, (LPCSTR)5);
    g_fn_ord6 = (void *)GetProcAddress(g_real_dplayx, (LPCSTR)6);
    g_fn_ord7 = (void *)GetProcAddress(g_real_dplayx, (LPCSTR)7);
    g_fn_ord8 = (void *)GetProcAddress(g_real_dplayx, (LPCSTR)8);
    g_fn_ord9 = (void *)GetProcAddress(g_real_dplayx, (LPCSTR)9);
}

/* Tail-jump proxy thunks (lazy-load real dplayx.dll outside DllMain; preserve exact stdcall stack) */
#define MAKE_THUNK(name, ptr) \
    __attribute__((naked)) void name(void) { \
        __asm__ __volatile__( \
            "movl _" #ptr ", %%eax\n\t" \
            "testl %%eax, %%eax\n\t" \
            "jnz 1f\n\t" \
            "pushal\n\t" \
            "call _load_real_dplayx\n\t" \
            "popal\n\t" \
            "movl _" #ptr ", %%eax\n\t" \
            "testl %%eax, %%eax\n\t" \
            "jz 2f\n\t" \
            "1:\n\t" \
            "jmp *%%eax\n\t" \
            "2:\n\t" \
            "movl $0x80004005, %%eax\n\t" \
            "ret\n\t" \
            ::: "eax" \
        ); \
    }

MAKE_THUNK(proxy_DirectPlayCreate,       g_fn_ord1)
MAKE_THUNK(proxy_DirectPlayEnumerateA,   g_fn_ord2)
MAKE_THUNK(proxy_DirectPlayEnumerateW,   g_fn_ord3)
MAKE_THUNK(proxy_DirectPlayLobbyCreateA, g_fn_ord4)
MAKE_THUNK(proxy_DirectPlayLobbyCreateW, g_fn_ord5)
MAKE_THUNK(proxy_ord6,                   g_fn_ord6)
MAKE_THUNK(proxy_ord7,                   g_fn_ord7)
MAKE_THUNK(proxy_ord8,                   g_fn_ord8)
MAKE_THUNK(proxy_DirectPlayEnumerate,    g_fn_ord9)

/*
 * Artillery misfire / self-destruction handler called from dw1.exe @ 0x00465ED6.
 * Returns target VA in dw1.exe:
 *   0x00465EE0 = original self-destruction ("Geschuetz zerstoert.")
 *   0x00465F70 = original misfire ("Nasse Lunte" / "Bedienungsfehler")
 *   0x00466043 = normal fire (with normal scatter rules)
 */
uint32_t __cdecl dw1_handle_artillery_roll(int32_t *roll_ptr) {
    int32_t roll = *roll_ptr;

    if (roll > 4) {
        return 0x00466043u;
    }

    if (GetPrivateProfileIntA("Cheats", "KeineArtillerieLadehemmung", 0, g_ini_path) != 0) {
        return 0x00466043u;
    }

    if (roll > 2) {
        return 0x00465F70u;
    }

    /* roll <= 2 -> normally self-destructs artillery */
    if (GetPrivateProfileIntA("Cheats", "KeineArtillerieSelbstzerstoerung", 0, g_ini_path) != 0) {
        *roll_ptr = 4; /* convert to harmless "Bedienungsfehler" */
        return 0x00465F70u;
    }

    return 0x00465EE0u;
}

/*
 * Naked hook jumped to from dw1.exe @ 0x00465ED6.
 * Fast-path avoids C call when roll > 4.
 * Preserves all registers and jumps to the returned target VA.
 */
__attribute__((naked)) static void artillery_hook_naked(void) {
    __asm__ __volatile__(
        "cmpl $4, -0x74(%%ebp)\n\t"
        "jg 1f\n\t"
        "subl $4, %%esp\n\t"
        "pushal\n\t"
        "leal -0x74(%%ebp), %%eax\n\t"
        "pushl %%eax\n\t"
        "call _dw1_handle_artillery_roll\n\t"
        "addl $4, %%esp\n\t"
        "movl %%eax, 32(%%esp)\n\t"
        "popal\n\t"
        "ret\n\t"
        "1:\n\t"
        "pushl $0x00466043\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

/*
 * Spell backfire handler called from dw1.exe @ 0x004183F2.
 * Returns target VA in dw1.exe:
 *   0x004183FF = 2 damage to caster (can kill)
 *   0x004185AF = 1 damage to caster (can kill)
 *   0x00418745 = harmless spell failure ("Der Zauber ist fehlgeschlagen.", MP cost only, no damage/death)
 */
uint32_t __cdecl dw1_handle_spell_backfire(int32_t roll) {
    if (GetPrivateProfileIntA("Cheats", "KeinZauberRueckschlag", 0, g_ini_path) != 0) {
        return 0x00418745u;
    }
    if (roll >= 28) return 0x004183FFu;
    if (roll >= 25 && roll <= 27) return 0x004185AFu;
    return 0x00418745u;
}

__attribute__((naked)) static void spell_backfire_hook_naked(void) {
    __asm__ __volatile__(
        "subl $4, %%esp\n\t"
        "pushal\n\t"
        "pushl -0x128(%%ebp)\n\t"
        "call _dw1_handle_spell_backfire\n\t"
        "addl $4, %%esp\n\t"
        "movl %%eax, 32(%%esp)\n\t"
        "popal\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

/*
 * AI Target-Priority Adjuster called from get_next_geg @ 0x004072A4 (KIFernkampfZielPrioritaet).
 * Boosts target score (word [ebp-0x1C], higher = better) for enemy artillery, mages, ranged units,
 * and badly wounded units using configurable INI weights.
 */
void __cdecl dw1_adjust_target_score(int16_t *score_ptr, const uint8_t *target_u) {
    if (GetPrivateProfileIntA("KI", "KIFernkampfZielPrioritaet", 0, g_ini_path) == 0) {
        return;
    }
    if (!score_ptr || !target_u) return;

    int32_t score = (int32_t)(*score_ptr);
    uint8_t ranged_type = target_u[0x24]; /* 1..3 ranged, 4/7/8 artillery */
    uint8_t magic_cap   = target_u[0x15]; /* >0 mage/druid */

    if (ranged_type == 4 || ranged_type == 7 || ranged_type == 8) {
        score += (int32_t)GetPrivateProfileIntA("KI", "KIGeschuetzBonus", 45, g_ini_path);
    } else if (magic_cap > 0) {
        score += (int32_t)GetPrivateProfileIntA("KI", "KIMagierBonus", 35, g_ini_path);
    } else if (ranged_type >= 1 && ranged_type <= 3) {
        score += (int32_t)GetPrivateProfileIntA("KI", "KIFernkampfBonus", 25, g_ini_path);
    }

    if (*score_ptr > 0 && *score_ptr < 50) {
        score += (int32_t)GetPrivateProfileIntA("KI", "KIAngeschlagenBonus", 15, g_ini_path);
    }

    if (score > 300) score = 300;
    *score_ptr = (int16_t)score;
}

__attribute__((naked)) static void target_score_hook_naked(void) {
    __asm__ __volatile__(
        "pushal\n\t"
        "pushl -0x10(%%ebp)\n\t"
        "leal -0x1C(%%ebp), %%eax\n\t"
        "pushl %%eax\n\t"
        "call _dw1_adjust_target_score\n\t"
        "addl $8, %%esp\n\t"
        "popal\n\t"
        "movl $1, -0x68(%%ebp)\n\t"
        "movl $1, -0x50(%%ebp)\n\t"
        "pushl $0x004072B2\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

/*
 * AI Turn-Order Sorter called from copmi @ 0x00402D23 (AIRangedFirstOrder).
 * Reorders the AI unit list word [0x00604BC0] (length word [0x00605510]) so that:
 *   Tier 0: Artillery / Ranged / Mages act first (clear line of fire!)
 *   Tier 1: Slower melee infantry advance together (ascending BP)
 *   Tier 2: Faster cavalry / flankers follow instead of suiciding ahead of the army
 */
static int ai_unit_priority(int16_t uid) {
    if (uid < 0 || uid >= 500) return 9999;
    const uint8_t *u = (const uint8_t *)(0x0056C628u + (uint32_t)uid * 117u);
    uint8_t ranged_type = u[0x24]; /* 0x56C64C: 1..3 ranged, 4/7/8 artillery */
    uint8_t magic_cap   = u[0x15]; /* 0x56C63D: >0 mage/druid */
    uint8_t bp          = u[0x17]; /* 0x56C63F: movement points */

    if (ranged_type == 4 || ranged_type == 7 || ranged_type == 8) return 100 + bp; /* Artillery first */
    if (magic_cap > 0)                                            return 200 + bp; /* Mages second */
    if (ranged_type > 0)                                          return 300 + bp; /* Archers/Ranged third */
    return 400 + bp; /* Melee: slower infantry first, fast cavalry last so army advances together */
}

void __cdecl dw1_sort_ai_turn_order(void) {
    /*
     * Optional Balancing: KurzstreckenBogenFix=1
     * Fixes 1997 units with ranged_type == 1 and tiny short_range <= 3 (e.g. "Gefolge der Ritter"
     * with short_range=2 -> only 4 hexes) to proper bow/crossbow range (6/9 -> 12/18 hexes)
     * so enemy bowmen actually fire instead of endlessly patrolling out of range.
     */
    if (GetPrivateProfileIntA("Balancing", "KurzstreckenBogenFix", 1, g_ini_path) != 0) {
        int32_t total_units = *(volatile int32_t *)0x004F8048u;
        if (total_units > 0 && total_units <= 500) {
            for (int32_t uid = 0; uid < total_units; ++uid) {
                uint8_t *u = (uint8_t *)(0x0056C628u + (uint32_t)uid * 117u);
                if (u[0x24] == 1 && u[0x25] > 0 && u[0x25] <= 3 && u[0x27] == 0 && u[0x29] == 0) {
                    u[0x25] = 6; /* short_range = 6 (12 hexes) */
                    u[0x27] = 9; /* med_range   = 9 (18 hexes) */
                    if (u[0x26] < 4) u[0x26] = 4; /* short_power = 4 */
                    if (u[0x28] < 3) u[0x28] = 3; /* med_power   = 3 */
                }
            }
        }
    }

    if (GetPrivateProfileIntA("KI", "KIFernkampfZuerst", 0, g_ini_path) == 0) {
        return;
    }
    int16_t count = *(volatile int16_t *)0x00605510u;
    if (count <= 1 || count > 256) return;
    int16_t *list = (int16_t *)0x00604BC0u;

    /* Simple stable insertion sort */
    for (int i = 1; i < (int)count; ++i) {
        int16_t key = list[i];
        int key_prio = ai_unit_priority(key);
        int j = i - 1;
        while (j >= 0 && ai_unit_priority(list[j]) > key_prio) {
            list[j + 1] = list[j];
            --j;
        }
        list[j + 1] = key;
    }
}

__attribute__((naked)) static void copmi_sort_hook_naked(void) {
    __asm__ __volatile__(
        "pushal\n\t"
        "call _dw1_sort_ai_turn_order\n\t"
        "popal\n\t"
        "movl $0, 0x005F1EE0\n\t"
        "pushl $0x00402D2D\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

/*
 * QoL Hotkeys called from WM_KEYDOWN @ 0x00482B5D:
 *   F5  (0x74) -> QuickSave (WM_COMMAND 0x7EE)
 *   F9  (0x78) -> QuickLoad (WM_COMMAND 0x7EF)
 *   Tab (0x09) -> Center camera on next unmoved player unit
 *   W/A/S/D    -> Smooth 4K-aware camera scrolling (disabled during text input)
 * Returns 1 if handled (skip original switch), 0 to continue to original WM_KEYDOWN.
 */
static int32_t g_last_tab_uid = -1;

int __cdecl dw1_handle_qol_keydown(uint32_t vk) {
    if ((GetKeyState(VK_CONTROL) & 0x8000) || (GetKeyState(VK_MENU) & 0x8000)) {
        return 0;
    }

    HWND hwnd = *(HWND *)0x004F8054u;

    /* WASD smooth camera scrolling (only when not in text input [0x4F9A5C] or modal menu [0x4F8068]) */
    if ((vk == 'W' || vk == 'A' || vk == 'S' || vk == 'D') &&
        *(volatile int32_t *)0x004F9A5Cu == 0 &&
        *(volatile int8_t *)0x004F8068u == 0 &&
        GetPrivateProfileIntA("Komfort", "WASDKamera", 1, g_ini_path) != 0) {
        int32_t screen_w = *(volatile int32_t *)0x004F97ECu;
        int32_t mult = (screen_w >= 2560) ? 3 : ((screen_w >= 1600) ? 2 : 1);
        int32_t step_x = 56 * mult;
        int32_t step_y = 46 * mult;
        int32_t cx = (int32_t)(*(volatile int16_t *)0x004F97D8u);
        int32_t cy = (int32_t)(*(volatile int16_t *)0x004F97DCu);
        if (vk == 'W') cy -= step_y;
        else if (vk == 'S') cy += step_y;
        else if (vk == 'A') cx -= step_x;
        else if (vk == 'D') cx += step_x;
        if (cx < 0) cx = 0;
        if (cy < 0) cy = 0;
        *(volatile int16_t *)0x004F97D8u = (int16_t)cx;
        *(volatile int16_t *)0x004F97DCu = (int16_t)cy;
        return 1;
    }

    if ((vk == VK_F5 || vk == VK_F9) &&
        GetPrivateProfileIntA("Komfort", "SchnellspeichernF5F9", 1, g_ini_path) != 0) {
        if (hwnd) {
            PostMessageA(hwnd, WM_COMMAND, (vk == VK_F5) ? 0x7EEu : 0x7EFu, 0);
            return 1;
        }
    }

    if (vk == VK_TAB &&
        GetPrivateProfileIntA("Komfort", "TabNaechsteEinheit", 1, g_ini_path) != 0) {
        int32_t cur_player = *(volatile int32_t *)0x005F1ED8u;
        int32_t total_units = *(volatile int32_t *)0x004F8048u;
        if (total_units > 0 && total_units <= 500) {
            int32_t start = (g_last_tab_uid >= 0 && g_last_tab_uid < total_units)
                          ? (g_last_tab_uid + 1) : 0;
            for (int32_t step = 0; step < total_units; ++step) {
                int32_t uid = (start + step) % total_units;
                const uint8_t *u = (const uint8_t *)(0x0056C628u + (uint32_t)uid * 117u);
                uint8_t owner = u[0x01]; /* 0x56C629 */
                uint8_t bases = u[0x06]; /* 0x56C62E */
                uint8_t ap    = *(const uint8_t *)(0x005CD5DBu + (uint32_t)uid * 45u);
                if ((int32_t)owner == cur_player && bases > 0 && ap > 6) {
                    g_last_tab_uid = uid;
                    typedef void (__cdecl *center_fn_t)(int32_t);
                    ((center_fn_t)0x0049FF76u)(uid);
                    return 1;
                }
            }
        }
        return 1;
    }

    return 0;
}

__attribute__((naked)) static void qol_keydown_hook_naked(void) {
    __asm__ __volatile__(
        "pushal\n\t"
        "pushl 0x10(%%ebp)\n\t"
        "call _dw1_handle_qol_keydown\n\t"
        "addl $4, %%esp\n\t"
        "testl %%eax, %%eax\n\t"
        "popal\n\t"
        "jnz 1f\n\t"
        "movl 0x10(%%ebp), %%eax\n\t"
        "movl %%eax, -0x48(%%ebp)\n\t"
        "pushl $0x00483656\n\t"
        "ret\n\t"
        "1:\n\t"
        "movl $1, %%eax\n\t"
        "pushl $0x00484FBE\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

/*
 * Auto-Save with 5-slot rotation at start of each player turn (hooked at 0x0046C8E1).
 * Rotates save\autosave_5.kpd <- autosave_4.kpd <- ... <- autosave_1.kpd and writes
 * the new turn silently via save_load_dispatch(0x825, path) without opening any menu.
 */
static int32_t g_last_autosave_halfround = -1;

static void dw1_build_autosave_path(char *out_buf, int slot) {
    char base_dir[MAX_PATH];
    lstrcpynA(base_dir, g_ini_path, MAX_PATH);
    char *slash = NULL;
    for (char *p = base_dir; *p; ++p) {
        if (*p == '\\' || *p == '/') slash = p;
    }
    if (slash) *(slash + 1) = '\0';
    else lstrcpynA(base_dir, ".\\", MAX_PATH);

    char save_dir[MAX_PATH];
    wsprintfA(save_dir, "%ssave", base_dir);
    CreateDirectoryA(save_dir, NULL);
    wsprintfA(out_buf, "%s\\autosave_%d.kpd", save_dir, slot);
}

void __cdecl dw1_check_autosave(void) {
    if (GetPrivateProfileIntA("Komfort", "AutoSpeichern", 1, g_ini_path) == 0) {
        return;
    }
    int32_t cur_player = *(volatile int32_t *)0x005F1ED8u;
    int32_t half_round = *(volatile int32_t *)0x004F97F8u;
    if (cur_player == 1 && half_round >= 2 && half_round != g_last_autosave_halfround) {
        g_last_autosave_halfround = half_round;

        int max_slots = (int)GetPrivateProfileIntA("Komfort", "AutoSpeichernSlots", 5, g_ini_path);
        if (max_slots < 1) max_slots = 1;
        if (max_slots > 10) max_slots = 10;

        char p_old[MAX_PATH], p_new[MAX_PATH];
        for (int s = max_slots; s >= 2; --s) {
            dw1_build_autosave_path(p_old, s - 1);
            dw1_build_autosave_path(p_new, s);
            MoveFileExA(p_old, p_new, MOVEFILE_REPLACE_EXISTING);
        }

        dw1_build_autosave_path(p_new, 1);
        typedef int (__cdecl *save_dispatch_fn_t)(int32_t mode, char *path);
        ((save_dispatch_fn_t)0x0044B7F9u)(0x825, p_new);
    }
}

__attribute__((naked)) static void autosave_hook_naked(void) {
    __asm__ __volatile__(
        "pushal\n\t"
        "call _dw1_check_autosave\n\t"
        "popal\n\t"
        "movl $0x004F41A0, %%eax\n\t"
        "movl $0x004F41A8, %%ecx\n\t"
        "pushl $0x0046C8EB\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

/*
 * Mana regeneration bonus for player mages @ 0x0046ACAA (Balancing: MagieRegenerationBonus).
 * Only called when original roll < 6 (successful mana gain); adds INI bonus before max-mana cap.
 */
int32_t __cdecl dw1_adjust_mana_regen(int32_t unit_id, int32_t roll) {
    int32_t bonus = (int32_t)GetPrivateProfileIntA("Balancing", "MagieRegenerationBonus", 0, g_ini_path);
    if (bonus <= 0 || unit_id < 0 || unit_id >= 500) return roll;
    const uint8_t *u = (const uint8_t *)(0x0056C628u + (uint32_t)unit_id * 117u);
    if (u[0x01] == 1) { /* Player (Imperium) mage */
        return roll + bonus;
    }
    return roll;
}

__attribute__((naked)) static void mana_regen_hook_naked(void) {
    __asm__ __volatile__(
        "movl %%eax, -0x18(%%ebp)\n\t"
        "cmpl $6, -0x18(%%ebp)\n\t"
        "jge 1f\n\t"
        "pushal\n\t"
        "pushl -0x18(%%ebp)\n\t"
        "pushl 0x08(%%ebp)\n\t"
        "call _dw1_adjust_mana_regen\n\t"
        "addl $8, %%esp\n\t"
        "movl %%eax, -0x18(%%ebp)\n\t"
        "popal\n\t"
        "pushl $0x0046ACB7\n\t"
        "ret\n\t"
        "1:\n\t"
        "pushl $0x0046AD1E\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

/*
 * AI Ranged/Mage Protection helper for KIAggressivesVorruecken (0x0040A224 & 0x0040A433).
 */
int32_t __cdecl dw1_get_advance_bp(int32_t unit_id, int32_t bp) {
    if (GetPrivateProfileIntA("KI", "KIAggressivesVorruecken", 1, g_ini_path) == 0) {
        return bp >> 1;
    }
    if (GetPrivateProfileIntA("KI", "KIFernkampfSchutz", 1, g_ini_path) != 0 &&
        unit_id >= 0 && unit_id < 500) {
        const uint8_t *u = (const uint8_t *)(0x0056C628u + (uint32_t)unit_id * 117u);
        if (u[0x24] != 0 || u[0x15] != 0) {
            return bp >> 1;
        }
    }
    return bp;
}

__attribute__((naked)) static void adv_bp_hook1_naked(void) {
    __asm__ __volatile__(
        "pushl %%eax\n\t"
        "pushl %%ecx\n\t"
        "pushl %%edx\n\t"
        "pushl %%ebx\n\t"
        "pushl 0x08(%%ebp)\n\t"
        "call _dw1_get_advance_bp\n\t"
        "addl $8, %%esp\n\t"
        "movl %%eax, %%ebx\n\t"
        "popl %%edx\n\t"
        "popl %%ecx\n\t"
        "popl %%eax\n\t"
        "movl 0x00604D50, %%eax\n\t"
        "pushl $0x0040A22B\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

__attribute__((naked)) static void adv_bp_hook2_naked(void) {
    __asm__ __volatile__(
        "pushl %%eax\n\t"
        "pushl %%ecx\n\t"
        "pushl %%edx\n\t"
        "pushl %%ebx\n\t"
        "pushl 0x08(%%ebp)\n\t"
        "call _dw1_get_advance_bp\n\t"
        "addl $8, %%esp\n\t"
        "movl %%eax, %%ebx\n\t"
        "popl %%edx\n\t"
        "popl %%ecx\n\t"
        "popl %%eax\n\t"
        "movl 0x00604D50, %%eax\n\t"
        "pushl $0x0040A43A\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

/*
 * Naked hook for WM_LBUTTONDOWN @ 0x00483EEF (Bug #2: FixAnimClickCrash).
 * If any animation bit in dword [0x004F9760] & 0x17B is active, ignore click (return 1).
 */
__attribute__((naked)) static void lbutton_anim_hook_naked(void) {
    __asm__ __volatile__(
        "testl $0x17B, 0x004F9760\n\t"
        "jnz 1f\n\t"
        "movl $1, 0x005EF650\n\t"
        "pushl $0x00483EF9\n\t"
        "ret\n\t"
        "1:\n\t"
        "movl $1, %%eax\n\t"
        "pushl $0x00484FBE\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

static void init_ini_path(void) {
    char buf[MAX_PATH];
    DWORD len = GetModuleFileNameA(NULL, buf, MAX_PATH - 20);
    if (len > 0 && len < MAX_PATH - 20) {
        char *slash = NULL;
        for (DWORD i = 0; i < len; ++i) {
            if (buf[i] == '\\' || buf[i] == '/') slash = buf + i;
        }
        if (slash) {
            lstrcpyA(slash + 1, "dw1_cheats.ini");
            lstrcpyA(g_ini_path, buf);
            lstrcpyA(slash + 1, "undo.hex");
            lstrcpyA(g_undo_path, buf);
            lstrcpyA(slash + 1, "temp.000");
            lstrcpyA(g_temp_path, buf);
            lstrcpyA(slash + 1, "hi.t");
            lstrcpyA(g_hi_path, buf);
        }
    }
}

static void patch_push_str_ptr(uintptr_t push_va, uint32_t expected_va, const char *new_str) {
    uint8_t *addr = (uint8_t *)push_va;
    MEMORY_BASIC_INFORMATION mbi;
    if (!VirtualQuery(addr, &mbi, sizeof(mbi)) || mbi.State != MEM_COMMIT) return;
    if (addr[0] != 0x68) return;
    uint32_t cur = (uint32_t)addr[1]
                 | ((uint32_t)addr[2] << 8)
                 | ((uint32_t)addr[3] << 16)
                 | ((uint32_t)addr[4] << 24);
    if (cur != expected_va) return;

    DWORD old_prot = 0, dummy = 0;
    if (VirtualProtect(addr + 1, 4, PAGE_EXECUTE_READWRITE, &old_prot)) {
        uint32_t np = (uint32_t)(uintptr_t)new_str;
        addr[1] = (uint8_t)(np & 0xFF);
        addr[2] = (uint8_t)((np >> 8) & 0xFF);
        addr[3] = (uint8_t)((np >> 16) & 0xFF);
        addr[4] = (uint8_t)((np >> 24) & 0xFF);
        VirtualProtect(addr + 1, 4, old_prot, &dummy);
        FlushInstructionCache(GetCurrentProcess(), addr, 5);
    }
}

static void apply_dw1_patches(void) {
    /* Verify we are inside dw1.exe v1.31 by checking the exact 10 bytes at 0x00465ED6 */
    static const uint8_t expected[10] = {
        0x83, 0x7D, 0x8C, 0x02,             /* cmp dword ptr [ebp-0x74], 2 */
        0x0F, 0x8F, 0x90, 0x00, 0x00, 0x00  /* jg 0x00465F70 */
    };
    uint8_t *hook_addr = (uint8_t *)0x00465ED6u;

    /* Safely check that address is readable before comparing */
    MEMORY_BASIC_INFORMATION mbi;
    if (!VirtualQuery(hook_addr, &mbi, sizeof(mbi))) return;
    if (mbi.State != MEM_COMMIT) return;

    for (int i = 0; i < 10; ++i) {
        if (hook_addr[i] != expected[i]) return;
    }

    DWORD old_prot = 0;
    if (!VirtualProtect(hook_addr, 10, PAGE_EXECUTE_READWRITE, &old_prot)) return;

    int32_t rel = (int32_t)((uintptr_t)&artillery_hook_naked - ((uintptr_t)hook_addr + 5));
    hook_addr[0] = 0xE9; /* jmp rel32 */
    hook_addr[1] = (uint8_t)(rel & 0xFF);
    hook_addr[2] = (uint8_t)((rel >> 8) & 0xFF);
    hook_addr[3] = (uint8_t)((rel >> 16) & 0xFF);
    hook_addr[4] = (uint8_t)((rel >> 24) & 0xFF);
    for (int i = 5; i < 10; ++i) hook_addr[i] = 0x90; /* nop */

    DWORD dummy = 0;
    VirtualProtect(hook_addr, 10, old_prot, &dummy);
    FlushInstructionCache(GetCurrentProcess(), hook_addr, 10);

    /*
     * Fix #1: Redirect hardcoded "c:\undo.hex" (0x00453E14: push 0x004F405C)
     * to <game_dir>\undo.hex so Win10/11 without admin rights doesn't fail with ERROR_ACCESS_DENIED.
     */
    if (GetPrivateProfileIntA("Fehlerbehebungen", "UndoPfadKorrigieren", 1, g_ini_path) != 0) {
        patch_push_str_ptr(0x00453E14u, 0x004F405Cu, g_undo_path);
    }

    /*
     * Fix #1b: Redirect hardcoded "c:\temp.000" (5 sites) and "c:\hi.t" (2 sites)
     * to <game_dir>\temp.000 and <game_dir>\hi.t (avoids C:\ Access Denied under Win10/11).
     */
    if (GetPrivateProfileIntA("Fehlerbehebungen", "TempUndHighscorePfadeKorrigieren", 1, g_ini_path) != 0) {
        patch_push_str_ptr(0x00401B78u, 0x004F0E14u, g_hi_path);
        patch_push_str_ptr(0x00401EE8u, 0x004F0E2Cu, g_hi_path);
        patch_push_str_ptr(0x0042EA48u, 0x004F21ACu, g_temp_path);
        patch_push_str_ptr(0x0049194Cu, 0x004FB050u, g_temp_path);
        patch_push_str_ptr(0x00491A22u, 0x004FB05Cu, g_temp_path);
        patch_push_str_ptr(0x00491A31u, 0x004FB068u, g_temp_path);
        patch_push_str_ptr(0x00491C94u, 0x004FB088u, g_temp_path);
    }

    /*
     * Fix #1c: Fix wrong registry key "Software\Ikarion\Demonworld" (0x0042E206)
     * -> "SOFTWARE\IKARION Software GmbH\Demonworld" (0x004F3668).
     */
    if (GetPrivateProfileIntA("Fehlerbehebungen", "RegistryPfadKorrigieren", 1, g_ini_path) != 0) {
        patch_push_str_ptr(0x0042E206u, 0x004F2190u, (const char *)0x004F3668u);
    }

    /*
     * Fix #2: Prevent UI/worker-thread race condition when clicking during spell/unit animations.
     * - WM_RBUTTONDOWN @ 0x00483ADD: skip sub_4AA43E(1) UI-thread animation pump -> jmp short 0x00483B15
     * - WM_LBUTTONDOWN @ 0x00483EEF: ignore left-click while animation bits (0x004F9760 & 0x17B) are active
     */
    if (GetPrivateProfileIntA("Fehlerbehebungen", "KlickAbsturzBeiAnimationBeheben", 1, g_ini_path) != 0) {
        /* WM_RBUTTONDOWN @ 0x00483ADD: A1 60 97 4F 00 -> EB 36 90 90 90 */
        static const uint8_t rbtn_expected[5] = { 0xA1, 0x60, 0x97, 0x4F, 0x00 };
        uint8_t *rbtn_addr = (uint8_t *)0x00483ADDu;
        if (VirtualQuery(rbtn_addr, &mbi, sizeof(mbi)) && mbi.State == MEM_COMMIT) {
            int match = 1;
            for (int i = 0; i < 5; ++i) {
                if (rbtn_addr[i] != rbtn_expected[i]) { match = 0; break; }
            }
            if (match && VirtualProtect(rbtn_addr, 5, PAGE_EXECUTE_READWRITE, &old_prot)) {
                rbtn_addr[0] = 0xEB; /* jmp short +0x36 (0x00483B15) */
                rbtn_addr[1] = 0x36;
                rbtn_addr[2] = 0x90;
                rbtn_addr[3] = 0x90;
                rbtn_addr[4] = 0x90;
                VirtualProtect(rbtn_addr, 5, old_prot, &dummy);
                FlushInstructionCache(GetCurrentProcess(), rbtn_addr, 5);
            }
        }

        /* WM_LBUTTONDOWN @ 0x00483EEF: C7 05 50 F6 5E 00 01 00 00 00 -> jmp lbutton_anim_hook_naked */
        static const uint8_t lbtn_expected[10] = {
            0xC7, 0x05, 0x50, 0xF6, 0x5E, 0x00, 0x01, 0x00, 0x00, 0x00
        };
        uint8_t *lbtn_addr = (uint8_t *)0x00483EEFu;
        if (VirtualQuery(lbtn_addr, &mbi, sizeof(mbi)) && mbi.State == MEM_COMMIT) {
            int match = 1;
            for (int i = 0; i < 10; ++i) {
                if (lbtn_addr[i] != lbtn_expected[i]) { match = 0; break; }
            }
            if (match && VirtualProtect(lbtn_addr, 10, PAGE_EXECUTE_READWRITE, &old_prot)) {
                int32_t lrel = (int32_t)((uintptr_t)&lbutton_anim_hook_naked - ((uintptr_t)lbtn_addr + 5));
                lbtn_addr[0] = 0xE9;
                lbtn_addr[1] = (uint8_t)(lrel & 0xFF);
                lbtn_addr[2] = (uint8_t)((lrel >> 8) & 0xFF);
                lbtn_addr[3] = (uint8_t)((lrel >> 16) & 0xFF);
                lbtn_addr[4] = (uint8_t)((lrel >> 24) & 0xFF);
                for (int i = 5; i < 10; ++i) lbtn_addr[i] = 0x90;
                VirtualProtect(lbtn_addr, 10, old_prot, &dummy);
                FlushInstructionCache(GetCurrentProcess(), lbtn_addr, 10);
            }
        }
    }

    /*
     * Fix #4: Copy-paste bug in Isthak defeat branches (0x004B9AF5 & 0x004B9B35).
     * Both branches show "Die Isthak haben verloren." but erroneously award victory to Isthak
     * (setting 0x4F9950 = [0x4F9930], 0x4F994C = 1, 0x4F992C = 0) instead of Imperium
     * (setting 0x4F994C = [0x4F992C], 0x4F9950 = 1, 0x4F9930 = 0).
     */
    if (GetPrivateProfileIntA("Fehlerbehebungen", "IsthakNiederlageBugBeheben", 1, g_ini_path) != 0) {
        static const uint8_t defeat_expected[30] = {
            0xA1, 0x30, 0x99, 0x4F, 0x00,                   /* mov eax, [0x004F9930] */
            0xA3, 0x50, 0x99, 0x4F, 0x00,                   /* mov [0x004F9950], eax */
            0xC7, 0x05, 0x4C, 0x99, 0x4F, 0x00, 1, 0, 0, 0, /* mov dword [0x004F994C], 1 */
            0xC7, 0x05, 0x2C, 0x99, 0x4F, 0x00, 0, 0, 0, 0  /* mov dword [0x004F992C], 0 */
        };
        static const uintptr_t defeat_addrs[2] = { 0x004B9AF5u, 0x004B9B35u };
        for (int b = 0; b < 2; ++b) {
            uint8_t *addr = (uint8_t *)defeat_addrs[b];
            if (VirtualQuery(addr, &mbi, sizeof(mbi)) && mbi.State == MEM_COMMIT) {
                int match = 1;
                for (int i = 0; i < 30; ++i) {
                    if (addr[i] != defeat_expected[i]) { match = 0; break; }
                }
                if (match && VirtualProtect(addr, 30, PAGE_EXECUTE_READWRITE, &old_prot)) {
                    addr[1]  = 0x2C; /* [0x004F992C] */
                    addr[6]  = 0x4C; /* [0x004F994C] */
                    addr[12] = 0x50; /* [0x004F9950] */
                    addr[22] = 0x30; /* [0x004F9930] */
                    VirtualProtect(addr, 30, old_prot, &dummy);
                    FlushInstructionCache(GetCurrentProcess(), addr, 30);
                }
            }
        }
    }

    /*
     * Fix #5: Prevent hard exit(0) on AI command buffer overflow ("Befehlsueberlauf") @ 0x00402ECF.
     * Instead of MessageBoxA + exit(0), jump cleanly to 0x00405A54 (skip faulty unit, continue AI turn).
     */
    if (GetPrivateProfileIntA("Fehlerbehebungen", "KIBefehlsueberlaufBeheben", 1, g_ini_path) != 0) {
        static const uint8_t ovf_expected[7] = {
            0x6A, 0x00, 0x68, 0xF0, 0x0E, 0x4F, 0x00 /* push 0; push "Fehler" */
        };
        uint8_t *ovf_addr = (uint8_t *)0x00402ECFu;
        if (VirtualQuery(ovf_addr, &mbi, sizeof(mbi)) && mbi.State == MEM_COMMIT) {
            int match = 1;
            for (int i = 0; i < 7; ++i) {
                if (ovf_addr[i] != ovf_expected[i]) { match = 0; break; }
            }
            if (match && VirtualProtect(ovf_addr, 5, PAGE_EXECUTE_READWRITE, &old_prot)) {
                /* jmp 0x00405A54: rel = 0x00405A54 - 0x00402ED4 = 0x00002B80 */
                ovf_addr[0] = 0xE9;
                ovf_addr[1] = 0x80;
                ovf_addr[2] = 0x2B;
                ovf_addr[3] = 0x00;
                ovf_addr[4] = 0x00;
                VirtualProtect(ovf_addr, 5, old_prot, &dummy);
                FlushInstructionCache(GetCurrentProcess(), ovf_addr, 5);
            }
        }
    }

    /*
     * Cheat: NoSpellBackfire (live INI toggle) @ 0x004183F2.
     * Prevents caster self-damage/death on failed spells (also fixes the original || bug at 0x00418595).
     */
    {
        static const uint8_t spell_expected[13] = {
            0x83, 0xBD, 0xD8, 0xFE, 0xFF, 0xFF, 0x1C,       /* cmp dword ptr [ebp-0x128], 28 */
            0x0F, 0x8C, 0x96, 0x01, 0x00, 0x00              /* jl 0x00418595 */
        };
        uint8_t *spell_addr = (uint8_t *)0x004183F2u;
        if (VirtualQuery(spell_addr, &mbi, sizeof(mbi)) && mbi.State == MEM_COMMIT) {
            int match = 1;
            for (int i = 0; i < 13; ++i) {
                if (spell_addr[i] != spell_expected[i]) { match = 0; break; }
            }
            if (match && VirtualProtect(spell_addr, 13, PAGE_EXECUTE_READWRITE, &old_prot)) {
                int32_t srel = (int32_t)((uintptr_t)&spell_backfire_hook_naked - ((uintptr_t)spell_addr + 5));
                spell_addr[0] = 0xE9;
                spell_addr[1] = (uint8_t)(srel & 0xFF);
                spell_addr[2] = (uint8_t)((srel >> 8) & 0xFF);
                spell_addr[3] = (uint8_t)((srel >> 16) & 0xFF);
                spell_addr[4] = (uint8_t)((srel >> 24) & 0xFF);
                for (int i = 5; i < 13; ++i) spell_addr[i] = 0x90;
                VirtualProtect(spell_addr, 13, old_prot, &dummy);
                FlushInstructionCache(GetCurrentProcess(), spell_addr, 13);
            }
        }
    }

    /*
     * AI Module 1: AICoordinatedFocus @ 0x0040788D in get_next_geg.
     * Changes target-score evaluation radius from BP / 3 to BP / 1 so AI uses its
     * coordinated target scoring across 3x greater distance instead of chasing nearest bait.
     */
    if (GetPrivateProfileIntA("KI", "KIKoordinierterFokus", 1, g_ini_path) != 0) {
        static const uint8_t focus_expected[5] = { 0xBB, 0x03, 0x00, 0x00, 0x00 }; /* mov ebx, 3 */
        uint8_t *focus_addr = (uint8_t *)0x0040788Du;
        if (VirtualQuery(focus_addr, &mbi, sizeof(mbi)) && mbi.State == MEM_COMMIT) {
            int match = 1;
            for (int i = 0; i < 5; ++i) {
                if (focus_addr[i] != focus_expected[i]) { match = 0; break; }
            }
            if (match && VirtualProtect(focus_addr + 1, 1, PAGE_EXECUTE_READWRITE, &old_prot)) {
                focus_addr[1] = 0x01; /* mov ebx, 1 */
                VirtualProtect(focus_addr + 1, 1, old_prot, &dummy);
                FlushInstructionCache(GetCurrentProcess(), focus_addr, 5);
            }
        }
    }

    /*
     * AI Module 2: KIAggressivesVorruecken + KIFernkampfSchutz (live INI toggles)
     * @ 0x0040A224 & 0x0040A433 in was_soll_ich_tun (7 bytes each: D1 FB A1 50 4D 60 00).
     */
    {
        static const uint8_t adv_expected[7] = { 0xD1, 0xFB, 0xA1, 0x50, 0x4D, 0x60, 0x00 };
        const uintptr_t adv_addrs[2] = { 0x0040A224u, 0x0040A433u };
        const uintptr_t adv_hooks[2] = { (uintptr_t)&adv_bp_hook1_naked, (uintptr_t)&adv_bp_hook2_naked };
        for (int a = 0; a < 2; ++a) {
            uint8_t *adv_addr = (uint8_t *)adv_addrs[a];
            if (VirtualQuery(adv_addr, &mbi, sizeof(mbi)) && mbi.State == MEM_COMMIT) {
                int match = 1;
                for (int i = 0; i < 7; ++i) {
                    if (adv_addr[i] != adv_expected[i]) { match = 0; break; }
                }
                if (match && VirtualProtect(adv_addr, 7, PAGE_EXECUTE_READWRITE, &old_prot)) {
                    int32_t arel = (int32_t)(adv_hooks[a] - ((uintptr_t)adv_addr + 5));
                    adv_addr[0] = 0xE9;
                    adv_addr[1] = (uint8_t)(arel & 0xFF);
                    adv_addr[2] = (uint8_t)((arel >> 8) & 0xFF);
                    adv_addr[3] = (uint8_t)((arel >> 16) & 0xFF);
                    adv_addr[4] = (uint8_t)((arel >> 24) & 0xFF);
                    adv_addr[5] = 0x90;
                    adv_addr[6] = 0x90;
                    VirtualProtect(adv_addr, 7, old_prot, &dummy);
                    FlushInstructionCache(GetCurrentProcess(), adv_addr, 7);
                }
            }
        }
    }

    /*
     * AI Module 3: AIRangedFirstOrder (live INI toggle) @ 0x00402D23 in copmi.
     * Reorders AI turn list so artillery/mages/ranged fire first, then infantry advances together,
     * and fast cavalry follows in coordination instead of suiciding alone.
     */
    {
        static const uint8_t sort_expected[10] = {
            0xC7, 0x05, 0xE0, 0x1E, 0x5F, 0x00, 0x00, 0x00, 0x00, 0x00
        };
        uint8_t *sort_addr = (uint8_t *)0x00402D23u;
        if (VirtualQuery(sort_addr, &mbi, sizeof(mbi)) && mbi.State == MEM_COMMIT) {
            int match = 1;
            for (int i = 0; i < 10; ++i) {
                if (sort_addr[i] != sort_expected[i]) { match = 0; break; }
            }
            if (match && VirtualProtect(sort_addr, 10, PAGE_EXECUTE_READWRITE, &old_prot)) {
                int32_t crel = (int32_t)((uintptr_t)&copmi_sort_hook_naked - ((uintptr_t)sort_addr + 5));
                sort_addr[0] = 0xE9;
                sort_addr[1] = (uint8_t)(crel & 0xFF);
                sort_addr[2] = (uint8_t)((crel >> 8) & 0xFF);
                sort_addr[3] = (uint8_t)((crel >> 16) & 0xFF);
                sort_addr[4] = (uint8_t)((crel >> 24) & 0xFF);
                for (int i = 5; i < 10; ++i) sort_addr[i] = 0x90;
                VirtualProtect(sort_addr, 10, old_prot, &dummy);
                FlushInstructionCache(GetCurrentProcess(), sort_addr, 10);
            }
        }
    }

    /*
     * AI Module 4: KIFernkampfZielPrioritaet (live INI toggle) @ 0x004072A4 in get_next_geg.
     * Prioritizes enemy artillery, mages, ranged units, and wounded targets.
     */
    {
        static const uint8_t score_expected[14] = {
            0xC7, 0x45, 0x98, 0x01, 0x00, 0x00, 0x00, /* mov dword ptr [ebp-0x68], 1 */
            0xC7, 0x45, 0xB0, 0x01, 0x00, 0x00, 0x00  /* mov dword ptr [ebp-0x50], 1 */
        };
        uint8_t *score_addr = (uint8_t *)0x004072A4u;
        if (VirtualQuery(score_addr, &mbi, sizeof(mbi)) && mbi.State == MEM_COMMIT) {
            int match = 1;
            for (int i = 0; i < 14; ++i) {
                if (score_addr[i] != score_expected[i]) { match = 0; break; }
            }
            if (match && VirtualProtect(score_addr, 14, PAGE_EXECUTE_READWRITE, &old_prot)) {
                int32_t trel = (int32_t)((uintptr_t)&target_score_hook_naked - ((uintptr_t)score_addr + 5));
                score_addr[0] = 0xE9;
                score_addr[1] = (uint8_t)(trel & 0xFF);
                score_addr[2] = (uint8_t)((trel >> 8) & 0xFF);
                score_addr[3] = (uint8_t)((trel >> 16) & 0xFF);
                score_addr[4] = (uint8_t)((trel >> 24) & 0xFF);
                for (int i = 5; i < 14; ++i) score_addr[i] = 0x90;
                VirtualProtect(score_addr, 14, old_prot, &dummy);
                FlushInstructionCache(GetCurrentProcess(), score_addr, 14);
            }
        }
    }

    /*
     * QoL Module 1: F5/F9 QuickSave/QuickLoad & Tab Next Unit @ 0x00482B5D (11 bytes).
     */
    {
        static const uint8_t key_expected[11] = {
            0x8B, 0x45, 0x10, 0x89, 0x45, 0xB8, 0xE9, 0xEE, 0x0A, 0x00, 0x00
        };
        uint8_t *key_addr = (uint8_t *)0x00482B5Du;
        if (VirtualQuery(key_addr, &mbi, sizeof(mbi)) && mbi.State == MEM_COMMIT) {
            int match = 1;
            for (int i = 0; i < 11; ++i) {
                if (key_addr[i] != key_expected[i]) { match = 0; break; }
            }
            if (match && VirtualProtect(key_addr, 11, PAGE_EXECUTE_READWRITE, &old_prot)) {
                int32_t krel = (int32_t)((uintptr_t)&qol_keydown_hook_naked - ((uintptr_t)key_addr + 5));
                key_addr[0] = 0xE9;
                key_addr[1] = (uint8_t)(krel & 0xFF);
                key_addr[2] = (uint8_t)((krel >> 8) & 0xFF);
                key_addr[3] = (uint8_t)((krel >> 16) & 0xFF);
                key_addr[4] = (uint8_t)((krel >> 24) & 0xFF);
                for (int i = 5; i < 11; ++i) key_addr[i] = 0x90;
                VirtualProtect(key_addr, 11, old_prot, &dummy);
                FlushInstructionCache(GetCurrentProcess(), key_addr, 11);
            }
        }
    }

    /*
     * QoL Module 2: Auto-Save at start of each player turn @ 0x0046C8E1 (10 bytes).
     */
    {
        static const uint8_t auto_expected[10] = {
            0xB8, 0xA0, 0x41, 0x4F, 0x00, 0xB9, 0xA8, 0x41, 0x4F, 0x00
        };
        uint8_t *auto_addr = (uint8_t *)0x0046C8E1u;
        if (VirtualQuery(auto_addr, &mbi, sizeof(mbi)) && mbi.State == MEM_COMMIT) {
            int match = 1;
            for (int i = 0; i < 10; ++i) {
                if (auto_addr[i] != auto_expected[i]) { match = 0; break; }
            }
            if (match && VirtualProtect(auto_addr, 10, PAGE_EXECUTE_READWRITE, &old_prot)) {
                int32_t srel = (int32_t)((uintptr_t)&autosave_hook_naked - ((uintptr_t)auto_addr + 5));
                auto_addr[0] = 0xE9;
                auto_addr[1] = (uint8_t)(srel & 0xFF);
                auto_addr[2] = (uint8_t)((srel >> 8) & 0xFF);
                auto_addr[3] = (uint8_t)((srel >> 16) & 0xFF);
                auto_addr[4] = (uint8_t)((srel >> 24) & 0xFF);
                for (int i = 5; i < 10; ++i) auto_addr[i] = 0x90;
                VirtualProtect(auto_addr, 10, old_prot, &dummy);
                FlushInstructionCache(GetCurrentProcess(), auto_addr, 10);
            }
        }
    }

    /*
     * Balancing Module: MagieRegenerationBonus @ 0x0046ACAA (13 bytes).
     */
    {
        static const uint8_t mana_expected[13] = {
            0x89, 0x45, 0xE8, 0x83, 0x7D, 0xE8, 0x06, 0x0F, 0x8D, 0x67, 0x00, 0x00, 0x00
        };
        uint8_t *mana_addr = (uint8_t *)0x0046ACAAu;
        if (VirtualQuery(mana_addr, &mbi, sizeof(mbi)) && mbi.State == MEM_COMMIT) {
            int match = 1;
            for (int i = 0; i < 13; ++i) {
                if (mana_addr[i] != mana_expected[i]) { match = 0; break; }
            }
            if (match && VirtualProtect(mana_addr, 13, PAGE_EXECUTE_READWRITE, &old_prot)) {
                int32_t mrel = (int32_t)((uintptr_t)&mana_regen_hook_naked - ((uintptr_t)mana_addr + 5));
                mana_addr[0] = 0xE9;
                mana_addr[1] = (uint8_t)(mrel & 0xFF);
                mana_addr[2] = (uint8_t)((mrel >> 8) & 0xFF);
                mana_addr[3] = (uint8_t)((mrel >> 16) & 0xFF);
                mana_addr[4] = (uint8_t)((mrel >> 24) & 0xFF);
                for (int i = 5; i < 13; ++i) mana_addr[i] = 0x90;
                VirtualProtect(mana_addr, 13, old_prot, &dummy);
                FlushInstructionCache(GetCurrentProcess(), mana_addr, 13);
            }
        }
    }
    /*
     * Audio Engine Upgrade (Phase 1): 64-voice stereo mixer, WAV overrides,
     * CRITICAL_SECTION thread safety, improved constant-power stereo panning,
     * and Unit-Sound-Slot-6 copy-paste loader fix (@ 0x0043C12E).
     */
    audio_engine_init(g_ini_path);
    portable_reg_init(g_ini_path, 0x006084B8u, 0x006084BCu, 0x006084B4u, 0x006084B0u, 0x006084C0u);
    apply_dw1_combat_fixes(g_ini_path);
    apply_dw1_widescreen(g_ini_path);
    apply_dw1_combat_hud(g_ini_path);
}

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, LPVOID reserved) {
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hinst);
        init_ini_path();
        apply_dw1_patches();
    } else if (reason == DLL_PROCESS_DETACH) {
        audio_engine_shutdown();
        if (g_real_dplayx) {
            FreeLibrary(g_real_dplayx);
            g_real_dplayx = NULL;
        }
    }
    return TRUE;
}
