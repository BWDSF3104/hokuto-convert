#ifndef PS2_SDL_BINDINGS_H
#define PS2_SDL_BINDINGS_H

// SDL host-input binding table shared by the runner HID pad backend
// (ps2_hid_pad_backend.cpp) and the launcher press-to-assign capture module
// (launcher_pad_capture.cpp). Single source of truth for "host token -> SDL
// game controller input", so the two sides cannot drift: every token in
// hokuto_input::kHostInputs appears here exactly once, and both sides resolve
// a press with the same kind/threshold/polarity rules.
//
// This header is SDL-specific (it includes <SDL.h> for the controller enums)
// and is only included from translation units that already have SDL available
// (the runner under PS2X_HID_PAD_BACKEND, the launcher under
// PS2X_LAUNCHER_PAD_CAPTURE). It is deliberately separate from the SDL-free
// runtime/ps2_controller_map.h.
//
// English-only source comments (MSVC C4819 codepage avoidance / portability).

#include <SDL.h>

namespace hokuto_input
{

// How a binding is read from the controller.
enum SdlBindingKind : int
{
    kSdlBindButton = 0,      // digital button: pressed when SDL_GameControllerGetButton == 1
    kSdlBindTriggerAxis = 1, // trigger axis: pressed when value > kSdlTriggerThreshold
    kSdlBindStickDir = 2     // stick direction: pressed when axisValue * polarity > kSdlStickDeadzone
};

struct SdlBinding
{
    const char *token; // matches hokuto_input::kHostInputs[].token
    int kind;          // SdlBindingKind
    int id;            // SDL_GameControllerButton or SDL_GameControllerAxis
    int polarity;      // stick direction sign (+1/-1); ignored for other kinds
};

// Trigger press threshold (SDL trigger axes run 0..32767; 8000 ~= fully pulled,
// matching the pre-shared pressAxis path).
constexpr int kSdlTriggerThreshold = 8000;

// Stick-direction deadzone. SDL thumbsticks run -32768 (up/left) .. 32767
// (down/right); a direction is "pressed" once the deflection passes this
// magnitude in that direction. Chosen high enough to ignore stick drift, low
// enough to feel responsive for stick-as-D-pad use.
constexpr int kSdlStickDeadzone = 12000;

// Order matches hokuto_input::kHostInputs (DPad, face, shoulders/triggers,
// stick clicks, meta, then L/R stick directions). Stick polarity follows the
// SDL convention documented in SDL_gamecontroller.h: thumbsticks report
// -32768 (up/left) .. 32767 (down/right), so "up"/"left" use polarity -1 and
// "down"/"right" use +1.
constexpr SdlBinding kSdlBindings[] = {
    {"DPAD_UP", kSdlBindButton, SDL_CONTROLLER_BUTTON_DPAD_UP, 0},
    {"DPAD_DOWN", kSdlBindButton, SDL_CONTROLLER_BUTTON_DPAD_DOWN, 0},
    {"DPAD_LEFT", kSdlBindButton, SDL_CONTROLLER_BUTTON_DPAD_LEFT, 0},
    {"DPAD_RIGHT", kSdlBindButton, SDL_CONTROLLER_BUTTON_DPAD_RIGHT, 0},
    {"A", kSdlBindButton, SDL_CONTROLLER_BUTTON_A, 0},
    {"B", kSdlBindButton, SDL_CONTROLLER_BUTTON_B, 0},
    {"X", kSdlBindButton, SDL_CONTROLLER_BUTTON_X, 0},
    {"Y", kSdlBindButton, SDL_CONTROLLER_BUTTON_Y, 0},
    {"L1", kSdlBindButton, SDL_CONTROLLER_BUTTON_LEFTSHOULDER, 0},
    {"R1", kSdlBindButton, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, 0},
    {"L2", kSdlBindTriggerAxis, SDL_CONTROLLER_AXIS_TRIGGERLEFT, 0},
    {"R2", kSdlBindTriggerAxis, SDL_CONTROLLER_AXIS_TRIGGERRIGHT, 0},
    {"L3", kSdlBindButton, SDL_CONTROLLER_BUTTON_LEFTSTICK, 0},
    {"R3", kSdlBindButton, SDL_CONTROLLER_BUTTON_RIGHTSTICK, 0},
    {"SELECT", kSdlBindButton, SDL_CONTROLLER_BUTTON_BACK, 0},
    {"START", kSdlBindButton, SDL_CONTROLLER_BUTTON_START, 0},
    {"LSTICK_UP", kSdlBindStickDir, SDL_CONTROLLER_AXIS_LEFTY, -1},
    {"LSTICK_DOWN", kSdlBindStickDir, SDL_CONTROLLER_AXIS_LEFTY, 1},
    {"LSTICK_LEFT", kSdlBindStickDir, SDL_CONTROLLER_AXIS_LEFTX, -1},
    {"LSTICK_RIGHT", kSdlBindStickDir, SDL_CONTROLLER_AXIS_LEFTX, 1},
    {"RSTICK_UP", kSdlBindStickDir, SDL_CONTROLLER_AXIS_RIGHTY, -1},
    {"RSTICK_DOWN", kSdlBindStickDir, SDL_CONTROLLER_AXIS_RIGHTY, 1},
    {"RSTICK_LEFT", kSdlBindStickDir, SDL_CONTROLLER_AXIS_RIGHTX, -1},
    {"RSTICK_RIGHT", kSdlBindStickDir, SDL_CONTROLLER_AXIS_RIGHTX, 1},
};

constexpr int kSdlBindingCount = static_cast<int>(sizeof(kSdlBindings) / sizeof(kSdlBindings[0]));

} // namespace hokuto_input

#endif // PS2_SDL_BINDINGS_H