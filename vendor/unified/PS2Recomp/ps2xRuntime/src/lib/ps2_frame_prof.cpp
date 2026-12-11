// Windows-only CPU-time sampling for PS2X_FRAME_PROF (optimization directive
// 2026-12-11). Isolated in its own TU so ps2_runtime.cpp does not need
// windows.h (name collisions there: CloseWindow, min/max macros, intrin
// redefinitions). Picked up by the kernel GLOB_RECURSE CONFIGURE_DEPENDS.
#include <windows.h>

#include "ps2_frame_prof.h"

namespace ps2FrameProf
{
    // Definitions live here (global namespace): ps2_runtime.cpp wraps its code
    // in an anonymous namespace, so defining them there would create a
    // different ::ps2FrameProf and leave the header's externs unresolved.
    std::atomic<uint64_t> gVifGifNs{0};
    std::atomic<uint64_t> gGsCallerNs{0};
    thread_local uint32_t tVifGifDepth = 0;
    thread_local uint32_t tGsDepth = 0;

    bool sampleCpu(uint64_t *proc100ns, uint64_t *game100ns, void *gameThread)
    {
        if (proc100ns != nullptr) *proc100ns = 0u;
        if (game100ns != nullptr) *game100ns = 0u;
        const auto ft100 = [](const FILETIME &f)
        {
            return (static_cast<uint64_t>(f.dwHighDateTime) << 32) | f.dwLowDateTime;
        };
        FILETIME a, b, c, d;
        if (GetProcessTimes(GetCurrentProcess(), &a, &b, &c, &d))
        {
            if (proc100ns != nullptr) *proc100ns = ft100(c) + ft100(d);
        }
        if (gameThread != nullptr &&
            GetThreadTimes(static_cast<HANDLE>(gameThread), &a, &b, &c, &d))
        {
            if (game100ns != nullptr) *game100ns = ft100(c) + ft100(d);
        }
        return true;
    }
}