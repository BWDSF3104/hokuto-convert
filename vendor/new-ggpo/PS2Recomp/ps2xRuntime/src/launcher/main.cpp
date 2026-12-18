// Hokuto launcher (Outlook 1/2/3 common foundation).
//
// Pre-game settings UI: display resolution (dynamically enumerated), window mode,
// frame-rate limit (default = original 60), VSync (default = off), GS presentation
// scale (Outlook 2: pure-2D high resolution; guest frame buffer stays 640x448),
// controller mapping (Outlook 3: PS2 button <- host gamepad input; modal native
// dialog editing runner_config/controller_map.ini). Persists to launcher.ini,
// assembles the runner environment, and launches ps2EntryRunner.exe.
//
// Native Win32 dialog UI (replaces the earlier raylib+imgui version). Modern
// common-controls v6 theme, Segoe UI, grouped layout, and a status bar for
// feedback. All Win32 APIs (display enumeration, ini path, env assembly, process
// launch) live in launcher_win32.cpp; this TU builds the native dialog and runs
// the message loop.
//
// CLI modes (for automated verification without GUI interaction):
//   --selftest         : enumerate resolutions + print the assembled env, then exit.
//   --launch           : load launcher.ini, launch the game, then exit.
//   --capture-selftest : poll a controller for ~20s and print each input detected
//                        as a host token (verifies press-to-assign capture).
// (no args)            : interactive native dialog.
//
// English-only source comments (MSVC C4819 codepage avoidance / portability).

#include "launcher_win32.h"
#include "launcher_pad_capture.h"
#include "runtime/ps2_controller_map.h"

#include <windows.h>
#include <commctrl.h>

#include <cstdio>
#include <cstdlib>
#include <filesystem>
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
        else if (key == "controller_map") s.controllerMap = val;
        else if (key == "controller_vid_pid") s.controllerVidPid = val;
        else if (key == "ggpo_mode") s.ggpoMode = val;
        else if (key == "ggpo_frame_delay") s.ggpoFrameDelay = std::atoi(val.c_str());
        else if (key == "ggpo_port") s.ggpoPort = std::atoi(val.c_str());
        else if (key == "ggpo_target_frames") s.ggpoTargetFrames = std::atoi(val.c_str());
        else if (key == "diag_stall_dump") s.diagStallDump = (val == "1" || val == "true");
        else if (key == "diag_pad_read") s.diagPadRead = (val == "1" || val == "true");
        else if (key == "diag_state_hash") s.diagStateHash = (val == "1" || val == "true");
        else if (key == "diag_sema") s.diagSema = (val == "1" || val == "true");
        else if (key == "diag_callback_stack") s.diagCallbackStack = (val == "1" || val == "true");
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
    out << "controller_map=" << s.controllerMap << "\n";
    out << "controller_vid_pid=" << s.controllerVidPid << "\n";
    out << "ggpo_mode=" << s.ggpoMode << "\n";
    out << "ggpo_frame_delay=" << s.ggpoFrameDelay << "\n";
    out << "ggpo_port=" << s.ggpoPort << "\n";
    out << "ggpo_target_frames=" << s.ggpoTargetFrames << "\n";
    out << "diag_stall_dump=" << (s.diagStallDump ? 1 : 0) << "\n";
    out << "diag_pad_read=" << (s.diagPadRead ? 1 : 0) << "\n";
    out << "diag_state_hash=" << (s.diagStateHash ? 1 : 0) << "\n";
    out << "diag_sema=" << (s.diagSema ? 1 : 0) << "\n";
    out << "diag_callback_stack=" << (s.diagCallbackStack ? 1 : 0) << "\n";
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

    // Controller device enumeration (Backlog 3): show what the UI would list and
    // confirm the runner-facing VID:PID form. PrintEnv below shows whether
    // PS2X_PAD_CONTROLLER_VID_PID is set from the persisted setting.
    const std::vector<ControllerDevice> controllers = EnumerateControllers();
    std::printf("[launcher-selftest] enumerated %zu controllers:\n", controllers.size());
    for (size_t i = 0; i < controllers.size(); ++i)
    {
        std::string name;
        const std::wstring &w = controllers[i].name;
        if (!w.empty())
        {
            const int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()),
                                              nullptr, 0, nullptr, nullptr);
            if (n > 0)
            {
                name.resize(static_cast<size_t>(n), '\0');
                WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()),
                                    &name[0], n, nullptr, nullptr);
            }
        }
        std::printf("[launcher-selftest]   [%zu] %s [%s]\n",
                    i, name.c_str(), controllers[i].vidPid.c_str());
    }

    ApplyEnv(s, resolutions);
    PrintEnv();
    std::printf("[launcher-selftest] ini=%s\n", IniPath().c_str());

    // Controller map (Outlook 3): show what the runner will load through
    // PS2X_CONTROLLER_MAP (same module the runner uses, so this exercises the
    // real parse/default path).
    std::string mapStatus;
    const hokuto_input::ControllerMap map =
        hokuto_input::LoadControllerMap(s.controllerMap, mapStatus);
    std::printf("[launcher-selftest] controller-map: %s\n", mapStatus.c_str());
    for (int i = 0; i < hokuto_input::kPs2ButtonCount; ++i)
    {
        std::printf("[launcher-selftest]   %-8s = %s\n",
                    hokuto_input::kPs2Buttons[i].name,
                    hokuto_input::FormatBindings(map, i).c_str());
    }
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

// Press-to-assign capture self-test (2026-12-08): verify the SDL capture path
// end to end without opening the GUI. Runs the launcher message loop for a short
// window (so WM_INPUT reaches SDL's internal message window) and prints each
// distinct controller input detected as a host token. Press buttons / deflect
// sticks while it runs. Exit 0 when capture is available, 1 when it is not
// (launcher built without the HID pad backend) so automation can tell the
// difference.
static int RunCaptureSelfTest(const Settings &s)
{
    const bool initOk = hokuto_launcher::PadCaptureInit();
    std::printf("[capture-selftest] init=%d controllers=%d vidpid=%s\n",
                initOk ? 1 : 0,
                hokuto_launcher::PadCaptureControllerCount(),
                s.controllerVidPid.empty() ? "(auto)" : s.controllerVidPid.c_str());
    if (!initOk)
    {
        std::printf("[capture-selftest] SDL game controller init failed; capture unavailable.\n");
        return 1;
    }
    if (hokuto_launcher::PadCaptureControllerCount() == 0)
        std::printf("[capture-selftest] WARNING: no game controller detected.\n");
    std::printf("[capture-selftest] polling ~20s; press controller buttons / deflect sticks...\n");

    const DWORD start = GetTickCount();
    std::string lastToken;
    bool running = true;
    while (running && (GetTickCount() - start) < 20000u)
    {
        MSG msg;
        while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE))
        {
            if (msg.message == WM_QUIT)
            {
                running = false;
                break;
            }
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
        std::string token;
        if (hokuto_launcher::PadCapturePoll(s.controllerVidPid, token))
        {
            if (token != lastToken)
            {
                std::printf("[capture-selftest] t=%lums token=%s\n",
                            static_cast<unsigned long>(GetTickCount() - start), token.c_str());
                lastToken = token;
            }
        }
        else
        {
            lastToken.clear(); // allow the same input to re-report on the next press
        }
        Sleep(16);
    }
    hokuto_launcher::PadCaptureShutdown();
    std::printf("[capture-selftest] done.\n");
    return 0;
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
static const int kIdControllerBtn = 1009;
// Controller device selection (Backlog 3): combo lists the attached game
// controllers; refresh re-enumerates them.
static const int kIdControllerCombo = 1010;
static const int kIdControllerRefresh = 1011;
// Diagnostics (2026-12-07): observation-only diagnostic toggles (Diagnostics
// group). Each maps to a runner env var via ApplyEnv; log/dump capture is wired
// in LaunchGame (per-launch timestamped runner.log + dump dir).
static const int kIdDiagStallDump = 1012;
static const int kIdDiagPadRead = 1013;
static const int kIdDiagStateHash = 1014;
static const int kIdDiagSema = 1015;
static const int kIdDiagCallbackStack = 1016;
// GGPO mode + session settings (Phase 09, design §12/§13.6, 2026-12-09):
// mode combo (local / synctest / session) + frame-delay / port / target-frames
// edits. ApplyEnv maps them to PS2X_GGPO_MODE / _FRAME_DELAY / _PORT /
// _TARGET_FRAMES (+ the deterministic-scheduler precondition vars).
static const int kIdGgpoModeCombo = 1017;
static const int kIdGgpoFrameDelayEdit = 1018;
static const int kIdGgpoPortEdit = 1019;
static const int kIdGgpoTargetFramesEdit = 1020;

// Controller mapping dialog (Outlook 3): modal-style owned popup window with
// one combo per PS2 button (2 columns x 8 rows). Combos carry the host-token
// index in their item data (0 = unbound, otherwise tokenIndex + 1).
static const wchar_t *kMapWndClass = L"HokutoControllerMapWnd";
static const int kIdMapComboBase = 1100;
static const int kIdMapResetBtn = 1120;
static const int kIdMapSaveBtn = 1121;
static const int kIdMapCloseBtn = 1122;
// Press-to-assign (2026-12-08): one "Set" button per PS2 button row. Clicking
// it arms capture for that row; the next controller input pressed is assigned.
static const int kIdMapSetBtnBase = 1130;
// WM_TIMER id used to poll the controller while a row is armed for capture.
static const UINT_PTR kCaptureTimerId = 1;

// GS presentation scale choices (Outlook 2). Index i -> multiplier i+1.
// The guest frame buffer stays 640x448; the multiplier only scales the
// presented 2D image (pcsx2gs DLL UpscaleMultiplier).
static const int kScaleChoices = 4;

struct GuiState
{
    Settings settings;
    std::vector<Resolution> resolutions;
    // Controller device selection (Backlog 3): enumerated game controllers and
    // the combo / refresh controls that drive the choice.
    std::vector<ControllerDevice> controllers;
    HWND controllerCombo = nullptr;
    HWND controllerRefreshBtn = nullptr;
    HWND resCombo = nullptr;
    HWND modeCombo = nullptr;
    HWND fpsEdit = nullptr;
    HWND vsyncCheck = nullptr;
    // Diagnostics (2026-12-07): the five observation-only diagnostic toggles.
    HWND diagStallDump = nullptr;
    HWND diagPadRead = nullptr;
    HWND diagStateHash = nullptr;
    HWND diagSema = nullptr;
    HWND diagCallbackStack = nullptr;
    HWND scaleCombo = nullptr;
    // GGPO mode + session settings (Phase 09, 2026-12-09).
    HWND ggpoModeCombo = nullptr;
    HWND ggpoFrameDelayEdit = nullptr;
    HWND ggpoPortEdit = nullptr;
    HWND ggpoTargetFramesEdit = nullptr;
    HWND statusBar = nullptr;
    HFONT font = nullptr;
    bool launched = false;

    // Controller mapping dialog state (Outlook 3).
    HWND mapWnd = nullptr;
    HWND mapCombos[hokuto_input::kPs2ButtonCount] = {};
    HWND mapSetBtns[hokuto_input::kPs2ButtonCount] = {};
    HWND mapStatus = nullptr;
    hokuto_input::ControllerMap map;
    // Press-to-assign: index of the PS2 button row currently armed for capture,
    // or -1 when idle. While >= 0 a WM_TIMER polls the controller and assigns the
    // first input detected (see StartMapCapture / StopMapCapture / WM_TIMER).
    int captureButton = -1;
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

// GGPO mode combo (Phase 09, design §12/§13.6). Item index maps to
// settings.ggpoMode: 0 = "local" (normal realtime play, GGPO env unset),
// 1 = "synctest" (headless determinism/rollback verification), 2 = "session"
// (online rollback session, headless until the presentation layer lands).
static void PopulateGgpoModeCombo(GuiState *g)
{
    SendMessageW(g->ggpoModeCombo, CB_ADDSTRING, 0, (LPARAM)L"Local play (normal)");
    SendMessageW(g->ggpoModeCombo, CB_ADDSTRING, 0, (LPARAM)L"GGPO synctest (verify)");
    SendMessageW(g->ggpoModeCombo, CB_ADDSTRING, 0, (LPARAM)L"GGPO session (online)");
    int sel = 0;
    if (g->settings.ggpoMode == "synctest") sel = 1;
    else if (g->settings.ggpoMode == "session") sel = 2;
    SendMessageW(g->ggpoModeCombo, CB_SETCURSEL, (WPARAM)sel, 0);
}

// Controller device selection (Backlog 3). Item 0 is "Auto" (no env var; the
// runner uses its default first-found behavior). Item i+1 maps to
// g->controllers[i]; its item data carries the controller index. The saved
// settings.controllerVidPid is re-selected when still attached.
static void PopulateControllerCombo(GuiState *g)
{
    if (!g->controllerCombo)
        return;
    SendMessageW(g->controllerCombo, CB_RESETCONTENT, 0, 0);
    SendMessageW(g->controllerCombo, CB_ADDSTRING, 0, (LPARAM)L"Auto (first controller found)");
    SendMessageW(g->controllerCombo, CB_SETITEMDATA, 0, (LPARAM)-1);
    for (size_t i = 0; i < g->controllers.size(); ++i)
    {
        const std::wstring label = g->controllers[i].name + L"  [" + ToWide(g->controllers[i].vidPid) + L"]";
        SendMessageW(g->controllerCombo, CB_ADDSTRING, 0, (LPARAM)label.c_str());
        SendMessageW(g->controllerCombo, CB_SETITEMDATA, (WPARAM)(i + 1), (LPARAM)(long)i);
    }
    int sel = 0;
    if (!g->settings.controllerVidPid.empty())
    {
        for (size_t i = 0; i < g->controllers.size(); ++i)
        {
            if (g->controllers[i].vidPid == g->settings.controllerVidPid)
            {
                sel = static_cast<int>(i) + 1;
                break;
            }
        }
    }
    SendMessageW(g->controllerCombo, CB_SETCURSEL, (WPARAM)sel, 0);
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

    // Controller device selection (Backlog 3): item 0 = Auto (empty VID:PID),
    // item i+1 = controllers[i]. The VID:PID is what ApplyEnv hands to the
    // runner as PS2X_PAD_CONTROLLER_VID_PID.
    if (g->controllerCombo)
    {
        const int ctrlSel = (int)SendMessageW(g->controllerCombo, CB_GETCURSEL, 0, 0);
        g->settings.controllerVidPid.clear();
        if (ctrlSel > 0)
        {
            const INT_PTR data = (INT_PTR)SendMessageW(g->controllerCombo, CB_GETITEMDATA, (WPARAM)ctrlSel, 0);
            if (data >= 0 && data < static_cast<INT_PTR>(g->controllers.size()))
                g->settings.controllerVidPid = g->controllers[data].vidPid;
        }
    }

    // Diagnostics (2026-12-07): read the five toggles into settings.
    if (g->diagStallDump)
        g->settings.diagStallDump = (SendMessageW(g->diagStallDump, BM_GETCHECK, 0, 0) == BST_CHECKED);
    if (g->diagPadRead)
        g->settings.diagPadRead = (SendMessageW(g->diagPadRead, BM_GETCHECK, 0, 0) == BST_CHECKED);
    if (g->diagStateHash)
        g->settings.diagStateHash = (SendMessageW(g->diagStateHash, BM_GETCHECK, 0, 0) == BST_CHECKED);
    if (g->diagSema)
        g->settings.diagSema = (SendMessageW(g->diagSema, BM_GETCHECK, 0, 0) == BST_CHECKED);
    if (g->diagCallbackStack)
        g->settings.diagCallbackStack = (SendMessageW(g->diagCallbackStack, BM_GETCHECK, 0, 0) == BST_CHECKED);

    // GGPO mode + session settings (Phase 09, 2026-12-09): mode combo maps to
    // local/synctest/session; numeric edits validated (frame delay 0-16, port
    // 1-65535, target frames 1-1000000). Reuses the buf above (overwritten).
    if (g->ggpoModeCombo)
    {
        const int ggpoSel = (int)SendMessageW(g->ggpoModeCombo, CB_GETCURSEL, 0, 0);
        g->settings.ggpoMode = (ggpoSel == 1) ? "synctest" : (ggpoSel == 2) ? "session" : "local";
        GetWindowTextW(g->ggpoFrameDelayEdit, buf, 32);
        const int delay = _wtoi(buf);
        if (delay < 0 || delay > 16)
        {
            if (err) *err = L"GGPO frame delay must be between 0 and 16.";
            return false;
        }
        g->settings.ggpoFrameDelay = delay;
        GetWindowTextW(g->ggpoPortEdit, buf, 32);
        const int port = _wtoi(buf);
        if (port < 1 || port > 65535)
        {
            if (err) *err = L"GGPO port must be between 1 and 65535.";
            return false;
        }
        g->settings.ggpoPort = port;
        GetWindowTextW(g->ggpoTargetFramesEdit, buf, 32);
        const int frames = _wtoi(buf);
        if (frames < 1 || frames > 1000000)
        {
            if (err) *err = L"GGPO target frames must be between 1 and 1000000.";
            return false;
        }
        g->settings.ggpoTargetFrames = frames;
    }
    return true;
}

// ---------------------------------------------------------------------------
// Controller mapping dialog (Outlook 3). Native Win32 popup owned by the main
// window; the parent is disabled while it is open (modal-style). Edits the
// shared controller map (runner_config/controller_map.ini by default) that the
// runner loads through PS2X_CONTROLLER_MAP. The UI edits one host input per
// PS2 button (the config format also accepts comma-separated OR lists for
// hand editing; saving from the dialog collapses a button to a single token).
// ---------------------------------------------------------------------------
static void SetMapStatus(GuiState *g, const std::wstring &text)
{
    if (g->mapStatus)
        SendMessageW(g->mapStatus, WM_SETTEXT, 0, (LPARAM)text.c_str());
}

static void PopulateMapCombo(GuiState *g, int buttonIndex)
{
    HWND combo = g->mapCombos[buttonIndex];
    if (!combo)
        return;
    SendMessageW(combo, CB_RESETCONTENT, 0, 0);
    SendMessageW(combo, CB_ADDSTRING, 0, (LPARAM)L"- unbound -");
    SendMessageW(combo, CB_SETITEMDATA, 0, 0);
    for (int t = 0; t < hokuto_input::kHostInputCount; ++t)
    {
        const std::wstring w = ToWide(hokuto_input::kHostInputs[t].label);
        SendMessageW(combo, CB_ADDSTRING, 0, (LPARAM)w.c_str());
        SendMessageW(combo, CB_SETITEMDATA, (WPARAM)(t + 1), (LPARAM)(t + 1));
    }
    int sel = 0;
    const std::vector<std::string> &binds = g->map.bindings[buttonIndex];
    if (!binds.empty())
    {
        const int tokenIndex = hokuto_input::HostInputIndexByToken(binds[0]);
        if (tokenIndex >= 0)
            sel = tokenIndex + 1;
    }
    SendMessageW(combo, CB_SETCURSEL, (WPARAM)sel, 0);
}

static void RepopulateAllMapCombos(GuiState *g)
{
    for (int i = 0; i < hokuto_input::kPs2ButtonCount; ++i)
        PopulateMapCombo(g, i);
}

// Absolute path the dialog saves to (same resolution as ApplyEnv).
static std::string ResolveMapSavePath(const Settings &s)
{
    const std::string &configured = s.controllerMap.empty()
                                        ? hokuto_input::DefaultConfigPath()
                                        : s.controllerMap;
    std::error_code ec;
    const std::filesystem::path absPath =
        std::filesystem::absolute(std::filesystem::path(configured), ec);
    return ec ? configured : absPath.lexically_normal().string();
}

static bool ReadMapControls(GuiState *g, hokuto_input::ControllerMap &out, std::wstring *err)
{
    out = g->map;
    out.source = "dialog";
    for (int i = 0; i < hokuto_input::kPs2ButtonCount; ++i)
    {
        const HWND combo = g->mapCombos[i];
        if (!combo)
        {
            if (err) *err = L"Controller dialog is not fully initialized.";
            return false;
        }
        const int sel = (int)SendMessageW(combo, CB_GETCURSEL, 0, 0);
        out.bindings[i].clear();
        if (sel <= 0)
            continue; // "- unbound -" (or nothing selected)
        const INT_PTR data = (INT_PTR)SendMessageW(combo, CB_GETITEMDATA, (WPARAM)sel, 0);
        if (data <= 0 || data > hokuto_input::kHostInputCount)
        {
            if (err) *err = L"Invalid host input selection.";
            return false;
        }
        out.bindings[i].emplace_back(hokuto_input::kHostInputs[data - 1].token);
    }
    return true;
}

// ---------------------------------------------------------------------------
// Press-to-assign capture (2026-12-08). Arming a row starts a WM_TIMER that
// polls the controller (launcher_pad_capture); the first input detected is
// written into the in-memory map and reflected in that row's combo. The user
// still presses Save to persist, matching the dropdown flow. Esc / re-click
// cancels. Switching rows moves the capture without leaking the old timer.
// ---------------------------------------------------------------------------
static void StopMapCapture(GuiState *g)
{
    if (g->captureButton >= 0 && g->mapSetBtns[g->captureButton])
        SetWindowTextW(g->mapSetBtns[g->captureButton], L"Set");
    if (g->mapWnd)
        KillTimer(g->mapWnd, kCaptureTimerId);
    g->captureButton = -1;
}

static void StartMapCapture(GuiState *g, int buttonIndex)
{
    if (buttonIndex < 0 || buttonIndex >= hokuto_input::kPs2ButtonCount)
        return;
    // Moving capture to another row: disarm the previous one first.
    if (g->captureButton >= 0 && g->captureButton != buttonIndex)
    {
        if (g->mapSetBtns[g->captureButton])
            SetWindowTextW(g->mapSetBtns[g->captureButton], L"Set");
        if (g->mapWnd)
            KillTimer(g->mapWnd, kCaptureTimerId);
    }

    g->captureButton = buttonIndex;
    if (g->mapSetBtns[buttonIndex])
        SetWindowTextW(g->mapSetBtns[buttonIndex], L"…");
    if (g->mapWnd)
        SetTimer(g->mapWnd, kCaptureTimerId, 60, nullptr);

    const std::wstring label = ToWide(hokuto_input::kPs2Buttons[buttonIndex].label);
    if (hokuto_launcher::PadCaptureControllerCount() == 0)
        SetMapStatus(g, label + L": no controller detected - connect one, then press an input…");
    else
        SetMapStatus(g, label + L": press a controller input to assign…  (Esc to cancel)");
}

static LRESULT CALLBACK MapWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    GuiState *g = reinterpret_cast<GuiState *>(GetWindowLongPtr(hwnd, GWLP_USERDATA));
    switch (msg)
    {
    case WM_CREATE:
    {
        CREATESTRUCT *cs = reinterpret_cast<CREATESTRUCT *>(lParam);
        g = reinterpret_cast<GuiState *>(cs->lpCreateParams);
        SetWindowLongPtr(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(g));
        g->mapWnd = hwnd;

        HINSTANCE hInst = GetModuleHandle(nullptr);
        auto mkStatic = [&](const wchar_t *text, int x, int y, int w, int h)
        {
            HWND c = CreateWindowExW(0, L"STATIC", text, WS_CHILD | WS_VISIBLE | SS_LEFT,
                                     x, y, w, h, hwnd, nullptr, hInst, nullptr);
            if (g->font) SendMessageW(c, WM_SETFONT, (WPARAM)g->font, TRUE);
            return c;
        };
        auto mkButton = [&](const wchar_t *text, int x, int y, int w, int h, int id, DWORD extraStyle)
        {
            HWND c = CreateWindowExW(0, L"BUTTON", text,
                                     WS_CHILD | WS_VISIBLE | WS_TABSTOP | extraStyle,
                                     x, y, w, h, hwnd, (HMENU)(INT_PTR)id, hInst, nullptr);
            if (g->font) SendMessageW(c, WM_SETFONT, (WPARAM)g->font, TRUE);
            return c;
        };

        mkStatic(L"PS2 button  <-  gamepad input    (\"Set\" = press a controller input to assign)",
                 12, 10, 480, 18);
        mkStatic(L"Save persists to the config file; the runner applies it on next launch.",
                 12, 30, 480, 18);

        // 16 rows: two columns of eight. Button i -> column i/8, row i%8.
        // Each row: label + dropdown (selection) + "Set" button (press-to-assign).
        for (int i = 0; i < hokuto_input::kPs2ButtonCount; ++i)
        {
            const int column = i / 8;
            const int row = i % 8;
            const int labelX = (column == 0) ? 12 : 256;
            const int comboX = (column == 0) ? 78 : 322;
            const int setX = (column == 0) ? 198 : 442;
            const int y = 56 + row * 26;

            const std::wstring label = ToWide(hokuto_input::kPs2Buttons[i].label);
            mkStatic(label.c_str(), labelX, y, 64, 20);

            g->mapCombos[i] = CreateWindowExW(WS_EX_CLIENTEDGE, L"COMBOBOX", L"",
                                              WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST,
                                              comboX, y - 2, 116, 300, hwnd,
                                              (HMENU)(INT_PTR)(kIdMapComboBase + i), hInst, nullptr);
            if (g->font) SendMessageW(g->mapCombos[i], WM_SETFONT, (WPARAM)g->font, TRUE);

            g->mapSetBtns[i] = mkButton(L"Set", setX, y - 2, 46, 24, kIdMapSetBtnBase + i, 0);
        }
        RepopulateAllMapCombos(g);

        mkButton(L"Reset Defaults", 12, 270, 130, 26, kIdMapResetBtn, 0);
        mkButton(L"Save", 150, 270, 90, 26, kIdMapSaveBtn, BS_DEFPUSHBUTTON);
        mkButton(L"Close", 408, 270, 80, 26, kIdMapCloseBtn, 0);

        g->mapStatus = CreateWindowExW(0, L"STATIC", L"",
                                       WS_CHILD | WS_VISIBLE | SS_LEFT,
                                       12, 304, 480, 18, hwnd, nullptr, hInst, nullptr);
        if (g->font) SendMessageW(g->mapStatus, WM_SETFONT, (WPARAM)g->font, TRUE);

        // Press-to-assign capture: bring up SDL game controller polling. No-op
        // stub when the launcher was built without the HID pad backend.
        hokuto_launcher::PadCaptureInit();

        SetMapStatus(g, ToWide("Loaded: " + g->map.source));
        return 0;
    }
    case WM_COMMAND:
    {
        const int id = LOWORD(wParam);
        if (id >= kIdMapComboBase && id < kIdMapComboBase + hokuto_input::kPs2ButtonCount &&
            HIWORD(wParam) == CBN_SELCHANGE)
        {
            const int i = id - kIdMapComboBase;
            const int sel = (int)SendMessageW(g->mapCombos[i], CB_GETCURSEL, 0, 0);
            std::wstring text = ToWide(hokuto_input::kPs2Buttons[i].label) + L" <- ";
            if (sel > 0 && sel <= hokuto_input::kHostInputCount)
                text += ToWide(hokuto_input::kHostInputs[sel - 1].label);
            else
                text += L"unbound";
            text += L"  (Save to persist)";
            SetMapStatus(g, text);
            return 0;
        }
        if (id >= kIdMapSetBtnBase && id < kIdMapSetBtnBase + hokuto_input::kPs2ButtonCount)
        {
            // Press-to-assign: click arms capture for this row (or disarms it if
            // already armed). The WM_TIMER handler assigns the next input.
            const int i = id - kIdMapSetBtnBase;
            if (g->captureButton == i)
                StopMapCapture(g);
            else
                StartMapCapture(g, i);
            return 0;
        }
        if (id == kIdMapResetBtn)
        {
            g->map = hokuto_input::DefaultControllerMap();
            RepopulateAllMapCombos(g);
            SetMapStatus(g, L"Defaults loaded - press Save to persist.");
            return 0;
        }
        if (id == kIdMapSaveBtn)
        {
            hokuto_input::ControllerMap out;
            std::wstring err;
            if (!ReadMapControls(g, out, &err))
            {
                SetMapStatus(g, err.empty() ? L"Save failed." : err);
                return 0;
            }
            const std::string path = ResolveMapSavePath(g->settings);
            std::string saveErr;
            if (hokuto_input::SaveControllerMapFile(out, path, saveErr))
            {
                g->map = out;
                SetMapStatus(g, ToWide("Saved: " + path));
            }
            else
            {
                SetMapStatus(g, ToWide("Save failed: " + saveErr));
            }
            return 0;
        }
        if (id == kIdMapCloseBtn)
        {
            DestroyWindow(hwnd);
            return 0;
        }
        return 0;
    }
    case WM_TIMER:
    {
        // Press-to-assign poll: while a row is armed, assign the first controller
        // input detected and disarm. The launcher message loop dispatches WM_INPUT
        // to SDL's internal message window, so controller state is current here.
        if (wParam == kCaptureTimerId && g && g->captureButton >= 0)
        {
            std::string token;
            if (hokuto_launcher::PadCapturePoll(g->settings.controllerVidPid, token))
            {
                const int i = g->captureButton;
                g->map.bindings[i].clear();
                g->map.bindings[i].push_back(token);
                PopulateMapCombo(g, i); // reflect the new binding in the dropdown
                StopMapCapture(g);

                std::wstring tokenLabel = L"?";
                for (int t = 0; t < hokuto_input::kHostInputCount; ++t)
                {
                    if (token == hokuto_input::kHostInputs[t].token)
                    {
                        tokenLabel = ToWide(hokuto_input::kHostInputs[t].label);
                        break;
                    }
                }
                SetMapStatus(g, ToWide(hokuto_input::kPs2Buttons[i].label) + L" <- " + tokenLabel +
                                    L"  (Save to persist)");
            }
        }
        return 0;
    }
    case WM_KEYDOWN:
    {
        if (wParam == VK_ESCAPE && g && g->captureButton >= 0)
        {
            StopMapCapture(g);
            SetMapStatus(g, L"Capture cancelled.");
            return 0;
        }
        return 0;
    }
    case WM_DESTROY:
        if (g)
        {
            StopMapCapture(g); // stop the capture timer + restore Set button labels
            hokuto_launcher::PadCaptureShutdown();
            g->mapWnd = nullptr;
            g->mapStatus = nullptr;
            for (int i = 0; i < hokuto_input::kPs2ButtonCount; ++i)
            {
                g->mapCombos[i] = nullptr;
                g->mapSetBtns[i] = nullptr;
            }
            HWND owner = GetWindow(hwnd, GW_OWNER);
            if (owner)
                EnableWindow(owner, TRUE);
        }
        return 0;
    }
    return DefWindowProc(hwnd, msg, wParam, lParam);
}

static void OpenControllerDialog(GuiState *g, HWND mainWnd)
{
    if (g->mapWnd && IsWindow(g->mapWnd))
    {
        SetForegroundWindow(g->mapWnd);
        return;
    }
    std::string status;
    g->map = hokuto_input::LoadControllerMap(g->settings.controllerMap, status);

    HINSTANCE hInst = GetModuleHandle(nullptr);
    const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU;
    HWND hwnd = CreateWindowExW(0, kMapWndClass, L"Controller Mapping", style,
                                CW_USEDEFAULT, CW_USEDEFAULT, 516, 367,
                                mainWnd, nullptr, hInst, g);
    if (!hwnd)
        return;
    // Fit the client area (controls end at x=488 / y=322; caption adds the rest).
    RECT rc{0, 0, 500, 328};
    AdjustWindowRectEx(&rc, style, FALSE, 0);
    SetWindowPos(hwnd, nullptr, 0, 0, rc.right - rc.left, rc.bottom - rc.top,
                 SWP_NOMOVE | SWP_NOZORDER);
    EnableWindow(mainWnd, FALSE);
    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);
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

        // Group: Controller (Backlog 3) - device selection handed to the runner
        // as PS2X_PAD_CONTROLLER_VID_PID. "Auto" leaves it unset (runner default).
        HWND grpController = CreateWindowExW(0, L"BUTTON", L"Controller",
                                             WS_CHILD | WS_VISIBLE | BS_GROUPBOX,
                                             8, 212, 328, 76, hwnd, nullptr, hInst, nullptr);
        if (g->font) SendMessageW(grpController, WM_SETFONT, (WPARAM)g->font, TRUE);
        mkStatic(L"Device:", 20, 238, 52, 20);
        g->controllerCombo = CreateWindowExW(WS_EX_CLIENTEDGE, L"COMBOBOX", L"",
                                             WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST,
                                             76, 234, 190, 300, hwnd,
                                             (HMENU)(INT_PTR)kIdControllerCombo, hInst, nullptr);
        if (g->font) SendMessageW(g->controllerCombo, WM_SETFONT, (WPARAM)g->font, TRUE);
        g->controllerRefreshBtn = CreateWindowExW(0, L"BUTTON", L"Refresh",
                                                  WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                                                  270, 234, 58, 24, hwnd,
                                                  (HMENU)(INT_PTR)kIdControllerRefresh, hInst, nullptr);
        if (g->font) SendMessageW(g->controllerRefreshBtn, WM_SETFONT, (WPARAM)g->font, TRUE);
        mkStatic(L"Choose which controller the runner reads.", 20, 262, 308, 18);

        // Group: GGPO / Online (Phase 09, design §12/§13.6, 2026-12-09). Mode
        // switch (local play vs GGPO synctest/session) + session settings.
        // GGPO modes launch the runner's headless fixed-step rollback loop; the
        // presentation layer is a later stage (§13.1), so GGPO launches verify
        // simulation/rollback only (logs land in scratch/runs/launcher_<stamp>/).
        HWND grpGgpo = CreateWindowExW(0, L"BUTTON", L"GGPO / Online",
                                       WS_CHILD | WS_VISIBLE | WS_GROUP | BS_GROUPBOX,
                                       8, 292, 328, 104, hwnd, nullptr, hInst, nullptr);
        if (g->font) SendMessageW(grpGgpo, WM_SETFONT, (WPARAM)g->font, TRUE);
        mkStatic(L"Mode:", 20, 316, 60, 20);
        g->ggpoModeCombo = CreateWindowExW(WS_EX_CLIENTEDGE, L"COMBOBOX", L"",
                                           WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST,
                                           104, 312, 216, 300, hwnd,
                                           (HMENU)(INT_PTR)kIdGgpoModeCombo, hInst, nullptr);
        if (g->font) SendMessageW(g->ggpoModeCombo, WM_SETFONT, (WPARAM)g->font, TRUE);
        mkStatic(L"Frame delay:", 20, 344, 76, 20);
        g->ggpoFrameDelayEdit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
                                                WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_NUMBER | ES_AUTOHSCROLL,
                                                96, 340, 52, 24, hwnd,
                                                (HMENU)(INT_PTR)kIdGgpoFrameDelayEdit, hInst, nullptr);
        if (g->font) SendMessageW(g->ggpoFrameDelayEdit, WM_SETFONT, (WPARAM)g->font, TRUE);
        mkStatic(L"(session; default 2)", 152, 344, 120, 20);
        mkStatic(L"Port:", 20, 372, 40, 20);
        g->ggpoPortEdit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
                                          WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_NUMBER | ES_AUTOHSCROLL,
                                          60, 368, 60, 24, hwnd,
                                          (HMENU)(INT_PTR)kIdGgpoPortEdit, hInst, nullptr);
        if (g->font) SendMessageW(g->ggpoPortEdit, WM_SETFONT, (WPARAM)g->font, TRUE);
        mkStatic(L"Target frames:", 132, 372, 88, 20);
        g->ggpoTargetFramesEdit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
                                                  WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_NUMBER | ES_AUTOHSCROLL,
                                                  220, 368, 60, 24, hwnd,
                                                  (HMENU)(INT_PTR)kIdGgpoTargetFramesEdit, hInst, nullptr);
        if (g->font) SendMessageW(g->ggpoTargetFramesEdit, WM_SETFONT, (WPARAM)g->font, TRUE);

        // Group: Diagnostics (2026-12-07). Observation-only toggles; each maps
        // to a runner env var via ApplyEnv, and LaunchGame captures stdout/stderr
        // + stall dumps to a per-launch timestamped directory (scratch/runs/).
        HWND grpDiag = CreateWindowExW(0, L"BUTTON", L"Diagnostics",
                                       WS_CHILD | WS_VISIBLE | BS_GROUPBOX,
                                       8, 400, 328, 152, hwnd, nullptr, hInst, nullptr);
        if (g->font) SendMessageW(grpDiag, WM_SETFONT, (WPARAM)g->font, TRUE);
        auto mkDiagCheck = [&](const wchar_t *text, int y, int id, HWND *out)
        {
            HWND c = CreateWindowExW(0, L"BUTTON", text,
                                     WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
                                     20, y, 300, 22, hwnd, (HMENU)(INT_PTR)id, hInst, nullptr);
            if (g->font) SendMessageW(c, WM_SETFONT, (WPARAM)g->font, TRUE);
            *out = c;
        };
        mkDiagCheck(L"Stall dump  (freeze -> capture dump)", 424, kIdDiagStallDump, &g->diagStallDump);
        mkDiagCheck(L"Pad read diagnostic  (input evidence)", 448, kIdDiagPadRead, &g->diagPadRead);
        mkDiagCheck(L"State hash  (determinism)", 472, kIdDiagStateHash, &g->diagStateHash);
        mkDiagCheck(L"Sema deadlock diagnostic", 496, kIdDiagSema, &g->diagSema);
        mkDiagCheck(L"Callback stack diagnostic", 520, kIdDiagCallbackStack, &g->diagCallbackStack);

        // Buttons.
        CreateWindowExW(0, L"BUTTON", L"Launch Game",
                        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
                        104, 560, 120, 30, hwnd, (HMENU)(INT_PTR)kIdLaunchBtn, hInst, nullptr);
        CreateWindowExW(0, L"BUTTON", L"Save",
                        WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                        232, 560, 80, 30, hwnd, (HMENU)(INT_PTR)kIdSaveBtn, hInst, nullptr);
        // Controller mapping (Outlook 3): opens the modal-style mapping dialog.
        HWND controllerBtn = CreateWindowExW(0, L"BUTTON", L"Controller Mapping...",
                                             WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                                             104, 596, 208, 26, hwnd,
                                             (HMENU)(INT_PTR)kIdControllerBtn, hInst, nullptr);
        if (g->font) SendMessageW(controllerBtn, WM_SETFONT, (WPARAM)g->font, TRUE);

        // Status bar.
        g->statusBar = CreateWindowExW(0, L"msctls_statusbar32", L"",
                                       WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP,
                                       0, 0, 0, 0, hwnd, (HMENU)(INT_PTR)kIdStatusBar, hInst, nullptr);
        if (g->font) SendMessageW(g->statusBar, WM_SETFONT, (WPARAM)g->font, TRUE);

        PopulateResCombo(g);
        PopulateModeCombo(g);
        PopulateScaleCombo(g);
        PopulateControllerCombo(g);
        PopulateGgpoModeCombo(g);
        wchar_t fps[16];
        swprintf(fps, 16, L"%d", g->settings.fpsLimit);
        SetWindowTextW(g->fpsEdit, fps);
        // GGPO session settings from persisted values (defaults: delay 2,
        // port 25500, target frames 300).
        wchar_t num[16];
        swprintf(num, 16, L"%d", g->settings.ggpoFrameDelay);
        SetWindowTextW(g->ggpoFrameDelayEdit, num);
        swprintf(num, 16, L"%d", g->settings.ggpoPort);
        SetWindowTextW(g->ggpoPortEdit, num);
        swprintf(num, 16, L"%d", g->settings.ggpoTargetFrames);
        SetWindowTextW(g->ggpoTargetFramesEdit, num);
        SendMessageW(g->vsyncCheck, BM_SETCHECK, g->settings.vsync ? BST_CHECKED : BST_UNCHECKED, 0);
        // Initialize diagnostic toggles from persisted settings.
        SendMessageW(g->diagStallDump, BM_SETCHECK, g->settings.diagStallDump ? BST_CHECKED : BST_UNCHECKED, 0);
        SendMessageW(g->diagPadRead, BM_SETCHECK, g->settings.diagPadRead ? BST_CHECKED : BST_UNCHECKED, 0);
        SendMessageW(g->diagStateHash, BM_SETCHECK, g->settings.diagStateHash ? BST_CHECKED : BST_UNCHECKED, 0);
        SendMessageW(g->diagSema, BM_SETCHECK, g->settings.diagSema ? BST_CHECKED : BST_UNCHECKED, 0);
        SendMessageW(g->diagCallbackStack, BM_SETCHECK, g->settings.diagCallbackStack ? BST_CHECKED : BST_UNCHECKED, 0);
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
        if (id == kIdGgpoModeCombo && HIWORD(wParam) == CBN_SELCHANGE)
        {
            // GGPO mode feedback (Phase 09): make the headless-verification
            // nature of the GGPO modes explicit (presentation is a later stage).
            const int sel = (int)SendMessageW(g->ggpoModeCombo, CB_GETCURSEL, 0, 0);
            if (sel == 1)
                SetStatus(g, L"GGPO synctest: headless determinism/rollback verification (local, no peer).");
            else if (sel == 2)
                SetStatus(g, L"GGPO session: online rollback session (headless; presentation is a later stage).");
            else
                SetStatus(g, L"Local play: normal realtime mode (GGPO env unset).");
            return 0;
        }
        if (id == kIdControllerCombo && HIWORD(wParam) == CBN_SELCHANGE)
        {
            // Controller device selection (Backlog 3): show the picked device.
            const int sel = (int)SendMessageW(g->controllerCombo, CB_GETCURSEL, 0, 0);
            if (sel <= 0)
            {
                SetStatus(g, L"Controller: Auto - runner uses the first controller found.");
            }
            else
            {
                const INT_PTR data = (INT_PTR)SendMessageW(g->controllerCombo, CB_GETITEMDATA, (WPARAM)sel, 0);
                if (data >= 0 && data < static_cast<INT_PTR>(g->controllers.size()))
                {
                    const std::wstring text = L"Controller: " + g->controllers[static_cast<size_t>(data)].name +
                                              L" [" + ToWide(g->controllers[static_cast<size_t>(data)].vidPid) +
                                              L"] - Save / Launch to apply.";
                    SetStatus(g, text);
                }
            }
            return 0;
        }
        if (id == kIdControllerRefresh)
        {
            // Re-enumerate attached controllers, preserving the previous choice
            // when that device is still present.
            const std::string prev = g->settings.controllerVidPid;
            g->controllers = EnumerateControllers();
            g->settings.controllerVidPid.clear();
            for (const ControllerDevice &c : g->controllers)
            {
                if (c.vidPid == prev)
                {
                    g->settings.controllerVidPid = prev;
                    break;
                }
            }
            PopulateControllerCombo(g);
            wchar_t txt[96];
            swprintf(txt, 96, L"Controllers: %u detected.", static_cast<unsigned>(g->controllers.size()));
            SetStatus(g, txt);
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
        if (id == kIdControllerBtn)
        {
            OpenControllerDialog(g, hwnd);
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

    // Controller mapping dialog class (Outlook 3).
    WNDCLASSEXW mc{ sizeof(mc) };
    mc.style = CS_HREDRAW | CS_VREDRAW;
    mc.lpfnWndProc = MapWndProc;
    mc.hInstance = GetModuleHandle(nullptr);
    mc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    mc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    mc.lpszClassName = kMapWndClass;
    RegisterClassExW(&mc);

    GuiState g;
    g.settings = s;
    g.resolutions = EnumerateResolutions();
    g.controllers = EnumerateControllers();

    const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    HWND hwnd = CreateWindowExW(0, kWndClass, L"Hokuto Launcher", style,
                                CW_USEDEFAULT, CW_USEDEFAULT, 360, 300,
                                nullptr, nullptr, GetModuleHandle(nullptr), &g);
    if (!hwnd)
        return 1;

    // Fit the client area so all controls are visible (the GGPO group ends at
    // y=396, the diagnostics group at y=552, the controller-mapping button at
    // y=622; the status bar occupies the bottom ~22px).
    RECT rc{ 0, 0, 352, 644 };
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
        if (arg == "--capture-selftest")
            return RunCaptureSelfTest(s);
    }

    return RunGui(s);
}