/*
 * Demonworld 1 (v1.31) — lsdll.dll Runtime Bugfixes ([L1..L10])
 *
 * Included from lsdll.c and invoked via apply_lsdll_fixes(g_ini_path).
 *
 * RELOCATION SAFETY:
 *   Unlike dw1.exe / Kampagne.exe (fixed ImageBase 0x00400000), lsdll_orig.dll
 *   WILL be relocated at runtime. EVERY target address is computed dynamically
 *   from its runtime HMODULE base: addr = g_orig_base + rva.
 *   Relocated imm32/disp32 operands are checked dynamically against
 *   g_orig_base + target_rva rather than hardcoded 0x1000xxxx constants.
 *
 *   All patched byte ranges are recorded in an undo list and cleanly restored
 *   on dynamic FreeLibrary (DLL_PROCESS_DETACH with reserved == NULL).
 *
 * INI switches under [LSDLL] in dw1_cheats.ini (all default = 1, LogAktiv = 0):
 *   EinheitKeyOverflowBeheben=1   ; [L1]  Redirect 500-slot stack KeyEntry[] to 1024-slot static buffer + cap
 *   EinheitHandleLeakBeheben=1    ; [L2]  Fix CloseHandle(hKey) typo -> CloseHandle(hDat) in error path
 *   ZipUndTempPfadeBeheben=1      ; [L3/L4] %TEMP% + dynamic HeapAlloc (no 1 MB cap) + atomic write + no caller mutation
 *   NormalizeStringBeheben=1      ; [L5]  Fix normalize_upper_strip_quotes OOB-read/NUL + copy name in load_einheit
 *   EinheitNameOffByOneBeheben=1  ; [L6]  Clamp name_len <= 0x4F (79) to prevent NUL write at UnitMod+0x50
 *   SaveEinTempPfadBeheben=1      ; [L7]  Replace c:\dwtemp.tmp + destructive MoveFileA with safe temp + MoveFileExA
 *   LoadGamNullChecksAktiv=1      ; [L8]  Guard chunk 9 slot 7 HeapAlloc size & NULL ReadFile targets
 *   SaveGamFastCopyAktiv=1        ; [L9]  Replace 4-byte ReadFile/WriteFile loop in chunk 8 with 64 KB buffer
 *   LoadKampaNullCheckAktiv=1     ; [L10] Guard HeapAlloc return value before ReadFile in chunk 6
 */

#define LSDLL_MAX_PATCHES 32
#define LSDLL_MAX_ORIG_BYTES 24

typedef struct {
    uint8_t *addr;
    size_t   len;
    uint8_t  orig[LSDLL_MAX_ORIG_BYTES];
} lp_undo_entry_t;

static uintptr_t       g_orig_base = 0;
static lp_undo_entry_t g_undo[LSDLL_MAX_PATCHES];
static int             g_undo_count = 0;

/* Runtime-enabled flags used by export wrappers */
static int g_fix_l3_zip  = 0;
static int g_fix_l5_name = 0;
static int g_fix_l7_ein  = 0;

/* Per-session sequence counter for unique temp filenames */
static LONG g_tmp_seq = 0;

/* [L1] Static 1024-entry KeyEntry buffer (1024 * 43 B = 44,032 B) */
#define LSDLL_L1_CAP 1024u
uint8_t g_l1_entries[LSDLL_L1_CAP * 0x2Bu];

/* [L3/L4] Active/temp path state for load_gam (never mutates caller path) */
static char        g_l3_temp_path[MAX_PATH];
const char        *g_l3_active_path = NULL;

/* [L7] Active temp path created during save_ein (for error cleanup) */
static char        g_l7_temp_path[MAX_PATH];

/* Dynamic zlib.dll function pointers (1996 ZLIB_WINAPI build uses __stdcall!) */
typedef int (__stdcall *zlib_compress_fn)(uint8_t *dest, unsigned long *destLen,
                                          const uint8_t *source, unsigned long sourceLen);
typedef int (__stdcall *zlib_uncompress_fn)(uint8_t *dest, unsigned long *destLen,
                                            const uint8_t *source, unsigned long sourceLen);
#define LSDLL_Z_OK        0
#define LSDLL_Z_BUF_ERROR (-5)

static zlib_compress_fn   g_zlib_compress   = NULL;
static zlib_uncompress_fn g_zlib_uncompress = NULL;

static int lp_resolve_zlib(void) {
    if (g_zlib_compress && g_zlib_uncompress) return 1;

    /* Prefer lsdll_orig.dll's already-resolved IAT slots (RVA 0x2F42C / 0x2F430) */
    if (g_orig_base != 0) {
        uintptr_t iat_c = *(const uintptr_t *)(g_orig_base + 0x2F42Cu);
        uintptr_t iat_u = *(const uintptr_t *)(g_orig_base + 0x2F430u);
        if (iat_c != 0 && iat_u != 0) {
            g_zlib_compress   = (zlib_compress_fn)iat_c;
            g_zlib_uncompress = (zlib_uncompress_fn)iat_u;
            return 1;
        }
    }

    HMODULE hZlib = GetModuleHandleA("zlib.dll");
    if (!hZlib) hZlib = LoadLibraryA("zlib.dll");
    if (!hZlib) return 0;

    FARPROC fc = GetProcAddress(hZlib, (LPCSTR)(uintptr_t)2);
    FARPROC fu = GetProcAddress(hZlib, (LPCSTR)(uintptr_t)26);
    if (!fc || !fu) return 0;

    g_zlib_compress   = (zlib_compress_fn)(uintptr_t)fc;
    g_zlib_uncompress = (zlib_uncompress_fn)(uintptr_t)fu;
    return 1;
}

static int lp_bytes_match(const uint8_t *addr, const uint8_t *expected, size_t len) {
    MEMORY_BASIC_INFORMATION mbi;
    if (!VirtualQuery(addr, &mbi, sizeof(mbi)) || mbi.State != MEM_COMMIT) {
        return 0;
    }
    for (size_t i = 0; i < len; ++i) {
        if (addr[i] != expected[i]) return 0;
    }
    return 1;
}

static void lp_record_undo(uint8_t *addr, size_t len) {
    if (g_undo_count >= LSDLL_MAX_PATCHES || len > LSDLL_MAX_ORIG_BYTES) return;
    lp_undo_entry_t *e = &g_undo[g_undo_count++];
    e->addr = addr;
    e->len  = len;
    for (size_t i = 0; i < len; ++i) e->orig[i] = addr[i];
}

static void lp_restore_all_patches(void) {
    for (int i = g_undo_count - 1; i >= 0; --i) {
        lp_undo_entry_t *e = &g_undo[i];
        DWORD old_prot = 0, dummy = 0;
        if (VirtualProtect(e->addr, e->len, PAGE_EXECUTE_READWRITE, &old_prot)) {
            for (size_t j = 0; j < e->len; ++j) e->addr[j] = e->orig[j];
            VirtualProtect(e->addr, e->len, old_prot, &dummy);
            FlushInstructionCache(GetCurrentProcess(), e->addr, e->len);
        }
    }
    g_undo_count = 0;
}

static int lp_patch_rva_raw(uint32_t rva, const uint8_t *expected,
                            const uint8_t *replacement, size_t len) {
    uint8_t *addr = (uint8_t *)(g_orig_base + rva);
    if (expected && !lp_bytes_match(addr, expected, len)) return 0;

    DWORD old_prot = 0, dummy = 0;
    if (!VirtualProtect(addr, len, PAGE_EXECUTE_READWRITE, &old_prot)) return 0;
    lp_record_undo(addr, len);
    for (size_t i = 0; i < len; ++i) addr[i] = replacement[i];
    VirtualProtect(addr, len, old_prot, &dummy);
    FlushInstructionCache(GetCurrentProcess(), addr, len);
    return 1;
}

static int lp_install_jmp_rva(uint32_t rva, const uint8_t *expected,
                              size_t len, uintptr_t target) {
    if (len < 5) return 0;
    uint8_t *addr = (uint8_t *)(g_orig_base + rva);
    if (expected && !lp_bytes_match(addr, expected, len)) return 0;

    uint8_t buf[LSDLL_MAX_ORIG_BYTES];
    if (len > sizeof(buf)) return 0;
    int32_t rel = (int32_t)(target - ((uintptr_t)addr + 5));
    buf[0] = 0xE9; /* jmp rel32 */
    buf[1] = (uint8_t)(rel & 0xFF);
    buf[2] = (uint8_t)((rel >> 8) & 0xFF);
    buf[3] = (uint8_t)((rel >> 16) & 0xFF);
    buf[4] = (uint8_t)((rel >> 24) & 0xFF);
    for (size_t i = 5; i < len; ++i) buf[i] = 0x90; /* nop */

    return lp_patch_rva_raw(rva, NULL, buf, len);
}

static void lp_put_u32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFF);
    p[1] = (uint8_t)((v >> 8) & 0xFF);
    p[2] = (uint8_t)((v >> 16) & 0xFF);
    p[3] = (uint8_t)((v >> 24) & 0xFF);
}

static int lp_make_temp_path(const char *dir_hint, const char *prefix,
                             char *out_buf, size_t out_cap) {
    if (!out_buf || out_cap < 32) return 0;
    LONG seq = InterlockedIncrement(&g_tmp_seq);
    DWORD pid = GetCurrentProcessId();
    char file_part[64];
    wsprintfA(file_part, "%s_%lu_%ld.tmp", prefix, (unsigned long)pid, (long)seq);
    size_t flen = (size_t)lstrlenA(file_part);

    if (dir_hint && dir_hint[0] != '\0') {
        const char *slash = NULL;
        for (const char *p = dir_hint; *p != '\0'; ++p) {
            if (*p == '\\' || *p == '/') slash = p;
        }
        size_t dlen = slash ? (size_t)(slash - dir_hint + 1) : 0;
        if (dlen > 0 && dlen + flen + 1 < out_cap) {
            memcpy(out_buf, dir_hint, dlen);
            memcpy(out_buf + dlen, file_part, flen + 1);
            return 1;
        }
    }

    char tmp_dir[MAX_PATH];
    DWORD tlen = GetTempPathA(sizeof(tmp_dir), tmp_dir);
    if (tlen > 0 && tlen < sizeof(tmp_dir) && (size_t)tlen + flen + 1 < out_cap) {
        memcpy(out_buf, tmp_dir, tlen);
        memcpy(out_buf + tlen, file_part, flen + 1);
        return 1;
    }

    if (flen + 1 < out_cap) {
        memcpy(out_buf, file_part, flen + 1);
        return 1;
    }
    return 0;
}

static int lp_read_all_file(HANDLE hf, uint8_t **out_buf, DWORD *out_size) {
    *out_buf  = NULL;
    *out_size = 0;
    DWORD sz_hi = 0;
    DWORD sz = GetFileSize(hf, &sz_hi);
    if (sz == INVALID_FILE_SIZE || sz_hi != 0 || sz > 0x10000000u) return 0;

    HANDLE hHeap = GetProcessHeap();
    uint8_t *buf = (uint8_t *)HeapAlloc(hHeap, 0, sz > 0 ? sz : 1);
    if (!buf) return 0;

    DWORD total = 0;
    while (total < sz) {
        DWORD chunk = sz - total;
        if (chunk > 0x100000u) chunk = 0x100000u;
        DWORD br = 0;
        if (!ReadFile(hf, buf + total, chunk, &br, NULL) || br == 0) {
            HeapFree(hHeap, 0, buf);
            return 0;
        }
        total += br;
    }
    *out_buf  = buf;
    *out_size = sz;
    return 1;
}

static int lp_write_all_file(HANDLE hf, const uint8_t *buf, DWORD size) {
    DWORD total = 0;
    while (total < size) {
        DWORD chunk = size - total;
        if (chunk > 0x10000u) chunk = 0x10000u;
        DWORD bw = 0;
        if (!WriteFile(hf, buf + total, chunk, &bw, NULL) || bw != chunk) {
            return 0;
        }
        total += bw;
    }
    return 1;
}

/* ============================================================================
 * [L1] Cap load_einheit KeyEntry loop at LSDLL_L1_CAP (1024) + jump to exit
 * ============================================================================ */
__attribute__((naked)) static void lp_l1_loop_hook(void) {
    __asm__ __volatile__(
        "cmpl $1024, -0x44(%%ebp)\n\t"
        "jae 1f\n\t"
        "pushl $0\n\t"
        "leal -0x544C(%%ebp), %%eax\n\t"
        "pushl %%eax\n\t"
        "movl _g_orig_base, %%eax\n\t"
        "addl $0x8F76, %%eax\n\t"
        "jmp *%%eax\n\t"
        "1:\n\t"
        "movl _g_orig_base, %%eax\n\t"
        "addl $0x9049, %%eax\n\t"
        "jmp *%%eax\n\t"
        ::: "memory"
    );
}

/* ============================================================================
 * [L3/L4] Dynamic in-memory zlib compress/uncompress (no 1 MB cap, %TEMP%)
 * ============================================================================ */
static int lp_decompress_to_temp(const char *src_path, char *out_tmp, size_t out_cap,
                                 int *out_was_zip) {
    *out_was_zip = 0;
    out_tmp[0]   = '\0';
    if (!src_path || !src_path[0]) return 0;

    HANDLE hIn = CreateFileA(src_path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                             NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hIn == INVALID_HANDLE_VALUE) return 0;

    uint8_t magic[3] = { 0, 0, 0 };
    DWORD br = 0;
    BOOL ok_magic = ReadFile(hIn, magic, 3, &br, NULL);
    if (!ok_magic || br < 3 || magic[0] != 'Z' || magic[1] != 'I' || magic[2] != 'P') {
        CloseHandle(hIn);
        return 1; /* uncompressed file: use original path unchanged */
    }

    *out_was_zip = 1;
    if (!lp_resolve_zlib()) {
        CloseHandle(hIn);
        return 0;
    }

    DWORD fsz_hi = 0;
    DWORD fsz = GetFileSize(hIn, &fsz_hi);
    if (fsz == INVALID_FILE_SIZE || fsz_hi != 0 || fsz <= 3 || fsz > 0x10000000u) {
        CloseHandle(hIn);
        return 0;
    }

    HANDLE hHeap = GetProcessHeap();
    DWORD comp_len = fsz - 3;
    uint8_t *comp_buf = (uint8_t *)HeapAlloc(hHeap, 0, comp_len);
    if (!comp_buf) {
        CloseHandle(hIn);
        return 0;
    }

    DWORD total = 0;
    while (total < comp_len) {
        DWORD chunk = comp_len - total;
        if (chunk > 0x100000u) chunk = 0x100000u;
        if (!ReadFile(hIn, comp_buf + total, chunk, &br, NULL) || br == 0) {
            HeapFree(hHeap, 0, comp_buf);
            CloseHandle(hIn);
            return 0;
        }
        total += br;
    }
    CloseHandle(hIn);

    /* Growing destination buffer (starts >= 64 KB or 4x compressed size, cap 256 MB) */
    DWORD dst_cap = comp_len <= 0x04000000u ? comp_len * 4u : 0x10000000u;
    if (dst_cap < 0x10000u) dst_cap = 0x10000u;
    if (dst_cap < 0x100000u) dst_cap = 0x100000u;

    uint8_t *dst_buf = NULL;
    unsigned long dst_len = 0;
    int zrc = LSDLL_Z_BUF_ERROR;
    while (dst_cap <= 0x10000000u) {
        if (dst_buf) HeapFree(hHeap, 0, dst_buf);
        dst_buf = (uint8_t *)HeapAlloc(hHeap, 0, dst_cap);
        if (!dst_buf) {
            HeapFree(hHeap, 0, comp_buf);
            return 0;
        }
        dst_len = dst_cap;
        zrc = g_zlib_uncompress(dst_buf, &dst_len, comp_buf, comp_len);
        if (zrc != LSDLL_Z_BUF_ERROR) break;
        if (dst_cap == 0x10000000u) break;
        dst_cap = (dst_cap <= 0x08000000u) ? (dst_cap * 2u) : 0x10000000u;
    }
    HeapFree(hHeap, 0, comp_buf);

    if (zrc != LSDLL_Z_OK) {
        if (dst_buf) HeapFree(hHeap, 0, dst_buf);
        return 0;
    }

    if (!lp_make_temp_path(NULL, "dw_uzip", out_tmp, out_cap)) {
        HeapFree(hHeap, 0, dst_buf);
        return 0;
    }

    HANDLE hOut = CreateFileA(out_tmp, GENERIC_WRITE, 0, NULL,
                              CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hOut == INVALID_HANDLE_VALUE) {
        out_tmp[0] = '\0';
        HeapFree(hHeap, 0, dst_buf);
        return 0;
    }

    int wok = lp_write_all_file(hOut, dst_buf, (DWORD)dst_len);
    CloseHandle(hOut);
    HeapFree(hHeap, 0, dst_buf);

    if (!wok) {
        DeleteFileA(out_tmp);
        out_tmp[0] = '\0';
        return 0;
    }
    return 1;
}

/* Helper called from load_gam @ RVA 0x54AA: never mutates caller path */
int __cdecl lp_l3_unzip_for_load_gam(const char *path) {
    int was_zip = 0;
    g_l3_temp_path[0] = '\0';
    g_l3_active_path  = path;

    if (!lp_decompress_to_temp(path, g_l3_temp_path, sizeof(g_l3_temp_path), &was_zip)) {
        return 0;
    }
    if (was_zip && g_l3_temp_path[0] != '\0') {
        g_l3_active_path = g_l3_temp_path;
    }
    return 1;
}

__attribute__((naked)) static void lp_l3_lg_call_hook(void) {
    __asm__ __volatile__(
        "subl $4, %%esp\n\t"
        "pushal\n\t"
        "pushl 0x08(%%ebp)\n\t"
        "call _lp_l3_unzip_for_load_gam\n\t"
        "addl $4, %%esp\n\t"
        "movl %%eax, 28(%%esp)\n\t"
        "movl _g_orig_base, %%eax\n\t"
        "addl $0x54B6, %%eax\n\t"
        "movl %%eax, 32(%%esp)\n\t"
        "popal\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

__attribute__((naked)) static void lp_l3_lg_open_hook(void) {
    __asm__ __volatile__(
        "pushl $0x80000000\n\t"
        "pushl _g_l3_active_path\n\t"
        "movl _g_orig_base, %%eax\n\t"
        "addl $0x54DB, %%eax\n\t"
        "jmp *%%eax\n\t"
        ::: "memory"
    );
}

/* Replacement for unzip_file @ RVA 0xBA17 (for any direct internal caller) */
int __cdecl lp_l3_safe_unzip_inplace(char *path) {
    char tmp_path[MAX_PATH];
    int was_zip = 0;
    if (!lp_decompress_to_temp(path, tmp_path, sizeof(tmp_path), &was_zip)) {
        return 0;
    }
    if (was_zip && tmp_path[0] != '\0') {
        lstrcpynA(path, tmp_path, MAX_PATH);
    }
    return 1;
}

/* Replacement for zip_file @ RVA 0xBDBD: atomic temp write, no 1 MB limit */
int __cdecl lp_l3_safe_zip_file(const char *path) {
    if (!path || !path[0] || !lp_resolve_zlib()) return 0;

    HANDLE hIn = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                             NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hIn == INVALID_HANDLE_VALUE) return 0;

    HANDLE hHeap = GetProcessHeap();
    uint8_t *src_buf = NULL;
    DWORD src_len = 0;
    if (!lp_read_all_file(hIn, &src_buf, &src_len)) {
        CloseHandle(hIn);
        return 0;
    }
    CloseHandle(hIn);

    DWORD dst_cap = src_len + (src_len / 1000u) + 64u;
    if (dst_cap < 128u) dst_cap = 128u;
    uint8_t *dst_buf = NULL;
    unsigned long dst_len = 0;
    int zrc = LSDLL_Z_BUF_ERROR;

    for (int attempt = 0; attempt < 4; ++attempt) {
        if (dst_buf) HeapFree(hHeap, 0, dst_buf);
        dst_buf = (uint8_t *)HeapAlloc(hHeap, 0, dst_cap);
        if (!dst_buf) {
            HeapFree(hHeap, 0, src_buf);
            return 0;
        }
        dst_len = dst_cap;
        zrc = g_zlib_compress(dst_buf, &dst_len, src_buf, src_len);
        if (zrc != LSDLL_Z_BUF_ERROR) break;
        dst_cap = dst_cap * 2u;
    }
    HeapFree(hHeap, 0, src_buf);

    if (zrc != LSDLL_Z_OK) {
        if (dst_buf) HeapFree(hHeap, 0, dst_buf);
        return 0;
    }

    char tmp_path[MAX_PATH];
    HANDLE hOut = INVALID_HANDLE_VALUE;
    if (lp_make_temp_path(path, "dw_zip", tmp_path, sizeof(tmp_path))) {
        hOut = CreateFileA(tmp_path, GENERIC_WRITE, 0, NULL,
                           CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    }
    if (hOut == INVALID_HANDLE_VALUE) {
        if (!lp_make_temp_path(NULL, "dw_zip", tmp_path, sizeof(tmp_path))) {
            HeapFree(hHeap, 0, dst_buf);
            return 0;
        }
        hOut = CreateFileA(tmp_path, GENERIC_WRITE, 0, NULL,
                           CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    }
    if (hOut == INVALID_HANDLE_VALUE) {
        HeapFree(hHeap, 0, dst_buf);
        return 0;
    }

    static const uint8_t zip_magic[3] = { 'Z', 'I', 'P' };
    int ok = lp_write_all_file(hOut, zip_magic, 3) &&
             lp_write_all_file(hOut, dst_buf, (DWORD)dst_len);
    CloseHandle(hOut);
    HeapFree(hHeap, 0, dst_buf);

    if (!ok) {
        DeleteFileA(tmp_path);
        return 0;
    }

    if (!MoveFileExA(tmp_path, path,
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_COPY_ALLOWED | MOVEFILE_WRITE_THROUGH)) {
        DeleteFileA(tmp_path);
        return 0;
    }
    return 1;
}

/* ============================================================================
 * [L5] Safe normalize_upper_strip_quotes (checks s[src] != '\0' + NUL-term)
 * ============================================================================ */
void __cdecl lp_l5_normalize_upper_strip_quotes(char *s) {
    if (!s) return;
    CharUpperA(s);
    size_t src = 0;
    size_t dst = 0;
    while (s[src] == ' ') ++src;
    while (s[src] != '\0') {
        if (s[src] != '"' && s[src] != '\r' && s[src] != '\n') {
            s[dst++] = s[src];
        }
        ++src;
    }
    s[dst] = '\0';
}

/* ============================================================================
 * [L7] save_ein safe temp path (same dir or %TEMP%) + atomic MoveFileExA
 * ============================================================================ */
void __cdecl lp_l7_build_temp_path(const char *target, char *out_buf) {
    g_l7_temp_path[0] = '\0';
    if (!out_buf) return;
    ZeroMemory(out_buf, 0x100);

    if (!lp_make_temp_path(target, "dw_ein", g_l7_temp_path, 0x100)) {
        (void)lp_make_temp_path(NULL, "dw_ein", g_l7_temp_path, 0x100);
    }
    lstrcpynA(out_buf, g_l7_temp_path, 0x100);
}

int __cdecl lp_l7_atomic_replace(const char *tmp_path, const char *target_path) {
    if (!tmp_path || !tmp_path[0] || !target_path || !target_path[0]) return 0;
    if (MoveFileExA(tmp_path, target_path,
                    MOVEFILE_REPLACE_EXISTING | MOVEFILE_COPY_ALLOWED | MOVEFILE_WRITE_THROUGH)) {
        g_l7_temp_path[0] = '\0';
        return 1;
    }
    DeleteFileA(tmp_path);
    g_l7_temp_path[0] = '\0';
    return 0;
}

__attribute__((naked)) static void lp_l7_tmp_hook(void) {
    __asm__ __volatile__(
        "subl $4, %%esp\n\t"
        "pushal\n\t"
        "leal -0x4E8(%%ebp), %%eax\n\t"
        "pushl %%eax\n\t"
        "pushl 0x08(%%ebp)\n\t"
        "call _lp_l7_build_temp_path\n\t"
        "addl $8, %%esp\n\t"
        "movl _g_orig_base, %%eax\n\t"
        "addl $0x509C, %%eax\n\t"
        "movl %%eax, 32(%%esp)\n\t"
        "popal\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

__attribute__((naked)) static void lp_l7_replace_hook(void) {
    __asm__ __volatile__(
        "subl $4, %%esp\n\t"
        "pushal\n\t"
        "pushl 0x08(%%ebp)\n\t"
        "leal -0x4E8(%%ebp), %%eax\n\t"
        "pushl %%eax\n\t"
        "call _lp_l7_atomic_replace\n\t"
        "addl $8, %%esp\n\t"
        "testl %%eax, %%eax\n\t"
        "jz 1f\n\t"
        "movl _g_orig_base, %%eax\n\t"
        "addl $0x5341, %%eax\n\t"
        "jmp 2f\n\t"
        "1:\n\t"
        "movl _g_orig_base, %%eax\n\t"
        "addl $0x53A5, %%eax\n\t"
        "2:\n\t"
        "movl %%eax, 32(%%esp)\n\t"
        "popal\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

/* ============================================================================
 * [L8] load_gam chunk 9: NULL-check ReadFile targets & slot 7 HeapAlloc size
 * ============================================================================ */
void __cdecl lp_l8_read_palette_slots(HANDLE hFile) {
    void    **ptrs  = (void **)(g_orig_base + 0x2D790u);
    uint32_t *sizes = (uint32_t *)(g_orig_base + 0x2D7B8u);
    HANDLE    hHeap = *(const HANDLE *)(g_orig_base + 0x2D844u);

    for (int slot = 0; slot < 10; ++slot) {
        DWORD br = 0;
        if (slot == 7) {
            uint32_t sz = 0;
            if (!ReadFile(hFile, &sz, 4, &br, NULL) || br != 4) {
                sizes[7] = 0;
                ptrs[7]  = NULL;
                break;
            }
            sizes[7] = sz;
            if (sz > 0 && sz <= 0x01000000u && hHeap != NULL) {
                ptrs[7] = HeapAlloc(hHeap, 0, sz);
            } else {
                ptrs[7] = NULL;
            }
        }
        uint32_t sz = sizes[slot];
        if (sz == 0) continue;
        if (ptrs[slot] != NULL) {
            (void)ReadFile(hFile, ptrs[slot], sz, &br, NULL);
        } else if (sz <= 0x7FFFFFFFu) {
            SetFilePointer(hFile, (LONG)sz, NULL, FILE_CURRENT);
        }
    }
}

__attribute__((naked)) static void lp_l8_pal_hook(void) {
    __asm__ __volatile__(
        "subl $4, %%esp\n\t"
        "pushal\n\t"
        "pushl -0x98(%%ebp)\n\t"
        "call _lp_l8_read_palette_slots\n\t"
        "addl $4, %%esp\n\t"
        "movl _g_orig_base, %%eax\n\t"
        "addl $0x8132, %%eax\n\t"
        "movl %%eax, 32(%%esp)\n\t"
        "popal\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

/* ============================================================================
 * [L9] save_gam chunk 8: 64 KB buffered copy instead of 4-byte syscall loop
 * ============================================================================ */
void __cdecl lp_l9_copy_file_fast(HANDLE hSrc, HANDLE hDst, int32_t remaining) {
    if (remaining <= 0) return;

    HANDLE hHeap = GetProcessHeap();
    DWORD cap = 65536u;
    uint8_t stack_buf[4096];
    uint8_t *buf = (uint8_t *)HeapAlloc(hHeap, 0, cap);
    if (!buf) {
        buf = stack_buf;
        cap = sizeof(stack_buf);
    }

    while (remaining > 0) {
        DWORD to_copy = ((DWORD)remaining < cap) ? (DWORD)remaining : cap;
        DWORD br = 0, bw = 0;
        if (!ReadFile(hSrc, buf, to_copy, &br, NULL) || br == 0) break;
        if (!WriteFile(hDst, buf, br, &bw, NULL) || bw != br) break;
        remaining -= (int32_t)br;
    }

    if (buf != stack_buf) {
        HeapFree(hHeap, 0, buf);
    }
}

__attribute__((naked)) static void lp_l9_copy_hook(void) {
    __asm__ __volatile__(
        "subl $4, %%esp\n\t"
        "pushal\n\t"
        "pushl -0x38(%%ebp)\n\t"
        "pushl -0x10(%%ebp)\n\t"
        "pushl -0x13C(%%ebp)\n\t"
        "call _lp_l9_copy_file_fast\n\t"
        "addl $12, %%esp\n\t"
        "movl $0, -0x38(%%ebp)\n\t"
        "movl _g_orig_base, %%eax\n\t"
        "addl $0x8D77, %%eax\n\t"
        "movl %%eax, 32(%%esp)\n\t"
        "popal\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

/* ============================================================================
 * [L10] load_kampa chunk 6: NULL-check HeapAlloc before ReadFile
 * ============================================================================ */
__attribute__((naked)) static void lp_l10_kampa_hook(void) {
    __asm__ __volatile__(
        "movl 0x10(%%ebp), %%ecx\n\t"
        "movl %%eax, (%%ecx)\n\t"
        "testl %%eax, %%eax\n\t"
        "jnz 1f\n\t"
        "movl 0x14(%%ebp), %%ecx\n\t"
        "movl $0, (%%ecx)\n\t"
        "movl _g_orig_base, %%eax\n\t"
        "addl $0x13F5, %%eax\n\t"
        "jmp *%%eax\n\t"
        "1:\n\t"
        "movl _g_orig_base, %%eax\n\t"
        "addl $0x13D9, %%eax\n\t"
        "jmp *%%eax\n\t"
        ::: "memory"
    );
}

/* ============================================================================
 * Apply all enabled patches (relocation-safe RVA verification)
 * ============================================================================ */
static void apply_lsdll_fixes(HMODULE hOrig, const char *ini_path) {
    g_orig_base   = (uintptr_t)hOrig;
    g_undo_count  = 0;
    g_fix_l3_zip  = 0;
    g_fix_l5_name = 0;
    g_fix_l7_ein  = 0;
    g_l3_temp_path[0] = '\0';
    g_l3_active_path  = NULL;
    g_l7_temp_path[0] = '\0';

    /* Sanity-check lsdll.dll (v1.31) via load_einheit prologue @ RVA 0x8E08 */
    static const uint8_t sig_load_einheit[10] = {
        0x55, 0x8B, 0xEC, 0xB8, 0x4C, 0x54, 0x00, 0x00, 0xE8, 0xFB
    };
    if (!lp_bytes_match((const uint8_t *)(g_orig_base + 0x8E08u),
                        sig_load_einheit, sizeof(sig_load_einheit))) {
        lp_log("Signatur-Pruefung fehlgeschlagen (nicht lsdll.dll v1.31) - keine Patches angewendet.");
        return;
    }

    int applied = 0;

    /* [L1] Redirect load_einheit 500-slot stack KeyEntry[] to 1024-slot static buffer + cap */
    if (GetPrivateProfileIntA("LSDLL", "EinheitKeyOverflowBeheben", 1, ini_path) != 0) {
        uint32_t base_addr = (uint32_t)(uintptr_t)g_l1_entries;
        uint32_t off_addr  = base_addr + 0x23u;
        uint32_t sz_addr   = base_addr + 0x27u;

        static const uint8_t l1_loop_exp[8] = {
            0x6A, 0x00, 0x8D, 0x85, 0xB4, 0xAB, 0xFF, 0xFF
        };
        static const uint8_t lea_exp[7] = { 0x8D, 0x84, 0x05, 0xBC, 0xAB, 0xFF, 0xFF };
        static const uint32_t lea_rvas[9] = {
            0x8F86u, 0x9031u, 0x90D2u, 0x90FBu, 0x9125u,
            0x9159u, 0x9187u, 0x91BBu, 0x92B9u
        };
        uint8_t lea_rep[7] = { 0x05, 0, 0, 0, 0, 0x90, 0x90 };
        lp_put_u32(lea_rep + 1, base_addr);

        static const uint8_t cmp_off0_exp[8] = { 0x83, 0xBC, 0x05, 0xDF, 0xAB, 0xFF, 0xFF, 0x00 };
        uint8_t cmp_off0_rep[8] = { 0x83, 0xB8, 0, 0, 0, 0, 0x00, 0x90 };
        lp_put_u32(cmp_off0_rep + 2, off_addr);

        static const uint8_t cmp_off1_exp[11] = {
            0x81, 0xBC, 0x05, 0xDF, 0xAB, 0xFF, 0xFF, 0x80, 0x96, 0x98, 0x00
        };
        uint8_t cmp_off1_rep[11] = { 0x81, 0xB8, 0, 0, 0, 0, 0x80, 0x96, 0x98, 0x00, 0x90 };
        lp_put_u32(cmp_off1_rep + 2, off_addr);

        static const uint8_t cmp_sz0_exp[8] = { 0x83, 0xBC, 0x05, 0xE3, 0xAB, 0xFF, 0xFF, 0x75 };
        uint8_t cmp_sz0_rep[8] = { 0x83, 0xB8, 0, 0, 0, 0, 0x75, 0x90 };
        lp_put_u32(cmp_sz0_rep + 2, sz_addr);

        static const uint8_t cmp_sz1_exp[11] = {
            0x81, 0xBC, 0x05, 0xE3, 0xAB, 0xFF, 0xFF, 0xA0, 0x86, 0x01, 0x00
        };
        uint8_t cmp_sz1_rep[11] = { 0x81, 0xB8, 0, 0, 0, 0, 0xA0, 0x86, 0x01, 0x00, 0x90 };
        lp_put_u32(cmp_sz1_rep + 2, sz_addr);

        static const uint8_t mov_off_exp[7] = { 0x8B, 0x84, 0x05, 0xDF, 0xAB, 0xFF, 0xFF };
        uint8_t mov_off_rep[7] = { 0x8B, 0x80, 0, 0, 0, 0, 0x90 };
        lp_put_u32(mov_off_rep + 2, off_addr);

        /* Verify all 15 sites before applying any byte */
        int all_ok = lp_bytes_match((const uint8_t *)(g_orig_base + 0x8F6Du), l1_loop_exp, 8) &&
                     lp_bytes_match((const uint8_t *)(g_orig_base + 0x8FBBu), cmp_off0_exp, 8) &&
                     lp_bytes_match((const uint8_t *)(g_orig_base + 0x8FD7u), cmp_off1_exp, 11) &&
                     lp_bytes_match((const uint8_t *)(g_orig_base + 0x8FF6u), cmp_sz0_exp, 8) &&
                     lp_bytes_match((const uint8_t *)(g_orig_base + 0x9012u), cmp_sz1_exp, 11) &&
                     lp_bytes_match((const uint8_t *)(g_orig_base + 0x920Bu), mov_off_exp, 7);
        for (int i = 0; i < 9 && all_ok; ++i) {
            all_ok &= lp_bytes_match((const uint8_t *)(g_orig_base + lea_rvas[i]), lea_exp, 7);
        }

        if (all_ok) {
            int ok = 1;
            ok &= lp_install_jmp_rva(0x8F6Du, l1_loop_exp, 8, (uintptr_t)&lp_l1_loop_hook);
            for (int i = 0; i < 9; ++i) {
                ok &= lp_patch_rva_raw(lea_rvas[i], lea_exp, lea_rep, 7);
            }
            ok &= lp_patch_rva_raw(0x8FBBu, cmp_off0_exp, cmp_off0_rep, 8);
            ok &= lp_patch_rva_raw(0x8FD7u, cmp_off1_exp, cmp_off1_rep, 11);
            ok &= lp_patch_rva_raw(0x8FF6u, cmp_sz0_exp, cmp_sz0_rep, 8);
            ok &= lp_patch_rva_raw(0x9012u, cmp_sz1_exp, cmp_sz1_rep, 11);
            ok &= lp_patch_rva_raw(0x920Bu, mov_off_exp, mov_off_rep, 7);
            if (ok) {
                lp_log("[L1] load_einheit KeyEntry[] auf 1024-Slot-Puffer umgeleitet.");
                ++applied;
            }
        }
    }

    /* [L2] Fix CloseHandle(hKey) typo -> CloseHandle(hDat) in load_einheit error path */
    if (GetPrivateProfileIntA("LSDLL", "EinheitHandleLeakBeheben", 1, ini_path) != 0) {
        static const uint8_t l2_exp[3] = { 0x8B, 0x45, 0xB8 };
        static const uint8_t l2_rep[3] = { 0x8B, 0x45, 0xF4 };
        if (lp_patch_rva_raw(0x9CB0u, l2_exp, l2_rep, 3)) {
            lp_log("[L2] CloseHandle(hDat)-Fix in load_einheit aktiv (RVA 0x9CB0).");
            ++applied;
        }
    }

    /* [L3/L4] Replace zip_file / unzip_file with %TEMP% + dynamic HeapAlloc + atomic write */
    if (GetPrivateProfileIntA("LSDLL", "ZipUndTempPfadeBeheben", 1, ini_path) != 0) {
        static const uint8_t lg_call_exp[9] = {
            0x8B, 0x45, 0x08, 0x50, 0xE8, 0x7F, 0xBB, 0xFF, 0xFF
        };
        static const uint8_t lg_open_exp[9] = {
            0x68, 0x00, 0x00, 0x00, 0x80, 0x8B, 0x45, 0x08, 0x50
        };
        static const uint8_t unzip_exp[6] = { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x2C };
        static const uint8_t zip_exp[6]   = { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x28 };

        int ok_l3 = 1;
        ok_l3 &= lp_install_jmp_rva(0x54AAu, lg_call_exp, sizeof(lg_call_exp),
                                    (uintptr_t)&lp_l3_lg_call_hook);
        ok_l3 &= lp_install_jmp_rva(0x54D2u, lg_open_exp, sizeof(lg_open_exp),
                                    (uintptr_t)&lp_l3_lg_open_hook);
        ok_l3 &= lp_install_jmp_rva(0xBA17u, unzip_exp, sizeof(unzip_exp),
                                    (uintptr_t)&lp_l3_safe_unzip_inplace);
        ok_l3 &= lp_install_jmp_rva(0xBDBDu, zip_exp, sizeof(zip_exp),
                                    (uintptr_t)&lp_l3_safe_zip_file);
        if (ok_l3) {
            g_fix_l3_zip = 1;
            lp_log("[L3/L4] %TEMP%-Pfade, dynamisches zlib & atomares Speichern aktiv.");
            ++applied;
        }
    }

    /* [L5] Safe normalize_upper_strip_quotes + protect caller name buffer in load_einheit */
    if (GetPrivateProfileIntA("LSDLL", "NormalizeStringBeheben", 1, ini_path) != 0) {
        static const uint8_t l5_exp[6] = { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x08 };
        if (lp_install_jmp_rva(0xB911u, l5_exp, sizeof(l5_exp),
                               (uintptr_t)&lp_l5_normalize_upper_strip_quotes)) {
            g_fix_l5_name = 1;
            lp_log("[L5] normalize_upper_strip_quotes & load_einheit-Namensschutz aktiv.");
            ++applied;
        }
    }

    /* [L6] Fix name_len <= 0x50 off-by-one NUL write at UnitMod+0x50 -> 0x4F (79) */
    if (GetPrivateProfileIntA("LSDLL", "EinheitNameOffByOneBeheben", 1, ini_path) != 0) {
        static const uint8_t l6_exp[7] = { 0x83, 0xBD, 0xB8, 0xAB, 0xFF, 0xFF, 0x50 };
        static const uint8_t l6_rep[7] = { 0x83, 0xBD, 0xB8, 0xAB, 0xFF, 0xFF, 0x4F };
        if (lp_patch_rva_raw(0x9565u, l6_exp, l6_rep, 7)) {
            lp_log("[L6] Off-by-One-Grenze (<= 79) in load_einheit aktiv (RVA 0x9565).");
            ++applied;
        }
    }

    /* [L7] save_ein: replace c:\dwtemp.tmp + destructive MoveFileA (reloc-safe check!) */
    if (GetPrivateProfileIntA("LSDLL", "SaveEinTempPfadBeheben", 1, ini_path) != 0) {
        const uint8_t *p_tmp = (const uint8_t *)(g_orig_base + 0x5068u);
        static const uint8_t l7_tail_exp[6] = { 0x8D, 0x8D, 0x18, 0xFB, 0xFF, 0xFF };
        static const uint8_t l7_rep_exp[15] = {
            0x8B, 0x45, 0x08, 0x50, 0xE8, 0x63, 0x9C, 0x00, 0x00,
            0x83, 0xC4, 0x04, 0x8B, 0x45, 0x08
        };
        MEMORY_BASIC_INFORMATION mbi;
        int tmp_match = 0;
        if (VirtualQuery(p_tmp, &mbi, sizeof(mbi)) && mbi.State == MEM_COMMIT) {
            uint32_t expected_str_va = (uint32_t)(g_orig_base + 0x2AB2Cu);
            uint32_t actual_imm = (uint32_t)p_tmp[1] |
                                  ((uint32_t)p_tmp[2] << 8) |
                                  ((uint32_t)p_tmp[3] << 16) |
                                  ((uint32_t)p_tmp[4] << 24);
            tmp_match = (p_tmp[0] == 0xB8) &&
                        (actual_imm == expected_str_va) &&
                        lp_bytes_match(p_tmp + 5, l7_tail_exp, sizeof(l7_tail_exp));
        }
        if (tmp_match &&
            lp_bytes_match((const uint8_t *)(g_orig_base + 0x5324u),
                           l7_rep_exp, sizeof(l7_rep_exp))) {
            int ok_l7 = 1;
            ok_l7 &= lp_install_jmp_rva(0x5068u, NULL, 11, (uintptr_t)&lp_l7_tmp_hook);
            ok_l7 &= lp_install_jmp_rva(0x5324u, l7_rep_exp, sizeof(l7_rep_exp),
                                        (uintptr_t)&lp_l7_replace_hook);
            if (ok_l7) {
                g_fix_l7_ein = 1;
                lp_log("[L7] save_ein sicherer Temp-Pfad & atomares MoveFileExA aktiv.");
                ++applied;
            }
        }
    }

    /* [L8] load_gam chunk 9: NULL-check ReadFile targets & slot 7 HeapAlloc size */
    if (GetPrivateProfileIntA("LSDLL", "LoadGamNullChecksAktiv", 1, ini_path) != 0) {
        static const uint8_t l8_exp[10] = {
            0xC7, 0x85, 0x70, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00
        };
        if (lp_install_jmp_rva(0x807Au, l8_exp, sizeof(l8_exp),
                               (uintptr_t)&lp_l8_pal_hook)) {
            lp_log("[L8] load_gam Chunk-9 NULL-/Groessen-Pruefung aktiv (RVA 0x807A).");
            ++applied;
        }
    }

    /* [L9] save_gam chunk 8: 64 KB buffered copy instead of 4-byte syscall loop */
    if (GetPrivateProfileIntA("LSDLL", "SaveGamFastCopyAktiv", 1, ini_path) != 0) {
        static const uint8_t l9_exp[10] = {
            0x83, 0x7D, 0xC8, 0x04, 0x0F, 0x8C, 0x3E, 0x00, 0x00, 0x00
        };
        if (lp_install_jmp_rva(0x8CE8u, l9_exp, sizeof(l9_exp),
                               (uintptr_t)&lp_l9_copy_hook)) {
            lp_log("[L9] save_gam Chunk-8 64-KB-Kopierpuffer aktiv (RVA 0x8CE8).");
            ++applied;
        }
    }

    /* [L10] load_kampa chunk 6: NULL-check HeapAlloc before ReadFile (patch 5B only, preserve 0x13D9 push 0!) */
    if (GetPrivateProfileIntA("LSDLL", "LoadKampaNullCheckAktiv", 1, ini_path) != 0) {
        static const uint8_t l10_exp[5] = {
            0x8B, 0x4D, 0x10, 0x89, 0x01
        };
        if (lp_install_jmp_rva(0x13D4u, l10_exp, sizeof(l10_exp),
                               (uintptr_t)&lp_l10_kampa_hook)) {
            lp_log("[L10] load_kampa Chunk-6 HeapAlloc-NULL-Check aktiv (RVA 0x13D4).");
            ++applied;
        }
    }

    char summary[64];
    wsprintfA(summary, "Fertig: %d Patch-Gruppen aktiviert.", applied);
    lp_log(summary);
}
