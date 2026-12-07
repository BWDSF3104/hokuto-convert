// Hokuto launcher (Outlook 1/2/3 common foundation).
//
// Pre-game settings UI: display resolution (dynamically enumerated), window mode,
// frame-rate limit (default = original 60), VSync (default = off). Persists to
// launcher.ini, assembles the runner environment, and launches ps2EntryRunner.exe.
//
// Native Win32 dialog UI (replaces the earlier raylib+imgui version, which looked
// like a debug overlay). All Win32 APIs (display enumeration, ini path, env
// assembly, process launch) live in launcher_win32.cpp; this TU builds the native
// dialog window + standard controls and runs the message loop.
//
// CLI modes (for automated verification without GUI interaction):
//   --selftest : enumerate resolutions + print the assembled env, then exit.
//   --launch   : load launcher.ini, launch the game, then exit.
// (no args)    : interactive native dialog.
//
// English-only source comments (MSVC C4819 codepage avoidance / portability).

#include "launcher_win32.h"

#include <windows.h>
#include <commctrl.h>

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include <vector>

using namespace hokuto_launcher;

namespace
{

static std::wstring ToWide(const std::string &s)
{
    if (s.empty())
        return std::wstring();
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
    std::wstring w((size_t)n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &w[0], n);
    return w;
}

// ---------------------------------------------------------------------------
// Settings + launcher.ini (flat key=value, '#' comments). Path from IniPath().
// ---------------------------------------------------------------------------
static void LoadIni(Settings &s)
{
    std::ifstream in(IniPath());
    if (!in)
        return;
    std::string line;
    while (std::getline(in, line))
    {
        const size_t hash = line.find('#');
        if (hash != std::string::npos)
            line = line.substr(0, hash);
        const size_t eq = line.find('=');
        if (eq == std::string::npos)
            continue;
        auto trim = [](std::string v)
        {
            size_t a = v.find_first_not_of(" \t\r\n");
            size_t b = v.find_last_not_of(" \t\r\n");
            return (a == std::string::npos) ? std::string() : v.substr(a, b - a + 1);
        };
        const std::string key = trim(line.substr(0, eq));
        const std::string val = trim(line.substr(eq + 1));
        if (key == "mode") s.mode = val;
        else if (key == "res_index") s.resIndex = std::atoi(val.c_str());
        else if (key == "fps_limit") s.fpsLimit = std::atoi(val.c_str());
        else if (key == "vsync") s.vsync = (val == "1" || val == "true");
        else if (key == "runner_exe") s.runnerExe = val;
        else if (key == "elf") s.elf = val;
        else if (key == "dll") s.dll = val;
        else if (key == "resources") s.resources = val;
        else if (key == "cache") s.cache = val;
    }
}

static void SaveIni(const Settings &s)
{
    std::ofstream out(IniPath(), std::ios::trunc);
    if (!out)
        return;
    out << "# Hokuto launcher settings (auto-generated)\n";
    out << "mode=" << s.mode << "\n";
    out << "res_index=" << s.resIndex << "\n";
    out << "fps_limit=" << s.fpsLimit << "\n";
    out << "vsync=" << (s.vsync ? 1 : 0) << "\n";
    out << "runner_exe=" << s.runnerExe << "\n";
    out << "elf=" << s.elf << "\n";
    out << "dll=" << s.dll << "\n";
    out << "resources=" << s.resources << "\n";
    out << "cache=" << s.cache << "\n";
}

// ---------------------------------------------------------------------------
// CLI modes (automated verification).
// ---------------------------------------------------------------------------
static int RunSelfTest(const Settings &s)
{
    const std::vector<Resolution> resolutions = EnumerateResolutions();
    std::printf("[launcher-selftest] enumerated %zu display resolutions:\n", resolutions.size());
    for (size_t i = 0; i < resolutions.size(); ++i)
        std::printf("[launcher-selftest]   [%zu] %s\n", i, FormatResolution(resolutions[i]).c_str());
    ApplyEnv(s, resolutions);
    PrintEnv();
    std::printf("[launcher-selftest] ini=%s\n", IniPath().c_str());
    return 0;
}

static int RunLaunch(const Settings &s)
{
    const std::vector<Resolution> resolutions = EnumerateResolutions();
    ApplyEnv(s, resolutions);
    std::string err;
    const bool ok = LaunchGame(s, err);
    std::printf("[launcher] launch %s\n", ok ? "ok" : ("failed: " + err).c_str());
    return ok ? 0 : 1;
}

// ---------------------------------------------------------------------------
// Native Win32 dialog UI.
// ---------------------------------------------------------------------------
static const wchar_t *kWndClass = L"HokutoLauncherWnd";
static const int kIdResCombo = 1001;
static const int kIdModeCombo = 1002;
static const int kIdFpsEdit = 1003;
static const int kIdVSyncCheck = 1004;
static const int kIdLaunchBtn = 1005;
static const int kIdSaveBtn = 1006;
static const int kIdResLabel = 1007;
static const int kIdModeLabel = 1008;
static const int kIdFpsLabel = 1009;

struct GuiState
{
    Settings settings;
    std::vector<Resolution> resolutions;
    HWND resCombo = nullptr;
    HWND modeCombo = nullptr;
    HWND fpsEdit = nullptr;
    HWND vsyncCheck = nullptr;
    bool launched = false;
};

static void PopulateResCombo(GuiState *g)
{
    SendMessageW(g->resCombo, CB_ADDSTRING, 0, (LPARAM)L"Native / default (640x448)");
    for (size_t i = 0; i < g->resolutions.size(); ++i)
    {
        std::wstring w = ToWide(FormatResolution(g->resolutions[i]));
        SendMessageW(g->resCombo, CB_ADDSTRING, 0, (LPARAM)w.c_str());
    }
    int sel = (g->settings.resIndex >= 0 && g->settings.resIndex < static_cast<int>(g->resolutions.size()))
                  ? (g->settings.resIndex + 1)
                  : 0;
    SendMessageW(g->resCombo, CB_SETCURSEL, (WPARAM)sel, 0);
}

static void PopulateModeCombo(GuiState *g)
{
    SendMessageW(g->modeCombo, CB_ADDSTRING, 0, (LPARAM)L"windowed");
    SendMessageW(g->modeCombo, CB_ADDSTRING, 0, (LPARAM)L"borderless");
    SendMessageW(g->modeCombo, CB_ADDSTRING, 0, (LPARAM)L"exclusive");
    int sel = 0;
    if (g->settings.mode == "borderless") sel = 1;
    else if (g->settings.mode == "exclusive") sel = 2;
    SendMessageW(g->modeCombo, CB_SETCURSEL, (WPARAM)sel, 0);
}

static void ReadControls(GuiState *g)
{
    const int resSel = (int)SendMessageW(g->resCombo, CB_GETCURSEL, 0, 0);
    g->settings.resIndex = (resSel <= 0) ? -1 : (resSel - 1);
    const int modeSel = (int)SendMessageW(g->modeCombo, CB_GETCURSEL, 0, 0);
    g->settings.mode = (modeSel == 1) ? "borderless" : (modeSel == 2) ? "exclusive" : "windowed";
    wchar_t buf[32] = L"";
    GetWindowTextW(g->fpsEdit, buf, 32);
    g->settings.fpsLimit = _wtoi(buf);
    if (g->settings.fpsLimit < 1) g->settings.fpsLimit = 1;
    g->settings.vsync = (SendMessageW(g->vsyncCheck, BM_GETCHECK, 0, 0) == BST_CHECKED);
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    GuiState *g = reinterpret_cast<GuiState *>(GetWindowLongPtr(hwnd, GWLP_USERDATA));
    switch (msg)
    {
    case WM_CREATE:
    {
        CREATESTRUCT *cs = reinterpret_cast<CREATESTRUCT *>(lParam);
        g = reinterpret_cast<GuiState *>(cs->lpCreateParams);
        SetWindowLongPtr(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(g));

        HFONT font = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
        auto mk = [&](const wchar_t *text, int id, int x, int y, int w, int h, int style)
        {
            HWND c = CreateWindowExW(0, text ? L"STATIC" : L"STATIC", text, WS_CHILD | WS_VISIBLE | style,
                                     x, y, w, h, hwnd, (HMENU)(INT_PTR)id, GetModuleHandle(nullptr), nullptr);
            if (font) SendMessageW(c, WM_SETFONT, (WPARAM)font, TRUE);
            return c;
        };
        mk(L"Resolution:", kIdResLabel, 12, 16, 90, 20, SS_LEFT);
        g->resCombo = CreateWindowExW(WS_EX_CLIENTEDGE, L"COMBOBOX", L"",
                                      WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST,
                                      110, 12, 220, 300, hwnd, (HMENU)kIdResCombo, GetModuleHandle(nullptr), nullptr);
        if (font) SendMessageW(g->resCombo, WM_SETFONT, (WPARAM)font, TRUE);

        mk(L"Window Mode:", kIdModeLabel, 12, 52, 90, 20, SS_LEFT);
        g->modeCombo = CreateWindowExW(WS_EX_CLIENTEDGE, L"COMBOBOX", L"",
                                       WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST,
                                       110, 48, 160, 200, hwnd, (HMENU)kIdModeCombo, GetModuleHandle(nullptr), nullptr);
        if (font) SendMessageW(g->modeCombo, WM_SETFONT, (WPARAM)font, TRUE);

        mk(L"FPS Limit:", kIdFpsLabel, 12, 88, 90, 20, SS_LEFT);
        g->fpsEdit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
                                     WS_CHILD | WS_VISIBLE | ES_NUMBER,
                                     110, 84, 80, 24, hwnd, (HMENU)kIdFpsEdit, GetModuleHandle(nullptr), nullptr);
        if (font) SendMessageW(g->fpsEdit, WM_SETFONT, (WPARAM)font, TRUE);

        g->vsyncCheck = CreateWindowExW(0, L"BUTTON", L"VSync",
                                        WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
                                        110, 116, 120, 22, hwnd, (HMENU)kIdVSyncCheck, GetModuleHandle(nullptr), nullptr);
        if (font) SendMessageW(g->vsyncCheck, WM_SETFONT, (WPARAM)font, TRUE);

        CreateWindowExW(0, L"BUTTON", L"Launch Game", WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON,
                        110, 150, 120, 30, hwnd, (HMENU)kIdLaunchBtn, GetModuleHandle(nullptr), nullptr);
        CreateWindowExW(0, L"BUTTON", L"Save", WS_CHILD | WS_VISIBLE,
                        240, 150, 80, 30, hwnd, (HMENU)kIdSaveBtn, GetModuleHandle(nullptr), nullptr);

        PopulateResCombo(g);
        PopulateModeCombo(g);
        wchar_t fps[16];
        swprintf(fps, 16, L"%d", g->settings.fpsLimit);
        SetWindowTextW(g->fpsEdit, fps);
        SendMessageW(g->vsyncCheck, BM_SETCHECK, g->settings.vsync ? BST_CHECKED : BST_UNCHECKED, 0);
        return 0;
    }
    case WM_COMMAND:
    {
        const int id = LOWORD(wParam);
        if (id == kIdSaveBtn)
        {
            ReadControls(g);
            SaveIni(g->settings);
            return 0;
        }
        if (id == kIdLaunchBtn)
        {
            ReadControls(g);
            SaveIni(g->settings);
            const std::vector<Resolution> rr = EnumerateResolutions();
            ApplyEnv(g->settings, rr);
            std::string err;
            if (LaunchGame(g->settings, err))
            {
                g->launched = true;
                DestroyWindow(hwnd);
            }
            else
            {
                MessageBoxW(hwnd, L"Launch failed. Check runner path / ELF.", L"Hokuto Launcher", MB_OK | MB_ICONERROR);
            }
            return 0;
        }
        return 0;
    }
    case WM_DESTROY:
        PostQuitMessage(g && g->launched ? 0 : 0);
        return 0;
    }
    return DefWindowProc(hwnd, msg, wParam, lParam);
}

static int RunGui(Settings &s)
{
    INITCOMMONCONTROLSEX icc{ sizeof(icc), ICC_STANDARD_CLASSES };
    InitCommonControlsEx(&icc);

    WNDCLASSEXW wc{ sizeof(wc) };
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = GetModuleHandle(nullptr);
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.lpszClassName = kWndClass;
    RegisterClassExW(&wc);

    GuiState g;
    g.settings = s;
    g.resolutions = EnumerateResolutions();

    HWND hwnd = CreateWindowExW(0, kWndClass, L"Hokuto Launcher",
                                WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU,
                                CW_USEDEFAULT, CW_USEDEFAULT, 360, 240,
                                nullptr, nullptr, GetModuleHandle(nullptr), &g);
    if (!hwnd)
        return 1;

    // Fit client area to 360x240.
    RECT rc{ 0, 0, 360, 240 };
    AdjustWindowRectEx(&rc, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU, FALSE, 0);
    SetWindowPos(hwnd, nullptr, 0, 0, rc.right - rc.left, rc.bottom - rc.top, SWP_NOMOVE | SWP_NOZORDER);

    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);

    MSG msg;
    while (GetMessage(&msg, nullptr, 0, 0) > 0)
    {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    return (int)msg.wParam;
}

} // namespace

int main(int argc, char **argv)
{
    Settings s;
    LoadIni(s);

    for (int i = 1; i < argc; ++i)
    {
        const std::string arg = argv[i];
        if (arg == "--selftest")
            return RunSelfTest(s);
        if (arg == "--launch")
            return RunLaunch(s);
    }

    return RunGui(s);
}