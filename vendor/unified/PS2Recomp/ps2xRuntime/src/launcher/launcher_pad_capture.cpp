#include "launcher_pad_capture.h"

#include <cstdint>
#include <cstdio>
#include <string>

#if defined(PS2X_LAUNCHER_PAD_CAPTURE)
#include <SDL.h>
#include "runtime/ps2_sdl_bindings.h"
#endif

namespace hokuto_launcher
{

#if defined(PS2X_LAUNCHER_PAD_CAPTURE)
namespace
{
    struct CaptureState
    {
        // Cached open handle so repeated polls do not churn device open/close.
        SDL_GameController *controller = nullptr;
        std::string controllerVidPid; // VID:PID of the cached handle ("", unknown)
        std::string desiredVidPid;    // vidPid the cache currently satisfies
        bool sdlOwned = false;        // true when PadCaptureInit initialized SDL
    };

    CaptureState g_capture;

    std::string FormatVidPid(uint16_t vid, uint16_t pid)
    {
        char buf[16];
        std::snprintf(buf, sizeof(buf), "%04X:%04X",
                      static_cast<unsigned>(vid), static_cast<unsigned>(pid));
        return std::string(buf);
    }

    bool IEquals(const std::string &a, const std::string &b)
    {
        if (a.size() != b.size())
            return false;
        for (size_t i = 0; i < a.size(); ++i)
        {
            char ca = a[i];
            char cb = b[i];
            if (ca >= 'a' && ca <= 'z') ca = static_cast<char>(ca - 32);
            if (cb >= 'a' && cb <= 'z') cb = static_cast<char>(cb - 32);
            if (ca != cb)
                return false;
        }
        return true;
    }

    // Read a joystick instance's VID:PID by opening it as a game controller.
    // Returns false (and leaves `out` empty) when the instance is not a game
    // controller or cannot be opened. The caller closes the handle when it is
    // not the one being kept.
    bool ReadInstanceVidPid(int instance, std::string &out, SDL_GameController *&opened)
    {
        opened = nullptr;
        if (instance < 0 || !SDL_IsGameController(instance))
            return false;
        SDL_GameController *c = SDL_GameControllerOpen(instance);
        if (!c)
            return false;
        opened = c;
        out = FormatVidPid(static_cast<uint16_t>(SDL_GameControllerGetVendor(c)),
                           static_cast<uint16_t>(SDL_GameControllerGetProduct(c)));
        return true;
    }

    // Pick the controller to poll and keep it open in the cache. Re-open only
    // when the requested vidPid changes or the cached device was lost, so the
    // common single-controller case does no per-poll work.
    void EnsureCaptureController(const std::string &vidPid)
    {
        const bool cacheValid = g_capture.controller != nullptr &&
                                SDL_GameControllerGetAttached(g_capture.controller) &&
                                g_capture.desiredVidPid == vidPid;
        if (cacheValid)
            return;

        if (g_capture.controller)
        {
            SDL_GameControllerClose(g_capture.controller);
            g_capture.controller = nullptr;
            g_capture.controllerVidPid.clear();
        }
        g_capture.desiredVidPid = vidPid;

        const int count = SDL_NumJoysticks();
        if (!vidPid.empty())
        {
            // Prefer the device matching vidPid (follows the runner selection).
            for (int i = 0; i < count; ++i)
            {
                std::string vidPidOfInstance;
                SDL_GameController *opened = nullptr;
                if (!ReadInstanceVidPid(i, vidPidOfInstance, opened))
                    continue;
                if (IEquals(vidPidOfInstance, vidPid))
                {
                    g_capture.controller = opened;
                    g_capture.controllerVidPid = vidPidOfInstance;
                    return;
                }
                SDL_GameControllerClose(opened);
            }
            // No match: fall through to the first controller below.
        }

        // First game controller (vidPid empty, or no VID:PID match).
        for (int i = 0; i < count; ++i)
        {
            std::string vidPidOfInstance;
            SDL_GameController *opened = nullptr;
            if (!ReadInstanceVidPid(i, vidPidOfInstance, opened))
                continue;
            g_capture.controller = opened;
            g_capture.controllerVidPid = vidPidOfInstance;
            return;
        }
    }

    // True when one bindable input of `binding` is active on `controller`.
    // Mirrors the runner HID backend read rules (shared kSdlBindings table).
    bool BindingActive(SDL_GameController *controller, const hokuto_input::SdlBinding &binding)
    {
        if (binding.kind == hokuto_input::kSdlBindTriggerAxis)
        {
            return SDL_GameControllerGetAxis(controller,
                                             static_cast<SDL_GameControllerAxis>(binding.id)) >
                   hokuto_input::kSdlTriggerThreshold;
        }
        if (binding.kind == hokuto_input::kSdlBindStickDir)
        {
            const int axisValue =
                SDL_GameControllerGetAxis(controller, static_cast<SDL_GameControllerAxis>(binding.id));
            return (axisValue * binding.polarity) > hokuto_input::kSdlStickDeadzone;
        }
        return SDL_GameControllerGetButton(controller,
                                           static_cast<SDL_GameControllerButton>(binding.id)) == 1;
    }
} // namespace
#endif // PS2X_LAUNCHER_PAD_CAPTURE

bool PadCaptureInit()
{
#if defined(PS2X_LAUNCHER_PAD_CAPTURE)
    if (!g_capture.sdlOwned)
    {
        if (SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER) != 0)
            return false;
        g_capture.sdlOwned = true;
    }
    return true;
#else
    return false;
#endif
}

void PadCaptureShutdown()
{
#if defined(PS2X_LAUNCHER_PAD_CAPTURE)
    if (g_capture.controller)
    {
        SDL_GameControllerClose(g_capture.controller);
        g_capture.controller = nullptr;
    }
    g_capture.controllerVidPid.clear();
    g_capture.desiredVidPid.clear();
    if (g_capture.sdlOwned)
    {
        SDL_QuitSubSystem(SDL_INIT_GAMECONTROLLER);
        g_capture.sdlOwned = false;
    }
#endif
}

int PadCaptureControllerCount()
{
#if defined(PS2X_LAUNCHER_PAD_CAPTURE)
    int count = 0;
    const int joysticks = SDL_NumJoysticks();
    for (int i = 0; i < joysticks; ++i)
    {
        if (SDL_IsGameController(i))
            ++count;
    }
    return count;
#else
    return 0;
#endif
}

bool PadCapturePoll(const std::string &vidPid, std::string &outToken)
{
#if defined(PS2X_LAUNCHER_PAD_CAPTURE)
    outToken.clear();
    if (!g_capture.sdlOwned)
        return false;

    // Refresh controller state. WM_INPUT for SDL's internal message window is
    // dispatched by the host app's message loop; these updates read it back.
    SDL_GameControllerUpdate();

    EnsureCaptureController(vidPid);
    SDL_GameController *controller = g_capture.controller;
    if (!controller)
        return false;

    for (int i = 0; i < hokuto_input::kSdlBindingCount; ++i)
    {
        const hokuto_input::SdlBinding &binding = hokuto_input::kSdlBindings[i];
        if (BindingActive(controller, binding))
        {
            outToken = binding.token;
            return true;
        }
    }
    return false;
#else
    (void)vidPid;
    (void)outToken;
    return false;
#endif
}

} // namespace hokuto_launcher