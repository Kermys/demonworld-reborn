/*
 * Demonworld 1 (v1.31) — Kampagne.exe Runtime Bugfixes ([K1..K17])
 *
 * Included from smackw32.c and invoked via apply_kampagne_fixes(g_ini_path).
 * Every single patch verifies exact expected bytes against Kampagne.exe (v1.31)
 * before writing, uses VirtualProtect + FlushInstructionCache, and leaves
 * Kampagne.exe untouched on disk.
 *
 * INI switches under [Kampagne] in dw1_cheats.ini (all default = 1, LogAktiv = 0):
 *   MappingNullCheckBeheben=1       ; [K1]  Anonymous CreateFileMappingA + NULL-checks + static fallback
 *   SaveHeapLeakBeheben=1           ; [K2]  HeapFree(0x694 B) in save_ein_wrap (0x00401842)
 *   IsthakBoundsBeheben=1           ; [K3]  ISTHAK index clamp 1..35 (0x00424B74)
 *   UnitNameTerminatorBeheben=1     ; [K4]  UNIT 40+ char name NUL-termination (0x00424642..0x0042476D)
 *   ScriptTrimUndKarteBeheben=1     ; [K6/K7/K16] scr_trim_line underflow, KARTE strcspn, scr_fgets EOF
 *   LauncherPfadeUndFehlerBeheben=1 ; [K8/K9b] bounded cmdline/quoting + CreateProcessA error dialog
 *   RegistryReadAccessBeheben=1     ; [K9a] RegOpenKeyExA(KEY_READ) before RegCreateKeyExA
 *   DwPalPfadKorrigieren=1          ; [K10] Redirect c:\dw.pal to <game_dir>\dw.pal
 *   ResetSchwierigkeitBeheben=1     ; [K11] Restore DW_STARTARMEE (0x00AD0F74) on RESET
 *   HighscoreBugsBeheben=1          ; [K12/K13] save_highscore overflow/wb + load_highscore OOB/shift/rb
 *   ArmeeUndItemBugsBeheben=1       ; [K14/K15] dismiss div0 + slots 0..4; add_item bounds + overflow
 *   LsdllGuardUndCacheAktiv=1       ; [K17a/b] load_ein_wrap NULL guard + lsdll.dll handle cache
 */

static int kp_bytes_match(const uint8_t *addr, const uint8_t *expected, size_t len) {
    MEMORY_BASIC_INFORMATION mbi;
    if (!VirtualQuery(addr, &mbi, sizeof(mbi)) || mbi.State != MEM_COMMIT) {
        return 0;
    }
    for (size_t i = 0; i < len; ++i) {
        if (addr[i] != expected[i]) return 0;
    }
    return 1;
}

static int kp_patch_bytes(uintptr_t va, const uint8_t *expected, const uint8_t *replacement, size_t len) {
    uint8_t *addr = (uint8_t *)va;
    if (!kp_bytes_match(addr, expected, len)) return 0;

    DWORD old_prot = 0, dummy = 0;
    if (!VirtualProtect(addr, len, PAGE_EXECUTE_READWRITE, &old_prot)) return 0;
    for (size_t i = 0; i < len; ++i) {
        addr[i] = replacement[i];
    }
    VirtualProtect(addr, len, old_prot, &dummy);
    FlushInstructionCache(GetCurrentProcess(), addr, len);
    return 1;
}

static int kp_install_jmp(uintptr_t va, const uint8_t *expected, size_t len, uintptr_t target) {
    if (len < 5) return 0;
    uint8_t *addr = (uint8_t *)va;
    if (!kp_bytes_match(addr, expected, len)) return 0;

    DWORD old_prot = 0, dummy = 0;
    if (!VirtualProtect(addr, len, PAGE_EXECUTE_READWRITE, &old_prot)) return 0;

    int32_t rel = (int32_t)(target - ((uintptr_t)addr + 5));
    addr[0] = 0xE9; /* jmp rel32 */
    addr[1] = (uint8_t)(rel & 0xFF);
    addr[2] = (uint8_t)((rel >> 8) & 0xFF);
    addr[3] = (uint8_t)((rel >> 16) & 0xFF);
    addr[4] = (uint8_t)((rel >> 24) & 0xFF);
    for (size_t i = 5; i < len; ++i) {
        addr[i] = 0x90; /* nop */
    }
    VirtualProtect(addr, len, old_prot, &dummy);
    FlushInstructionCache(GetCurrentProcess(), addr, len);
    return 1;
}

static int kp_install_call(uintptr_t va, const uint8_t *expected, size_t len, uintptr_t target) {
    if (len < 5) return 0;
    uint8_t *addr = (uint8_t *)va;
    if (!kp_bytes_match(addr, expected, len)) return 0;

    DWORD old_prot = 0, dummy = 0;
    if (!VirtualProtect(addr, len, PAGE_EXECUTE_READWRITE, &old_prot)) return 0;

    int32_t rel = (int32_t)(target - ((uintptr_t)addr + 5));
    addr[0] = 0xE8; /* call rel32 */
    addr[1] = (uint8_t)(rel & 0xFF);
    addr[2] = (uint8_t)((rel >> 8) & 0xFF);
    addr[3] = (uint8_t)((rel >> 16) & 0xFF);
    addr[4] = (uint8_t)((rel >> 24) & 0xFF);
    for (size_t i = 5; i < len; ++i) {
        addr[i] = 0x90; /* nop */
    }
    VirtualProtect(addr, len, old_prot, &dummy);
    FlushInstructionCache(GetCurrentProcess(), addr, len);
    return 1;
}

static int kp_patch_push_str(uintptr_t push_va, uint32_t expected_va, const char *new_str) {
    uint8_t expected[5];
    uint8_t replacement[5];
    uint32_t np = (uint32_t)(uintptr_t)new_str;

    expected[0] = 0x68;
    expected[1] = (uint8_t)(expected_va & 0xFF);
    expected[2] = (uint8_t)((expected_va >> 8) & 0xFF);
    expected[3] = (uint8_t)((expected_va >> 16) & 0xFF);
    expected[4] = (uint8_t)((expected_va >> 24) & 0xFF);

    replacement[0] = 0x68;
    replacement[1] = (uint8_t)(np & 0xFF);
    replacement[2] = (uint8_t)((np >> 8) & 0xFF);
    replacement[3] = (uint8_t)((np >> 16) & 0xFF);
    replacement[4] = (uint8_t)((np >> 24) & 0xFF);

    return kp_patch_bytes(push_va, expected, replacement, 5);
}

static size_t kp_strnlen_s(const char *s, size_t max_len) {
    if (!s) return 0;
    size_t n = 0;
    while (n < max_len && s[n] != '\0') ++n;
    return n;
}

static size_t kp_append_str(char *dst, size_t cap, size_t pos, const char *src) {
    if (!dst || cap == 0 || !src) return pos;
    while (pos + 1 < cap && *src != '\0') {
        dst[pos++] = *src++;
    }
    dst[pos] = '\0';
    return pos;
}

/* ============================================================================
 * [K1] Safe anonymous CreateFileMappingA + MapViewOfFile NULL-check + fallback
 * ============================================================================ */
static uint8_t g_k1_fallback_buf[1000];

void __cdecl kp_k1_init_mapping(void) {
    HANDLE hMap = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, 1000u, NULL);
    *(HANDLE *)0x004F2B20u = hMap;

    void *view = NULL;
    if (hMap != NULL) {
        view = MapViewOfFile(hMap, FILE_MAP_ALL_ACCESS, 0, 0, 0);
    }
    if (view == NULL) {
        view = g_k1_fallback_buf;
    }

    *(void **)0x00AD12A4u = view;
    FillMemory(view, 1000u, 0xFF);
}

__attribute__((naked)) static void kp_k1_hook_naked(void) {
    __asm__ __volatile__(
        "pushal\n\t"
        "call _kp_k1_init_mapping\n\t"
        "popal\n\t"
        "pushl $0x0040D782\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

/* ============================================================================
 * [K2] HeapFree leaked 0x694-byte header buffer in save_ein_wrap (0x00401842)
 * ============================================================================ */
void __cdecl kp_k2_free_ext_hdr(void) {
    HANDLE heap = *(HANDLE *)0x004CA204u;
    void *ptr   = *(void **)0x00458A30u;
    if (heap != NULL && ptr != NULL) {
        HeapFree(heap, 0, ptr);
        *(void **)0x00458A30u = NULL;
    }
}

__attribute__((naked)) static void kp_k2_hook_naked(void) {
    __asm__ __volatile__(
        "movl $0x00401096, %%eax\n\t"
        "call *%%eax\n\t"
        "addl $8, %%esp\n\t"
        "pushal\n\t"
        "call _kp_k2_free_ext_hdr\n\t"
        "popal\n\t"
        "pushl $0x0040184A\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

/* ============================================================================
 * [K3] ISTHAK bounds check (1 <= index <= 35) @ 0x00424B74
 * ============================================================================ */
__attribute__((naked)) static void kp_k3_isthak_bounds_hook(void) {
    __asm__ __volatile__(
        "cmpl $1, %%eax\n\t"
        "jl 1f\n\t"
        "cmpl $35, %%eax\n\t"
        "jg 1f\n\t"
        "movl $1, 0x00AD0F78(,%%eax,4)\n\t"
        "1:\n\t"
        "pushl $0x00424B7F\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

/* ============================================================================
 * [K4] UNIT parser NUL-termination for 40+ char unit names (20x in script!)
 * ============================================================================ */
char g_k4_unit_name[64];

void __cdecl kp_k4_copy_unit_name(void) {
    const char *src = (const char *)0x00FC5F80u;
    size_t i = 0;
    while (i + 1 < sizeof(g_k4_unit_name)) {
        char c = src[i];
        if (c == '"' || c == '\0') break;
        g_k4_unit_name[i++] = c;
    }
    g_k4_unit_name[i] = '\0';
}

__attribute__((naked)) static void kp_k4_clear_hook(void) {
    __asm__ __volatile__(
        "movb $0, -0xF8(%%ebp)\n\t"
        "movb $0, _g_k4_unit_name\n\t"
        "pushl $0x00424649\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

__attribute__((naked)) static void kp_k4_copy_hook(void) {
    __asm__ __volatile__(
        "pushal\n\t"
        "call _kp_k4_copy_unit_name\n\t"
        "popal\n\t"
        "pushl $0x004246CC\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

/* ============================================================================
 * [K6] scr_trim_line 16-bit index underflow on empty / "//" / ">>>" lines
 * ============================================================================ */
__attribute__((naked)) static void kp_k6_len_check_hook(void) {
    __asm__ __volatile__(
        "testl %%eax, %%eax\n\t"
        "jnz 1f\n\t"
        "pushl $0x004238B7\n\t"
        "ret\n\t"
        "1:\n\t"
        "decl %%eax\n\t"
        "movw %%ax, -0x04(%%ebp)\n\t"
        "pushl $0x00423827\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

__attribute__((naked)) static void kp_k6_dec_check_hook(void) {
    __asm__ __volatile__(
        "cmpw $0, -0x04(%%ebp)\n\t"
        "je 1f\n\t"
        "decw -0x04(%%ebp)\n\t"
        "pushl $0x00423827\n\t"
        "ret\n\t"
        "1:\n\t"
        "pushl $0x004238B7\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

/* ============================================================================
 * [K7] KARTE parser: verify strcspn actually found ',' before scr_trim_line
 * ============================================================================ */
__attribute__((naked)) static void kp_k7_comma1_hook(void) {
    __asm__ __volatile__(
        "cmpl $0xFF, %%eax\n\t"
        "jae 1f\n\t"
        "cmpb $0x2C, 0x00FC5F80(%%eax)\n\t"
        "jne 1f\n\t"
        "incl %%eax\n\t"
        "pushl %%eax\n\t"
        "movl $0x00401159, %%eax\n\t"
        "call *%%eax\n\t"
        "pushl $0x00424943\n\t"
        "ret\n\t"
        "1:\n\t"
        "pushl $0x0042499C\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

__attribute__((naked)) static void kp_k7_comma2_hook(void) {
    __asm__ __volatile__(
        "cmpl $0xFF, %%eax\n\t"
        "jae 1f\n\t"
        "cmpb $0x2C, 0x00FC5F80(%%eax)\n\t"
        "jne 1f\n\t"
        "incl %%eax\n\t"
        "pushl %%eax\n\t"
        "movl $0x00401159, %%eax\n\t"
        "call *%%eax\n\t"
        "pushl $0x00424979\n\t"
        "ret\n\t"
        "1:\n\t"
        "pushl $0x0042499C\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

/* ============================================================================
 * [K8 / K9b] Safe bounded launcher cmdline (with quoting for spaces) + errors
 * ============================================================================ */
static int kp_has_space(const char *s) {
    if (!s) return 0;
    for (size_t i = 0; s[i] != '\0'; ++i) {
        if (s[i] == ' ' || s[i] == '\t') return 1;
    }
    return 0;
}

static void kp_build_exe_cmdline(char *dst, size_t cap, const char *exe_name, const char *arg1, const char *arg2) {
    const char *bin = (const char *)0x004D90B0u;
    size_t pos = 0;
    int quote = kp_has_space(bin) || kp_has_space(exe_name);

    dst[0] = '\0';
    if (quote) pos = kp_append_str(dst, cap, pos, "\"");
    pos = kp_append_str(dst, cap, pos, bin);
    pos = kp_append_str(dst, cap, pos, exe_name);
    if (quote) pos = kp_append_str(dst, cap, pos, "\"");
    if (arg1 && arg1[0] != '\0') {
        pos = kp_append_str(dst, cap, pos, " ");
        pos = kp_append_str(dst, cap, pos, arg1);
        if (arg2 && arg2[0] != '\0') {
            pos = kp_append_str(dst, cap, pos, arg2);
        }
    }
}

void __cdecl kp_k8_build_dw1_cmd(char *dst) {
    kp_build_exe_cmdline(dst, 0x108u, "dw1.exe", "Kampagne", NULL);
}

void __cdecl kp_k8_build_isog_cmd(char *dst) {
    kp_build_exe_cmdline(dst, 0x108u, "isog.exe", "Kampagne", NULL);
}

void __cdecl kp_k8_build_loadgame_cmd(char *dst) {
    const char *save = (const char *)0x00AD1080u;
    kp_build_exe_cmdline(dst, 0x108u, "dw1.exe", "loadgame:", save);
}

void __cdecl kp_k8_build_isog_cfg_path(char *dst) {
    const char *bin = (const char *)0x004D90B0u;
    size_t pos = 0;
    dst[0] = '\0';
    pos = kp_append_str(dst, 0x108u, pos, bin);
    (void)kp_append_str(dst, 0x108u, pos, "isog.cfg");
}

__attribute__((naked)) static void kp_k8_dw1_hook(void) {
    __asm__ __volatile__(
        "pushal\n\t"
        "leal -0x164(%%ebp), %%eax\n\t"
        "pushl %%eax\n\t"
        "call _kp_k8_build_dw1_cmd\n\t"
        "addl $4, %%esp\n\t"
        "popal\n\t"
        "pushl $0x0040C28C\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

__attribute__((naked)) static void kp_k8_isog_hook(void) {
    __asm__ __volatile__(
        "pushal\n\t"
        "leal -0x268(%%ebp), %%eax\n\t"
        "pushl %%eax\n\t"
        "call _kp_k8_build_isog_cmd\n\t"
        "addl $4, %%esp\n\t"
        "popal\n\t"
        "pushl $0x0040C858\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

__attribute__((naked)) static void kp_k8_isog_cfg_hook(void) {
    __asm__ __volatile__(
        "pushal\n\t"
        "leal -0x164(%%ebp), %%eax\n\t"
        "pushl %%eax\n\t"
        "call _kp_k8_build_isog_cfg_path\n\t"
        "addl $4, %%esp\n\t"
        "popal\n\t"
        "pushl $0x0040C6CE\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

__attribute__((naked)) static void kp_k8_loadgame_hook(void) {
    __asm__ __volatile__(
        "pushal\n\t"
        "leal -0x164(%%ebp), %%eax\n\t"
        "pushl %%eax\n\t"
        "call _kp_k8_build_loadgame_cmd\n\t"
        "addl $4, %%esp\n\t"
        "popal\n\t"
        "pushl $0x0040CCAE\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

DWORD __cdecl kp_k9_report_launch_error(const char *exe_label) {
    DWORD err = GetLastError();
    *(int32_t *)0x00AD0738u = 0;

    char msg[320];
    wsprintfA(msg,
        "Fehler beim Starten von %s (Win32-Fehlercode %lu).\r\n\r\n"
        "Bitte pr\xFC" "fen Sie, ob die Datei im Spielordner vorhanden ist "
        "und die Registry-Pfade korrekt gesetzt sind.",
        exe_label, (unsigned long)err);
    MessageBoxA(NULL, msg, "Kampagne.exe - Startfehler", MB_OK | MB_ICONERROR);
    return err;
}

const char g_k9_lbl_dw1[]      = "dw1.exe";
const char g_k9_lbl_isog[]     = "isog.exe";
const char g_k9_lbl_loadgame[] = "dw1.exe (loadgame)";

__attribute__((naked)) static void kp_k9_err_dw1_hook(void) {
    __asm__ __volatile__(
        "subl $4, %%esp\n\t"
        "pushal\n\t"
        "pushl $_g_k9_lbl_dw1\n\t"
        "call _kp_k9_report_launch_error\n\t"
        "addl $4, %%esp\n\t"
        "movl %%eax, 32(%%esp)\n\t"
        "popal\n\t"
        "popl -0x18(%%ebp)\n\t"
        "pushl $0x0040C49A\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

__attribute__((naked)) static void kp_k9_err_isog_hook(void) {
    __asm__ __volatile__(
        "subl $4, %%esp\n\t"
        "pushal\n\t"
        "pushl $_g_k9_lbl_isog\n\t"
        "call _kp_k9_report_launch_error\n\t"
        "addl $4, %%esp\n\t"
        "movl %%eax, 32(%%esp)\n\t"
        "popal\n\t"
        "popl -0x18(%%ebp)\n\t"
        "pushl $0x0040CA66\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

__attribute__((naked)) static void kp_k9_err_loadgame_hook(void) {
    __asm__ __volatile__(
        "subl $4, %%esp\n\t"
        "pushal\n\t"
        "pushl $_g_k9_lbl_loadgame\n\t"
        "call _kp_k9_report_launch_error\n\t"
        "addl $4, %%esp\n\t"
        "movl %%eax, 32(%%esp)\n\t"
        "popal\n\t"
        "popl -0x18(%%ebp)\n\t"
        "pushl $0x0040CEC8\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

/* ============================================================================
 * [K9a] RegOpenKeyExA(KEY_READ) fallback to RegCreateKeyExA (zero ADVAPI32 link)
 * ============================================================================ */
typedef LONG (WINAPI *reg_open_ex_a_fn)(HKEY, LPCSTR, DWORD, REGSAM, PHKEY);
typedef LONG (WINAPI *reg_create_ex_a_fn)(HKEY, LPCSTR, DWORD, LPSTR, DWORD, REGSAM,
                                          LPSECURITY_ATTRIBUTES, PHKEY, LPDWORD);

static reg_open_ex_a_fn   g_reg_open_ex_a   = NULL;
static reg_create_ex_a_fn g_reg_create_ex_a = NULL;

static LONG WINAPI kp_k9_reg_open_read_or_create(
    HKEY hKey, LPCSTR lpSubKey, DWORD reserved, LPSTR lpClass,
    DWORD dwOptions, REGSAM samDesired, LPSECURITY_ATTRIBUTES lpSA,
    PHKEY phkResult, LPDWORD lpdwDisposition)
{
    if (g_reg_open_ex_a != NULL) {
        LONG rc = g_reg_open_ex_a(hKey, lpSubKey, 0, KEY_READ, phkResult);
        if (rc == ERROR_SUCCESS) {
            if (lpdwDisposition != NULL) {
                *lpdwDisposition = REG_OPENED_EXISTING_KEY;
            }
            return ERROR_SUCCESS;
        }
    }
    if (g_reg_create_ex_a != NULL) {
        return g_reg_create_ex_a(hKey, lpSubKey, reserved, lpClass,
                                 dwOptions, samDesired, lpSA, phkResult, lpdwDisposition);
    }
    return ERROR_ACCESS_DENIED;
}

/* ============================================================================
 * [K18] RegSetValueExA REG_SZ cbData=4 truncation fix (0x0040BA29 + 8 init sites)
 * Original Kampagne.exe passed sizeof(char*) = 4 as cbData for REG_SZ values
 * (e.g. DW_HEX_LEVEL = "1_a_1.dhx" -> truncated to "1_a_" on WinNT/10/11!).
 * ============================================================================ */
typedef LONG (WINAPI *reg_set_value_ex_a_fn)(HKEY, LPCSTR, DWORD, DWORD, const BYTE *, DWORD);
static reg_set_value_ex_a_fn g_reg_set_value_ex_a = NULL;

static LONG WINAPI kp_k18_reg_set_value_ex_a(
    HKEY hKey, LPCSTR lpValueName, DWORD reserved, DWORD dwType,
    const BYTE *lpData, DWORD cbData)
{
    if ((dwType == REG_SZ || dwType == REG_EXPAND_SZ) && lpData != NULL && cbData == 4u) {
        cbData = (DWORD)lstrlenA((LPCSTR)lpData) + 1u;
    }
    if (g_reg_set_value_ex_a != NULL) {
        return g_reg_set_value_ex_a(hKey, lpValueName, reserved, dwType, lpData, cbData);
    }
    return ERROR_ACCESS_DENIED;
}

/* ============================================================================
 * [K19] Real-time QueryPerformanceFrequency() video/scene timer @ 0x00414D73
 * Original Kampagne.exe hardcoded 0x1D1EB (119,275 = 1997 PIT 1.193 MHz / 10).
 * On Win10/11 (QPC = 10 MHz), 0x00AD09D8 ticks 8.38x too fast, cutting off
 * Kaiser & story movies prematurely before they finish!
 * ============================================================================ */
static LARGE_INTEGER g_k19_qpc_freq;

void __cdecl kp_k19_update_qpc_timer(void) {
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    *(LARGE_INTEGER *)0x004D8F98u = now;

    if (g_k19_qpc_freq.QuadPart <= 0) {
        if (!QueryPerformanceFrequency(&g_k19_qpc_freq) || g_k19_qpc_freq.QuadPart <= 0) {
            g_k19_qpc_freq.QuadPart = 1192750LL;
        }
    }

    LARGE_INTEGER start = *(const LARGE_INTEGER *)0x004F2D88u;
    int64_t diff = now.QuadPart - start.QuadPart;
    if (diff < 0) diff = 0;

    uint32_t ticks = (uint32_t)(((uint64_t)diff * 10ULL) / (uint64_t)g_k19_qpc_freq.QuadPart);
    *(uint32_t *)0x00AD09D8u = ticks;
}

__attribute__((naked)) static void kp_k19_qpc_hook(void) {
    __asm__ __volatile__(
        "pushal\n\t"
        "call _kp_k19_update_qpc_timer\n\t"
        "popal\n\t"
        "pushl $0x00414D97\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

/* ============================================================================
 * [K11] RESET handler: restore DW_STARTARMEE (0x00AD0F74) as well as NACHSCHUB
 * ============================================================================ */
__attribute__((naked)) static void kp_k11_reset_hook(void) {
    __asm__ __volatile__(
        "movl 0x00AD13A0, %%eax\n\t"
        "movl %%eax, 0x00AD0F78\n\t"
        "movl 0x00AD1338, %%eax\n\t"
        "movl %%eax, 0x00AD0F74\n\t"
        "pushl $0x00424AE6\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

/* ============================================================================
 * [K12 / K13] Highscore binary I/O, bounded buffer, OOB fix & proper shifting
 * ============================================================================ */
typedef struct {
    char    name[260];
    char    date[260];
    int32_t score;
} kp_highscore_entry_t;

static int kp_build_highscore_path(char *out, size_t cap) {
    const char *dir = (const char *)0x00AD08D0u;
    size_t pos = 0;
    out[0] = '\0';
    pos = kp_append_str(out, cap, pos, dir);
    pos = kp_append_str(out, cap, pos, "highscore.000");
    return (pos > 0 && pos < cap);
}

static void kp_xor_buffer(char *buf, size_t len) {
    for (size_t i = 0; i < len; ++i) {
        char c = buf[i];
        if (c != '\n' && c != '\r' && c != '\0') {
            buf[i] = (char)(c ^ (char)0xFF);
        }
    }
}

static int kp_read_hs_line(FILE *fp, char *buf, size_t cap) {
    if (!fp || !buf || cap == 0) return 0;
    size_t pos = 0;
    int got_any = 0;
    int ch;

    while ((ch = fgetc(fp)) != EOF) {
        got_any = 1;
        if (ch == '\n') break;
        if (pos + 1 < cap) {
            buf[pos++] = (char)ch;
        }
    }
    if (!got_any) {
        buf[0] = '\0';
        return 0;
    }

    buf[pos] = '\0';
    kp_xor_buffer(buf, pos);
    while (pos > 0 && buf[pos - 1] == '\r') {
        buf[--pos] = '\0';
    }
    return 1;
}

static int32_t kp_parse_int(const char *s) {
    if (!s) return 0;
    while (*s == ' ' || *s == '\t') ++s;
    int neg = 0;
    if (*s == '-') { neg = 1; ++s; }
    else if (*s == '+') { ++s; }
    uint32_t val = 0;
    while (*s >= '0' && *s <= '9') {
        val = val * 10u + (uint32_t)(*s - '0');
        ++s;
    }
    return neg ? -(int32_t)val : (int32_t)val;
}

void __cdecl kp_k12_save_highscore(void) {
    char path[MAX_PATH];
    if (!kp_build_highscore_path(path, sizeof(path))) return;

    FILE *fp = fopen(path, "wb");
    if (!fp) return;

    const kp_highscore_entry_t *hs = (const kp_highscore_entry_t *)0x004F2D98u;
    for (int i = 0; i < 10; ++i) {
        char line[600];
        char name_safe[260];
        char date_safe[260];
        size_t nlen = kp_strnlen_s(hs[i].name, 259);
        size_t dlen = kp_strnlen_s(hs[i].date, 259);
        memcpy(name_safe, hs[i].name, nlen);
        name_safe[nlen] = '\0';
        memcpy(date_safe, hs[i].date, dlen);
        date_safe[dlen] = '\0';

        int out_len = wsprintfA(line, "%s\n%s\n%d\n", name_safe, date_safe, (int)hs[i].score);
        if (out_len > 0 && (size_t)out_len < sizeof(line)) {
            kp_xor_buffer(line, (size_t)out_len);
            fwrite(line, 1, (size_t)out_len, fp);
        }
    }
    fclose(fp);
}

int32_t __cdecl kp_k13_load_highscore(int32_t new_score) {
    char path[MAX_PATH];
    kp_highscore_entry_t *hs = (kp_highscore_entry_t *)0x004F2D98u;

    if (!kp_build_highscore_path(path, sizeof(path))) return 10;
    FILE *fp = fopen(path, "rb");
    if (!fp) return 10;

    kp_highscore_entry_t loaded[10];
    ZeroMemory(loaded, sizeof(loaded));
    int count = 0;
    char score_buf[260];

    for (int i = 0; i < 10; ++i) {
        if (!kp_read_hs_line(fp, loaded[i].name, sizeof(loaded[i].name))) break;
        if (!kp_read_hs_line(fp, loaded[i].date, sizeof(loaded[i].date))) break;
        if (!kp_read_hs_line(fp, score_buf, sizeof(score_buf))) break;
        loaded[i].score = kp_parse_int(score_buf);
        ++count;
    }
    fclose(fp);

    int32_t rank = 10;
    int insert_pos = -1;
    for (int i = 0; i < count; ++i) {
        if (loaded[i].score <= new_score) {
            insert_pos = i;
            break;
        }
    }

    if (insert_pos >= 0) {
        for (int j = 9; j > insert_pos; --j) {
            loaded[j] = loaded[j - 1];
        }
        ZeroMemory(&loaded[insert_pos], sizeof(loaded[insert_pos]));
        loaded[insert_pos].score = new_score;
        rank = insert_pos;
    }

    memcpy(hs, loaded, sizeof(loaded));
    return rank;
}

__attribute__((naked)) static void kp_k13_hook_naked(void) {
    __asm__ __volatile__(
        "subl $4, %%esp\n\t"
        "pushal\n\t"
        "pushl 0x08(%%ebp)\n\t"
        "call _kp_k13_load_highscore\n\t"
        "addl $4, %%esp\n\t"
        "movl %%eax, 32(%%esp)\n\t"
        "popal\n\t"
        "popl -0x108(%%ebp)\n\t"
        "pushl $0x0040F6CB\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

/* ============================================================================
 * [K14] dismiss_unit_for_points: guard max_elem == 0 div0 + recover slots 0..4
 * ============================================================================ */
__attribute__((naked)) static void kp_k14_div_guard_hook(void) {
    __asm__ __volatile__(
        "testl %%ebx, %%ebx\n\t"
        "jnz 1f\n\t"
        "xorl %%eax, %%eax\n\t"
        "pushl $0x0042E954\n\t"
        "ret\n\t"
        "1:\n\t"
        "movl %%edx, %%eax\n\t"
        "cdq\n\t"
        "idivl %%ebx\n\t"
        "pushl $0x0042E954\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

void __cdecl kp_k14_recover_all_slots(int32_t list_idx) {
    typedef void (__cdecl *add_item_fn_t)(int32_t pos, int32_t item_id);
    if (list_idx < 0 || list_idx >= 300) return;

    int32_t uid = ((const int32_t *)0x00FC65E8u)[list_idx];
    int32_t max_units = *(const int32_t *)0x004599B0u;
    if (uid < 0 || uid >= max_units + 50) return;

    uint8_t *dyn_base = *(uint8_t **)0x00AD0750u;
    if (!dyn_base) return;
    uint8_t *items = dyn_base + (uint32_t)uid * 0x2Du + 0x0Cu;

    add_item_fn_t add_item_fn = (add_item_fn_t)0x00401073u;
    for (int s = 0; s < 5; ++s) {
        uint8_t id = items[s];
        if (id != 0) {
            add_item_fn(0, (int32_t)id);
            items[s] = 0;
        }
    }
}

__attribute__((naked)) static void kp_k14_items_hook(void) {
    __asm__ __volatile__(
        "pushal\n\t"
        "pushl 0x08(%%ebp)\n\t"
        "call _kp_k14_recover_all_slots\n\t"
        "addl $4, %%esp\n\t"
        "popal\n\t"
        "pushl $0x0042E9E3\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

/* ============================================================================
 * [K15] add_item: bounds check (0 <= pos < 100) + avoid losing items[99]
 * ============================================================================ */
void __cdecl kp_k15_add_item(int32_t pos, int32_t item_id) {
    int32_t *pool = (int32_t *)0x00AD09F0u;
    if (pos < 0 || pos >= 100) return;

    /* Find the first empty slot >= pos so we never discard items[99] needlessly */
    int end_slot = 99;
    for (int i = pos; i < 100; ++i) {
        if (pool[i] == 0) {
            end_slot = i;
            break;
        }
    }
    if (end_slot == 99 && pool[99] != 0) {
        kp_log("[K15] Item-Pool voll (100/100) - Einfuegen blockiert.");
        return;
    }

    for (int i = end_slot; i > pos; --i) {
        pool[i] = pool[i - 1];
    }
    pool[pos] = item_id;
}

/* ============================================================================
 * [K16] scr_fgets: return NULL immediately on EOF before XOR-0xFF loop
 * ============================================================================ */
__attribute__((naked)) static void kp_k16_eof_hook(void) {
    __asm__ __volatile__(
        "movl $0x0043C890, %%eax\n\t"
        "call *%%eax\n\t"
        "addl $0x0C, %%esp\n\t"
        "movl %%eax, -0x0C(%%ebp)\n\t"
        "testl %%eax, %%eax\n\t"
        "jnz 1f\n\t"
        "pushl $0x0040F1F1\n\t"
        "ret\n\t"
        "1:\n\t"
        "pushl $0x0040F134\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

/* ============================================================================
 * [K17a] load_ein_wrap: NULL-check g_ext_hdr_ptr before memcpy
 * [K17b] add_unit_from_db: cache lsdll.dll handle across 337 UNIT loads
 * ============================================================================ */
__attribute__((naked)) static void kp_k17a_memcpy_guard_hook(void) {
    __asm__ __volatile__(
        "cmpl $0, 0x00458A30\n\t"
        "je 1f\n\t"
        "movl 0x00458A34, %%eax\n\t"
        "testl %%eax, %%eax\n\t"
        "jz 1f\n\t"
        "pushl %%eax\n\t"
        "pushl $0x00401773\n\t"
        "ret\n\t"
        "1:\n\t"
        "pushl $0x00401786\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

static HMODULE g_cached_lsdll = NULL;
static char    g_cached_lsdll_path[MAX_PATH];

HMODULE __cdecl kp_k17b_get_lsdll(const char *path) {
    if (g_cached_lsdll != NULL && path != NULL && lstrcmpiA(g_cached_lsdll_path, path) == 0) {
        return g_cached_lsdll;
    }
    HMODULE mod = LoadLibraryA(path);
    if (mod != NULL) {
        if (GetProcAddress(mod, "load_einheit") != NULL) {
            if (g_cached_lsdll != NULL) {
                FreeLibrary(g_cached_lsdll);
            }
            g_cached_lsdll = mod;
            g_cached_lsdll_path[0] = '\0';
            (void)kp_append_str(g_cached_lsdll_path, sizeof(g_cached_lsdll_path), 0, path);
        }
    }
    return mod;
}

__attribute__((naked)) static void kp_k17b_load_hook(void) {
    __asm__ __volatile__(
        "subl $4, %%esp\n\t"
        "pushal\n\t"
        "leal -0x108(%%ebp), %%eax\n\t"
        "pushl %%eax\n\t"
        "call _kp_k17b_get_lsdll\n\t"
        "addl $4, %%esp\n\t"
        "movl %%eax, 32(%%esp)\n\t"
        "popal\n\t"
        "popl %%eax\n\t"
        "pushl $0x00401994\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

static void kampagne_fixes_shutdown(void) {
    if (g_cached_lsdll != NULL) {
        FreeLibrary(g_cached_lsdll);
        g_cached_lsdll = NULL;
        g_cached_lsdll_path[0] = '\0';
    }
}

static void apply_kampagne_fixes(const char *ini_path) {
    /* Sanity-check we are attached to Kampagne.exe (v1.31) via WinMain signature @ 0x0041374E */
    static const uint8_t sig_winmain[12] = {
        0x55, 0x8B, 0xEC, 0x81, 0xEC, 0x2C, 0x01, 0x00, 0x00, 0x53, 0x56, 0x57
    };
    if (!kp_bytes_match((const uint8_t *)0x0041374Eu, sig_winmain, sizeof(sig_winmain))) {
        kp_log("Signatur-Pruefung fehlgeschlagen (nicht Kampagne.exe v1.31) - keine Patches angewendet.");
        return;
    }

    int applied = 0;

    /* [K1] Anonymous CreateFileMappingA + MapViewOfFile NULL-check + static fallback */
    if (GetPrivateProfileIntA("Kampagne", "MappingNullCheckBeheben", 1, ini_path) != 0) {
        static const uint8_t k1_exp[14] = {
            0x50, 0x68, 0xE8, 0x03, 0x00, 0x00,
            0x6A, 0x00, 0x6A, 0x04, 0x6A, 0x00, 0x6A, 0xFF
        };
        if (kp_install_jmp(0x0040D738u, k1_exp, sizeof(k1_exp), (uintptr_t)&kp_k1_hook_naked)) {
            kp_log("[K1] CreateFileMappingA NULL-Check & anonymes Mapping aktiv (0x0040D738).");
            ++applied;
        }
    }

    /* [K2] HeapFree leaked 0x694-byte buffer in save_ein_wrap */
    if (GetPrivateProfileIntA("Kampagne", "SaveHeapLeakBeheben", 1, ini_path) != 0) {
        static const uint8_t k2_exp[8] = {
            0xE8, 0x4F, 0xF8, 0xFF, 0xFF, 0x83, 0xC4, 0x08
        };
        if (kp_install_jmp(0x00401842u, k2_exp, sizeof(k2_exp), (uintptr_t)&kp_k2_hook_naked)) {
            kp_log("[K2] HeapFree-Fix in save_ein_wrap aktiv (0x00401842).");
            ++applied;
        }
    }

    /* [K3] ISTHAK index bounds check (1..35) */
    if (GetPrivateProfileIntA("Kampagne", "IsthakBoundsBeheben", 1, ini_path) != 0) {
        static const uint8_t k3_exp[11] = {
            0xC7, 0x04, 0x85, 0x78, 0x0F, 0xAD, 0x00, 0x01, 0x00, 0x00, 0x00
        };
        if (kp_install_jmp(0x00424B74u, k3_exp, sizeof(k3_exp), (uintptr_t)&kp_k3_isthak_bounds_hook)) {
            kp_log("[K3] ISTHAK-Bounds-Check (1..35) aktiv (0x00424B74).");
            ++applied;
        }
    }

    /* [K4] UNIT parser NUL-termination for 40+ char unit names */
    if (GetPrivateProfileIntA("Kampagne", "UnitNameTerminatorBeheben", 1, ini_path) != 0) {
        static const uint8_t k4a_exp[7]  = { 0xC6, 0x85, 0x08, 0xFF, 0xFF, 0xFF, 0x00 };
        static const uint8_t k4b_exp[10] = { 0xC7, 0x85, 0x44, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00 };
        static const uint8_t k4c_exp[6]  = { 0x8D, 0x85, 0x08, 0xFF, 0xFF, 0xFF };
        uint32_t buf_addr = (uint32_t)(uintptr_t)g_k4_unit_name;
        uint8_t k4c_rep[6] = {
            0xB8,
            (uint8_t)(buf_addr & 0xFF),
            (uint8_t)((buf_addr >> 8) & 0xFF),
            (uint8_t)((buf_addr >> 16) & 0xFF),
            (uint8_t)((buf_addr >> 24) & 0xFF),
            0x90
        };
        int ok = 1;
        ok &= kp_install_jmp(0x00424642u, k4a_exp, sizeof(k4a_exp), (uintptr_t)&kp_k4_clear_hook);
        ok &= kp_install_jmp(0x00424663u, k4b_exp, sizeof(k4b_exp), (uintptr_t)&kp_k4_copy_hook);
        ok &= kp_patch_bytes(0x0042471Du, k4c_exp, k4c_rep, 6);
        ok &= kp_patch_bytes(0x0042476Du, k4c_exp, k4c_rep, 6);
        if (ok) {
            kp_log("[K4] UNIT-Namenspuffer NUL-Terminierung aktiv (0x00424642..0x0042476D).");
            ++applied;
        }
    }

    /* [K6, K7, K16] Script parser hardening */
    if (GetPrivateProfileIntA("Kampagne", "ScriptTrimUndKarteBeheben", 1, ini_path) != 0) {
        /* [K6] */
        static const uint8_t k6a_exp[5] = { 0x48, 0x66, 0x89, 0x45, 0xFC };
        static const uint8_t k6b_exp[9] = { 0x66, 0xFF, 0x4D, 0xFC, 0xE9, 0x70, 0xFF, 0xFF, 0xFF };
        if (kp_install_jmp(0x00423822u, k6a_exp, sizeof(k6a_exp), (uintptr_t)&kp_k6_len_check_hook) &&
            kp_install_jmp(0x004238AEu, k6b_exp, sizeof(k6b_exp), (uintptr_t)&kp_k6_dec_check_hook)) {
            kp_log("[K6] scr_trim_line 16-Bit-Underflow-Fix aktiv (0x00423822, 0x004238AE).");
            ++applied;
        }
        /* [K7] */
        static const uint8_t k7a_exp[7] = { 0x40, 0x50, 0xE8, 0x16, 0xC8, 0xFD, 0xFF };
        static const uint8_t k7b_exp[7] = { 0x40, 0x50, 0xE8, 0xE0, 0xC7, 0xFD, 0xFF };
        if (kp_install_jmp(0x0042493Cu, k7a_exp, sizeof(k7a_exp), (uintptr_t)&kp_k7_comma1_hook) &&
            kp_install_jmp(0x00424972u, k7b_exp, sizeof(k7b_exp), (uintptr_t)&kp_k7_comma2_hook)) {
            kp_log("[K7] KARTE-Kommapruefung (strcspn) aktiv (0x0042493C, 0x00424972).");
            ++applied;
        }
        /* [K16] */
        static const uint8_t k16_exp[11] = {
            0xE8, 0x62, 0xD7, 0x02, 0x00, 0x83, 0xC4, 0x0C, 0x89, 0x45, 0xF4
        };
        if (kp_install_jmp(0x0040F129u, k16_exp, sizeof(k16_exp), (uintptr_t)&kp_k16_eof_hook)) {
            kp_log("[K16] scr_fgets EOF-Pruefung vor XOR aktiv (0x0040F129).");
            ++applied;
        }
    }

    /* [K8 / K9b] Safe bounded launcher cmdlines (with quoting) + CreateProcessA error dialog */
    if (GetPrivateProfileIntA("Kampagne", "LauncherPfadeUndFehlerBeheben", 1, ini_path) != 0) {
        static const uint8_t k8_dw1_exp[5] = { 0x68, 0xB0, 0x90, 0x4D, 0x00 };
        static const uint8_t k8_err_exp[19] = {
            0xC7, 0x05, 0x38, 0x07, 0xAD, 0x00, 0x00, 0x00, 0x00, 0x00,
            0xFF, 0x15, 0x84, 0x36, 0x00, 0x01, 0x89, 0x45, 0xE8
        };
        int ok8 = 0;
        ok8 += kp_install_jmp(0x0040C264u, k8_dw1_exp, 5, (uintptr_t)&kp_k8_dw1_hook);
        ok8 += kp_install_jmp(0x0040C6A6u, k8_dw1_exp, 5, (uintptr_t)&kp_k8_isog_cfg_hook);
        ok8 += kp_install_jmp(0x0040C830u, k8_dw1_exp, 5, (uintptr_t)&kp_k8_isog_hook);
        ok8 += kp_install_jmp(0x0040CC72u, k8_dw1_exp, 5, (uintptr_t)&kp_k8_loadgame_hook);
        if (ok8 == 4) {
            kp_log("[K8] Begrenzte Launcher-Kommandozeilen & Quoting aktiv (4 Stellen).");
            ++applied;
        }
        int ok9b = 0;
        ok9b += kp_install_jmp(0x0040C487u, k8_err_exp, sizeof(k8_err_exp), (uintptr_t)&kp_k9_err_dw1_hook);
        ok9b += kp_install_jmp(0x0040CA53u, k8_err_exp, sizeof(k8_err_exp), (uintptr_t)&kp_k9_err_isog_hook);
        ok9b += kp_install_jmp(0x0040CEB5u, k8_err_exp, sizeof(k8_err_exp), (uintptr_t)&kp_k9_err_loadgame_hook);
        if (ok9b == 3) {
            kp_log("[K9b] CreateProcessA-Fehlermeldungen aktiv (3 Launcher).");
            ++applied;
        }
    }

    /* [Portable] Registry-free virtualization (dw1_registry.ini + dynamic game_dir paths) */
    int portable_on = portable_reg_init(ini_path, 0u, 0x01003524u, 0x01003518u, 0x01003520u, 0x0100351Cu);
    if (portable_on) {
        kp_log("[Portable] Registry-freier Modus aktiv (dw1_registry.ini).");
        ++applied;
    }

    /* [K9a] RegOpenKeyExA(KEY_READ) before RegCreateKeyExA on HKLM read/init paths (only if PortableModus=0) */
    if (!portable_on && GetPrivateProfileIntA("Kampagne", "RegistryReadAccessBeheben", 1, ini_path) != 0) {
        HMODULE advapi = GetModuleHandleA("advapi32.dll");
        if (!advapi) advapi = LoadLibraryA("advapi32.dll");
        if (advapi) {
            /* Cast through FARPROC->uintptr_t? Keep direct FARPROC-compatible wrapper lookup */
            g_reg_open_ex_a   = (reg_open_ex_a_fn)(uintptr_t)GetProcAddress(advapi, "RegOpenKeyExA");
            g_reg_create_ex_a = (reg_create_ex_a_fn)(uintptr_t)GetProcAddress(advapi, "RegCreateKeyExA");
        }
        if (g_reg_open_ex_a && g_reg_create_ex_a) {
            static const uint8_t reg_call_exp[6] = { 0xFF, 0x15, 0x24, 0x35, 0x00, 0x01 };
            static const uintptr_t reg_sites[8] = {
                0x0040BB60u, 0x0040BB8Fu, 0x0040BBBEu, /* reg_get_dword */
                0x0040D193u, 0x0040D1C5u, 0x0040D1F7u, /* init_registry_and_ipc */
                0x00421ECDu,                           /* CD 1 check */
                0x00422462u                            /* CD 2 check */
            };
            int ok_reg = 0;
            for (int i = 0; i < 8; ++i) {
                ok_reg += kp_install_call(reg_sites[i], reg_call_exp, 6,
                                          (uintptr_t)&kp_k9_reg_open_read_or_create);
            }
            if (ok_reg > 0) {
                kp_log("[K9a] RegOpenKeyExA(KEY_READ)-Fallback aktiv (8 Stellen).");
                ++applied;
            }
        }

        /* [K18] Fix REG_SZ cbData=4 truncation (DW_HEX_LEVEL "1_a_1.dhx" -> "1_a_") via IAT 0x01003520 */
        if (advapi) {
            g_reg_set_value_ex_a = (reg_set_value_ex_a_fn)(uintptr_t)GetProcAddress(advapi, "RegSetValueExA");
            if (g_reg_set_value_ex_a != NULL) {
                uintptr_t *iat_slot = (uintptr_t *)0x01003520u;
                MEMORY_BASIC_INFORMATION mbi;
                if (VirtualQuery(iat_slot, &mbi, sizeof(mbi)) && mbi.State == MEM_COMMIT) {
                    DWORD old_prot = 0, dummy = 0;
                    if (VirtualProtect(iat_slot, sizeof(uintptr_t), PAGE_READWRITE, &old_prot)) {
                        *iat_slot = (uintptr_t)&kp_k18_reg_set_value_ex_a;
                        VirtualProtect(iat_slot, sizeof(uintptr_t), old_prot, &dummy);
                        kp_log("[K18] RegSetValueExA REG_SZ cbData=4 Fix aktiv (IAT 0x01003520).");
                        ++applied;
                    }
                }
            }
        }
    }

    /* [K10] Redirect hardcoded "c:\dw.pal" to <game_dir>\dw.pal */
    if (GetPrivateProfileIntA("Kampagne", "DwPalPfadKorrigieren", 1, ini_path) != 0) {
        int ok10 = 0;
        ok10 += kp_patch_push_str(0x004393DEu, 0x004B8244u, g_dw_pal_path);
        ok10 += kp_patch_push_str(0x00439471u, 0x004B8250u, g_dw_pal_path);
        if (ok10 == 2) {
            kp_log("[K10] c:\\dw.pal auf Spielordner umgeleitet (2 Stellen).");
            ++applied;
        }
    }

    /* [K11] RESET restores DW_STARTARMEE (0x00AD0F74) alongside DW_NACHSCHUB */
    if (GetPrivateProfileIntA("Kampagne", "ResetSchwierigkeitBeheben", 1, ini_path) != 0) {
        static const uint8_t k11_exp[10] = {
            0xA1, 0xA0, 0x13, 0xAD, 0x00, 0xA3, 0x78, 0x0F, 0xAD, 0x00
        };
        if (kp_install_jmp(0x00424ADCu, k11_exp, sizeof(k11_exp), (uintptr_t)&kp_k11_reset_hook)) {
            kp_log("[K11] RESET restauriert DW_STARTARMEE (0x00424ADC).");
            ++applied;
        }
    }

    /* [K12 / K13] Highscore binary I/O, stack overflow fix, OOB palette fix & shift */
    if (GetPrivateProfileIntA("Kampagne", "HighscoreBugsBeheben", 1, ini_path) != 0) {
        static const uint8_t k12_exp[9] = {
            0x55, 0x8B, 0xEC, 0x81, 0xEC, 0x10, 0x02, 0x00, 0x00
        };
        static const uint8_t k13_exp[5] = { 0x68, 0x1C, 0xA7, 0x45, 0x00 };
        if (kp_install_jmp(0x0040F1F6u, k12_exp, sizeof(k12_exp), (uintptr_t)&kp_k12_save_highscore)) {
            kp_log("[K12] save_highscore sicher & binaer aktiv (0x0040F1F6).");
            ++applied;
        }
        if (kp_install_jmp(0x0040F420u, k13_exp, sizeof(k13_exp), (uintptr_t)&kp_k13_hook_naked)) {
            kp_log("[K13] load_highscore OOB-/Shift-/Binaer-Fix aktiv (0x0040F420).");
            ++applied;
        }
    }

    /* [K14 / K15] Army dismiss & item pool fixes */
    if (GetPrivateProfileIntA("Kampagne", "ArmeeUndItemBugsBeheben", 1, ini_path) != 0) {
        static const uint8_t k14a_exp[5] = { 0x8B, 0xC2, 0x99, 0xF7, 0xFB };
        static const uint8_t k14b_exp[10] = {
            0x8B, 0x45, 0x08, 0x8B, 0x04, 0x85, 0xE8, 0x65, 0xFC, 0x00
        };
        static const uint8_t k15_exp[6] = { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x04 };
        if (kp_install_jmp(0x0042E94Fu, k14a_exp, sizeof(k14a_exp), (uintptr_t)&kp_k14_div_guard_hook) &&
            kp_install_jmp(0x0042E97Du, k14b_exp, sizeof(k14b_exp), (uintptr_t)&kp_k14_items_hook)) {
            kp_log("[K14] dismiss_unit div0-Guard & Slots 0..4 Rueckgabe aktiv.");
            ++applied;
        }
        if (kp_install_jmp(0x0042E750u, k15_exp, sizeof(k15_exp), (uintptr_t)&kp_k15_add_item)) {
            kp_log("[K15] add_item Bounds- & Voll-Pool-Schutz aktiv (0x0042E750).");
            ++applied;
        }
    }

    /* [K17a / K17b] load_ein_wrap NULL guard + lsdll.dll handle caching */
    if (GetPrivateProfileIntA("Kampagne", "LsdllGuardUndCacheAktiv", 1, ini_path) != 0) {
        static const uint8_t k17a_exp[6] = { 0xA1, 0x34, 0x8A, 0x45, 0x00, 0x50 };
        static const uint8_t k17b_load_exp[13] = {
            0x8D, 0x85, 0xF8, 0xFE, 0xFF, 0xFF, 0x50,
            0xFF, 0x15, 0x60, 0x36, 0x00, 0x01
        };
        static const uint8_t k17b_free_exp[13] = {
            0x8B, 0x85, 0xF4, 0xFE, 0xFF, 0xFF, 0x50,
            0xFF, 0x15, 0x68, 0x36, 0x00, 0x01
        };
        static const uint8_t k17b_free_nop[13] = {
            0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90,
            0x90, 0x90, 0x90, 0x90, 0x90, 0x90
        };
        if (kp_install_jmp(0x0040176Du, k17a_exp, sizeof(k17a_exp), (uintptr_t)&kp_k17a_memcpy_guard_hook)) {
            kp_log("[K17a] load_ein_wrap NULL-Guard vor memcpy aktiv (0x0040176D).");
            ++applied;
        }
        if (kp_install_jmp(0x00401987u, k17b_load_exp, sizeof(k17b_load_exp), (uintptr_t)&kp_k17b_load_hook) &&
            kp_patch_bytes(0x00401AB6u, k17b_free_exp, k17b_free_nop, sizeof(k17b_free_nop))) {
            kp_log("[K17b] lsdll.dll Handle-Caching in add_unit_from_db aktiv.");
            ++applied;
        }
    }

    /* [K19] Real-time QueryPerformanceFrequency() timer for story/intro videos (replaces 0x1D1EB) */
    {
        static const uint8_t k19_exp[11] = {
            0x68, 0x98, 0x8F, 0x4D, 0x00,
            0xFF, 0x15, 0x70, 0x36, 0x00, 0x01
        };
        if (kp_install_jmp(0x00414D73u, k19_exp, sizeof(k19_exp), (uintptr_t)&kp_k19_qpc_hook)) {
            kp_log("[K19] QPC-Echtzeit-Timer fuer Videoszenen aktiv (0x00414D73).");
            ++applied;
        }
    }

    char summary[64];
    wsprintfA(summary, "Fertig: %d Patch-Gruppen aktiviert.", applied);
    kp_log(summary);
}
