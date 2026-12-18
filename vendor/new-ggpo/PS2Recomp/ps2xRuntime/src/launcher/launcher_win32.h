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

// A game controller detected by the launcher (Backlog 3). vidPid is the USB
// VID:PID in "VID:PID" uppercase-hex form (e.g. "054C:0DF2"), which is what the
// runner consumes via PS2X_PAD_CONTROLLER_VID_PID. name is the HID product
// string (wide, for display; may be a generic fallback when the device exposes
// no product string).
struct ControllerDevice
{
    std::string vidPid;
    std::wstring name;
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
    // GGPO rollback netcode (Phase 09, design §12.4/§13.6): local input frame
    // delay, handed to the runner as PS2X_GGPO_FRAME_DELAY (the runner applies it
    // via ggpo_set_frame_delay before the first synchronize_input; session mode
    // only - synctest runs delay 0). Initial = 2 (§12.4, user decision
    // 2026-12-09, fracture-priority); a launcher variable, not hardcoded. GUI
    // control + launcher.ini persistence (ggpo_frame_delay) added with the GGPO
    // mode switch (2026-12-09); the runner also defaults to 2 when this env is
    // unset, so non-GGPO launches are unaffected.
    int ggpoFrameDelay = 2;
    // GGPO launch mode (Phase 09, design §12/§13.6, user decision 2026-12-09):
    // "local" = normal realtime play (all GGPO env vars unset - existing
    // behavior); "synctest" = local determinism/rollback verification (headless
    // fixed-step loop, prediction+verify double execution, §3.4); "session" =
    // online rollback session (headless; presentation layer is a later stage).
    // GGPO modes require the deterministic scheduler precondition (§14.2), so
    // ApplyEnv additionally sets PS2X_SCHED_DETERMINISTIC=1 +
    // PS2X_GUEST_HEAP_GUARD=0 for them (verified env combo, Stage 3 smoke test);
    // local play leaves both unset. Handed to the runner as PS2X_GGPO_MODE.
    std::string ggpoMode = "local"; // local | synctest | session
    // GGPO session settings (GGPO modes only): UDP port for session mode
    // (PS2X_GGPO_PORT, runner default 25500) and the driver-loop frame budget
    // (PS2X_GGPO_TARGET_FRAMES, runner default 300; 0/negative clamps to 300).
    int ggpoPort = 25500;
    int ggpoTargetFrames = 300;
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
    // Controller device selection (Backlog 3): USB VID:PID ("VID:PID" hex) of
    // the controller the runner should use, handed to the runner as
    // PS2X_PAD_CONTROLLER_VID_PID. Empty = auto (runner uses its default
    // "first game controller found" behavior). Chosen from the enumerated
    // controller list in the UI; persisted to launcher.ini as controller_vid_pid.
    std::string controllerVidPid;
    // Diagnostics (2026-12-07): observation-only diagnostic toggles surfaced in
    // the dialog's Diagnostics group. When enabled, ApplyEnv sets the matching
    // runner env var; LaunchGame additionally redirects the runner stdout/stderr
    // to a timestamped runner.log and points PS2X_R013_DUMP_DIR at a per-launch
    // dump directory so freeze/stall dumps are captured even from the GUI
    // (which has no console). Defaults favor freeze-capture + controller
    // evidence; the heavier analyzers default off. Persisted to launcher.ini.
    bool diagStallDump = true;      // PS2X_R013_STALL_DUMP (freeze -> dump capture)
    bool diagPadRead = true;        // PS2X_PAD_READ_DIAG (controller input evidence)
    bool diagStateHash = false;     // PS2X_STATE_HASH=100 (determinism tracking)
    bool diagSema = false;          // PS2X_SEMA_DEADLOCK_DIAG (deadlock capture)
    bool diagCallbackStack = false; // PS2X_CALLBACK_STACK_DIAG (callback stack)
};

std::string FormatResolution(const Resolution &r);
bool FileExists(const std::string &path);
std::vector<Resolution> EnumerateResolutions();
// Enumerate attached game controllers (Backlog 3) via SetupAPI + HID. Returns
// devices whose top-level HID collection is Generic Desktop / Joystick or
// Gamepad, deduplicated by VID:PID. Empty when none are attached.
std::vector<ControllerDevice> EnumerateControllers();
std::string IniPath();
void ApplyEnv(const Settings &s, const std::vector<Resolution> &resolutions);
void PrintEnv();
bool LaunchGame(const Settings &s, std::string &err);

} // namespace hokuto_launcher