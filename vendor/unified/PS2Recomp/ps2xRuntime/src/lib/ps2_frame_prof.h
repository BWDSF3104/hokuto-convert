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

    // PS2X_SAVE_PROFILE=1: save / EE-timer breakdown probe (perf item1, 2026-12-16).
    // Probe-only instrumentation for the dedicated probe build; remove before any
    // judgment (Release LTCG) build. Counters are relaxed atomics; dump is a
    // one-shot end-of-run block ([save-prof]) so no per-frame writes occur.
    bool saveProfileEnabled();
    void dumpSaveProfile();
    // Battle-entry snapshot (session established): the dump reports the
    // battle-window delta (end - snapshot) so per-frame call rates exclude
    // the boot/state-load frames.
    void markSaveProfileBattleEntry();

    extern std::atomic<uint64_t> gSaveFullCalls;
    extern std::atomic<uint64_t> gSaveFullNs;
    extern std::atomic<uint64_t> gSaveDeltaCalls;
    extern std::atomic<uint64_t> gSaveDeltaDirtyNs;
    extern std::atomic<uint64_t> gSaveDeltaRemainderNs;
    extern std::atomic<uint64_t> gSaveDirtyPagesTotal;
    extern std::atomic<uint64_t> gSaveDirtyPagesMax;

    // saveStateRemainder section indices (order matches the save code path).
    enum
    {
        kRemScratchpad = 0,
        kRemIopRam,
        kRemGsVram,
        kRemGsRegs,
        kRemEeTimers,
        kRemTlb,
        kRemIoRegisters,
        kRemVuCodeData,
        kRemCodeRegions,
        kRemRngCpuHeap,
        kRemTransient,
        kRemRpcSifAudio,
        kRemVuInterpreter,
        kRemIopSubsystem,
        kRemScheduler,
        kRemSectionCount
    };
    extern std::atomic<uint64_t> gRemSectNs[kRemSectionCount];

    // advanceEeTimers: every call counted; phase timing sampled (1 of 61 calls).
    extern std::atomic<uint64_t> gEeTimerCalls;
    extern std::atomic<uint64_t> gEeTimerSamples;
    extern std::atomic<uint64_t> gEeTimerTotalNs;
    extern std::atomic<uint64_t> gEeTimerIpuNs;
    extern std::atomic<uint64_t> gEeTimerGifNs;
    extern std::atomic<uint64_t> gEeTimerLoopNs;
    extern std::atomic<uint64_t> gCheckpointDueCalls;
    extern std::atomic<uint64_t> gAdvanceGuestCycleCalls;
    extern std::atomic<uint64_t> gAdvanceGuestCycleSum;

    // C1 build 2: flush R counters (defined in ps2_memory.cpp; array size matches
    // PS2Memory::EeTimerFlushTrigger::kEeTimerFlushTriggerCount = 6).
    extern std::atomic<uint64_t> gEeLazyFlushByTrigger[6];
    extern std::atomic<uint64_t> gEeLazyFlushEmpty;
    extern std::atomic<uint64_t> gEeLazyFlushAppliedCycles;
    extern std::atomic<uint64_t> gEeLazyFlushNs;

    // Step-decomposition probe (perf item1 deep, 2026-12-16): dispatch frequency
    // (per-instruction store/dispatch candidate) + IOP-flush sampled cost (IOP
    // batch / checkpoint-path candidate). Counters are relaxed atomics; IOP-flush
    // timing samples 1 of 61 calls. Probe-only; remove before judgment build.
    extern std::atomic<uint64_t> gDispatchCalls;
    extern std::atomic<uint64_t> gIopFlushCalls;
    extern std::atomic<uint64_t> gIopFlushNs;
    extern std::atomic<uint64_t> gIopFlushSamples;

    // Battle-entry shadow snapshot (all-zero = never marked).
    struct SaveProfileSnapshot
    {
        uint64_t eeTimerCalls = 0;
        uint64_t checkpointCalls = 0;
        uint64_t agCalls = 0;
        uint64_t agSum = 0;
        uint64_t saveDeltaCalls = 0;
        uint64_t saveFullCalls = 0;
        uint64_t remNs[kRemSectionCount] = {};
        // Step-decomposition (deep, 2026-12-16):
        uint64_t dispatchCalls = 0;
        uint64_t iopFlushCalls = 0;
        uint64_t iopFlushNs = 0;
        uint64_t iopFlushSamples = 0;
    };
    extern SaveProfileSnapshot gSaveProfileBattle;

    // Windows CPU-time sampling (implemented in ps2_frame_prof.cpp so this
    // header and ps2_runtime.cpp stay free of windows.h). proc100ns/game100ns
    // are kernel+user 100ns units for the whole process / the game thread;
    // gameThread may be null (game100ns then stays 0).
    bool sampleCpu(uint64_t *proc100ns, uint64_t *game100ns, void *gameThread);
}

#define PS2X_PROF_VIFGIF ps2FrameProf::ScopedNs _ps2ProfVifGif(&ps2FrameProf::gVifGifNs, ps2FrameProf::tVifGifDepth)
#define PS2X_PROF_GS ps2FrameProf::ScopedNs _ps2ProfGs(&ps2FrameProf::gGsCallerNs, ps2FrameProf::tGsDepth)