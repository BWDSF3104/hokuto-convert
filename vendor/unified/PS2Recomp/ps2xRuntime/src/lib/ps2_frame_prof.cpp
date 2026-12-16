// Windows-only CPU-time sampling for PS2X_FRAME_PROF (optimization directive
// 2026-12-11). Isolated in its own TU so ps2_runtime.cpp does not need
// windows.h (name collisions there: CloseWindow, min/max macros, intrin
// redefinitions). Picked up by the kernel GLOB_RECURSE CONFIGURE_DEPENDS.
#include <windows.h>

#include <cstdlib>
#include <iostream>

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

    // PS2X_SAVE_PROFILE probe counters (perf item1, 2026-12-16).
    std::atomic<uint64_t> gSaveFullCalls{0};
    std::atomic<uint64_t> gSaveFullNs{0};
    std::atomic<uint64_t> gSaveDeltaCalls{0};
    std::atomic<uint64_t> gSaveDeltaDirtyNs{0};
    std::atomic<uint64_t> gSaveDeltaRemainderNs{0};
    std::atomic<uint64_t> gSaveDirtyPagesTotal{0};
    std::atomic<uint64_t> gSaveDirtyPagesMax{0};
    std::atomic<uint64_t> gRemSectNs[kRemSectionCount];
    std::atomic<uint64_t> gEeTimerCalls{0};
    std::atomic<uint64_t> gEeTimerSamples{0};
    std::atomic<uint64_t> gEeTimerTotalNs{0};
    std::atomic<uint64_t> gEeTimerIpuNs{0};
    std::atomic<uint64_t> gEeTimerGifNs{0};
    std::atomic<uint64_t> gEeTimerLoopNs{0};
    std::atomic<uint64_t> gCheckpointDueCalls{0};
    std::atomic<uint64_t> gAdvanceGuestCycleCalls{0};
    std::atomic<uint64_t> gAdvanceGuestCycleSum{0};
    std::atomic<uint64_t> gDispatchCalls{0};
    std::atomic<uint64_t> gIopFlushCalls{0};
    std::atomic<uint64_t> gIopFlushNs{0};
    std::atomic<uint64_t> gIopFlushSamples{0};
    // C1 build 2 flush R counters (incremented in ps2_memory.cpp flushEeTimerCycles;
    // array size matches PS2Memory::EeTimerFlushTrigger::kEeTimerFlushTriggerCount).
    std::atomic<uint64_t> gEeLazyFlushByTrigger[6]{};
    std::atomic<uint64_t> gEeLazyFlushEmpty{0};
    std::atomic<uint64_t> gEeLazyFlushAppliedCycles{0};
    std::atomic<uint64_t> gEeLazyFlushNs{0};

    bool saveProfileEnabled()
    {
        static const bool v = []
        {
            const char *e = std::getenv("PS2X_SAVE_PROFILE");
            return e != nullptr && e[0] != '\0' && e[0] != '0';
        }();
        return v;
    }

    SaveProfileSnapshot gSaveProfileBattle;

    void markSaveProfileBattleEntry()
    {
        if (!saveProfileEnabled())
        {
            return;
        }
        gSaveProfileBattle.eeTimerCalls = gEeTimerCalls.load(std::memory_order_relaxed);
        gSaveProfileBattle.checkpointCalls = gCheckpointDueCalls.load(std::memory_order_relaxed);
        gSaveProfileBattle.agCalls = gAdvanceGuestCycleCalls.load(std::memory_order_relaxed);
        gSaveProfileBattle.agSum = gAdvanceGuestCycleSum.load(std::memory_order_relaxed);
        gSaveProfileBattle.saveDeltaCalls = gSaveDeltaCalls.load(std::memory_order_relaxed);
        gSaveProfileBattle.saveFullCalls = gSaveFullCalls.load(std::memory_order_relaxed);
        gSaveProfileBattle.dispatchCalls = gDispatchCalls.load(std::memory_order_relaxed);
        gSaveProfileBattle.iopFlushCalls = gIopFlushCalls.load(std::memory_order_relaxed);
        gSaveProfileBattle.iopFlushNs = gIopFlushNs.load(std::memory_order_relaxed);
        gSaveProfileBattle.iopFlushSamples = gIopFlushSamples.load(std::memory_order_relaxed);
        for (uint32_t i = 0; i < kRemSectionCount; ++i)
        {
            gSaveProfileBattle.remNs[i] = gRemSectNs[i].load(std::memory_order_relaxed);
        }
    }

    void dumpSaveProfile()
    {
        if (!saveProfileEnabled())
        {
            return;
        }
        const auto us = [](uint64_t ns, uint64_t n)
        {
            return n != 0u ? ns / n / 1000u : 0u;
        };
        const auto avgNs = [](uint64_t ns, uint64_t n)
        {
            return n != 0u ? ns / n : 0u;
        };
        // Clock-read calibration: average cost of one nowNs() pair delta, so the
        // sampled advanceEeTimers phases can be corrected (each phase interval
        // includes one nowNs() cost).
        uint64_t calibNs = 0u;
        {
            const uint64_t t0 = nowNs();
            uint64_t acc = 0u;
            for (uint32_t i = 0; i < 1024u; ++i)
            {
                const uint64_t a = nowNs();
                const uint64_t b = nowNs();
                acc += b - a;
                (void)a;
            }
            calibNs = acc / 1024u;
            const uint64_t t1 = nowNs();
            (void)t1;
            (void)t0;
        }
        const uint64_t fullCalls = gSaveFullCalls.load(std::memory_order_relaxed);
        const uint64_t deltaCalls = gSaveDeltaCalls.load(std::memory_order_relaxed);
        const uint64_t pagesTotal = gSaveDirtyPagesTotal.load(std::memory_order_relaxed);
        const uint64_t samples = gEeTimerSamples.load(std::memory_order_relaxed);
        const uint64_t timerCalls = gEeTimerCalls.load(std::memory_order_relaxed);
        const uint64_t ckCalls = gCheckpointDueCalls.load(std::memory_order_relaxed);
        const uint64_t agCalls = gAdvanceGuestCycleCalls.load(std::memory_order_relaxed);
        const uint64_t agSum = gAdvanceGuestCycleSum.load(std::memory_order_relaxed);
        std::cerr << "[save-prof] clock_pair_ns=" << calibNs << std::endl;
        std::cerr << "[save-prof] saveFull n=" << fullCalls
                  << " avg_us=" << us(gSaveFullNs.load(std::memory_order_relaxed), fullCalls)
                  << " | saveDelta n=" << deltaCalls
                  << " avg_us=" << us(gSaveDeltaCalls.load(std::memory_order_relaxed) != 0u
                                          ? (gSaveDeltaDirtyNs.load(std::memory_order_relaxed) +
                                             gSaveDeltaRemainderNs.load(std::memory_order_relaxed))
                                          : 0u,
                                      deltaCalls)
                  << " dirty_avg_us=" << us(gSaveDeltaDirtyNs.load(std::memory_order_relaxed), deltaCalls)
                  << " remainder_avg_us=" << us(gSaveDeltaRemainderNs.load(std::memory_order_relaxed), deltaCalls)
                  << " dirtyPages_avg=" << (deltaCalls ? pagesTotal / deltaCalls : 0u)
                  << " dirtyPages_max=" << gSaveDirtyPagesMax.load(std::memory_order_relaxed) << std::endl;
        static const char *const kNames[kRemSectionCount] = {
            "scratchpad", "iopRam", "gsVram", "gsRegs", "eeTimers", "tlb", "ioRegisters",
            "vuCodeData", "codeRegions", "rngCpuHeap", "transient", "rpcSifAudio",
            "vuInterpreter", "iopSubsystem", "scheduler"};
        std::cerr << "[save-prof] remainder sections us/save:";
        for (uint32_t i = 0; i < kRemSectionCount; ++i)
        {
            std::cerr << ' ' << kNames[i] << '='
                      << us(gRemSectNs[i].load(std::memory_order_relaxed), deltaCalls + fullCalls);
        }
        std::cerr << std::endl;
        std::cerr << "[save-prof] eeTimers calls=" << timerCalls
                  << " samples=" << samples
                  << " avg_ns total=" << avgNs(gEeTimerTotalNs.load(std::memory_order_relaxed), samples)
                  << " ipu=" << avgNs(gEeTimerIpuNs.load(std::memory_order_relaxed), samples)
                  << " gif=" << avgNs(gEeTimerGifNs.load(std::memory_order_relaxed), samples)
                  << " loop=" << avgNs(gEeTimerLoopNs.load(std::memory_order_relaxed), samples)
                  << " | checkpointDue n=" << ckCalls
                  << " advanceGuestCycles n=" << agCalls
                  << " cycles_avg=" << (agCalls ? agSum / agCalls : 0u) << std::endl;
        // C1 build 2: flush R counters (R = forced flushes, by trigger) + flush cost
        // (ns measured under SAVE_PROFILE). Threshold recomputation for the R model.
        {
            uint64_t lazyTotal = 0;
            for (uint32_t i = 0; i < 6; ++i)
            {
                lazyTotal += gEeLazyFlushByTrigger[i].load(std::memory_order_relaxed);
            }
            static const char *const kLazyTrigNames[6] = {"read", "write", "query", "vblank", "everyN", "process"};
            std::cerr << "[save-prof] eeLazyFlush total=" << lazyTotal
                      << " empty=" << gEeLazyFlushEmpty.load(std::memory_order_relaxed)
                      << " applied_cycles=" << gEeLazyFlushAppliedCycles.load(std::memory_order_relaxed)
                      << " flush_ns=" << gEeLazyFlushNs.load(std::memory_order_relaxed);
            for (uint32_t i = 0; i < 6; ++i)
            {
                std::cerr << ' ' << kLazyTrigNames[i] << '='
                          << gEeLazyFlushByTrigger[i].load(std::memory_order_relaxed);
            }
            std::cerr << std::endl;
        }
        // Battle-window delta (marked at session established / battle entry).
        if (gSaveProfileBattle.eeTimerCalls != 0u || gSaveProfileBattle.saveDeltaCalls != 0u)
        {
            const uint64_t bwTimerCalls = timerCalls - gSaveProfileBattle.eeTimerCalls;
            const uint64_t bwCkCalls = ckCalls - gSaveProfileBattle.checkpointCalls;
            const uint64_t bwAgCalls = agCalls - gSaveProfileBattle.agCalls;
            const uint64_t bwAgSum = agSum - gSaveProfileBattle.agSum;
            const uint64_t bwDelta = deltaCalls - gSaveProfileBattle.saveDeltaCalls;
            const uint64_t bwFull = fullCalls - gSaveProfileBattle.saveFullCalls;
            const uint64_t bwSaves = bwDelta + bwFull;
            std::cerr << "[save-prof] battle: saves=" << bwSaves
                      << " (delta=" << bwDelta << " full=" << bwFull << ")"
                      << " eeTimerCalls=" << bwTimerCalls
                      << " calls_per_save=" << (bwSaves ? bwTimerCalls / bwSaves : 0u)
                      << " checkpointCalls=" << bwCkCalls
                      << " agCalls=" << bwAgCalls
                      << " ag_cycles_avg=" << (bwAgCalls ? bwAgSum / bwAgCalls : 0u);
            std::cerr << " | remainder us/save:";
            for (uint32_t i = 0; i < kRemSectionCount; ++i)
            {
                std::cerr << ' ' << kNames[i] << '='
                          << us(gRemSectNs[i].load(std::memory_order_relaxed) - gSaveProfileBattle.remNs[i], bwSaves);
            }
            std::cerr << std::endl;
        }
        // Step-decomposition (deep): dispatch frequency + IOP-flush sampled cost.
        {
            const uint64_t dispCalls = gDispatchCalls.load(std::memory_order_relaxed);
            const uint64_t iopCalls = gIopFlushCalls.load(std::memory_order_relaxed);
            const uint64_t iopSamples = gIopFlushSamples.load(std::memory_order_relaxed);
            const uint64_t iopNs = gIopFlushNs.load(std::memory_order_relaxed);
            std::cerr << "[step-prof] dispatch total n=" << dispCalls
                      << " iopFlush total n=" << iopCalls
                      << " avg_us=" << (iopSamples != 0u ? iopNs / iopSamples / 1000u : 0u)
                      << " samples=" << iopSamples;
            if (gSaveProfileBattle.dispatchCalls != 0u || gSaveProfileBattle.eeTimerCalls != 0u)
            {
                const uint64_t bwDisp = dispCalls - gSaveProfileBattle.dispatchCalls;
                const uint64_t bwIop = iopCalls - gSaveProfileBattle.iopFlushCalls;
                const uint64_t bwIopSamples = iopSamples - gSaveProfileBattle.iopFlushSamples;
                const uint64_t bwIopNs = iopNs - gSaveProfileBattle.iopFlushNs;
                std::cerr << " | battle dispatch n=" << bwDisp
                          << " iopFlush n=" << bwIop
                          << " avg_us=" << (bwIopSamples != 0u ? bwIopNs / bwIopSamples / 1000u : 0u);
            }
            std::cerr << std::endl;
        }
    }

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