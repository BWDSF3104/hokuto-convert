#pragma once
// Env-gated per-subsystem wall-time accumulators for battle-window profiling
// (optimization directive 2026-12-11). PS2X_FRAME_PROF=1 enables; when the env
// is unset every ScopedNs is inert (no clock reads, no atomics), so the hot
// paths pay nothing in the default configuration. Nesting is tolerated: only
// the outermost span per thread per category accumulates, so wrapped call
// chains (e.g. pending transfers -> VIF interpreters) do not double-count.
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdlib>

namespace ps2FrameProf
{
    extern std::atomic<uint64_t> gVifGifNs;
    extern std::atomic<uint64_t> gGsCallerNs;

    inline bool enabled()
    {
        static const bool v = []()
        {
            const char *e = std::getenv("PS2X_FRAME_PROF");
            return e != nullptr && e[0] != '\0' && e[0] != '0';
        }();
        return v;
    }

    inline uint64_t nowNs()
    {
        return static_cast<uint64_t>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(
                std::chrono::steady_clock::now().time_since_epoch())
                .count());
    }

    struct ScopedNs
    {
        std::atomic<uint64_t> *const acc;
        uint32_t &depth;
        const bool on;
        uint64_t t0;
        ScopedNs(std::atomic<uint64_t> *a, uint32_t &d) : acc(a), depth(d), on(enabled()), t0(0u)
        {
            if (on && depth == 0u)
                t0 = nowNs();
            if (on)
                ++depth;
        }
        ~ScopedNs()
        {
            if (on)
            {
                --depth;
                if (depth == 0u)
                    acc->fetch_add(nowNs() - t0, std::memory_order_relaxed);
            }
        }
    };

    extern thread_local uint32_t tVifGifDepth;
    extern thread_local uint32_t tGsDepth;

    // Windows CPU-time sampling (implemented in ps2_frame_prof.cpp so this
    // header and ps2_runtime.cpp stay free of windows.h). proc100ns/game100ns
    // are kernel+user 100ns units for the whole process / the game thread;
    // gameThread may be null (game100ns then stays 0).
    bool sampleCpu(uint64_t *proc100ns, uint64_t *game100ns, void *gameThread);
}

#define PS2X_PROF_VIFGIF ps2FrameProf::ScopedNs _ps2ProfVifGif(&ps2FrameProf::gVifGifNs, ps2FrameProf::tVifGifDepth)
#define PS2X_PROF_GS ps2FrameProf::ScopedNs _ps2ProfGs(&ps2FrameProf::gGsCallerNs, ps2FrameProf::tGsDepth)