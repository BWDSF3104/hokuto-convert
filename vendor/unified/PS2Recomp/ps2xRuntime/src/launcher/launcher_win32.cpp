// Win32 side of the Hokuto launcher. This translation unit includes <windows.h>
// but NOT raylib.h, so there is no raylib/Win32 declaration conflict here. The
// raylib+imgui UI lives in main.cpp (which includes the shared launcher_win32.h).
//
// English-only source comments (MSVC C4819 codepage avoidance / portability).

#include "launcher_win32.h"

#include <windows.h>
#include <setupapi.h>
#include <hidsdi.h>
#include <hidpi.h>
#include <hidusage.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cwctype>
#include <filesystem>
#include <string>
#include <vector>

namespace hokuto_launcher
{

std::string FormatResolution(const Resolution &r)
{
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%dx%d (%d Hz)", r.width, r.height, r.hz);
    return std::string(buf);
}

bool FileExists(const std::string &path)
{
    const DWORD attr = GetFileAttributesA(path.c_str());
    return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

std::vector<Resolution> EnumerateResolutions()
{
    std::vector<Resolution> out;
    DEVMODEW dm{};
    dm.dmSize = sizeof(dm);
    for (int i = 0; EnumDisplaySettingsW(nullptr, i, &dm) == TRUE; ++i)
    {
        if (dm.dmPelsWidth < 640 || dm.dmPelsHeight < 400)
            continue;
        Resolution r{static_cast<int>(dm.dmPelsWidth), static_cast<int>(dm.dmPelsHeight),
                     static_cast<int>(dm.dmDisplayFrequency)};
        bool dup = false;
        for (const Resolution &o : out)
            if (o.width == r.width && o.height == r.height && o.hz == r.hz) { dup = true; break; }
        if (!dup)
            out.push_back(r);
    }
    std::sort(out.begin(), out.end(), [](const Resolution &a, const Resolution &b)
    {
        if (a.width != b.width) return a.width > b.width;
        if (a.height != b.height) return a.height > b.height;
        return a.hz > b.hz;
    });
    return out;
}

// ---------------------------------------------------------------------------
// Controller enumeration (Backlog 3): native Win32 via SetupAPI + HID.
//
// Enumerates present HID device interfaces, keeps those whose top-level
// collection usage is Generic Desktop / Joystick or Gamepad (i.e. game
// controllers, not keyboards/mice), and reports VID:PID + product name. VID:PID
// is parsed from the device interface path (\\?\hid#vid_xxxx&pid_yyyy#...). The
// runner consumes the same "VID:PID" form via PS2X_PAD_CONTROLLER_VID_PID, so
// the selection is stable regardless of enumeration order or plug-in sequence.
// ---------------------------------------------------------------------------
namespace
{

std::string FormatVidPid(uint16_t vid, uint16_t pid)
{
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%04X:%04X", static_cast<unsigned>(vid), static_cast<unsigned>(pid));
    return std::string(buf);
}

// Parse "vid_xxxx" / "pid_yyyy" (4 hex digits each, case-insensitive) from a
// device interface path. Returns false when either field is missing/malformed.
bool ParseVidPidFromDevicePath(const std::wstring &path, uint16_t &vid, uint16_t &pid)
{
    std::wstring lower = path;
    std::transform(lower.begin(), lower.end(), lower.begin(),
                   [](wchar_t c) { return static_cast<wchar_t>(std::towlower(c)); });
    const size_t v = lower.find(L"vid_");
    const size_t p = lower.find(L"pid_");
    if (v == std::wstring::npos || p == std::wstring::npos)
        return false;
    if (v + 7 > lower.size() || p + 7 > lower.size())
        return false;
    auto hex4 = [](const std::wstring &s, size_t pos, unsigned int &outVal) -> bool
    {
        outVal = 0;
        for (int i = 0; i < 4; ++i)
        {
            const wchar_t c = s[pos + static_cast<size_t>(i)];
            unsigned int d;
            if (c >= L'0' && c <= L'9') d = static_cast<unsigned>(c - L'0');
            else if (c >= L'a' && c <= L'f') d = static_cast<unsigned>(c - L'a') + 10u;
            else if (c >= L'A' && c <= L'F') d = static_cast<unsigned>(c - L'A') + 10u;
            else return false;
            outVal = outVal * 16u + d;
        }
        return true;
    };
    unsigned int vidVal = 0, pidVal = 0;
    if (!hex4(lower, v + 4, vidVal)) return false;
    if (!hex4(lower, p + 4, pidVal)) return false;
    vid = static_cast<uint16_t>(vidVal);
    pid = static_cast<uint16_t>(pidVal);
    return true;
}

} // namespace

std::vector<ControllerDevice> EnumerateControllers()
{
    std::vector<ControllerDevice> out;

    GUID hidGuid;
    HidD_GetHidGuid(&hidGuid);

    HDEVINFO devInfo = SetupDiGetClassDevsW(&hidGuid, nullptr, nullptr,
                                            DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    if (devInfo == INVALID_HANDLE_VALUE)
        return out;

    SP_DEVICE_INTERFACE_DATA ifaceData;
    ifaceData.cbSize = sizeof(ifaceData);
    for (DWORD i = 0; SetupDiEnumDeviceInterfaces(devInfo, nullptr, &hidGuid, i, &ifaceData); ++i)
    {
        // First pass: query the required detail buffer size.
        DWORD required = 0;
        SetupDiGetDeviceInterfaceDetailW(devInfo, &ifaceData, nullptr, 0, &required, nullptr);
        if (required == 0)
            continue;
        std::vector<BYTE> buffer(required);
        auto *detail = reinterpret_cast<PSP_DEVICE_INTERFACE_DETAIL_DATA_W>(buffer.data());
        detail->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W);
        if (!SetupDiGetDeviceInterfaceDetailW(devInfo, &ifaceData, detail, required, nullptr, nullptr))
            continue;

        const std::wstring path = detail->DevicePath;
        uint16_t vid = 0, pid = 0;
        if (!ParseVidPidFromDevicePath(path, vid, pid))
            continue;

        // Query-only open (access 0) to read the HID capabilities + product
        // string. Sharing flags let the runner / SDL open the same device
        // concurrently; we close immediately after querying.
        HANDLE hDev = CreateFileW(path.c_str(), 0,
                                  FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                                  OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (hDev == INVALID_HANDLE_VALUE)
            continue;

        std::wstring name;
        wchar_t productBuf[128] = {};
        if (HidD_GetProductString(hDev, productBuf, sizeof(productBuf)))
            name = productBuf;

        // Game-controller test: top-level collection must be Generic Desktop
        // with Joystick (0x04) or Gamepad (0x05) usage. This excludes keyboards
        // (0x06), mice (0x02), and other HID devices.
        bool isController = false;
        PHIDP_PREPARSED_DATA preparsed = nullptr;
        if (HidD_GetPreparsedData(hDev, &preparsed) == TRUE)
        {
            HIDP_CAPS caps;
            if (HidP_GetCaps(preparsed, &caps) == HIDP_STATUS_SUCCESS)
            {
                isController = (caps.UsagePage == HID_USAGE_PAGE_GENERIC) &&
                               (caps.Usage == HID_USAGE_GENERIC_JOYSTICK ||
                                caps.Usage == HID_USAGE_GENERIC_GAMEPAD);
            }
            HidD_FreePreparsedData(preparsed);
        }
        CloseHandle(hDev);

        if (!isController)
            continue;

        // Deduplicate by VID:PID: one physical controller can expose several HID
        // interfaces, and the runner selects by VID:PID regardless, so listing
        // the same VID:PID twice would be noise.
        const std::string vidPid = FormatVidPid(vid, pid);
        bool dup = false;
        for (const ControllerDevice &o : out)
            if (o.vidPid == vidPid) { dup = true; break; }
        if (dup)
            continue;

        if (name.empty())
            name = L"Controller";
        out.push_back(ControllerDevice{vidPid, name});
    }

    SetupDiDestroyDeviceInfoList(devInfo);
    return out;
}

std::string IniPath()
{
    char buf[MAX_PATH];
    const UINT n = GetModuleFileNameA(nullptr, buf, MAX_PATH);
    if (n == 0 || n >= MAX_PATH)
        return "launcher.ini";
    const std::string exe(buf, n);
    const size_t slash = exe.find_last_of("\\/");
    return (slash == std::string::npos) ? std::string("launcher.ini") : exe.substr(0, slash) + "\\launcher.ini";
}

void ApplyEnv(const Settings &s, const std::vector<Resolution> &resolutions)
{
    // Resolve the chosen display size from the enumerated list (-1 = native/default).
    int w = 0, h = 0;
    if (s.resIndex >= 0 && s.resIndex < static_cast<int>(resolutions.size()))
    {
        w = resolutions[s.resIndex].width;
        h = resolutions[s.resIndex].height;
    }

    SetEnvironmentVariableA("PS2X_DISPLAY_MODE", s.mode.c_str());
    if (w > 0 && h > 0)
    {
        SetEnvironmentVariableA("PS2X_DISPLAY_WIDTH", std::to_string(w).c_str());
        SetEnvironmentVariableA("PS2X_DISPLAY_HEIGHT", std::to_string(h).c_str());
    }
    else
    {
        SetEnvironmentVariableA("PS2X_DISPLAY_WIDTH", nullptr);
        SetEnvironmentVariableA("PS2X_DISPLAY_HEIGHT", nullptr);
    }
    // Frame-rate limit (default original 60) + VSync (default off).
    SetEnvironmentVariableA("PS2X_HOST_TARGET_FPS", std::to_string(s.fpsLimit).c_str());
    SetEnvironmentVariableA("PS2X_PCSX2GS_VSYNC", s.vsync ? "1" : "0");
    // GS backend (pcsx2gs DLL) -- required for the authoritative DLL path.
    SetEnvironmentVariableA("PS2X_GS_BACKEND", "pcsx2");
    SetEnvironmentVariableA("PS2X_GS_AUTHORITATIVE", "1");
    SetEnvironmentVariableA("PS2X_PCSX2GS_DLL", s.dll.c_str());
    SetEnvironmentVariableA("PS2X_PCSX2GS_RESOURCES", s.resources.c_str());
    SetEnvironmentVariableA("PS2X_PCSX2GS_CACHE", s.cache.c_str());
    // GS presentation scale (Outlook 2: pure-2D high resolution). The guest frame
    // buffer stays 640x448; the multiplier only scales the presented 2D image
    // (handed to the pcsx2gs DLL as UpscaleMultiplier). Clamp to >= 1: the DLL
    // also floors at 1.0, but a sane env is better than a silent floor.
    const std::string scaleStr = std::to_string(s.gsScale < 1 ? 1 : s.gsScale);
    SetEnvironmentVariableA("PS2X_PCSX2GS_SCALE", scaleStr.c_str());
    // GGPO rollback frame delay (design §12.4/§13.6): passed to the runner as
    // PS2X_GGPO_FRAME_DELAY (applied via ggpo_set_frame_delay before the first
    // synchronize_input; session mode only). Clamp to >= 0 (a negative delay is
    // invalid).
    SetEnvironmentVariableA("PS2X_GGPO_FRAME_DELAY",
                            std::to_string(s.ggpoFrameDelay < 0 ? 0 : s.ggpoFrameDelay).c_str());
    // GGPO launch mode (Phase 09, design §12/§13.6): PS2X_GGPO_MODE drives the
    // runner's headless fixed-step GGPO loop (synctest|session); unset = normal
    // realtime play (existing behavior, all GGPO vars cleared). GGPO modes
    // require the deterministic scheduler precondition (§14.2: step() refuses
    // without it), so the verified Stage 3 smoke-test combo is applied:
    // PS2X_SCHED_DETERMINISTIC=1 + PS2X_GUEST_HEAP_GUARD=0. Local play clears
    // all of them so it is bit-for-bit the pre-GGPO launcher behavior.
    const bool ggpoActive = (s.ggpoMode == "synctest" || s.ggpoMode == "session");
    SetEnvironmentVariableA("PS2X_GGPO_MODE", ggpoActive ? s.ggpoMode.c_str() : nullptr);
    SetEnvironmentVariableA("PS2X_SCHED_DETERMINISTIC", ggpoActive ? "1" : nullptr);
    SetEnvironmentVariableA("PS2X_GUEST_HEAP_GUARD", ggpoActive ? "0" : nullptr);
    if (ggpoActive)
    {
        SetEnvironmentVariableA("PS2X_GGPO_TARGET_FRAMES",
                                std::to_string(s.ggpoTargetFrames > 0 ? s.ggpoTargetFrames : 300).c_str());
    }
    else
    {
        SetEnvironmentVariableA("PS2X_GGPO_TARGET_FRAMES", nullptr);
    }
    // UDP port: session mode only (synctest has no network peer).
    if (s.ggpoMode == "session")
    {
        SetEnvironmentVariableA("PS2X_GGPO_PORT", std::to_string(s.ggpoPort).c_str());
    }
    else
    {
        SetEnvironmentVariableA("PS2X_GGPO_PORT", nullptr);
    }
    // Controller map (Outlook 3): hand the runner the config path the launcher
    // edits. Resolve relative paths against the current working directory so
    // the runner loads the same file regardless of its own working directory.
    // Empty setting = leave the env unset (runner falls back to its default
    // <cwd>/runner_config/controller_map.ini, then built-in defaults).
    if (!s.controllerMap.empty())
    {
        std::error_code ec;
        const std::filesystem::path absPath =
            std::filesystem::absolute(std::filesystem::path(s.controllerMap), ec);
        const std::string mapPath = ec ? s.controllerMap : absPath.lexically_normal().string();
        SetEnvironmentVariableA("PS2X_CONTROLLER_MAP", mapPath.c_str());
    }
    else
    {
        SetEnvironmentVariableA("PS2X_CONTROLLER_MAP", nullptr);
    }
    // Controller device selection (Backlog 3): hand the runner the chosen USB
    // VID:PID so it selects that controller instead of "first found". Empty
    // setting = leave the env unset (runner falls back to its default
    // first-game-controller-found behavior).
    if (!s.controllerVidPid.empty())
    {
        SetEnvironmentVariableA("PS2X_PAD_CONTROLLER_VID_PID", s.controllerVidPid.c_str());
    }
    else
    {
        SetEnvironmentVariableA("PS2X_PAD_CONTROLLER_VID_PID", nullptr);
    }
    // Diagnostics (2026-12-07): observation-only diagnostic toggles from the
    // dialog's Diagnostics group. Each sets (or unsets, when off) the matching
    // runner env var so the runner's diagnostics follow the UI. Log capture
    // (stdout/stderr redirect) and the stall-dump directory are wired in
    // LaunchGame, which owns the per-launch timestamped output directory.
    auto setDiag = [](const char *name, bool on, const char *value)
    {
        SetEnvironmentVariableA(name, on ? value : nullptr);
    };
    setDiag("PS2X_R013_STALL_DUMP", s.diagStallDump, "1");
    setDiag("PS2X_PAD_READ_DIAG", s.diagPadRead, "1");
    setDiag("PS2X_STATE_HASH", s.diagStateHash, "100");
    setDiag("PS2X_SEMA_DEADLOCK_DIAG", s.diagSema, "1");
    setDiag("PS2X_CALLBACK_STACK_DIAG", s.diagCallbackStack, "1");
}

void PrintEnv()
{
    const char *keys[] = {"PS2X_DISPLAY_MODE", "PS2X_DISPLAY_WIDTH", "PS2X_DISPLAY_HEIGHT",
                          "PS2X_HOST_TARGET_FPS", "PS2X_PCSX2GS_VSYNC", "PS2X_GS_BACKEND",
                          "PS2X_PCSX2GS_DLL", "PS2X_PCSX2GS_CACHE", "PS2X_PCSX2GS_SCALE",
                          "PS2X_CONTROLLER_MAP", "PS2X_PAD_CONTROLLER_VID_PID",
                          "PS2X_GGPO_MODE", "PS2X_GGPO_FRAME_DELAY", "PS2X_GGPO_PORT",
                          "PS2X_GGPO_TARGET_FRAMES", "PS2X_SCHED_DETERMINISTIC",
                          "PS2X_GUEST_HEAP_GUARD",
                          "PS2X_R013_STALL_DUMP", "PS2X_PAD_READ_DIAG", "PS2X_STATE_HASH",
                          "PS2X_SEMA_DEADLOCK_DIAG", "PS2X_CALLBACK_STACK_DIAG"};
    for (const char *k : keys)
    {
        char buf[512];
        const DWORD n = GetEnvironmentVariableA(k, buf, sizeof(buf));
        std::printf("[launcher-env] %s=%s\n", k, (n > 0 && n < sizeof(buf)) ? buf : "(unset)");
    }
}

bool LaunchGame(const Settings &s, std::string &err)
{
    if (!FileExists(s.runnerExe))
    {
        err = "runner exe not found: " + s.runnerExe;
        return false;
    }
    if (!FileExists(s.elf))
    {
        err = "game ELF not found: " + s.elf;
        return false;
    }
    // Quote the ELF argument (paths may contain spaces).
    const std::string cmd = "\"" + s.runnerExe + "\" \"" + s.elf + "\"";

    // Per-launch timestamped output directory: scratch/runs/launcher_<stamp>/.
    // The GUI launcher has no console, so capture the runner's stdout/stderr to
    // runner.log and point the stall-dump directory here -- freeze/stall dumps
    // and diagnostic logs are then captured even when launched from the dialog.
    // Best effort: if directory/file creation fails we still launch (uncaptured).
    SYSTEMTIME st{};
    GetLocalTime(&st);
    char stamp[32];
    std::snprintf(stamp, sizeof(stamp), "%04d%02d%02d_%02d%02d%02d", st.wYear, st.wMonth,
                  st.wDay, st.wHour, st.wMinute, st.wSecond);
    std::error_code ec;
    std::filesystem::path outPath =
        std::filesystem::absolute(std::string("scratch/runs/launcher_") + stamp, ec);
    const std::string outDir =
        ec ? (std::string("scratch/runs/launcher_") + stamp) : outPath.lexically_normal().string();
    const std::string dumpDir = (std::filesystem::path(outDir) / "dump").string();
    const std::string logPath = (std::filesystem::path(outDir) / "runner.log").string();
    std::filesystem::create_directories(dumpDir, ec);
    // The stall detector writes its dumps here (only consumed when
    // PS2X_R013_STALL_DUMP is on; harmless otherwise). Set before CreateProcessA
    // so the runner inherits it; the runner resolves it against its cwd, which
    // is inherited from the launcher (project root), matching outDir.
    SetEnvironmentVariableA("PS2X_R013_DUMP_DIR", dumpDir.c_str());

    // Redirect the runner's stdout/stderr to runner.log. The runner sets stderr
    // unbuffered (_IONBF) and stdout line-buffered (_IOLBF), so diagnostic lines
    // flush per line and are captured even without a console.
    HANDLE logHandle = CreateFileA(logPath.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr,
                                   CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);

    STARTUPINFOA si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    std::vector<char> mutableCmd(cmd.begin(), cmd.end());
    mutableCmd.push_back('\0');
    BOOL inheritHandles = FALSE;
    if (logHandle != INVALID_HANDLE_VALUE)
    {
        SetHandleInformation(logHandle, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT);
        si.dwFlags = STARTF_USESTDHANDLES;
        si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
        si.hStdOutput = logHandle;
        si.hStdError = logHandle;
        inheritHandles = TRUE;
    }
    const BOOL ok = CreateProcessA(nullptr, mutableCmd.data(), nullptr, nullptr, inheritHandles,
                                   0, nullptr, nullptr, &si, &pi);
    if (logHandle != INVALID_HANDLE_VALUE)
        CloseHandle(logHandle);
    if (!ok)
    {
        err = std::string("CreateProcessA failed: ") + std::to_string(GetLastError());
        return false;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return true;
}

} // namespace hokuto_launcher