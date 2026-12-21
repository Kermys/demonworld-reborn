/*
 * Demonworld 1 (v1.31) — Isog.exe Runtime Bugfixes ([I1], [I6..I10], [I12], [I14], [I15a])
 *
 * Included from lsdll.c and invoked via apply_isog_fixes(hinst, g_ini_path).
 *
 * HOST SAFETY:
 *   Only activates when loaded inside Isog.exe (v1.31, ImageBase 0x00400000,
 *   SizeOfImage >= 0x001FE000, exact WinMain prologue @ 0x0041ABD6, and
 *   FreeLibrary call @ 0x0040A235). Never touches dw1.exe or Kampagne.exe.
 *
 * DLL PINNING & IDEMPOTENCY ([I13]):
 *   Isog.exe calls FreeLibrary(hLib) at 0x0040A235 after EVERY lsdll_dispatch
 *   call. Before installing any hook/patch, this module pins lsdll.dll in the
 *   Isog.exe process permanently via GetModuleHandleExA(PIN | FROM_ADDRESS),
 *   with a LoadLibraryA(self_path) fallback, and uses a patch-once guard.
 *
 * INI switches under [Isog] in dw1_cheats.ini (all default = 1):
 *   TempIsoPfadBeheben=1         ; [I1]   Guard strrchr NULL before temp.iso strcpy (0x0040A572)
 *   KampfFormelBeheben=1         ; [I6]   Attacker power (+Waffe fallback for 0) & no wear on miss
 *   KillElementBoundsBeheben=1   ; [I7]   Bounds-check visibility slot < 13 (0x0040E197)
 *   HeapAllocNullCheckBeheben=1  ; [I8]   NULL-guard lsdll_dispatch HeapAlloc before memset (0x00409AF1)
 *   BinPathUnderreadBeheben=1    ; [I9]   Guard 1-byte stack underread when DW_BIN_PATH is empty (0x00409BE4)
 *   PathfindingBoundsBeheben=1   ; [I10]  Bounds-check (x, y) in recursive_ap_floodfill (0x0040AAD3)
 *   CdfDivZeroBeheben=1          ; [I12]  Guard div-by-zero when CDF sum <= 1 (0x00403C32)
 *   MixerKanalBoundsBeheben=1    ; [I14]  Bounds-check mixer channel 0 <= ch < 20 (0x00401671)
 *   KeinCDCheck=1                ; [I15a] Skip CD-1 prompt (kampa.dat) on exit (0x0041836A)
 *
 * Deliberately skipped / conservative:
 *   - [I6] 5/11 hit chance: Geschick (+0x14) & Wahrscheinlichkeit (+0x3F) are
 *     never referenced in combat code (HUD only), so a formula is speculative.
 *   - [I8] script loader 0x00409866: only called from 0x0040540B before lsdll.dll loads.
 *   - [I10] cost >= ap_left: GroundTile+0x03 == 0 is the unvisited/unreachable sentinel
 *     checked by move_unit_along_path (0x0040B583), so changing >= to > alone is unsafe.
 *   - [I15d] 0x888 dur-- quirk (0x00426881): shared verbatim with dw1.exe; kept unchanged.
 */

#include "../common/portable_reg.h"

#ifndef ISOG_GMHE_FLAG_PIN
#define ISOG_GMHE_FLAG_PIN          0x00000001u
#endif
#ifndef ISOG_GMHE_FLAG_FROM_ADDRESS
#define ISOG_GMHE_FLAG_FROM_ADDRESS 0x00000004u
#endif

typedef BOOL (WINAPI *isog_gmhe_fn_t)(DWORD dwFlags, LPCSTR lpModuleName, HMODULE *phModule);

static int  g_isog_applied = 0;
static char g_isog_dw_pal_path[MAX_PATH] = ".\\dw.pal";

static int isog_is_target_host(void) {
    HMODULE hMain = GetModuleHandleA(NULL);
    if (hMain != (HMODULE)(uintptr_t)0x00400000u) return 0;

    const uint8_t *base = (const uint8_t *)hMain;
    const IMAGE_DOS_HEADER *dos = (const IMAGE_DOS_HEADER *)base;
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return 0;
    if (dos->e_lfanew <= 0 || dos->e_lfanew > 0x1000) return 0;

    const IMAGE_NT_HEADERS *nt = (const IMAGE_NT_HEADERS *)(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return 0;
    if (nt->OptionalHeader.ImageBase != 0x00400000u) return 0;
    if (nt->OptionalHeader.SizeOfImage < 0x001FE000u) return 0;

    /* Exact 16-byte WinMain prologue @ 0x0041ABD6 */
    static const uint8_t sig_winmain[16] = {
        0x55, 0x8B, 0xEC, 0x81, 0xEC, 0x28, 0x01, 0x00,
        0x00, 0x53, 0x56, 0x57, 0xC7, 0x05, 0xF8, 0xA1
    };
    /* FreeLibrary(hLib) call @ 0x0040A235 */
    static const uint8_t sig_freelib[6] = {
        0xFF, 0x15, 0xF4, 0x43, 0x54, 0x00
    };

    if (!lp_bytes_match((const uint8_t *)0x0041ABD6u, sig_winmain, sizeof(sig_winmain))) {
        return 0;
    }
    if (!lp_bytes_match((const uint8_t *)0x0040A235u, sig_freelib, sizeof(sig_freelib))) {
        return 0;
    }
    return 1;
}

static int isog_pin_self(HINSTANCE hinst) {
    HMODULE hK32 = GetModuleHandleA("kernel32.dll");
    if (hK32) {
        isog_gmhe_fn_t pfn = (isog_gmhe_fn_t)(uintptr_t)GetProcAddress(hK32, "GetModuleHandleExA");
        if (pfn) {
            HMODULE pinned = NULL;
            if (pfn(ISOG_GMHE_FLAG_PIN | ISOG_GMHE_FLAG_FROM_ADDRESS,
                    (LPCSTR)&g_isog_applied, &pinned) && pinned != NULL) {
                return 1;
            }
        }
    }

    char self_path[MAX_PATH];
    DWORD len = GetModuleFileNameA(hinst, self_path, MAX_PATH);
    if (len > 0 && len < MAX_PATH) {
        if (LoadLibraryA(self_path) != NULL) {
            return 1;
        }
    }
    return 0;
}

static int isog_patch_va_raw(uintptr_t va, const uint8_t *expected,
                             const uint8_t *replacement, size_t len) {
    uint8_t *addr = (uint8_t *)va;
    if (expected && !lp_bytes_match(addr, expected, len)) return 0;

    DWORD old_prot = 0, dummy = 0;
    if (!VirtualProtect(addr, len, PAGE_EXECUTE_READWRITE, &old_prot)) return 0;
    for (size_t i = 0; i < len; ++i) addr[i] = replacement[i];
    VirtualProtect(addr, len, old_prot, &dummy);
    FlushInstructionCache(GetCurrentProcess(), addr, len);
    return 1;
}

static int isog_install_jmp_va(uintptr_t va, const uint8_t *expected,
                               size_t len, uintptr_t target) {
    if (len < 5 || len > 24) return 0;
    uint8_t *addr = (uint8_t *)va;
    if (expected && !lp_bytes_match(addr, expected, len)) return 0;

    uint8_t buf[24];
    int32_t rel = (int32_t)(target - (va + 5));
    buf[0] = 0xE9; /* jmp rel32 */
    buf[1] = (uint8_t)(rel & 0xFF);
    buf[2] = (uint8_t)((rel >> 8) & 0xFF);
    buf[3] = (uint8_t)((rel >> 16) & 0xFF);
    buf[4] = (uint8_t)((rel >> 24) & 0xFF);
    for (size_t i = 5; i < len; ++i) buf[i] = 0x90;

    return isog_patch_va_raw(va, NULL, buf, len);
}

/* ============================================================================
 * [I1] Guard strrchr(path, '\\') NULL return before strcpy(..., "temp.iso")
 *      Hook @ 0x0040A572 (5 B): add esp,8; inc eax; push eax
 * ============================================================================ */
__attribute__((naked)) static void isog_i1_hook(void) {
    __asm__ __volatile__(
        "addl $8, %%esp\n\t"
        "testl %%eax, %%eax\n\t"
        "jz 1f\n\t"
        "incl %%eax\n\t"
        "jmp 2f\n\t"
        "1:\n\t"
        "leal -0xDE0(%%ebp), %%eax\n\t"
        "2:\n\t"
        "pushl %%eax\n\t"
        "movl $0x0040A577, %%eax\n\t"
        "jmp *%%eax\n\t"
        ::: "memory"
    );
}

/* ============================================================================
 * [I6a] Use attacker's power stat instead of defender's in calc_iso_attack_damage
 *       Reads StaticUnit[atk_unit] (+0x1D/+0x3E), falling back to Waffe (+0x09/+0x42)
 *       when zero (e.g. Dar Kilmor in E12.DAT #0).
 *       Hook @ 0x0040DD7D (6 B) -> resumes @ 0x0040DDB8 with ebx = power.
 * ============================================================================ */
uint32_t __cdecl isog_i6_get_power(int16_t atk_unit) {
    if (atk_unit < 0) return 0;
    const uint8_t *units = *(const uint8_t * const *)0x0049E1B8u;
    if (!units) return 0;
    const uint8_t *u = units + (uint32_t)(uint16_t)atk_unit * 0x75u;
    uint32_t pwr = ((uint32_t)u[0x1D] << 8) | (uint32_t)u[0x3E];
    if (pwr == 0) {
        pwr = ((uint32_t)u[0x09] << 8) | (uint32_t)u[0x42];
    }
    return pwr;
}

__attribute__((naked)) static void isog_i6_power_hook(void) {
    __asm__ __volatile__(
        "movswl -0x14(%%ebp), %%eax\n\t"
        "pushl %%eax\n\t"
        "call _isog_i6_get_power\n\t"
        "addl $4, %%esp\n\t"
        "movl %%eax, %%ebx\n\t"
        "movl $0x0040DDB8, %%eax\n\t"
        "jmp *%%eax\n\t"
        ::: "memory"
    );
}

/* ============================================================================
 * [I6b] Skip defender armor degradation on misses
 *       Hook @ 0x0040DE18 (14 B) -> sets raw/net dmg = 0 and jumps to 0x0040DEDA.
 * ============================================================================ */
__attribute__((naked)) static void isog_i6_miss_hook(void) {
    __asm__ __volatile__(
        "movw $0, -0x4(%%ebp)\n\t"
        "movw $0, -0x8(%%ebp)\n\t"
        "movl $0x0040DEDA, %%eax\n\t"
        "jmp *%%eax\n\t"
        ::: "memory"
    );
}

/* ============================================================================
 * [I7] Bounds-check visibility slot < 13 before memset(0x50A3C8 + (slot << 14))
 *      Hook @ 0x0040E197 (9 B): shl edx,14; add edx,0x50A3C8
 *      Slots 0..12 end at 0x53E3C8 (< EXT_DESC @ 0x541550, hHeap @ 0x541CA0).
 * ============================================================================ */
__attribute__((naked)) static void isog_i7_hook(void) {
    __asm__ __volatile__(
        "cmpl $13, %%edx\n\t"
        "jae 1f\n\t"
        "shll $14, %%edx\n\t"
        "addl $0x0050A3C8, %%edx\n\t"
        "movl $0x0040E1A0, %%eax\n\t"
        "jmp *%%eax\n\t"
        "1:\n\t"
        "addl $8, %%esp\n\t"
        "movl $0x0040E1A9, %%eax\n\t"
        "jmp *%%eax\n\t"
        ::: "memory"
    );
}

/* ============================================================================
 * [I8] NULL-guard HeapAlloc buffers (0x450814 / 0x450870) before memset
 *      Hook @ 0x00409AF1 (5 B) -> resumes @ 0x00409B33.
 * ============================================================================ */
void __cdecl isog_i8_zero_lsdll_bufs(void) {
    int32_t count = *(const int32_t *)0x00451528u;
    if (count <= 0) return;

    uint8_t *p1 = *(uint8_t * const *)0x00450814u;
    if (p1 != NULL) {
        size_t n1 = (size_t)count * 14u;
        for (size_t i = 0; i < n1; ++i) p1[i] = 0xFFu;
    }

    uint8_t *p2 = *(uint8_t * const *)0x00450870u;
    if (p2 != NULL) {
        size_t n2 = (size_t)count * 28u;
        for (size_t i = 0; i < n2; ++i) p2[i] = 0x00u;
    }
}

__attribute__((naked)) static void isog_i8_buf_hook(void) {
    __asm__ __volatile__(
        "call _isog_i8_zero_lsdll_bufs\n\t"
        "movl $0x00409B33, %%eax\n\t"
        "jmp *%%eax\n\t"
        ::: "memory"
    );
}

/* ============================================================================
 * [I9] Guard 1-byte stack underread when DW_BIN_PATH is empty in lsdll_dispatch
 *      Hook @ 0x00409BE4 (8 B): movsx eax, byte ptr [ebp+eax-0x111]
 * ============================================================================ */
__attribute__((naked)) static void isog_i9_hook(void) {
    __asm__ __volatile__(
        "testl %%eax, %%eax\n\t"
        "jz 1f\n\t"
        "movsbl -0x111(%%ebp,%%eax,1), %%eax\n\t"
        "movl $0x00409BEC, %%ecx\n\t"
        "jmp *%%ecx\n\t"
        "1:\n\t"
        "movl $0x00409C09, %%eax\n\t"
        "jmp *%%eax\n\t"
        ::: "memory"
    );
}

/* ============================================================================
 * [I10] Bounds-check (x, y) in recursive_ap_floodfill @ 0x0040AAD3 (6 B)
 *       map_w @ 0x0050A330, map_h @ 0x0050A334
 * ============================================================================ */
__attribute__((naked)) static void isog_i10_bounds_hook(void) {
    __asm__ __volatile__(
        "pushl %%ebp\n\t"
        "movl %%esp, %%ebp\n\t"
        "pushl %%ebx\n\t"
        "pushl %%esi\n\t"
        "pushl %%edi\n\t"
        "movl 0x08(%%ebp), %%eax\n\t"
        "testl %%eax, %%eax\n\t"
        "jl 1f\n\t"
        "cmpl 0x0050A330, %%eax\n\t"
        "jge 1f\n\t"
        "movl 0x0C(%%ebp), %%eax\n\t"
        "testl %%eax, %%eax\n\t"
        "jl 1f\n\t"
        "cmpl 0x0050A334, %%eax\n\t"
        "jge 1f\n\t"
        "movl $0x0040AAD9, %%eax\n\t"
        "jmp *%%eax\n\t"
        "1:\n\t"
        "movl $0x0040AE6C, %%eax\n\t"
        "jmp *%%eax\n\t"
        ::: "memory"
    );
}

/* ============================================================================
 * [I12] Guard div-by-zero in sample_cdf_table when sum <= 1
 *       Hook @ 0x00403C32 (7 B): mov ecx, [0x44E368]; dec ecx
 *       NOTE: Preserves eax (rand() return value) on normal path!
 * ============================================================================ */
__attribute__((naked)) static void isog_i12_hook(void) {
    __asm__ __volatile__(
        "movl 0x0044E368, %%ecx\n\t"
        "cmpl $1, %%ecx\n\t"
        "jle 1f\n\t"
        "decl %%ecx\n\t"
        "movl $0x00403C39, %%edx\n\t"
        "jmp *%%edx\n\t"
        "1:\n\t"
        "movl $1, %%eax\n\t"
        "movl $0x00403C8C, %%edx\n\t"
        "jmp *%%edx\n\t"
        ::: "memory"
    );
}

/* ============================================================================
 * [I14] Bounds-check mixer channel index (0 <= ch < 20) in play_sound_channel
 *       Hook @ 0x00401671 (6 B): push ebp; mov ebp,esp; sub esp,0x28
 * ============================================================================ */
__attribute__((naked)) static void isog_i14_hook(void) {
    __asm__ __volatile__(
        "pushl %%ebp\n\t"
        "movl %%esp, %%ebp\n\t"
        "subl $0x28, %%esp\n\t"
        "cmpl $20, 0x08(%%ebp)\n\t"
        "jae 1f\n\t"
        "movl $0x00401677, %%eax\n\t"
        "jmp *%%eax\n\t"
        "1:\n\t"
        "xorl %%eax, %%eax\n\t"
        "leave\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

/* ============================================================================
 * Entry point: detect Isog.exe, pin DLL, apply enabled fixes once
 * ============================================================================ */
static void apply_isog_fixes(HINSTANCE hinst, const char *ini_path) {
    if (g_isog_applied) return;
    if (!isog_is_target_host()) return;

    g_isog_applied = 1;

    if (!isog_pin_self(hinst)) {
        lp_log("[Isog] WARNUNG: DLL-Pinning fehlgeschlagen - keine Isog-Hooks installiert.");
        return;
    }

    lp_log("Isog.exe erkannt - lsdll.dll dauerhaft gepinnt, wende Isog-Patches an.");
    int applied = 0;

    /* [I1] strrchr NULL guard for temp.iso */
    if (GetPrivateProfileIntA("Isog", "TempIsoPfadBeheben", 1, ini_path) != 0) {
        static const uint8_t i1_exp[5] = { 0x83, 0xC4, 0x08, 0x40, 0x50 };
        if (isog_install_jmp_va(0x0040A572u, i1_exp, sizeof(i1_exp),
                                (uintptr_t)&isog_i1_hook)) {
            lp_log("[I1] strrchr-NULL-Check fuer temp.iso aktiv (0x0040A572).");
            ++applied;
        }
    }

    /* [I6] calc_iso_attack_damage: attacker power (+Waffe fallback) & no wear on miss */
    if (GetPrivateProfileIntA("Isog", "KampfFormelBeheben", 1, ini_path) != 0) {
        static const uint8_t i6a_exp[6] = { 0x0F, 0xBF, 0x45, 0xE8, 0x8B, 0xC8 };
        static const uint8_t i6b_exp[14] = {
            0x66, 0xC7, 0x45, 0xFC, 0x00, 0x00, 0x66, 0x8B,
            0x45, 0xFC, 0x66, 0x89, 0x45, 0xF8
        };
        if (lp_bytes_match((const uint8_t *)0x0040DD7Du, i6a_exp, sizeof(i6a_exp)) &&
            lp_bytes_match((const uint8_t *)0x0040DE18u, i6b_exp, sizeof(i6b_exp))) {
            int ok_i6 = 1;
            ok_i6 &= isog_install_jmp_va(0x0040DD7Du, i6a_exp, sizeof(i6a_exp),
                                         (uintptr_t)&isog_i6_power_hook);
            ok_i6 &= isog_install_jmp_va(0x0040DE18u, i6b_exp, sizeof(i6b_exp),
                                         (uintptr_t)&isog_i6_miss_hook);
            if (ok_i6) {
                lp_log("[I6] Angreifer-Staerke (+Waffe-Fallback) & kein Ruestungsverschleiss bei Fehlschlag aktiv.");
                ++applied;
            }
        }
    }

    /* [I7] kill_element visibility slot bounds check (slot < 13) */
    if (GetPrivateProfileIntA("Isog", "KillElementBoundsBeheben", 1, ini_path) != 0) {
        static const uint8_t i7_exp[9] = {
            0xC1, 0xE2, 0x0E, 0x81, 0xC2, 0xC8, 0xA3, 0x50, 0x00
        };
        if (isog_install_jmp_va(0x0040E197u, i7_exp, sizeof(i7_exp),
                                (uintptr_t)&isog_i7_hook)) {
            lp_log("[I7] kill_element Sicht-Slot-Grenze (< 13) aktiv (0x0040E197).");
            ++applied;
        }
    }

    /* [I8] lsdll_dispatch HeapAlloc NULL guard before memset */
    if (GetPrivateProfileIntA("Isog", "HeapAllocNullCheckBeheben", 1, ini_path) != 0) {
        static const uint8_t i8_exp[5] = { 0xA1, 0x28, 0x15, 0x45, 0x00 };
        if (isog_install_jmp_va(0x00409AF1u, i8_exp, sizeof(i8_exp),
                                (uintptr_t)&isog_i8_buf_hook)) {
            lp_log("[I8] lsdll_dispatch HeapAlloc-NULL-Guard aktiv (0x00409AF1).");
            ++applied;
        }
    }

    /* [I9] lsdll_dispatch DW_BIN_PATH empty-string 1-byte stack underread guard */
    if (GetPrivateProfileIntA("Isog", "BinPathUnderreadBeheben", 1, ini_path) != 0) {
        static const uint8_t i9_exp[8] = {
            0x0F, 0xBE, 0x84, 0x05, 0xEF, 0xFE, 0xFF, 0xFF
        };
        if (isog_install_jmp_va(0x00409BE4u, i9_exp, sizeof(i9_exp),
                                (uintptr_t)&isog_i9_hook)) {
            lp_log("[I9] DW_BIN_PATH Stack-Underread-Guard aktiv (0x00409BE4).");
            ++applied;
        }
    }

    /* [I10] recursive_ap_floodfill (x, y) bounds check */
    if (GetPrivateProfileIntA("Isog", "PathfindingBoundsBeheben", 1, ini_path) != 0) {
        static const uint8_t i10_exp[6] = { 0x55, 0x8B, 0xEC, 0x53, 0x56, 0x57 };
        if (isog_install_jmp_va(0x0040AAD3u, i10_exp, sizeof(i10_exp),
                                (uintptr_t)&isog_i10_bounds_hook)) {
            lp_log("[I10] Pathfinding-(x,y)-Bounds-Check aktiv (0x0040AAD3).");
            ++applied;
        }
    }

    /* [I12] sample_cdf_table div-by-zero guard (sum <= 1 -> return 1) */
    if (GetPrivateProfileIntA("Isog", "CdfDivZeroBeheben", 1, ini_path) != 0) {
        static const uint8_t i12_exp[7] = {
            0x8B, 0x0D, 0x68, 0xE3, 0x44, 0x00, 0x49
        };
        if (isog_install_jmp_va(0x00403C32u, i12_exp, sizeof(i12_exp),
                                (uintptr_t)&isog_i12_hook)) {
            lp_log("[I12] sample_cdf_table Div-by-Zero-Guard aktiv (0x00403C32).");
            ++applied;
        }
    }

    /* [I14] play_sound_channel channel bounds check (0 <= ch < 20) */
    if (GetPrivateProfileIntA("Isog", "MixerKanalBoundsBeheben", 1, ini_path) != 0) {
        static const uint8_t i14_exp[6] = { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x28 };
        if (isog_install_jmp_va(0x00401671u, i14_exp, sizeof(i14_exp),
                                (uintptr_t)&isog_i14_hook)) {
            lp_log("[I14] Mixer-Kanal-Grenze (0..19) aktiv (0x00401671).");
            ++applied;
        }
    }

    /* [I15a] Skip CD-1 prompt (kampa.dat) on exit */
    if (GetPrivateProfileIntA("Isog", "KeinCDCheck", 1, ini_path) != 0) {
        static const uint8_t i15a_exp[5] = { 0xE8, 0x21, 0x71, 0x00, 0x00 };
        static const uint8_t i15a_rep[5] = { 0x90, 0x90, 0x90, 0x90, 0x90 };
        if (isog_patch_va_raw(0x0041836Au, i15a_exp, i15a_rep, sizeof(i15a_exp))) {
            lp_log("[I15a] CD-1-Abfrage beim Beenden uebersprungen (0x0041836A).");
            ++applied;
        }
    }

    /* [I5b] Redirect hardcoded "c:\dw.pal" (0x0042E26A & 0x0042E2FD) to <game_dir>\dw.pal */
    if (GetPrivateProfileIntA("Isog", "DwPalPfadBeheben", 1, ini_path) != 0) {
        lstrcpynA(g_isog_dw_pal_path, ini_path, MAX_PATH - 12);
        char *pslash = NULL;
        for (char *p = g_isog_dw_pal_path; *p; ++p) {
            if (*p == '\\' || *p == '/') pslash = p;
        }
        if (pslash) lstrcpyA(pslash + 1, "dw.pal");
        else lstrcpyA(g_isog_dw_pal_path, ".\\dw.pal");

        static const uint8_t pal1_exp[5] = { 0x68, 0x20, 0x21, 0x45, 0x00 };
        static const uint8_t pal2_exp[5] = { 0x68, 0x2C, 0x21, 0x45, 0x00 };
        uint32_t ptr_va = (uint32_t)(uintptr_t)g_isog_dw_pal_path;
        uint8_t pal_rep[5] = {
            0x68,
            (uint8_t)(ptr_va & 0xFFu),
            (uint8_t)((ptr_va >> 8) & 0xFFu),
            (uint8_t)((ptr_va >> 16) & 0xFFu),
            (uint8_t)((ptr_va >> 24) & 0xFFu)
        };
        int ok_pal = 1;
        ok_pal &= isog_patch_va_raw(0x0042E26Au, pal1_exp, pal_rep, 5);
        ok_pal &= isog_patch_va_raw(0x0042E2FDu, pal2_exp, pal_rep, 5);
        if (ok_pal) {
            lp_log("[I5b] c:\\dw.pal auf Spielordner umgeleitet (0x0042E26A, 0x0042E2FD).");
            ++applied;
        }
    }

    /* [Portable] Registry-free virtualization for Isog.exe (ADVAPI32 IAT 0x00544350..0x0054435C) */
    if (portable_reg_init(ini_path, 0u, 0x00544354u, 0x00544350u, 0x00544358u, 0x0054435Cu)) {
        lp_log("[Portable] Registry-freier Modus fuer Isog.exe aktiv (dw1_registry.ini).");
        ++applied;
    }

    char summary[64];
    wsprintfA(summary, "[Isog] Fertig: %d Patch-Gruppen aktiviert.", applied);
    lp_log(summary);
}
