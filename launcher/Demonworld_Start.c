/*
 * Demonworld: Reborn — 100% Portable Registry-Free Launcher (Demonworld_Start.exe)
 *
 * Replaces demonworld.exe + launch_dw1.vbs for portable / SMB / USB installs:
 *   - Zero Windows Registry dependency (all paths resolved relative to own EXE dir)
 *   - Sets single-core CPU affinity (mask 1) for rock-solid 1997 timing stability
 *   - Direct CreateProcessA (no cmd.exe / VBS wrapper, works on mapped drives & UNC)
 *   - Plays STARTUP.wav asynchronously if present in the game directory
 *
 * Build (32-bit MinGW):
 *   i686-w64-mingw32-gcc -O2 -Wall -Wextra -Werror -s -mwindows -static-libgcc \
 *       -o launcher/Demonworld_Start.exe launcher/Demonworld_Start.c -lwinmm
 */

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>

#define ID_BTN_KAMPAGNE  101
#define ID_BTN_EINZEL    102
#define ID_BTN_INTRO     104
#define ID_BTN_CONFIG    105
#define ID_BTN_LEGACY    107
#define ID_BTN_EXIT      106

static char  g_base_dir[MAX_PATH];
static HFONT g_font_title = NULL;
static HFONT g_font_btn   = NULL;
static HFONT g_font_small = NULL;
static HBRUSH g_bg_brush  = NULL;

static void init_base_dir(void) {
    DWORD n = GetModuleFileNameA(NULL, g_base_dir, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) {
        lstrcpyA(g_base_dir, ".\\");
        return;
    }
    char *last = NULL;
    for (char *p = g_base_dir; *p; ++p) {
        if (*p == '\\' || *p == '/') last = p;
    }
    if (last) *(last + 1) = '\0';
    else lstrcpyA(g_base_dir, ".\\");
}

static int launch_game_exe(HWND hwnd, const char *exe_name, const char *args, int affinity1) {
    char exe_path[MAX_PATH];
    char cmd_line[MAX_PATH * 2];
    wsprintfA(exe_path, "%s%s", g_base_dir, exe_name);

    if (GetFileAttributesA(exe_path) == INVALID_FILE_ATTRIBUTES) {
        char msg[MAX_PATH + 96];
        wsprintfA(msg, "Datei nicht gefunden:\n%s", exe_path);
        MessageBoxA(hwnd, msg, "Demonworld: Reborn", MB_OK | MB_ICONERROR);
        return 0;
    }

    if (args && args[0]) {
        wsprintfA(cmd_line, "\"%s\" %s", exe_path, args);
    } else {
        wsprintfA(cmd_line, "\"%s\"", exe_path);
    }

    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    ZeroMemory(&si, sizeof(si));
    ZeroMemory(&pi, sizeof(pi));
    si.cb = sizeof(si);

    /* Strip trailing backslash for lpCurrentDirectory unless root drive (e.g. "P:\") */
    char work_dir[MAX_PATH];
    lstrcpynA(work_dir, g_base_dir, MAX_PATH);
    int len = lstrlenA(work_dir);
    if (len > 3 && (work_dir[len - 1] == '\\' || work_dir[len - 1] == '/')) {
        work_dir[len - 1] = '\0';
    }

    DWORD flags = affinity1 ? CREATE_SUSPENDED : 0;
    if (!CreateProcessA(exe_path, cmd_line, NULL, NULL, FALSE, flags, NULL, work_dir, &si, &pi)) {
        char msg[MAX_PATH + 96];
        wsprintfA(msg, "Konnte %s nicht starten (Fehler %lu).", exe_name, (unsigned long)GetLastError());
        MessageBoxA(hwnd, msg, "Demonworld: Reborn", MB_OK | MB_ICONERROR);
        return 0;
    }

    if (affinity1) {
        SetProcessAffinityMask(pi.hProcess, 1);
        ResumeThread(pi.hThread);
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return 1;
}

static void open_config_ini(HWND hwnd) {
    char ini_path[MAX_PATH];
    char cmd_line[MAX_PATH + 32];
    wsprintfA(ini_path, "%sdw1_cheats.ini", g_base_dir);
    wsprintfA(cmd_line, "notepad.exe \"%s\"", ini_path);

    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    ZeroMemory(&si, sizeof(si));
    ZeroMemory(&pi, sizeof(pi));
    si.cb = sizeof(si);
    if (!CreateProcessA(NULL, cmd_line, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
        MessageBoxA(hwnd, "Konnte dw1_cheats.ini nicht mit Notepad oeffnen.", "Demonworld: Reborn", MB_OK | MB_ICONWARNING);
        return;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
}

static LRESULT CALLBACK launcher_wndproc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE: {
        g_bg_brush   = CreateSolidBrush(RGB(28, 24, 20));
        g_font_title = CreateFontA(22, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                   ANSI_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                   CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_ROMAN, "Georgia");
        g_font_btn   = CreateFontA(16, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                                   ANSI_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                   CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, "Segoe UI");
        g_font_small = CreateFontA(12, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                   ANSI_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                   CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, "Segoe UI");

        HWND hTitle = CreateWindowA("STATIC", "DEMONWORLD: REBORN",
                                    WS_CHILD | WS_VISIBLE | SS_CENTER,
                                    16, 14, 308, 28, hwnd, NULL, NULL, NULL);
        SendMessageA(hTitle, WM_SETFONT, (WPARAM)g_font_title, TRUE);

        HWND hSub = CreateWindowA("STATIC", "Portabler Starter (100% Registry-frei)",
                                  WS_CHILD | WS_VISIBLE | SS_CENTER,
                                  16, 44, 308, 18, hwnd, NULL, NULL, NULL);
        SendMessageA(hSub, WM_SETFONT, (WPARAM)g_font_small, TRUE);

        const struct { int id; const char *label; int y; } btns[] = {
            { ID_BTN_KAMPAGNE, "Kampagne starten",               74 },
            { ID_BTN_EINZEL,   "Einzel- / Mehrspieler (HEX)",   118 },
            { ID_BTN_INTRO,    "Intro-Video abspielen",         162 },
            { ID_BTN_CONFIG,   "Einstellungen (dw1_cheats.ini)", 206 },
            { ID_BTN_LEGACY,   "Original-Launcher (Legacy)",    250 },
            { ID_BTN_EXIT,     "Beenden",                       298 }
        };
        for (int i = 0; i < (int)(sizeof(btns) / sizeof(btns[0])); ++i) {
            HWND hb = CreateWindowA("BUTTON", btns[i].label,
                                    WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                                    30, btns[i].y, 280, 34, hwnd,
                                    (HMENU)(uintptr_t)btns[i].id, NULL, NULL);
            SendMessageA(hb, WM_SETFONT, (WPARAM)g_font_btn, TRUE);
        }

        /* Play STARTUP.wav asynchronously if present */
        char wav[MAX_PATH];
        wsprintfA(wav, "%sSTARTUP.wav", g_base_dir);
        if (GetFileAttributesA(wav) != INVALID_FILE_ATTRIBUTES) {
            PlaySoundA(wav, NULL, SND_FILENAME | SND_ASYNC | SND_NODEFAULT);
        }
        return 0;
    }

    case WM_CTLCOLORSTATIC: {
        HDC hdc = (HDC)wParam;
        SetTextColor(hdc, RGB(230, 198, 132));
        SetBkColor(hdc, RGB(28, 24, 20));
        return (LRESULT)g_bg_brush;
    }

    case WM_ERASEBKGND: {
        RECT rc;
        GetClientRect(hwnd, &rc);
        FillRect((HDC)wParam, &rc, g_bg_brush);
        return 1;
    }

    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case ID_BTN_KAMPAGNE:
            if (launch_game_exe(hwnd, "Kampagne.exe", NULL, 1)) PostQuitMessage(0);
            return 0;
        case ID_BTN_EINZEL:
            if (launch_game_exe(hwnd, "dw1.exe", NULL, 1)) PostQuitMessage(0);
            return 0;
        case ID_BTN_INTRO:
            launch_game_exe(hwnd, "ddf.exe", "Movies\\intro.smk", 1);
            return 0;
        case ID_BTN_CONFIG:
            open_config_ini(hwnd);
            return 0;
        case ID_BTN_LEGACY:
            if (launch_game_exe(hwnd, "demonworld.exe", NULL, 1)) PostQuitMessage(0);
            return 0;
        case ID_BTN_EXIT:
            PostQuitMessage(0);
            return 0;
        }
        break;

    case WM_KEYDOWN:
        if (wParam == VK_ESCAPE) {
            PostQuitMessage(0);
            return 0;
        }
        break;

    case WM_DESTROY:
        PlaySoundA(NULL, NULL, 0);
        if (g_bg_brush)   DeleteObject(g_bg_brush);
        if (g_font_title) DeleteObject(g_font_title);
        if (g_font_btn)   DeleteObject(g_font_btn);
        if (g_font_small) DeleteObject(g_font_small);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(hwnd, msg, wParam, lParam);
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrev, LPSTR lpCmd, int nShow) {
    (void)hPrev;
    (void)lpCmd;
    init_base_dir();

    WNDCLASSA wc;
    ZeroMemory(&wc, sizeof(wc));
    wc.lpfnWndProc   = launcher_wndproc;
    wc.hInstance     = hInst;
    wc.hCursor       = LoadCursorA(NULL, IDC_ARROW);
    wc.lpszClassName = "DemonworldRebornLauncher";

    /* Load Dw1.ico from game directory if present */
    char ico_path[MAX_PATH];
    wsprintfA(ico_path, "%sDw1.ico", g_base_dir);
    HICON hIco = (HICON)LoadImageA(NULL, ico_path, IMAGE_ICON, 32, 32, LR_LOADFROMFILE);
    wc.hIcon = hIco ? hIco : LoadIconA(NULL, IDI_APPLICATION);

    if (!RegisterClassA(&wc)) return 1;

    int win_w = 346;
    int win_h = 376;
    int sx = GetSystemMetrics(SM_CXSCREEN);
    int sy = GetSystemMetrics(SM_CYSCREEN);
    int x = (sx > win_w) ? (sx - win_w) / 2 : 100;
    int y = (sy > win_h) ? (sy - win_h) / 2 : 100;

    HWND hwnd = CreateWindowExA(
        0, wc.lpszClassName, "Demonworld: Reborn",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        x, y, win_w, win_h, NULL, NULL, hInst, NULL
    );
    if (!hwnd) return 1;

    ShowWindow(hwnd, nShow ? nShow : SW_SHOW);
    UpdateWindow(hwnd);

    MSG msg;
    while (GetMessageA(&msg, NULL, 0, 0) > 0) {
        if (!IsDialogMessageA(hwnd, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
        }
    }
    return 0;
}
