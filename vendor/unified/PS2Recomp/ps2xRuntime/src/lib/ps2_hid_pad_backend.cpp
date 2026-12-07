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
        int selectedInstance = -1;
        SDL_GameController *controller = nullptr;
        std::string identity = "none";
        uint16_t vendorId = 0;
        uint16_t productId = 0;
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
        if (backend && backend->controller)
        {
            SDL_GameControllerClose(backend->controller);
            backend->controller = nullptr;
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

bool PSPadHidBackend::readController(uint16_t &btns, uint8_t &rx, uint8_t &ry, uint8_t &lx, uint8_t &ly,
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

    int count = 0;
    int selected = -1;
    for (int instance = 0; instance < SDL_NumJoysticks(); ++instance)
    {
        if (!SDL_IsGameController(instance))
        {
            continue;
        }
        ++count;
        if (selected < 0)
        {
            selected = instance;
        }
    }

    m_controllerCount = count;
    controllerCount = count;

    if (selected < 0)
    {
        if (backend->controller)
        {
            SDL_GameControllerClose(backend->controller);
            backend->controller = nullptr;
        }
        backend->selectedInstance = -1;
        backend->identity = "none";
        identity = backend->identity;
        return false;
    }

    // Keep the controller open across reads (re-open only on first detection or
    // when the selected instance changes). Per-read open/close churns RawInput
    // registration and drops button-state updates; a persistent handle lets the
    // pumped events above keep button state current.
    if (!backend->controller || backend->selectedInstance != selected)
    {
        if (backend->controller)
        {
            SDL_GameControllerClose(backend->controller);
            backend->controller = nullptr;
        }
        backend->controller = SDL_GameControllerOpen(selected);
        backend->selectedInstance = selected;
    }

    SDL_GameController *controller = backend->controller;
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
