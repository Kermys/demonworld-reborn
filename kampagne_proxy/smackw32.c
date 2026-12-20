#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/*
 * Demonworld 1 (v1.31) — Kampagne.exe Proxy-DLL (smackw32.dll)
 *
 * Installation:
 *   1. Rename the original SMACKW32.DLL to smackw32_orig.dll
 *   2. Place this proxy smackw32.dll next to Kampagne.exe
 *
 * - Forwards all 39 SMACKW32.DLL exports (#1..#39) via stack-preserving
 *   naked jmp thunks (safe for both __stdcall and __cdecl).
 * - Patches Kampagne.exe in memory at runtime (leaves Kampagne.exe untouched).
 * - Optional toggles under [Kampagne] in dw1_cheats.ini (all default = 1).
 */

static HMODULE g_orig_smack = NULL;
static char g_ini_path[MAX_PATH]    = ".\\dw1_cheats.ini";
static char g_log_path[MAX_PATH]    = ".\\kampagne_proxy.log";
static char g_dw_pal_path[MAX_PATH] = ".\\dw.pal";
static int  g_log_enabled = 0;

static void kp_log(const char *msg) {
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
            lstrcpyA(slash + 1, "kampagne_proxy.log");
            lstrcpyA(g_log_path, buf);
            lstrcpyA(slash + 1, "dw.pal");
            lstrcpyA(g_dw_pal_path, buf);
        }
    }
    g_log_enabled = (GetPrivateProfileIntA("Kampagne", "LogAktiv", 0, g_ini_path) != 0);
}

/* Function pointer slots for all 39 SMACKW32.DLL exports (ordinals 1..39) */
FARPROC g_fn_ord1  = NULL;
FARPROC g_fn_ord2  = NULL;
FARPROC g_fn_ord3  = NULL;
FARPROC g_fn_ord4  = NULL;
FARPROC g_fn_ord5  = NULL;
FARPROC g_fn_ord6  = NULL;
FARPROC g_fn_ord7  = NULL;
FARPROC g_fn_ord8  = NULL;
FARPROC g_fn_ord9  = NULL;
FARPROC g_fn_ord10 = NULL;
FARPROC g_fn_ord11 = NULL;
FARPROC g_fn_ord12 = NULL;
FARPROC g_fn_ord13 = NULL;
FARPROC g_fn_ord14 = NULL; /* _SmackOpen@12 */
FARPROC g_fn_ord15 = NULL;
FARPROC g_fn_ord16 = NULL;
FARPROC g_fn_ord17 = NULL;
FARPROC g_fn_ord18 = NULL; /* _SmackClose@4 */
FARPROC g_fn_ord19 = NULL; /* _SmackDoFrame@4 */
FARPROC g_fn_ord20 = NULL;
FARPROC g_fn_ord21 = NULL; /* _SmackNextFrame@4 */
FARPROC g_fn_ord22 = NULL;
FARPROC g_fn_ord23 = NULL; /* _SmackToBuffer@28 */
FARPROC g_fn_ord24 = NULL;
FARPROC g_fn_ord25 = NULL; /* _SmackColorRemap@16 */
FARPROC g_fn_ord26 = NULL;
FARPROC g_fn_ord27 = NULL;
FARPROC g_fn_ord28 = NULL;
FARPROC g_fn_ord29 = NULL;
FARPROC g_fn_ord30 = NULL;
FARPROC g_fn_ord31 = NULL;
FARPROC g_fn_ord32 = NULL; /* _SmackWait@4 */
FARPROC g_fn_ord33 = NULL;
FARPROC g_fn_ord34 = NULL;
FARPROC g_fn_ord35 = NULL;
FARPROC g_fn_ord36 = NULL;
FARPROC g_fn_ord37 = NULL;
FARPROC g_fn_ord38 = NULL;
FARPROC g_fn_ord39 = NULL;

static FARPROC *const g_fn_table[39] = {
    &g_fn_ord1,  &g_fn_ord2,  &g_fn_ord3,  &g_fn_ord4,  &g_fn_ord5,
    &g_fn_ord6,  &g_fn_ord7,  &g_fn_ord8,  &g_fn_ord9,  &g_fn_ord10,
    &g_fn_ord11, &g_fn_ord12, &g_fn_ord13, &g_fn_ord14, &g_fn_ord15,
    &g_fn_ord16, &g_fn_ord17, &g_fn_ord18, &g_fn_ord19, &g_fn_ord20,
    &g_fn_ord21, &g_fn_ord22, &g_fn_ord23, &g_fn_ord24, &g_fn_ord25,
    &g_fn_ord26, &g_fn_ord27, &g_fn_ord28, &g_fn_ord29, &g_fn_ord30,
    &g_fn_ord31, &g_fn_ord32, &g_fn_ord33, &g_fn_ord34, &g_fn_ord35,
    &g_fn_ord36, &g_fn_ord37, &g_fn_ord38, &g_fn_ord39
};

static int load_orig_smack(HINSTANCE hinst) {
    char orig_path[MAX_PATH];
    DWORD len = GetModuleFileNameA(hinst, orig_path, MAX_PATH - 20);
    if (len == 0 || len >= MAX_PATH - 20) {
        lstrcpyA(orig_path, ".\\smackw32_orig.dll");
    } else {
        char *slash = NULL;
        for (DWORD i = 0; i < len; ++i) {
            if (orig_path[i] == '\\' || orig_path[i] == '/') slash = orig_path + i;
        }
        if (slash) {
            lstrcpyA(slash + 1, "smackw32_orig.dll");
        } else {
            lstrcpyA(orig_path, "smackw32_orig.dll");
        }
    }

    g_orig_smack = LoadLibraryA(orig_path);
    if (!g_orig_smack) {
        MessageBoxA(
            NULL,
            "Die Original-Bibliothek 'smackw32_orig.dll' wurde nicht gefunden.\r\n\r\n"
            "Bitte benennen Sie vor dem Kopieren der Proxy-DLL die originale\r\n"
            "SMACKW32.DLL im Spielordner in 'smackw32_orig.dll' um.",
            "smackw32.dll Proxy - Datei fehlt",
            MB_OK | MB_ICONERROR
        );
        return 0;
    }

    for (UINT ord = 1; ord <= 39; ++ord) {
        *g_fn_table[ord - 1] = GetProcAddress(g_orig_smack, (LPCSTR)(uintptr_t)ord);
    }

    /* Verify all 7 ordinals imported by Kampagne.exe */
    static const UINT required[7] = { 14, 18, 19, 21, 23, 25, 32 };
    for (int i = 0; i < 7; ++i) {
        if (*g_fn_table[required[i] - 1] == NULL) {
            MessageBoxA(
                NULL,
                "Die Datei 'smackw32_orig.dll' enthaelt nicht alle erforderlichen\r\n"
                "Smacker-Exporte fuer Kampagne.exe.",
                "smackw32.dll Proxy - Exportfehler",
                MB_OK | MB_ICONERROR
            );
            FreeLibrary(g_orig_smack);
            g_orig_smack = NULL;
            return 0;
        }
    }
    return 1;
}

/* Stack- and register-preserving forwarding thunks (safe for __stdcall and __cdecl) */
#define MAKE_THUNK(ord) \
    __attribute__((naked)) void proxy_ord##ord(void) { \
        __asm__ __volatile__("jmp *_g_fn_ord" #ord "\n\t"); \
    }

MAKE_THUNK(1)
MAKE_THUNK(2)
MAKE_THUNK(3)
MAKE_THUNK(4)
MAKE_THUNK(5)
MAKE_THUNK(6)
MAKE_THUNK(7)
MAKE_THUNK(8)
MAKE_THUNK(9)
MAKE_THUNK(10)
MAKE_THUNK(11)
MAKE_THUNK(12)
MAKE_THUNK(13)
MAKE_THUNK(14)
MAKE_THUNK(15)
MAKE_THUNK(16)
MAKE_THUNK(17)
MAKE_THUNK(18)
MAKE_THUNK(19)
MAKE_THUNK(20)
MAKE_THUNK(21)
MAKE_THUNK(22)
MAKE_THUNK(23)
MAKE_THUNK(24)
MAKE_THUNK(25)
MAKE_THUNK(26)
MAKE_THUNK(27)
MAKE_THUNK(28)
MAKE_THUNK(29)
MAKE_THUNK(30)
MAKE_THUNK(31)
MAKE_THUNK(32)
MAKE_THUNK(33)
MAKE_THUNK(34)
MAKE_THUNK(35)
MAKE_THUNK(36)
MAKE_THUNK(37)
MAKE_THUNK(38)
MAKE_THUNK(39)

#include "../common/portable_reg.h"
#include "kampagne_fixes.c"

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, LPVOID reserved) {
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hinst);
        init_paths(hinst);
        if (!load_orig_smack(hinst)) {
            return FALSE;
        }
        kp_log("smackw32.dll Proxy geladen - wende Kampagne.exe Patches an.");
        apply_kampagne_fixes(g_ini_path);
    } else if (reason == DLL_PROCESS_DETACH) {
        kampagne_fixes_shutdown();
        if (g_orig_smack != NULL) {
            FreeLibrary(g_orig_smack);
            g_orig_smack = NULL;
        }
    }
    return TRUE;
}
