#include "runtime/ps2_hid_pad_backend.h"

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
    constexpr uint16_t PAD_LEFT = 0x0080u;
    constexpr uint16_t PAD_DOWN = 0x0040u;
    constexpr uint16_t PAD_RIGHT = 0x0020u;
    constexpr uint16_t PAD_UP = 0x0010u;
    constexpr uint16_t PAD_START = 0x0008u;
    constexpr uint16_t PAD_R3 = 0x0004u;
    constexpr uint16_t PAD_L3 = 0x0002u;
    constexpr uint16_t PAD_SELECT = 0x0001u;
    constexpr uint16_t PAD_SQUARE = 0x8000u;
    constexpr uint16_t PAD_CROSS = 0x4000u;
    constexpr uint16_t PAD_CIRCLE = 0x2000u;
    constexpr uint16_t PAD_TRIANGLE = 0x1000u;
    constexpr uint16_t PAD_R1 = 0x0800u;
    constexpr uint16_t PAD_L1 = 0x0400u;
    constexpr uint16_t PAD_R2 = 0x0200u;
    constexpr uint16_t PAD_L2 = 0x0100u;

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
    // SDL_GameControllerGetButton always returns 0 — real presses never reach the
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

    auto press = [&](SDL_GameControllerButton button, uint16_t mask)
    {
        if (SDL_GameControllerGetButton(controller, button) == 1)
        {
            btns = static_cast<uint16_t>(btns & ~mask);
        }
    };

    press(SDL_CONTROLLER_BUTTON_DPAD_UP, PAD_UP);
    press(SDL_CONTROLLER_BUTTON_DPAD_DOWN, PAD_DOWN);
    press(SDL_CONTROLLER_BUTTON_DPAD_LEFT, PAD_LEFT);
    press(SDL_CONTROLLER_BUTTON_DPAD_RIGHT, PAD_RIGHT);
    press(SDL_CONTROLLER_BUTTON_X, PAD_SQUARE);
    press(SDL_CONTROLLER_BUTTON_A, PAD_CROSS);
    press(SDL_CONTROLLER_BUTTON_B, PAD_CIRCLE);
    press(SDL_CONTROLLER_BUTTON_Y, PAD_TRIANGLE);
    auto pressAxis = [&](SDL_GameControllerAxis axis, uint16_t mask)
    {
        if (SDL_GameControllerGetAxis(controller, axis) > 8000)
        {
            btns = static_cast<uint16_t>(btns & ~mask);
        }
    };

    press(SDL_CONTROLLER_BUTTON_LEFTSHOULDER, PAD_L1);
    press(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, PAD_R1);
    pressAxis(SDL_CONTROLLER_AXIS_TRIGGERLEFT, PAD_L2);
    pressAxis(SDL_CONTROLLER_AXIS_TRIGGERRIGHT, PAD_R2);
    press(SDL_CONTROLLER_BUTTON_BACK, PAD_SELECT);
    press(SDL_CONTROLLER_BUTTON_START, PAD_START);
    press(SDL_CONTROLLER_BUTTON_LEFTSTICK, PAD_L3);
    press(SDL_CONTROLLER_BUTTON_RIGHTSTICK, PAD_R3);

    lx = axisToByte(axisToFloat(SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_LEFTX)));
    ly = axisToByte(axisToFloat(SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_LEFTY)));
    rx = axisToByte(axisToFloat(SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_RIGHTX)));
    ry = axisToByte(axisToFloat(SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_RIGHTY)));

    // Keep the controller open (not closed per read); it is closed in the
    // destructor or when the device is lost.
    return true;
#endif
}
