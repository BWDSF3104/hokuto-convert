// Hokuto launcher (Outlook 1/2/3 common foundation).
//
// Pre-game settings UI: display resolution (dynamically enumerated), window mode,
// frame-rate limit (default = original 60), VSync (default = off), GS presentation
// scale (Outlook 2: pure-2D high resolution; guest frame buffer stays 640x448).
// Persists to launcher.ini, assembles the runner environment, and launches
// ps2EntryRunner.exe.
//
// Native Win32 dialog UI (replaces the earlier raylib+imgui version). Modern
// common-controls v6 theme, Segoe UI, grouped layout, and a status bar for
// feedback. All Win32 APIs (display enumeration, ini path, env assembly, process
// launch) live in launcher_win32.cpp; this TU builds the native dialog and runs
// the message loop.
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

// Enable the modern (Aero) common-controls v6 theme so native controls render
// with the current Windows visual style instead of the classic look.
#pragma comment(linker, "/manifestdependency:\"type='win32' " \
    "name='Microsoft.Windows.Common-Controls' version='6.0.0.0' " \
    "processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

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
        else if (key == "gs_scale") s.gsScale = std::atoi(val.c_str());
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
    out << "gs_scale=" << s.gsScale << "\n";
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
static const int kIdStatusBar = 1007;
static const int kIdScaleCombo = 1008;

// GS presentation scale choices (Outlook 2). Index i -> multiplier i+1.
// The guest frame buffer stays 640x448; the multiplier only scales the
// presented 2D image (pcsx2gs DLL UpscaleMultiplier).
static const int kScaleChoices = 4;

struct GuiState
{
    Settings settings;
    std::vector<Resolution> resolutions;
    HWND resCombo = nullptr;
    HWND modeCombo = nullptr;
    HWND fpsEdit = nullptr;
    HWND vsyncCheck = nullptr;
    HWND scaleCombo = nullptr;
    HWND statusBar = nullptr;
    HFONT font = nullptr;
    bool launched = false;
};

static void SetStatus(GuiState *g, const std::wstring &text)
{
    if (g->statusBar)
        SendMessageW(g->statusBar, SB_SETTEXTW, 0, (LPARAM)text.c_str());
}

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

static void PopulateScaleCombo(GuiState *g)
{
    SendMessageW(g->scaleCombo, CB_ADDSTRING, 0, (LPARAM)L"1x (native)");
    SendMessageW(g->scaleCombo, CB_ADDSTRING, 0, (LPARAM)L"2x");
    SendMessageW(g->scaleCombo, CB_ADDSTRING, 0, (LPARAM)L"3x");
    SendMessageW(g->scaleCombo, CB_ADDSTRING, 0, (LPARAM)L"4x");
    int sel = g->settings.gsScale - 1;
    if (sel < 0) sel = 0;
    if (sel > kScaleChoices - 1) sel = kScaleChoices - 1;
    SendMessageW(g->scaleCombo, CB_SETCURSEL, (WPARAM)sel, 0);
}

static bool ReadControls(GuiState *g, std::wstring *err)
{
    const int resSel = (int)SendMessageW(g->resCombo, CB_GETCURSEL, 0, 0);
    g->settings.resIndex = (resSel <= 0) ? -1 : (resSel - 1);
    const int modeSel = (int)SendMessageW(g->modeCombo, CB_GETCURSEL, 0, 0);
    g->settings.mode = (modeSel == 1) ? "borderless" : (modeSel == 2) ? "exclusive" : "windowed";

    wchar_t buf[32] = L"";
    GetWindowTextW(g->fpsEdit, buf, 32);
    const int fps = _wtoi(buf);
    if (fps < 1 || fps > 1000)
    {
        if (err) *err = L"FPS limit must be between 1 and 1000.";
        return false;
    }
    g->settings.fpsLimit = fps;
    g->settings.vsync = (SendMessageW(g->vsyncCheck, BM_GETCHECK, 0, 0) == BST_CHECKED);

    const int scaleSel = (int)SendMessageW(g->scaleCombo, CB_GETCURSEL, 0, 0);
    if (scaleSel < 0 || scaleSel > kScaleChoices - 1)
    {
        if (err) *err = L"GS scale must be between 1x and 4x.";
        return false;
    }
    g->settings.gsScale = scaleSel + 1;
    return true;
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

        // Segoe UI 9pt (modern Windows default UI font).
        g->font = CreateFontW(-12, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                              OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                              DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");

        HINSTANCE hInst = GetModuleHandle(nullptr);
        auto mkStatic = [&](const wchar_t *text, int x, int y, int w, int h)
        {
            HWND c = CreateWindowExW(0, L"STATIC", text, WS_CHILD | WS_VISIBLE | SS_LEFT,
                                     x, y, w, h, hwnd, nullptr, hInst, nullptr);
            if (g->font) SendMessageW(c, WM_SETFONT, (WPARAM)g->font, TRUE);
            return c;
        };

        // Group: Display.
        HWND grpDisplay = CreateWindowExW(0, L"BUTTON", L"Display",
                                          WS_CHILD | WS_VISIBLE | WS_GROUP | BS_GROUPBOX,
                                          8, 4, 328, 96, hwnd, nullptr, hInst, nullptr);
        if (g->font) SendMessageW(grpDisplay, WM_SETFONT, (WPARAM)g->font, TRUE);
        mkStatic(L"Resolution:", 20, 28, 80, 20);
        g->resCombo = CreateWindowExW(WS_EX_CLIENTEDGE, L"COMBOBOX", L"",
                                      WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST,
                                      104, 24, 216, 300, hwnd, (HMENU)(INT_PTR)kIdResCombo, hInst, nullptr);
        if (g->font) SendMessageW(g->resCombo, WM_SETFONT, (WPARAM)g->font, TRUE);
        mkStatic(L"Window mode:", 20, 60, 80, 20);
        g->modeCombo = CreateWindowExW(WS_EX_CLIENTEDGE, L"COMBOBOX", L"",
                                       WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST,
                                       104, 56, 160, 200, hwnd, (HMENU)(INT_PTR)kIdModeCombo, hInst, nullptr);
        if (g->font) SendMessageW(g->modeCombo, WM_SETFONT, (WPARAM)g->font, TRUE);

        // Group: Performance.
        HWND grpPerf = CreateWindowExW(0, L"BUTTON", L"Performance",
                                       WS_CHILD | WS_VISIBLE | BS_GROUPBOX,
                                       8, 104, 328, 104, hwnd, nullptr, hInst, nullptr);
        if (g->font) SendMessageW(grpPerf, WM_SETFONT, (WPARAM)g->font, TRUE);
        mkStatic(L"FPS limit:", 20, 128, 80, 20);
        g->fpsEdit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
                                     WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_NUMBER | ES_AUTOHSCROLL,
                                     104, 124, 72, 24, hwnd, (HMENU)(INT_PTR)kIdFpsEdit, hInst, nullptr);
        if (g->font) SendMessageW(g->fpsEdit, WM_SETFONT, (WPARAM)g->font, TRUE);
        mkStatic(L"(default = original 60)", 184, 128, 140, 20);
        g->vsyncCheck = CreateWindowExW(0, L"BUTTON", L"VSync  (default = off)",
                                        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
                                        104, 152, 200, 22, hwnd, (HMENU)(INT_PTR)kIdVSyncCheck, hInst, nullptr);
        if (g->font) SendMessageW(g->vsyncCheck, WM_SETFONT, (WPARAM)g->font, TRUE);
        mkStatic(L"Scale:", 20, 180, 80, 20);
        g->scaleCombo = CreateWindowExW(WS_EX_CLIENTEDGE, L"COMBOBOX", L"",
                                        WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST,
                                        104, 176, 120, 200, hwnd, (HMENU)(INT_PTR)kIdScaleCombo, hInst, nullptr);
        if (g->font) SendMessageW(g->scaleCombo, WM_SETFONT, (WPARAM)g->font, TRUE);
        mkStatic(L"(guest FB 640x448)", 232, 180, 104, 20);

        // Buttons.
        CreateWindowExW(0, L"BUTTON", L"Launch Game",
                        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
                        104, 212, 120, 30, hwnd, (HMENU)(INT_PTR)kIdLaunchBtn, hInst, nullptr);
        CreateWindowExW(0, L"BUTTON", L"Save",
                        WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                        232, 212, 80, 30, hwnd, (HMENU)(INT_PTR)kIdSaveBtn, hInst, nullptr);

        // Status bar.
        g->statusBar = CreateWindowExW(0, L"msctls_statusbar32", L"",
                                       WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP,
                                       0, 0, 0, 0, hwnd, (HMENU)(INT_PTR)kIdStatusBar, hInst, nullptr);
        if (g->font) SendMessageW(g->statusBar, WM_SETFONT, (WPARAM)g->font, TRUE);

        PopulateResCombo(g);
        PopulateModeCombo(g);
        PopulateScaleCombo(g);
        wchar_t fps[16];
        swprintf(fps, 16, L"%d", g->settings.fpsLimit);
        SetWindowTextW(g->fpsEdit, fps);
        SendMessageW(g->vsyncCheck, BM_SETCHECK, g->settings.vsync ? BST_CHECKED : BST_UNCHECKED, 0);
        SetStatus(g, L"Ready.");
        return 0;
    }
    case WM_COMMAND:
    {
        const int id = LOWORD(wParam);
        if (id == kIdScaleCombo && HIWORD(wParam) == CBN_SELCHANGE)
        {
            // Feedback for the presentation-scale invariant (Outlook 2).
            const int sel = (int)SendMessageW(g->scaleCombo, CB_GETCURSEL, 0, 0);
            if (sel >= 0)
            {
                wchar_t txt[96];
                swprintf(txt, 96, L"Presentation scale: %dx (guest frame buffer stays 640x448)", sel + 1);
                SetStatus(g, txt);
            }
            return 0;
        }
        if (id == kIdSaveBtn)
        {
            std::wstring err;
            if (ReadControls(g, &err))
            {
                SaveIni(g->settings);
                SetStatus(g, L"Settings saved.");
            }
            else
            {
                SetStatus(g, err.c_str());
            }
            return 0;
        }
        if (id == kIdLaunchBtn)
        {
            std::wstring err;
            if (!ReadControls(g, &err))
            {
                SetStatus(g, err.c_str());
                return 0;
            }
            SaveIni(g->settings);
            const std::vector<Resolution> rr = EnumerateResolutions();
            ApplyEnv(g->settings, rr);
            std::string lerr;
            if (LaunchGame(g->settings, lerr))
            {
                g->launched = true;
                DestroyWindow(hwnd);
            }
            else
            {
                SetStatus(g, L"Launch failed - check runner path / ELF.");
                MessageBoxW(hwnd, L"Launch failed. Check runner path / ELF.",
                            L"Hokuto Launcher", MB_OK | MB_ICONERROR);
            }
            return 0;
        }
        return 0;
    }
    case WM_SIZE:
        if (g && g->statusBar)
            SendMessageW(g->statusBar, WM_SIZE, 0, 0);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProc(hwnd, msg, wParam, lParam);
}

static int RunGui(Settings &s)
{
    INITCOMMONCONTROLSEX icc{ sizeof(icc), ICC_STANDARD_CLASSES | ICC_BAR_CLASSES };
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

    const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    HWND hwnd = CreateWindowExW(0, kWndClass, L"Hokuto Launcher", style,
                                CW_USEDEFAULT, CW_USEDEFAULT, 360, 300,
                                nullptr, nullptr, GetModuleHandle(nullptr), &g);
    if (!hwnd)
        return 1;

    // Fit the client area so all controls are visible (buttons end at y=242;
    // the status bar occupies the bottom ~22px of the client area).
    RECT rc{ 0, 0, 352, 268 };
    AdjustWindowRectEx(&rc, style, FALSE, 0);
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