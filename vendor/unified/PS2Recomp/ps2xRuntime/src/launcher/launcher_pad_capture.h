// SDL-based controller input capture for the launcher press-to-assign
// controller-mapping dialog. This translation unit includes <SDL.h> but NOT
// <windows.h> (same TU-separation rule as the rest of the launcher: the Win32
// UI lives in main.cpp / launcher_win32.cpp, and raylib/SDL headers are kept
// apart from windows.h to avoid declaration collisions).
//
// SDL creates an internal message-only window and registers RawInput
// (RIDEV_INPUTSINK) against it when the game controller subsystem is
// initialized, so controller state advances as long as the host app pumps
// window messages through its GetMessage/DispatchMessage loop (the launcher
// already does). No visible window is required here.
//
// English-only source comments (MSVC C4819 codepage avoidance / portability).
#pragma once

#include <string>

namespace hokuto_launcher
{

// Initialize the SDL game controller subsystem for input capture. Reference
// counted and idempotent; safe to call on every dialog open. Pair with
// PadCaptureShutdown(). Returns false when SDL cannot init.
bool PadCaptureInit();

// Release the SDL game controller subsystem and the cached capture handle.
// Pair with PadCaptureInit().
void PadCaptureShutdown();

// Number of game controllers currently attached (0 when none). Cheap: no
// device open. Used for status / self-test reporting.
int PadCaptureControllerCount();

// Poll the selected controller once and report the first active bindable input
// as a host token (matches hokuto_input::kHostInputs[].token, including the
// LSTICK_*/RSTICK_* stick directions). `vidPid` (optional "VID:PID" uppercase
// hex) prefers that device so capture follows the runner's selection; empty =
// first game controller found. Returns true when a token was written to
// outToken. Call repeatedly from a message loop that dispatches window
// messages (see file header).
bool PadCapturePoll(const std::string &vidPid, std::string &outToken);

} // namespace hokuto_launcher