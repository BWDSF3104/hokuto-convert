#ifndef PS2_CONTROLLER_MAP_H
#define PS2_CONTROLLER_MAP_H

#include <cstdint>
#include <string>
#include <vector>

// Controller mapping shared by the runner HID pad backend and the Hokuto
// launcher native controller-mapping dialog (Outlook 3, 2026-12-07).
//
// Pure C++ (no SDL, no raylib, no Win32): this translation unit is compiled
// into both ps2_runtime and hokuto_launcher. Host-token resolution to
// SDL_GameControllerButton / SDL_GameControllerAxis lives in the HID backend
// (the only translation unit that includes SDL.h); this module owns the PS2
// button model, the valid host-token list, config parsing / saving, and the
// built-in default map.
//
// Config file (default: <cwd>/runner_config/controller_map.ini), INI style:
//   [gamepad]
//   <PS2_BUTTON> = <HOST_TOKEN>[, <HOST_TOKEN>...]
// '-' or an empty value = unbound (the PS2 button never presses). Multiple
// comma-separated tokens = OR (any one of them presses the button). Buttons
// missing from the file keep their built-in default binding. Unknown section,
// button, or token names make the whole file invalid (the caller then falls
// back to the built-in defaults and reports the reason).
//
// The guest-visible PS2 button model is unchanged: this map only decides which
// host inputs clear which active-low bit of the dual analog pad response.
//
// English-only source comments (MSVC C4819 codepage avoidance / portability).

namespace hokuto_input
{

constexpr int kPs2ButtonCount = 16;
// 16 face/d-pad/shoulder/meta inputs + 8 analog-stick directions (L/R stick
// up/down/left/right). Stick directions let a stick deflect stand in for a
// digital press (e.g. map L-Stick Right -> D-Pad Right) so the sticks are
// usable even in games that never read analog mode.
constexpr int kHostInputCount = 24;

// One PS2 digital button (dual analog pad; active-low mask in response bytes 2-3).
struct Ps2ButtonDef
{
    const char *name;  // config key / canonical id
    const char *label; // UI display label
    uint16_t mask;     // active-low bit in the pad button response
};

// One bindable host gamepad input (token resolved by the HID backend).
struct HostInputDef
{
    const char *token; // config value
    const char *label; // UI display label
};

extern const Ps2ButtonDef kPs2Buttons[kPs2ButtonCount];
extern const HostInputDef kHostInputs[kHostInputCount];

// PS2 button -> bound host tokens (empty = unbound / never presses).
struct ControllerMap
{
    std::vector<std::string> bindings[kPs2ButtonCount];
    // Human-readable load outcome, e.g. "env:<path>", "file:<path>", or
    // "defaults (...)" when the built-in default map is in effect.
    std::string source;
};

// Built-in default map (matches the pre-Outlook-3 hardcoded HID mapping:
// DPAD->D-Pad, A/B/X/Y->Cross/Circle/Square/Triangle, shoulders->L1/R1,
// trigger axes->L2/R2, stick clicks->L3/R3, Back->Select, Start->Start).
ControllerMap DefaultControllerMap();

// Parse one config file. On any problem (unreadable file, unsupported section,
// unknown button/token name, malformed line) `err` is set and the result is
// the built-in default map with source "defaults (...)".
ControllerMap ParseControllerMapFile(const std::string &path, std::string &err);

// Write a config file (creates the parent directory when needed). All 16
// buttons are written explicitly (unbound as '-').
bool SaveControllerMapFile(const ControllerMap &map, const std::string &path, std::string &err);

// Default config location, relative to the current working directory.
std::string DefaultConfigPath();

// Load order: envPath (used only when non-empty and the file exists) >
// DefaultConfigPath() (when it exists) > built-in defaults. Never fails;
// `status` receives the same text as the returned map's `source`.
ControllerMap LoadControllerMap(const std::string &envPath, std::string &status);

// Process-wide effective map (lazy singleton, loaded once). The runner HID
// backend reads it on every pad poll; PSPadBackend warms it up at construction
// so the load happens (and can be logged) before the first poll.
const ControllerMap &EffectiveControllerMap();

// Index helpers (-1 when unknown). Names/tokens match case-insensitively.
int Ps2ButtonIndexByName(const std::string &name);
int HostInputIndexByToken(const std::string &token);

// "A", "A, B" or "unbound" for one PS2 button.
std::string FormatBindings(const ControllerMap &map, int buttonIndex);

} // namespace hokuto_input

#endif // PS2_CONTROLLER_MAP_H