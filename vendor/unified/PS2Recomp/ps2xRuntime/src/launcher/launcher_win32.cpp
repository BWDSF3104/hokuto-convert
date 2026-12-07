// Win32 side of the Hokuto launcher. This translation unit includes <windows.h>
// but NOT raylib.h, so there is no raylib/Win32 declaration conflict here. The
// raylib+imgui UI lives in main.cpp (which includes the shared launcher_win32.h).
//
// English-only source comments (MSVC C4819 codepage avoidance / portability).

#include "launcher_win32.h"

#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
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
}

void PrintEnv()
{
    const char *keys[] = {"PS2X_DISPLAY_MODE", "PS2X_DISPLAY_WIDTH", "PS2X_DISPLAY_HEIGHT",
                          "PS2X_HOST_TARGET_FPS", "PS2X_PCSX2GS_VSYNC", "PS2X_GS_BACKEND",
                          "PS2X_PCSX2GS_DLL", "PS2X_PCSX2GS_CACHE", "PS2X_PCSX2GS_SCALE",
                          "PS2X_CONTROLLER_MAP"};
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
    STARTUPINFOA si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    std::vector<char> mutableCmd(cmd.begin(), cmd.end());
    mutableCmd.push_back('\0');
    const BOOL ok = CreateProcessA(nullptr, mutableCmd.data(), nullptr, nullptr, FALSE,
                                   0, nullptr, nullptr, &si, &pi);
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