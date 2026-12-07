#include "runtime/ps2_hid_pad_backend.h"
#include "runtime/ps2_controller_map.h"

#include "ps2_log.h"

#include <cstdint>
#include <string>

#ifndef PS2X_HID_PAD_BACKEND
#define PS2X_HID_PAD_BACKEND 0
#endif

#if PS2X_HID_PAD_BACKEND
#include <SDL.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#endif

namespace
{
    // PS2 button masks live in runtime/ps2_controller_map.h (kPs2Buttons) since
    // Outlook 3; this TU only resolves host tokens and clears response bits.
    constexpr uint8_t kPadStickCenter = 0x80;

#if PS2X_HID_PAD_BACKEND
    float axisToFloat(int axis)
    {
        if (axis > 5000)
        {
            return static_cast<float>(axis - 5000) / 27767.0f;
        }
        if (axis < -5000)
        {
            return static_cast<float>(axis + 5000) / 27767.0f;
        }
        return 0.0f;
    }

    uint8_t axisToByte(float axis)
    {
        if (axis < -1.0f)
            axis = -1.0f;
        if (axis > 1.0f)
            axis = 1.0f;
        return static_cast<uint8_t>(128 + axis * 127.0f);
    }

    std::string controllerFamily(uint16_t vendorId, uint16_t productId)
    {
        if (vendorId == 0x054Cu)
        {
            switch (productId)
            {
            case 0x05C4u:
            case 0x09CCu:
                return "DS4-candidate";
            case 0x09CEu:
                return "DualSense-candidate";
            case 0x09DFu:
                return "DualSenseEdge-candidate";
            default:
                return "Sony-candidate";
            }
        }
        return "unknown-vendor";
    }
#endif
}

#if PS2X_HID_PAD_BACKEND
namespace
{
    struct SdlPadBackend
    {
        // Per-port controller state (port 0 = P1, port 1 = P2). The previous
        // design kept a single open handle and ignored the requested port, so
        // every scePadRead port returned the same device and P1 input mirrored
        // onto P2 (the enemy driven by the same pad). Each port now selects its
        // own SDL instance and keeps its own handle; a port with no distinct
        // device reports disconnected instead of borrowing the P1 pad.
        static constexpr int kPortCount = 2;
        SDL_GameController *controllers[kPortCount] = {nullptr, nullptr};
        int selectedInstanceByPort[kPortCount] = {-1, -1};
        std::string selectionSourceByPort[kPortCount] = {"none", "none"};
        std::string identity = "none";
        uint16_t vendorId = 0;
        uint16_t productId = 0;
        // Device selection (Backlog 3). selectionSource records how the current
        // device was chosen ("fallback" / "env-vidpid" / "env-index" / "none")
        // so a change of the choice is logged once. probeHandles caches raw
        // SDL_Joystick handles (indexed by SDL joystick instance) used only to
        // read VID/PID for the PS2X_PAD_CONTROLLER_VID_PID filter; keeping them
        // open avoids per-read open/close churn. SDL ref-counts joystick handles,
        // so a handle shared with the open GameController stays valid until both
        // sides close it.
        std::vector<SDL_Joystick *> probeHandles;
    };

    // Host-token resolution (Outlook 3): maps a token from
    // hokuto_input::kHostInputs to an SDL gamepad input. The ids mirror
    // SDL_GameControllerButton / SDL_GameControllerAxis of the pinned SDL2
    // build; `isAxis` selects the getter (triggers are axes). Every token in
    // kHostInputs must appear here; a missing token is skipped with a one-time
    // warning at poll time (drift guard between module and SDL table).
    struct SdlBindingEntry
    {
        const char *token;
        bool isAxis;
        int id;
    };

    const SdlBindingEntry *FindSdlBinding(const std::string &token)
    {
        static const SdlBindingEntry kTable[] = {
            {"DPAD_UP", false, SDL_CONTROLLER_BUTTON_DPAD_UP},
            {"DPAD_DOWN", false, SDL_CONTROLLER_BUTTON_DPAD_DOWN},
            {"DPAD_LEFT", false, SDL_CONTROLLER_BUTTON_DPAD_LEFT},
            {"DPAD_RIGHT", false, SDL_CONTROLLER_BUTTON_DPAD_RIGHT},
            {"A", false, SDL_CONTROLLER_BUTTON_A},
            {"B", false, SDL_CONTROLLER_BUTTON_B},
            {"X", false, SDL_CONTROLLER_BUTTON_X},
            {"Y", false, SDL_CONTROLLER_BUTTON_Y},
            {"L1", false, SDL_CONTROLLER_BUTTON_LEFTSHOULDER},
            {"R1", false, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER},
            {"L2", true, SDL_CONTROLLER_AXIS_TRIGGERLEFT},
            {"R2", true, SDL_CONTROLLER_AXIS_TRIGGERRIGHT},
            {"L3", false, SDL_CONTROLLER_BUTTON_LEFTSTICK},
            {"R3", false, SDL_CONTROLLER_BUTTON_RIGHTSTICK},
            {"SELECT", false, SDL_CONTROLLER_BUTTON_BACK},
            {"START", false, SDL_CONTROLLER_BUTTON_START},
        };
        for (const SdlBindingEntry &entry : kTable)
        {
            if (token == entry.token)
                return &entry;
        }
        return nullptr;
    }

    // -----------------------------------------------------------------------
    // Device selection via environment (Backlog 3).
    //
    // PS2X_PAD_CONTROLLER_VID_PID selects a controller by USB VID:PID (hex,
    // "VID:PID", optional 0x prefix), which is stable across enumeration
    // systems and does not depend on plug-in order. PS2X_PAD_CONTROLLER_INDEX
    // selects by SDL joystick instance number. VID:PID takes precedence; when
    // it is unset, invalid, or matches no attached game controller, selection
    // falls back to the legacy "first game controller found" behavior so
    // existing setups are unchanged.
    // -----------------------------------------------------------------------
    struct DeviceSelectionRequest
    {
        bool hasVidPid = false;
        uint16_t vid = 0;
        uint16_t pid = 0;
        bool hasIndex = false;
        int index = -1;
    };

    std::string FormatVidPid(uint16_t vid, uint16_t pid)
    {
        char buf[16];
        std::snprintf(buf, sizeof(buf), "%04X:%04X",
                      static_cast<unsigned>(vid), static_cast<unsigned>(pid));
        return std::string(buf);
    }

    // Parse "VID:PID" (hex, optional 0x prefix) into 16-bit values. Rejects
    // malformed input (missing separator, non-hex characters, out of range).
    bool ParseVidPid(const char *text, uint16_t &vid, uint16_t &pid)
    {
        if (text == nullptr)
        {
            return false;
        }
        const char *colon = std::strchr(text, ':');
        if (colon == nullptr)
        {
            return false;
        }
        const std::string vidText(text, colon);
        const std::string pidText(colon + 1);
        if (vidText.empty() || pidText.empty())
        {
            return false;
        }
        char *end = nullptr;
        const long vidVal = std::strtol(vidText.c_str(), &end, 16);
        if (end == nullptr || *end != '\0' || vidVal < 0 || vidVal > 0xFFFF)
        {
            return false;
        }
        end = nullptr;
        const long pidVal = std::strtol(pidText.c_str(), &end, 16);
        if (end == nullptr || *end != '\0' || pidVal < 0 || pidVal > 0xFFFF)
        {
            return false;
        }
        vid = static_cast<uint16_t>(vidVal);
        pid = static_cast<uint16_t>(pidVal);
        return true;
    }

    bool ParseControllerIndex(const char *text, int &index)
    {
        if (text == nullptr)
        {
            return false;
        }
        char *end = nullptr;
        const long val = std::strtol(text, &end, 10);
        if (end == nullptr || *end != '\0' || val < 0)
        {
            return false;
        }
        index = static_cast<int>(val);
        return true;
    }

    // Parsed once (static) on first use; an invalid env value is logged a single
    // time and ignored (selection then falls back).
    const DeviceSelectionRequest &DeviceSelectionRequestFromEnv()
    {
        static const DeviceSelectionRequest request = []
        {
            DeviceSelectionRequest r;
            if (const char *vidPid = std::getenv("PS2X_PAD_CONTROLLER_VID_PID"))
            {
                if (vidPid[0] != '\0')
                {
                    if (ParseVidPid(vidPid, r.vid, r.pid))
                    {
                        r.hasVidPid = true;
                    }
                    else
                    {
                        RUNTIME_LOG("[pad-hid] status=env-invalid var=PS2X_PAD_CONTROLLER_VID_PID value=\""
                                    << vidPid << "\" (ignored)\n");
                    }
                }
            }
            if (const char *idx = std::getenv("PS2X_PAD_CONTROLLER_INDEX"))
            {
                if (idx[0] != '\0')
                {
                    int parsed = -1;
                    if (ParseControllerIndex(idx, parsed))
                    {
                        r.hasIndex = true;
                        r.index = parsed;
                    }
                    else
                    {
                        RUNTIME_LOG("[pad-hid] status=env-invalid var=PS2X_PAD_CONTROLLER_INDEX value=\""
                                    << idx << "\" (ignored)\n");
                    }
                }
            }
            return r;
        }();
        return request;
    }

    // Ensure a cached raw joystick handle for `instance` and read its VID/PID.
    // Returns false when the device cannot be opened (caller skips it). The
    // handle is cached in backend->probeHandles so repeated reads do not churn
    // RawInput registration. SDL_JoystickOpen is ref-counted, so this is safe
    // even when the same instance is also open as an SDL_GameController.
    bool ReadInstanceVidPid(SdlPadBackend *backend, int instance, uint16_t &vid, uint16_t &pid)
    {
        if (backend == nullptr || instance < 0 ||
            static_cast<size_t>(instance) >= backend->probeHandles.size())
        {
            return false;
        }
        SDL_Joystick *probe = backend->probeHandles[instance];
        if (probe != nullptr && !SDL_JoystickGetAttached(probe))
        {
            SDL_JoystickClose(probe);
            probe = nullptr;
            backend->probeHandles[instance] = nullptr;
        }
        if (probe == nullptr)
        {
            probe = SDL_JoystickOpen(instance);
            if (probe == nullptr)
            {
                return false;
            }
            backend->probeHandles[instance] = probe;
        }
        vid = static_cast<uint16_t>(SDL_JoystickGetVendor(probe));
        pid = static_cast<uint16_t>(SDL_JoystickGetProduct(probe));
        return true;
    }
}
#endif

PSPadHidBackend::PSPadHidBackend()
{
#if PS2X_HID_PAD_BACKEND
    auto *backend = new SdlPadBackend();
    if (SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER) == 0)
    {
        m_context = backend;
        m_initialized = true;
    }
    else
    {
        delete backend;
        m_initialized = false;
    }
#endif
}

PSPadHidBackend::~PSPadHidBackend()
{
#if PS2X_HID_PAD_BACKEND
    if (m_initialized)
    {
        auto *backend = static_cast<SdlPadBackend *>(m_context);
        if (backend)
        {
            for (SDL_Joystick *probe : backend->probeHandles)
            {
                if (probe)
                {
                    SDL_JoystickClose(probe);
                }
            }
            backend->probeHandles.clear();
            for (int p = 0; p < SdlPadBackend::kPortCount; ++p)
            {
                if (backend->controllers[p])
                {
                    SDL_GameControllerClose(backend->controllers[p]);
                    backend->controllers[p] = nullptr;
                }
            }
        }
        SDL_QuitSubSystem(SDL_INIT_GAMECONTROLLER);
    }
    delete static_cast<SdlPadBackend *>(m_context);
    m_context = nullptr;
#endif
}

bool PSPadHidBackend::initialized() const
{
    return m_initialized;
}

int PSPadHidBackend::controllerCount() const
{
    return m_controllerCount;
}

bool PSPadHidBackend::readController(int port, uint16_t &btns, uint8_t &rx, uint8_t &ry, uint8_t &lx, uint8_t &ly,
                                     std::string &identity, int &controllerCount)
{
    btns = 0xFFFFu;
    rx = ry = lx = ly = kPadStickCenter;

#if !PS2X_HID_PAD_BACKEND
    identity = "disabled";
    controllerCount = 0;
    return false;
#else
    auto *backend = static_cast<SdlPadBackend *>(m_context);
    if (!backend)
    {
        identity = "uninitialized";
        controllerCount = 0;
        return false;
    }
    if (port < 0 || port >= SdlPadBackend::kPortCount)
    {
        identity = "bad-port";
        controllerCount = 0;
        return false;
    }

    // Pump SDL events so HID reports (WM_INPUT etc.) are processed and joystick /
    // button state is refreshed. Without pumping, button state stays at the value
    // captured when the controller was opened (all released) and
    // SDL_GameControllerGetButton always returns 0 - real presses never reach the
    // guest. This is the fix for DualSense Edge btns stuck at 0xffff.
    SDL_Event sdlEvent;
    while (SDL_PollEvent(&sdlEvent))
    {
    }

    SDL_GameControllerUpdate();

    const int numJoysticks = SDL_NumJoysticks();

    // Maintain the raw joystick probe handle cache (Backlog 3): grow/shrink to
    // the current device count and drop handles whose device detached, so the
    // VID/PID env scan below reads from cached handles instead of churning
    // RawInput registration every frame.
    if (static_cast<int>(backend->probeHandles.size()) > numJoysticks)
    {
        for (size_t i = static_cast<size_t>(numJoysticks); i < backend->probeHandles.size(); ++i)
        {
            if (backend->probeHandles[i])
            {
                SDL_JoystickClose(backend->probeHandles[i]);
            }
        }
        backend->probeHandles.resize(static_cast<size_t>(numJoysticks));
    }
    else if (static_cast<int>(backend->probeHandles.size()) < numJoysticks)
    {
        backend->probeHandles.resize(static_cast<size_t>(numJoysticks), nullptr);
    }
    for (int i = 0; i < numJoysticks; ++i)
    {
        SDL_Joystick *probe = backend->probeHandles[i];
        if (probe != nullptr && !SDL_JoystickGetAttached(probe))
        {
            SDL_JoystickClose(probe);
            backend->probeHandles[i] = nullptr;
        }
    }

    int count = 0;
    int firstFound = -1;
    std::vector<int> gameInstances;
    gameInstances.reserve(static_cast<size_t>(numJoysticks));
    for (int instance = 0; instance < numJoysticks; ++instance)
    {
        if (!SDL_IsGameController(instance))
        {
            continue;
        }
        ++count;
        gameInstances.push_back(instance);
        if (firstFound < 0)
        {
            firstFound = instance;
        }
    }

    m_controllerCount = count;
    controllerCount = count;

    // Device selection (Backlog 3): PS2X_PAD_CONTROLLER_VID_PID takes
    // precedence, then PS2X_PAD_CONTROLLER_INDEX. Unset / invalid / no-match
    // falls back to the legacy "first game controller found" behavior.
    const DeviceSelectionRequest &request = DeviceSelectionRequestFromEnv();
    int selected = -1;
    const char *selectionSource = "fallback";
    if (request.hasVidPid)
    {
        for (int instance = 0; instance < numJoysticks; ++instance)
        {
            if (!SDL_IsGameController(instance))
            {
                continue;
            }
            uint16_t vid = 0;
            uint16_t pid = 0;
            if (!ReadInstanceVidPid(backend, instance, vid, pid))
            {
                continue;
            }
            if (vid == request.vid && pid == request.pid)
            {
                selected = instance;
                selectionSource = "env-vidpid";
                break;
            }
        }
    }
    if (selected < 0 && request.hasIndex)
    {
        if (request.index >= 0 && request.index < numJoysticks && SDL_IsGameController(request.index))
        {
            selected = request.index;
            selectionSource = "env-index";
        }
    }
    if (selected < 0)
    {
        selected = firstFound;
        selectionSource = "fallback";
    }

    // Port mapping: port 0 keeps the VID:PID/INDEX/fallback device above. For
    // port >= 1 pick the first game-controller instance that is NOT the port-0
    // device so the two ports never share one pad. With a single controller the
    // secondary stays -1 and this port reports disconnected (selected < 0 below)
    // instead of mirroring P1. `selected` is recomputed every call, so the
    // exclusion is correct regardless of which port the guest reads first.
    if (port > 0)
    {
        int secondary = -1;
        for (int inst : gameInstances)
        {
            if (inst != selected)
            {
                secondary = inst;
                break;
            }
        }
        selected = secondary;
        selectionSource = (selected >= 0) ? "port-secondary" : "none";
    }

    if (selected < 0)
    {
        if (backend->controllers[port])
        {
            SDL_GameControllerClose(backend->controllers[port]);
            backend->controllers[port] = nullptr;
        }
        backend->selectedInstanceByPort[port] = -1;
        backend->selectionSourceByPort[port] = "none";
        backend->identity = "none";
        identity = backend->identity;
        return false;
    }

    // Log the selection when it changes (instance or source), so the chosen
    // device and whether it came from the env vars or the fallback are
    // observable in the runner log.
    if (selected != backend->selectedInstanceByPort[port] ||
        std::string(selectionSource) != backend->selectionSourceByPort[port])
    {
        uint16_t logVid = 0;
        uint16_t logPid = 0;
        const bool haveVidPid = ReadInstanceVidPid(backend, selected, logVid, logPid);
        const char *rawName = SDL_JoystickNameForIndex(selected);
        std::string reqSuffix;
        if (request.hasVidPid)
        {
            reqSuffix += " requested-vidpid=" + FormatVidPid(request.vid, request.pid);
        }
        if (request.hasIndex)
        {
            reqSuffix += " requested-index=" + std::to_string(request.index);
        }
        RUNTIME_LOG("[pad-hid] status=select port=" << port
                  << " instance=" << selected
                  << " vidpid=" << (haveVidPid ? FormatVidPid(logVid, logPid) : std::string("unknown"))
                  << " name=\"" << (rawName ? rawName : "unknown") << "\""
                  << " source=" << selectionSource
                  << reqSuffix << "\n");
        backend->selectionSourceByPort[port] = selectionSource;
    }

    // Keep the controller open across reads (re-open only on first detection or
    // when the selected instance changes). Per-read open/close churns RawInput
    // registration and drops button-state updates; a persistent handle lets the
    // pumped events above keep button state current.
    if (!backend->controllers[port] || backend->selectedInstanceByPort[port] != selected)
    {
        if (backend->controllers[port])
        {
            SDL_GameControllerClose(backend->controllers[port]);
            backend->controllers[port] = nullptr;
        }
        backend->controllers[port] = SDL_GameControllerOpen(selected);
        backend->selectedInstanceByPort[port] = selected;
    }

    SDL_GameController *controller = backend->controllers[port];
    if (!controller)
    {
        backend->identity = "open-failed";
        identity = backend->identity;
        return false;
    }

    const uint16_t vendorId = static_cast<uint16_t>(SDL_GameControllerGetVendor(controller));
    const uint16_t productId = static_cast<uint16_t>(SDL_GameControllerGetProduct(controller));
    const char *rawName = SDL_GameControllerName(controller);
    const std::string name = rawName ? rawName : "unknown";

    backend->vendorId = vendorId;
    backend->productId = productId;
    backend->identity = controllerFamily(vendorId, productId) +
                        " vendor=" + std::to_string(vendorId) +
                        " product=" + std::to_string(productId) +
                        " name=" + name;
    identity = backend->identity;

    // Outlook 3: apply the controller map (config file or built-in defaults)
    // instead of the previously hardcoded SDL->PS2 table. The default map
    // reproduces the old bindings exactly (DPad->D-Pad, A/B/X/Y->Cross/Circle/
    // Square/Triangle, shoulders->L1/R1, trigger axes->L2/R2, stick clicks->
    // L3/R3, Back->Select, Start->Start), so guest-visible behavior is
    // unchanged unless the user rebinds inputs in the launcher.
    const auto &map = hokuto_input::EffectiveControllerMap();
    for (int i = 0; i < hokuto_input::kPs2ButtonCount; ++i)
    {
        for (const std::string &token : map.bindings[i])
        {
            const SdlBindingEntry *binding = FindSdlBinding(token);
            if (binding == nullptr)
            {
                static bool gapLogged = false;
                if (!gapLogged)
                {
                    gapLogged = true;
                    RUNTIME_LOG("[pad-map] status=token-gap token=" << token << " skipped\n");
                }
                continue;
            }

            bool pressed = false;
            if (binding->isAxis)
            {
                // Triggers are analog axes: pressed when fully pulled
                // (same >8000 threshold as the pre-Outlook-3 pressAxis path).
                pressed = SDL_GameControllerGetAxis(controller,
                                                    static_cast<SDL_GameControllerAxis>(binding->id)) > 8000;
            }
            else
            {
                pressed = SDL_GameControllerGetButton(controller,
                                                      static_cast<SDL_GameControllerButton>(binding->id)) == 1;
            }
            if (pressed)
            {
                btns = static_cast<uint16_t>(btns & ~hokuto_input::kPs2Buttons[i].mask);
            }
        }
    }

    lx = axisToByte(axisToFloat(SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_LEFTX)));
    ly = axisToByte(axisToFloat(SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_LEFTY)));
    rx = axisToByte(axisToFloat(SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_RIGHTX)));
    ry = axisToByte(axisToFloat(SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_RIGHTY)));

    // Keep the controller open (not closed per read); it is closed in the
    // destructor or when the device is lost.
    return true;
#endif
}
