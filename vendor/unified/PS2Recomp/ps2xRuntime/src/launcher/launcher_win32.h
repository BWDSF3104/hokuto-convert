// Win32 side of the Hokuto launcher: display resolution enumeration, launcher.ini
// path, runner environment assembly, and game process launch.
//
// Kept in a separate translation unit from the raylib UI (main.cpp) so that
// raylib.h and <windows.h> are never included together. They collide otherwise:
//   - wingdi.h GDI Rectangle() function vs raylib Rectangle struct (C2365).
//   - winuser.h character-set macros (LoadImage -> LoadImageA, DrawText ->
//     DrawTextA, PlaySound -> PlaySoundA, ...) vs raylib same-named functions
//     (C2733, extern "C" cannot overload).
// This mirrors the runner, which keeps windows.h (gs_pcsx2_backend.cpp) and
// raylib in different translation units.
//
// English-only source comments (MSVC C4819 codepage avoidance / portability).
#pragma once

#include <string>
#include <vector>

namespace hokuto_launcher
{

struct Resolution
{
    int width = 0;
    int height = 0;
    int hz = 0;
};

struct Settings
{
    // Display (Outlook 1). resIndex -1 = native/default (runner 640x448).
    int resIndex = 0;              // index into the enumerated list; -1 = native/default
    std::string mode = "windowed"; // windowed | borderless | exclusive
    int displayWidth = 0;          // resolved from resIndex at launch (0 = default)
    int displayHeight = 0;
    // Frame rate + VSync (user decision 2026-12-07). Defaults = original / off.
    int fpsLimit = 60;
    bool vsync = false;
    // Outlook 2 (pure-2D high resolution): GS presentation scale multiplier.
    // Guest frame buffer stays 640x448; this scales the presented 2D image
    // (passed to the pcsx2gs DLL as PS2X_PCSX2GS_SCALE). 1 = native.
    int gsScale = 1;
    // Launch paths (relative to the working directory / project root by default).
    std::string runnerExe = "scratch/build/PS2Recomp_unified_dev_noltcg_ninja/ps2xRuntime/ps2EntryRunner.exe";
    std::string elf = "scratch/extracted/SLPM_666.60";
    std::string dll = "scratch/build/pcsx2gs/Release/pcsx2gs.dll";
    std::string resources = "scratch/vendor_unified/PS2Recomp/ps2xRuntime/third_party/pcsx2gs_ref/pcsx2-gs/resources";
    std::string cache = "scratch/pcsx2gs_cache";
    // Controller map (Outlook 3): PS2 button <- host gamepad input bindings.
    // Relative paths resolve against the working directory (project root).
    // The absolute path is handed to the runner as PS2X_CONTROLLER_MAP so it
    // loads exactly the file the launcher edits. Empty = runner default
    // (<cwd>/runner_config/controller_map.ini) / built-in defaults.
    std::string controllerMap = "runner_config/controller_map.ini";
};

std::string FormatResolution(const Resolution &r);
bool FileExists(const std::string &path);
std::vector<Resolution> EnumerateResolutions();
std::string IniPath();
void ApplyEnv(const Settings &s, const std::vector<Resolution> &resolutions);
void PrintEnv();
bool LaunchGame(const Settings &s, std::string &err);

} // namespace hokuto_launcher