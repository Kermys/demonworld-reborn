/*
 * Demonworld 1 (v1.31) — Portable Registry-Free Virtualization Layer
 *
 * Shared header-only module included by:
 *   - dw1_proxy/dplayx.c        (dw1.exe)
 *   - kampagne_proxy/smackw32.c (Kampagne.exe)
 *   - lsdll_proxy/isog_fixes.c  (Isog.exe)
 *
 * When [Komfort] PortableModus=1 in dw1_cheats.ini (default: 1):
 *   - Intercepts ADVAPI32.dll IAT calls for SOFTWARE\IKARION Software GmbH\Demonworld
 *     (and the typo key Software\Ikarion\Demonworld) via both single-step and 3-step opens.
 *   - Synthesizes all 10 DW_*_PATH values dynamically from <game_dir>\ so the game folder
 *     can be moved freely across drives, PCs, Wine, or Steam Deck with zero Registry entries
 *     and zero UAC/VirtualStore issues.
 *   - Persists all runtime settings & campaign handoff values (DW_HEX_LEVEL, DW_KAMPA,
 *     DW_FX, DW_MUSIK, DW_SPRACH, difficulty, etc.) in <game_dir>\dw1_registry.ini.
 *   - Automatically includes the [K18] REG_SZ cbData=4 truncation fix and KEY_READ fallback.
 *   - Passes all unrelated Windows/DirectDraw registry keys straight through to advapi32.dll.
 *
 * Zero extra link libraries required (resolves advapi32.dll dynamically at runtime).
 */

#ifndef DW1_PORTABLE_REG_H
#define DW1_PORTABLE_REG_H

#include <windows.h>
#include <stdint.h>
#include <string.h>

#define PR_HKEY_IKARION ((HKEY)(uintptr_t)0x57445202u)
#define PR_HKEY_DW      ((HKEY)(uintptr_t)0x57445203u)

typedef LONG (WINAPI *pr_reg_open_fn)(HKEY, LPCSTR, DWORD, REGSAM, PHKEY);
typedef LONG (WINAPI *pr_reg_create_fn)(HKEY, LPCSTR, DWORD, LPSTR, DWORD, REGSAM,
                                        LPSECURITY_ATTRIBUTES, PHKEY, LPDWORD);
typedef LONG (WINAPI *pr_reg_query_fn)(HKEY, LPCSTR, LPDWORD, LPDWORD, LPBYTE, LPDWORD);
typedef LONG (WINAPI *pr_reg_set_fn)(HKEY, LPCSTR, DWORD, DWORD, const BYTE *, DWORD);
typedef LONG (WINAPI *pr_reg_close_fn)(HKEY);

static pr_reg_open_fn   g_pr_real_open   = NULL;
static pr_reg_create_fn g_pr_real_create = NULL;
static pr_reg_query_fn  g_pr_real_query  = NULL;
static pr_reg_set_fn    g_pr_real_set    = NULL;
static pr_reg_close_fn  g_pr_real_close  = NULL;

static char g_pr_game_dir[MAX_PATH] = ".\\";
static char g_pr_reg_ini[MAX_PATH]  = ".\\dw1_registry.ini";
static int  g_pr_active             = 0;

static void pr_set_paths_from_ini(const char *ini_path) {
    lstrcpyA(g_pr_game_dir, ".\\");
    lstrcpyA(g_pr_reg_ini, ".\\dw1_registry.ini");
    if (!ini_path || !ini_path[0]) return;

    char buf[MAX_PATH];
    lstrcpynA(buf, ini_path, MAX_PATH - 24);
    char *slash = NULL;
    for (char *p = buf; *p; ++p) {
        if (*p == '\\' || *p == '/') slash = p;
    }
    if (slash) {
        slash[1] = '\0';
        lstrcpynA(g_pr_game_dir, buf, sizeof(g_pr_game_dir));
        lstrcpynA(g_pr_reg_ini, buf, sizeof(g_pr_reg_ini) - 20);
        lstrcatA(g_pr_reg_ini, "dw1_registry.ini");
    }
}

static int pr_is_dw_full_subkey(LPCSTR sub) {
    if (!sub) return 0;
    return (lstrcmpiA(sub, "SOFTWARE\\IKARION Software GmbH\\Demonworld") == 0) ||
           (lstrcmpiA(sub, "Software\\Ikarion\\Demonworld") == 0);
}

static int pr_is_ikarion_subkey(LPCSTR sub) {
    if (!sub) return 0;
    return (lstrcmpiA(sub, "IKARION Software GmbH") == 0) ||
           (lstrcmpiA(sub, "Ikarion") == 0);
}

static int pr_get_dynamic_path(LPCSTR name, char *out, size_t cap) {
    if (!name || !out || cap < 4) return 0;
    const char *sub = NULL;

    if (lstrcmpiA(name, "DW_BIN_PATH") == 0)              sub = "";
    else if (lstrcmpiA(name, "DW_HEX_PATH") == 0)         sub = "hex_lib\\";
    else if (lstrcmpiA(name, "DW_HEX_PATH16") == 0)       sub = "hex_lib\\";
    else if (lstrcmpiA(name, "DW_HEX_LEVEL_PATH") == 0)   sub = "level\\";
    else if (lstrcmpiA(name, "DW_SAVEGAME_PATH") == 0)    sub = "Savegame\\";
    else if (lstrcmpiA(name, "DW_KAMPAGNE_PATH") == 0)    sub = "kam_lib\\";
    else if (lstrcmpiA(name, "DW_ISO_PATH") == 0)         sub = "ISO_LIB\\";
    else if (lstrcmpiA(name, "DW_MOVIE_PATH") == 0)       sub = "Movies\\";
    else if (lstrcmpiA(name, "DW_MOVIE_SHOW_PATH") == 0)  sub = "Movies\\";
    else if (lstrcmpiA(name, "DW_MOVIE_SPEAK_PATH") == 0) sub = "Movies\\";
    else return 0;

    lstrcpynA(out, g_pr_game_dir, (int)cap);
    size_t len = (size_t)lstrlenA(out);
    if (len + (size_t)lstrlenA(sub) + 1 <= cap) {
        lstrcpyA(out + len, sub);
    }
    return 1;
}

static int pr_is_string_value(LPCSTR name, const char **out_default) {
    if (!name) return 0;
    if (lstrcmpiA(name, "DW_GUID") == 0) {
        if (out_default) *out_default = "display";
        return 1;
    }
    if (lstrcmpiA(name, "DW_HEX_LEVEL") == 0 || lstrcmpiA(name, "DW_ISO_LEVEL") == 0) {
        if (out_default) *out_default = "";
        return 1;
    }
    return 0;
}

static DWORD pr_get_default_dword(LPCSTR name) {
    if (!name) return 0;
    if (lstrcmpiA(name, "DW_COLDEEP") == 0)       return 16u;
    if (lstrcmpiA(name, "DW_AUFHEX") == 0)        return 2u;
    if (lstrcmpiA(name, "DW_ANIHEX") == 0)        return 2u;
    if (lstrcmpiA(name, "DW_AUFISO") == 0)        return 1u;
    if (lstrcmpiA(name, "DW_ANIISO") == 0)        return 1u;
    if (lstrcmpiA(name, "DW_MUSIK") == 0)         return 0u; /* 0 = AN in Demonworld */
    if (lstrcmpiA(name, "DW_FX") == 0)            return 0u; /* 0 = AN in Demonworld */
    if (lstrcmpiA(name, "DW_SPRACH") == 0)        return 0u; /* 0 = AN in Demonworld */
    if (lstrcmpiA(name, "DW_ZEIT") == 0)          return 1u;
    if (lstrcmpiA(name, "DW_STAERKE") == 0)       return 1u;
    if (lstrcmpiA(name, "DW_NACHSCHUB") == 0)     return 1u;
    if (lstrcmpiA(name, "DW_STARTARMEE") == 0)    return 1u;
    if (lstrcmpiA(name, "DW_ZEIT_EINZEL") == 0)   return 1u;
    if (lstrcmpiA(name, "DW_STAERKE_EINZEL") == 0)return 1u;
    return 0u;
}

static LONG WINAPI pr_hook_RegOpenKeyExA(
    HKEY hKey, LPCSTR lpSubKey, DWORD ulOptions, REGSAM samDesired, PHKEY phkResult)
{
    if (phkResult) {
        if (pr_is_dw_full_subkey(lpSubKey)) {
            *phkResult = PR_HKEY_DW;
            return ERROR_SUCCESS;
        }
        if (hKey == PR_HKEY_IKARION && lpSubKey && lstrcmpiA(lpSubKey, "Demonworld") == 0) {
            *phkResult = PR_HKEY_DW;
            return ERROR_SUCCESS;
        }
        if (pr_is_ikarion_subkey(lpSubKey)) {
            *phkResult = PR_HKEY_IKARION;
            return ERROR_SUCCESS;
        }
    }
    if (g_pr_real_open) {
        return g_pr_real_open(hKey, lpSubKey, ulOptions, samDesired, phkResult);
    }
    return ERROR_FILE_NOT_FOUND;
}

static LONG WINAPI pr_hook_RegCreateKeyExA(
    HKEY hKey, LPCSTR lpSubKey, DWORD reserved, LPSTR lpClass,
    DWORD dwOptions, REGSAM samDesired, LPSECURITY_ATTRIBUTES lpSA,
    PHKEY phkResult, LPDWORD lpdwDisposition)
{
    if (phkResult) {
        if (pr_is_dw_full_subkey(lpSubKey)) {
            *phkResult = PR_HKEY_DW;
            if (lpdwDisposition) *lpdwDisposition = REG_OPENED_EXISTING_KEY;
            return ERROR_SUCCESS;
        }
        if (hKey == PR_HKEY_IKARION && lpSubKey && lstrcmpiA(lpSubKey, "Demonworld") == 0) {
            *phkResult = PR_HKEY_DW;
            if (lpdwDisposition) *lpdwDisposition = REG_OPENED_EXISTING_KEY;
            return ERROR_SUCCESS;
        }
        if (pr_is_ikarion_subkey(lpSubKey)) {
            *phkResult = PR_HKEY_IKARION;
            if (lpdwDisposition) *lpdwDisposition = REG_OPENED_EXISTING_KEY;
            return ERROR_SUCCESS;
        }
        /* For parent "SOFTWARE" key, open read-only first so Win10/11 never denies non-admin */
        if (lpSubKey && lstrcmpiA(lpSubKey, "SOFTWARE") == 0 && g_pr_real_open) {
            LONG rc = g_pr_real_open(hKey, lpSubKey, 0, KEY_READ, phkResult);
            if (rc == ERROR_SUCCESS) {
                if (lpdwDisposition) *lpdwDisposition = REG_OPENED_EXISTING_KEY;
                return ERROR_SUCCESS;
            }
        }
    }
    if (g_pr_real_create) {
        return g_pr_real_create(hKey, lpSubKey, reserved, lpClass,
                                dwOptions, samDesired, lpSA, phkResult, lpdwDisposition);
    }
    return ERROR_ACCESS_DENIED;
}

static LONG WINAPI pr_hook_RegQueryValueExA(
    HKEY hKey, LPCSTR lpValueName, LPDWORD lpReserved,
    LPDWORD lpType, LPBYTE lpData, LPDWORD lpcbData)
{
    if (hKey != PR_HKEY_DW) {
        if (g_pr_real_query) {
            return g_pr_real_query(hKey, lpValueName, lpReserved, lpType, lpData, lpcbData);
        }
        return ERROR_FILE_NOT_FOUND;
    }

    char sbuf[MAX_PATH];
    const char *str_def = NULL;
    int is_str = 0;

    if (pr_get_dynamic_path(lpValueName, sbuf, sizeof(sbuf))) {
        is_str = 1;
    } else if (pr_is_string_value(lpValueName, &str_def)) {
        GetPrivateProfileStringA("Demonworld", lpValueName, str_def, sbuf, sizeof(sbuf), g_pr_reg_ini);
        is_str = 1;
    }

    if (is_str) {
        DWORD needed = (DWORD)lstrlenA(sbuf) + 1u;
        if (lpType) *lpType = REG_SZ;
        if (!lpData) {
            if (lpcbData) *lpcbData = needed;
            return ERROR_SUCCESS;
        }
        if (!lpcbData || *lpcbData < needed) {
            if (lpcbData) *lpcbData = needed;
            return ERROR_MORE_DATA;
        }
        memcpy(lpData, sbuf, needed);
        *lpcbData = needed;
        return ERROR_SUCCESS;
    }

    /* DWORD value stored in dw1_registry.ini */
    DWORD def_val = pr_get_default_dword(lpValueName);
    DWORD val = (DWORD)GetPrivateProfileIntA("Demonworld", lpValueName, (INT)def_val, g_pr_reg_ini);
    if (lpType) *lpType = REG_DWORD;
    if (!lpData) {
        if (lpcbData) *lpcbData = 4u;
        return ERROR_SUCCESS;
    }
    if (!lpcbData || *lpcbData < 4u) {
        if (lpcbData) *lpcbData = 4u;
        return ERROR_MORE_DATA;
    }
    memcpy(lpData, &val, 4u);
    *lpcbData = 4u;
    return ERROR_SUCCESS;
}

static LONG WINAPI pr_hook_RegSetValueExA(
    HKEY hKey, LPCSTR lpValueName, DWORD reserved, DWORD dwType,
    const BYTE *lpData, DWORD cbData)
{
    if (hKey != PR_HKEY_DW) {
        if ((dwType == REG_SZ || dwType == REG_EXPAND_SZ) && lpData && cbData == 4u) {
            cbData = (DWORD)lstrlenA((LPCSTR)lpData) + 1u;
        }
        if (g_pr_real_set) {
            return g_pr_real_set(hKey, lpValueName, reserved, dwType, lpData, cbData);
        }
        return ERROR_ACCESS_DENIED;
    }

    if (!lpValueName || !lpData) return ERROR_SUCCESS;

    /* Ignore writes to the 10 dynamic path keys (always derived from <game_dir>) */
    char dummy[MAX_PATH];
    if (pr_get_dynamic_path(lpValueName, dummy, sizeof(dummy))) {
        return ERROR_SUCCESS;
    }

    if (dwType == REG_SZ || dwType == REG_EXPAND_SZ) {
        /* Automatically fixes [K18] (cbData == 4 on REG_SZ) by writing NUL-terminated string */
        WritePrivateProfileStringA("Demonworld", lpValueName, (LPCSTR)lpData, g_pr_reg_ini);
        return ERROR_SUCCESS;
    }

    if (dwType == REG_DWORD && cbData >= 4u) {
        DWORD val = 0;
        memcpy(&val, lpData, 4u);
        char nbuf[32];
        wsprintfA(nbuf, "%lu", (unsigned long)val);
        WritePrivateProfileStringA("Demonworld", lpValueName, nbuf, g_pr_reg_ini);
        return ERROR_SUCCESS;
    }

    return ERROR_SUCCESS;
}

static LONG WINAPI pr_hook_RegCloseKey(HKEY hKey) {
    if (hKey == PR_HKEY_DW || hKey == PR_HKEY_IKARION) {
        return ERROR_SUCCESS;
    }
    if (g_pr_real_close) {
        return g_pr_real_close(hKey);
    }
    return ERROR_SUCCESS;
}

static int pr_patch_iat_slot(uintptr_t iat_va, uintptr_t hook_va) {
    if (iat_va == 0) return 0;
    uintptr_t *slot = (uintptr_t *)iat_va;
    MEMORY_BASIC_INFORMATION mbi;
    if (!VirtualQuery(slot, &mbi, sizeof(mbi)) || mbi.State != MEM_COMMIT) return 0;
    DWORD old_prot = 0, dummy = 0;
    if (!VirtualProtect(slot, sizeof(uintptr_t), PAGE_READWRITE, &old_prot)) return 0;
    *slot = hook_va;
    VirtualProtect(slot, sizeof(uintptr_t), old_prot, &dummy);
    return 1;
}

static int portable_reg_init(
    const char *ini_path,
    uintptr_t iat_open,
    uintptr_t iat_create,
    uintptr_t iat_query,
    uintptr_t iat_set,
    uintptr_t iat_close)
{
    if (GetPrivateProfileIntA("Komfort", "PortableModus", 1, ini_path) == 0) {
        g_pr_active = 0;
        return 0;
    }

    pr_set_paths_from_ini(ini_path);

    HMODULE advapi = GetModuleHandleA("advapi32.dll");
    if (!advapi) advapi = LoadLibraryA("advapi32.dll");
    if (!advapi) return 0;

    g_pr_real_open   = (pr_reg_open_fn)(uintptr_t)GetProcAddress(advapi, "RegOpenKeyExA");
    g_pr_real_create = (pr_reg_create_fn)(uintptr_t)GetProcAddress(advapi, "RegCreateKeyExA");
    g_pr_real_query  = (pr_reg_query_fn)(uintptr_t)GetProcAddress(advapi, "RegQueryValueExA");
    g_pr_real_set    = (pr_reg_set_fn)(uintptr_t)GetProcAddress(advapi, "RegSetValueExA");
    g_pr_real_close  = (pr_reg_close_fn)(uintptr_t)GetProcAddress(advapi, "RegCloseKey");

    int ok = 0;
    ok += pr_patch_iat_slot(iat_open,   (uintptr_t)&pr_hook_RegOpenKeyExA);
    ok += pr_patch_iat_slot(iat_create, (uintptr_t)&pr_hook_RegCreateKeyExA);
    ok += pr_patch_iat_slot(iat_query,  (uintptr_t)&pr_hook_RegQueryValueExA);
    ok += pr_patch_iat_slot(iat_set,    (uintptr_t)&pr_hook_RegSetValueExA);
    ok += pr_patch_iat_slot(iat_close,  (uintptr_t)&pr_hook_RegCloseKey);

    g_pr_active = (ok > 0) ? 1 : 0;
    return g_pr_active;
}

#endif /* DW1_PORTABLE_REG_H */
