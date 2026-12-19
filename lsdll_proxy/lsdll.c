#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <string.h>

/*
 * Demonworld 1 (v1.31) — lsdll.dll Proxy-DLL
 *
 * Installation:
 *   1. Rename the original lsdll.dll to lsdll_orig.dll
 *   2. Place this proxy lsdll.dll next to dw1.exe / Kampagne.exe / Isog.exe
 *
 * - Exports all 9 __cdecl functions (#1..#9) with exact ordinals and names.
 * - Patches lsdll_orig.dll in memory at runtime using relocation-safe RVAs
 *   computed from its runtime HMODULE base (leaves lsdll_orig.dll untouched).
 * - Optional toggles under [LSDLL] in dw1_cheats.ini (all default = 1).
 */

static HMODULE g_hOrig = NULL;
static char    g_ini_path[MAX_PATH] = ".\\dw1_cheats.ini";
static char    g_log_path[MAX_PATH] = ".\\lsdll_proxy.log";
static int     g_log_enabled = 0;

static void lp_log(const char *msg) {
    if (!g_log_enabled || !msg) return;
    HANDLE hf = CreateFileA(g_log_path, FILE_APPEND_DATA, FILE_SHARE_READ, NULL,
                            OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hf == INVALID_HANDLE_VALUE) return;
    DWORD written = 0;
    WriteFile(hf, msg, (DWORD)lstrlenA(msg), &written, NULL);
    WriteFile(hf, "\r\n", 2, &written, NULL);
    CloseHandle(hf);
}

static void init_paths(HINSTANCE hinst) {
    char buf[MAX_PATH];
    DWORD len = GetModuleFileNameA(hinst, buf, MAX_PATH - 24);
    if (len > 0 && len < MAX_PATH - 24) {
        char *slash = NULL;
        for (DWORD i = 0; i < len; ++i) {
            if (buf[i] == '\\' || buf[i] == '/') slash = buf + i;
        }
        if (slash) {
            lstrcpyA(slash + 1, "dw1_cheats.ini");
            lstrcpyA(g_ini_path, buf);
            lstrcpyA(slash + 1, "lsdll_proxy.log");
            lstrcpyA(g_log_path, buf);
        }
    }
    g_log_enabled = (GetPrivateProfileIntA("LSDLL", "LogAktiv", 0, g_ini_path) != 0);
}

/* Function pointers for all 9 exports of lsdll_orig.dll */
FARPROC g_fn_fin_load     = NULL; /* #1 */
FARPROC g_fn_load_add_ein = NULL; /* #2 */
FARPROC g_fn_load_ein     = NULL; /* #3 */
FARPROC g_fn_load_einheit = NULL; /* #4 */
FARPROC g_fn_load_gam     = NULL; /* #5 */
FARPROC g_fn_load_kampa   = NULL; /* #6 */
FARPROC g_fn_save_ein     = NULL; /* #7 */
FARPROC g_fn_save_gam     = NULL; /* #8 */
FARPROC g_fn_save_kampa   = NULL; /* #9 */

static int load_orig_lsdll(HINSTANCE hinst) {
    char orig_path[MAX_PATH];
    DWORD len = GetModuleFileNameA(hinst, orig_path, MAX_PATH - 20);
    if (len == 0 || len >= MAX_PATH - 20) {
        lstrcpyA(orig_path, ".\\lsdll_orig.dll");
    } else {
        char *slash = NULL;
        for (DWORD i = 0; i < len; ++i) {
            if (orig_path[i] == '\\' || orig_path[i] == '/') slash = orig_path + i;
        }
        if (slash) {
            lstrcpyA(slash + 1, "lsdll_orig.dll");
        } else {
            lstrcpyA(orig_path, "lsdll_orig.dll");
        }
    }

    g_hOrig = LoadLibraryA(orig_path);
    if (!g_hOrig) {
        MessageBoxA(
            NULL,
            "Die Original-Bibliothek 'lsdll_orig.dll' wurde nicht gefunden.\r\n\r\n"
            "Bitte benennen Sie vor dem Kopieren der Proxy-DLL die originale\r\n"
            "lsdll.dll im Spielordner in 'lsdll_orig.dll' um.",
            "lsdll.dll Proxy - Datei fehlt",
            MB_OK | MB_ICONERROR
        );
        return 0;
    }

    g_fn_fin_load     = GetProcAddress(g_hOrig, "fin_load");
    g_fn_load_add_ein = GetProcAddress(g_hOrig, "load_add_ein");
    g_fn_load_ein     = GetProcAddress(g_hOrig, "load_ein");
    g_fn_load_einheit = GetProcAddress(g_hOrig, "load_einheit");
    g_fn_load_gam     = GetProcAddress(g_hOrig, "load_gam");
    g_fn_load_kampa   = GetProcAddress(g_hOrig, "load_kampa");
    g_fn_save_ein     = GetProcAddress(g_hOrig, "save_ein");
    g_fn_save_gam     = GetProcAddress(g_hOrig, "save_gam");
    g_fn_save_kampa   = GetProcAddress(g_hOrig, "save_kampa");

    if (!g_fn_fin_load || !g_fn_load_add_ein || !g_fn_load_ein ||
        !g_fn_load_einheit || !g_fn_load_gam || !g_fn_load_kampa ||
        !g_fn_save_ein || !g_fn_save_gam || !g_fn_save_kampa) {
        MessageBoxA(
            NULL,
            "Die Datei 'lsdll_orig.dll' enthaelt nicht alle 9 erforderlichen\r\n"
            "Demonworld-Exporte.",
            "lsdll.dll Proxy - Exportfehler",
            MB_OK | MB_ICONERROR
        );
        FreeLibrary(g_hOrig);
        g_hOrig = NULL;
        return 0;
    }
    return 1;
}

#include "lsdll_fixes.c"
#include "isog_fixes.c"

/* Stack- and register-preserving forwarding thunks for unmodified exports */
#define MAKE_THUNK(name) \
    __attribute__((naked)) void proxy_##name(void) { \
        __asm__ __volatile__("jmp *_g_fn_" #name "\n\t"); \
    }

MAKE_THUNK(fin_load)
MAKE_THUNK(load_add_ein)
MAKE_THUNK(load_ein)
MAKE_THUNK(load_kampa)
MAKE_THUNK(save_gam)
MAKE_THUNK(save_kampa)

typedef int (__cdecl *load_einheit_fn_t)(void *st, int unit_id, char *name);
typedef int (__cdecl *load_gam_fn_t)(char *path, int flags, void *st);
typedef int (__cdecl *save_ein_fn_t)(const char *path, int unused, void *st);

/* #4 load_einheit: [L5] pass local copy so caller's name buffer is never mutated */
int __cdecl proxy_load_einheit(void *st, int unit_id, char *name) {
    load_einheit_fn_t fn = (load_einheit_fn_t)(uintptr_t)g_fn_load_einheit;
    if (g_fix_l5_name && name != NULL) {
        char name_copy[260];
        lstrcpynA(name_copy, name, sizeof(name_copy));
        return fn(st, unit_id, name_copy);
    }
    return fn(st, unit_id, name);
}

/* #5 load_gam: [L3/L4] clean up per-PID %TEMP% unzip file after load completes */
int __cdecl proxy_load_gam(char *path, int flags, void *st) {
    load_gam_fn_t fn = (load_gam_fn_t)(uintptr_t)g_fn_load_gam;
    if (!g_fix_l3_zip) {
        return fn(path, flags, st);
    }

    char prev_tmp[MAX_PATH];
    const char *prev_active = g_l3_active_path;
    lstrcpynA(prev_tmp, g_l3_temp_path, MAX_PATH);
    g_l3_temp_path[0] = '\0';
    g_l3_active_path  = path;

    int rc = fn(path, flags, st);

    if (g_l3_temp_path[0] != '\0') {
        DeleteFileA(g_l3_temp_path);
        g_l3_temp_path[0] = '\0';
    }
    lstrcpynA(g_l3_temp_path, prev_tmp, MAX_PATH);
    g_l3_active_path = prev_active;
    return rc;
}

/* #7 save_ein: [L7] ensure temp file is deleted if an early error path fired */
int __cdecl proxy_save_ein(const char *path, int unused, void *st) {
    save_ein_fn_t fn = (save_ein_fn_t)(uintptr_t)g_fn_save_ein;
    if (!g_fix_l7_ein) {
        return fn(path, unused, st);
    }

    g_l7_temp_path[0] = '\0';
    int rc = fn(path, unused, st);
    if (g_l7_temp_path[0] != '\0') {
        DeleteFileA(g_l7_temp_path);
        g_l7_temp_path[0] = '\0';
    }
    return rc;
}

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, LPVOID reserved) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hinst);
        init_paths(hinst);
        if (!load_orig_lsdll(hinst)) {
            return FALSE;
        }
        lp_log("lsdll.dll Proxy geladen - wende lsdll_orig.dll Patches an.");
        apply_lsdll_fixes(g_hOrig, g_ini_path);
        apply_isog_fixes(hinst, g_ini_path);
    } else if (reason == DLL_PROCESS_DETACH) {
        if (reserved == NULL) {
            /* Dynamic FreeLibrary: restore patched bytes cleanly before unloading */
            lp_restore_all_patches();
            if (g_hOrig != NULL) {
                FreeLibrary(g_hOrig);
                g_hOrig = NULL;
            }
        }
    }
    return TRUE;
}
