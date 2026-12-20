// Windows-only CPU-time sampling for PS2X_FRAME_PROF (optimization directive
// 2026-12-11). Isolated in its own TU so ps2_runtime.cpp does not need
// windows.h (name collisions there: CloseWindow, min/max macros, intrin
// redefinitions). Picked up by the kernel GLOB_RECURSE CONFIGURE_DEPENDS.
#include <windows.h>

#include <algorithm>
#include <cstring>
#include <cstdlib>
#include <iostream>
#include <mutex>
#include <unordered_map>
#include <vector>

#include "ps2_frame_prof.h"

// PS2X_STEP_DEEP dirty-page histogram (defined in ps2_memory.cpp; extent =
// PS2_RAM_DIRTY_PAGE_COUNT = 8192). Re-declared here with the same extent so
// the [step-deep] dump can read it without including ps2_memory.h.
extern uint32_t g_ps2StepDeepDirtyPageHist[8192];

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
    // P2->P1->P3 perf-probe counters (runbook §2). P1 phase sampling: call
    // indices are executor-thread-only (plain); ns/sample totals are relaxed
    // atomics written on 1-of-61 sampled calls. P2 battle snapshot of the
    // FRAME_PROF transfer+GS accumulators (see markStepDeepBattleEntry).
    uint64_t gPerfDispatchCallIdx = 0;
    std::atomic<uint64_t> gPerfDispatchNs{0};
    std::atomic<uint64_t> gPerfDispatchSamples{0};
    uint64_t gPerfIdleCallIdx = 0;
    std::atomic<uint64_t> gPerfIdleNs{0};
    std::atomic<uint64_t> gPerfIdleSamples{0};
    uint64_t gPerfBattleVifGifNs = 0;
    uint64_t gPerfBattleGsCallerNs = 0;

    // --- PS2X_PERF_PC_TIME per-PC dispatch-time probe (task
    // --- 2026-12-18-dispatch-optimization-investigation, 2026-12-18) ---------
    // Plain arrays (game/executor-thread writer; benign races, distribution data
    // only — same policy as gStepDeepDispatchHist). Slot = (pc-0x100000)>>2.
    uint64_t gPerfPcFnNs[kPerfPcTimeSlots] = {};
    uint32_t gPerfPcFnSamples[kPerfPcTimeSlots] = {};
    uint64_t gPerfPcFnNsBattle[kPerfPcTimeSlots] = {};
    uint32_t gPerfPcFnSamplesBattle[kPerfPcTimeSlots] = {};
    uint64_t gPerfBranchCallIdx = 0;
    uint64_t gPerfBranchPreNs = 0;
    uint32_t gPerfBranchPreSamples = 0;
    uint64_t gPerfBranchFnNs = 0;
    uint32_t gPerfBranchFnSamples = 0;
    uint64_t gPerfPcExclNs[kPerfPcTimeSlots] = {};
    uint32_t gPerfPcExclSamples[kPerfPcTimeSlots] = {};
    uint64_t gPerfPcExclNsBattle[kPerfPcTimeSlots] = {};
    uint32_t gPerfPcExclSamplesBattle[kPerfPcTimeSlots] = {};
    uint64_t gPerfBranchExclNs = 0;
    uint32_t gPerfBranchExclSamples = 0;
    uint64_t gPerfBranchExclNsBattle = 0;
    uint32_t gPerfBranchExclSamplesBattle = 0;
    uint32_t gLabelFreqCounts[kLabelFreqSlots] = {};
    uint32_t gLabelFreqCountsBattle[kLabelFreqSlots] = {};
    uint64_t gLabelFreqSamples = 0;
    uint64_t gLabelFreqSamplesBattle = 0;
    bool gLabelFreqBattleMarked = false;
    // Battle-entry snapshots of the mechanism/function totals (cpp-local; the
    // dump reports the battle-window delta so boot/state-load is excluded,
    // consistent with the per-PC fnBattle delta).
    uint64_t gPerfBranchPreNsBattle = 0;
    uint32_t gPerfBranchPreSamplesBattle = 0;
    uint64_t gPerfBranchFnNsBattle = 0;
    uint32_t gPerfBranchFnSamplesBattle = 0;
    bool gPerfPcTimeBattleMarked = false;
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
                      << " avg_ns=" << (iopSamples != 0u ? iopNs / iopSamples : 0u)
                      << " samples=" << iopSamples;
            if (gSaveProfileBattle.dispatchCalls != 0u || gSaveProfileBattle.eeTimerCalls != 0u)
            {
                const uint64_t bwDisp = dispCalls - gSaveProfileBattle.dispatchCalls;
                const uint64_t bwIop = iopCalls - gSaveProfileBattle.iopFlushCalls;
                const uint64_t bwIopSamples = iopSamples - gSaveProfileBattle.iopFlushSamples;
                const uint64_t bwIopNs = iopNs - gSaveProfileBattle.iopFlushNs;
                std::cerr << " | battle dispatch n=" << bwDisp
                          << " iopFlush n=" << bwIop
                          << " avg_us=" << (bwIopSamples != 0u ? bwIopNs / bwIopSamples / 1000u : 0u)
                          << " avg_ns=" << (bwIopSamples != 0u ? bwIopNs / bwIopSamples : 0u);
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

    // --- PS2X_STEP_DEEP post-C1 step-decomposition probe (task
    // --- post-c1-step-prof-probe, 2026-12-17) -------------------------------
    uint32_t gStepDeepDispatchHist[kStepDeepDispatchSlots] = {};
    uint32_t gStepDeepDispatchHistBattle[kStepDeepDispatchSlots] = {};
    uint64_t gStepDeepDispatchOOR = 0;
    uint64_t gStepDeepDispatchOORBattle = 0;

    namespace
    {
        struct RpcStat
        {
            uint64_t calls = 0;
            uint64_t ns = 0;
        };
        std::mutex gRpcMapMutex;
        std::unordered_map<uint64_t, RpcStat> gRpcMap;
        std::unordered_map<uint64_t, RpcStat> gRpcMapBattle;
        uint32_t gDirtyPageHistBattle[8192] = {};
        bool gStepDeepBattleMarked = false;
    }

    void rpcAddNs(uint64_t key, uint64_t ns)
    {
        std::lock_guard<std::mutex> lock(gRpcMapMutex);
        RpcStat &st = gRpcMap[key];
        ++st.calls;
        st.ns += ns;
    }

    void markStepDeepBattleEntry()
    {
        if (!stepDeepEnabled())
            return;
        std::memcpy(gStepDeepDispatchHistBattle, gStepDeepDispatchHist, sizeof(gStepDeepDispatchHist));
        gStepDeepDispatchOORBattle = gStepDeepDispatchOOR;
        std::memcpy(gDirtyPageHistBattle, g_ps2StepDeepDirtyPageHist, sizeof(gDirtyPageHistBattle));
        {
            std::lock_guard<std::mutex> lock(gRpcMapMutex);
            gRpcMapBattle = gRpcMap;
        }
        // P2: battle-entry snapshot of the FRAME_PROF transfer+GS accumulators
        // (meaningful when PS2X_FRAME_PROF=1; the dump reports the battle delta
        // so the transfer+GS point is resolved without the boot/state-load bias).
        gPerfBattleVifGifNs = gVifGifNs.load(std::memory_order_relaxed);
        gPerfBattleGsCallerNs = gGsCallerNs.load(std::memory_order_relaxed);
        gStepDeepBattleMarked = true;
    }

    void markPerfPcTimeBattleEntry()
    {
        if (!perfPcTimeEnabled() && !perfPcTimeExclEnabled())
            return;
        std::memcpy(gPerfPcFnNsBattle, gPerfPcFnNs, sizeof(gPerfPcFnNs));
        std::memcpy(gPerfPcFnSamplesBattle, gPerfPcFnSamples, sizeof(gPerfPcFnSamples));
        gPerfBranchPreNsBattle = gPerfBranchPreNs;
        gPerfBranchPreSamplesBattle = gPerfBranchPreSamples;
        gPerfBranchFnNsBattle = gPerfBranchFnNs;
        gPerfBranchFnSamplesBattle = gPerfBranchFnSamples;
        if (perfPcTimeExclEnabled())
        {
            std::memcpy(gPerfPcExclNsBattle, gPerfPcExclNs, sizeof(gPerfPcExclNs));
            std::memcpy(gPerfPcExclSamplesBattle, gPerfPcExclSamples, sizeof(gPerfPcExclSamples));
            gPerfBranchExclNsBattle = gPerfBranchExclNs;
            gPerfBranchExclSamplesBattle = gPerfBranchExclSamples;
        }
        gPerfPcTimeBattleMarked = true;
    }

    void dumpPerfPcTime()
    {
        if (!perfPcTimeEnabled() && !perfPcTimeExclEnabled())
            return;
        if (perfPcTimeEnabled())
        {
        const bool marked = gPerfPcTimeBattleMarked;
        std::vector<std::pair<uint64_t, uint32_t>> pt(kPerfPcTimeSlots);
        uint64_t fnTotal = 0;
        uint64_t fnBattle = 0;
        uint64_t sampleTotal = 0;
        uint64_t sampleBattle = 0;
        for (uint32_t i = 0; i < kPerfPcTimeSlots; ++i)
        {
            const uint64_t cur = gPerfPcFnNs[i];
            fnTotal += cur;
            const uint64_t d = marked ? (cur - gPerfPcFnNsBattle[i]) : cur;
            pt[i] = {d, i};
            fnBattle += d;
            const uint32_t scur = gPerfPcFnSamples[i];
            sampleTotal += scur;
            sampleBattle += marked ? (scur - gPerfPcFnSamplesBattle[i]) : scur;
        }
        const uint64_t preNs = marked ? (gPerfBranchPreNs - gPerfBranchPreNsBattle) : gPerfBranchPreNs;
        const uint32_t preSamples = marked ? (gPerfBranchPreSamples - gPerfBranchPreSamplesBattle) : gPerfBranchPreSamples;
        const uint64_t fnNs = marked ? (gPerfBranchFnNs - gPerfBranchFnNsBattle) : gPerfBranchFnNs;
        const uint32_t fnSamples = marked ? (gPerfBranchFnSamples - gPerfBranchFnSamplesBattle) : gPerfBranchFnSamples;
        std::cerr << "[step-deep] pc_time total_ns=" << fnTotal
                  << " battle_ns=" << fnBattle
                  << " window=" << (marked ? "battle" : "cumulative(no-battle-mark)")
                  << " samples_total=" << sampleTotal
                  << " samples_battle=" << sampleBattle
                  << " branch_pre_ns=" << preNs
                  << " branch_pre_samples=" << preSamples
                  << " branch_fn_ns=" << fnNs
                  << " branch_fn_samples=" << fnSamples
                  << std::endl;
        const uint32_t topN = std::min<uint32_t>(48u, kPerfPcTimeSlots);
        std::nth_element(pt.begin(), pt.begin() + (topN - 1u), pt.end(),
                         [](const std::pair<uint64_t, uint32_t> &a, const std::pair<uint64_t, uint32_t> &b)
                         { return a.first > b.first; });
        std::sort(pt.begin(), pt.begin() + topN,
                  [](const std::pair<uint64_t, uint32_t> &a, const std::pair<uint64_t, uint32_t> &b)
                  { return a.first > b.first; });
        for (uint32_t i = 0; i < topN; ++i)
        {
            if (pt[i].first == 0u)
                break;
            const uint32_t slot = pt[i].second;
            const uint32_t sc = marked ? (gPerfPcFnSamples[slot] - gPerfPcFnSamplesBattle[slot])
                                       : gPerfPcFnSamples[slot];
            std::cerr << "[step-deep] pc_time_top pc=0x" << std::hex << (0x100000u + (slot << 2))
                      << std::dec << " ns=" << pt[i].first
                      << " samples=" << sc
                      << " share=" << (fnBattle != 0u ? static_cast<double>(pt[i].first) * 100.0 / static_cast<double>(fnBattle) : 0.0)
                      << "%" << std::endl;
        }
        } // perfPcTimeEnabled()
        if (perfPcTimeExclEnabled())
        {
            const bool markedEx = gPerfPcTimeBattleMarked;
            std::vector<std::pair<uint64_t, uint32_t>> px(kPerfPcTimeSlots);
            uint64_t exclTotal = 0;
            uint64_t exclBattle = 0;
            uint64_t exclSamplesBattle = 0;
            for (uint32_t i = 0; i < kPerfPcTimeSlots; ++i)
            {
                const uint64_t cur = gPerfPcExclNs[i];
                exclTotal += cur;
                const uint64_t d = markedEx ? (cur - gPerfPcExclNsBattle[i]) : cur;
                px[i] = {d, i};
                exclBattle += d;
                exclSamplesBattle += markedEx ? (gPerfPcExclSamples[i] - gPerfPcExclSamplesBattle[i]) : gPerfPcExclSamples[i];
            }
            const uint64_t exclNs = markedEx ? (gPerfBranchExclNs - gPerfBranchExclNsBattle) : gPerfBranchExclNs;
            const uint32_t exclSamples = markedEx ? (gPerfBranchExclSamples - gPerfBranchExclSamplesBattle) : gPerfBranchExclSamples;
            std::cerr << "[step-deep] pc_excl total_ns=" << exclTotal
                      << " battle_ns=" << exclBattle
                      << " window=" << (markedEx ? "battle" : "cumulative(no-battle-mark)")
                      << " samples_battle=" << exclSamplesBattle
                      << " branch_excl_ns=" << exclNs
                      << " branch_excl_samples=" << exclSamples
                      << std::endl;
            const uint32_t topEx = std::min<uint32_t>(48u, kPerfPcTimeSlots);
            std::nth_element(px.begin(), px.begin() + (topEx - 1u), px.end(),
                             [](const std::pair<uint64_t, uint32_t> &a, const std::pair<uint64_t, uint32_t> &b)
                             { return a.first > b.first; });
            std::sort(px.begin(), px.begin() + topEx,
                      [](const std::pair<uint64_t, uint32_t> &a, const std::pair<uint64_t, uint32_t> &b)
                      { return a.first > b.first; });
            for (uint32_t i = 0; i < topEx; ++i)
            {
                if (px[i].first == 0u)
                    break;
                const uint32_t slot = px[i].second;
                const uint32_t sc = markedEx ? (gPerfPcExclSamples[slot] - gPerfPcExclSamplesBattle[slot])
                                             : gPerfPcExclSamples[slot];
                std::cerr << "[step-deep] pc_excl_top pc=0x" << std::hex << (0x100000u + (slot << 2))
                          << std::dec << " ns=" << px[i].first
                          << " samples=" << sc
                          << " share=" << (exclBattle != 0u ? static_cast<double>(px[i].first) * 100.0 / static_cast<double>(exclBattle) : 0.0)
                          << "%" << std::endl;
            }
        }
    }

    void markLabelFreqBattleEntry()
    {
        if (!perfLabelFreqEnabled())
            return;
        std::memcpy(gLabelFreqCountsBattle, gLabelFreqCounts, sizeof(gLabelFreqCounts));
        gLabelFreqSamplesBattle = gLabelFreqSamples;
        gLabelFreqBattleMarked = true;
    }

    void dumpLabelFreq()
    {
        if (!perfLabelFreqEnabled())
            return;
        const bool marked = gLabelFreqBattleMarked;
        std::vector<std::pair<uint64_t, uint32_t>> lf(kLabelFreqSlots);
        uint64_t total = 0;
        uint64_t battleTotal = 0;
        uint32_t distinct = 0;
        for (uint32_t i = 0; i < kLabelFreqSlots; ++i)
        {
            const uint64_t cur = gLabelFreqCounts[i];
            total += cur;
            if (cur != 0u) { ++distinct; }
            const uint64_t d = marked ? (cur - gLabelFreqCountsBattle[i]) : cur;
            lf[i] = {d, i};
            battleTotal += d;
        }
        std::cerr << "[step-deep] label_freq range=0x" << std::hex << kLabelFreqBase
                  << "-0x" << kLabelFreqEnd << std::dec
                  << " window=" << (marked ? "battle" : "cumulative(no-battle-mark)")
                  << " total=" << total << " battle=" << battleTotal
                  << " distinct=" << distinct << std::endl;
        const uint32_t topN = std::min<uint32_t>(32u, kLabelFreqSlots);
        std::nth_element(lf.begin(), lf.begin() + (topN - 1u), lf.end(),
                         [](const std::pair<uint64_t, uint32_t> &a, const std::pair<uint64_t, uint32_t> &b)
                         { return a.first > b.first; });
        std::sort(lf.begin(), lf.begin() + topN,
                  [](const std::pair<uint64_t, uint32_t> &a, const std::pair<uint64_t, uint32_t> &b)
                  { return a.first > b.first; });
        for (uint32_t i = 0; i < topN; ++i)
        {
            if (lf[i].first == 0u) break;
            std::cerr << "[step-deep] label_freq_top pc=0x" << std::hex
                      << (kLabelFreqBase + (lf[i].second << 2)) << std::dec
                      << " count=" << lf[i].first
                      << " share=" << (battleTotal != 0u ? static_cast<double>(lf[i].first) * 100.0 / static_cast<double>(battleTotal) : 0.0)
                      << "%" << std::endl;
        }
    }

    void dumpStepDeep()
    {
        if (!stepDeepEnabled())
            return;
        const bool marked = gStepDeepBattleMarked;
        // Dispatch histogram: per-slot battle-window delta, top-64 by count.
        std::vector<std::pair<uint64_t, uint32_t>> dd(kStepDeepDispatchSlots);
        uint64_t dispTotal = 0;
        uint64_t dispBattle = 0;
        for (uint32_t i = 0; i < kStepDeepDispatchSlots; ++i)
        {
            const uint64_t cur = gStepDeepDispatchHist[i];
            dispTotal += cur;
            const uint64_t d = marked ? (cur - gStepDeepDispatchHistBattle[i]) : cur;
            dd[i] = {d, i};
            dispBattle += d;
        }
        const uint64_t oorBattle = marked ? (gStepDeepDispatchOOR - gStepDeepDispatchOORBattle) : gStepDeepDispatchOOR;
        std::cerr << "[step-deep] dispatch total=" << dispTotal
                  << " battle=" << dispBattle
                  << " oor_total=" << gStepDeepDispatchOOR
                  << " oor_battle=" << oorBattle
                  << " window=" << (marked ? "battle" : "cumulative(no-battle-mark)")
                  << std::endl;
        const uint32_t topN = std::min<uint32_t>(64u, kStepDeepDispatchSlots);
        std::nth_element(dd.begin(), dd.begin() + (topN - 1u), dd.end(),
                         [](const std::pair<uint64_t, uint32_t> &a, const std::pair<uint64_t, uint32_t> &b)
                         { return a.first > b.first; });
        std::sort(dd.begin(), dd.begin() + topN,
                  [](const std::pair<uint64_t, uint32_t> &a, const std::pair<uint64_t, uint32_t> &b)
                  { return a.first > b.first; });
        for (uint32_t i = 0; i < topN; ++i)
        {
            if (dd[i].first == 0u)
                break;
            std::cerr << "[step-deep] disp_top pc=0x" << std::hex << (0x100000u + (dd[i].second << 2))
                      << std::dec << " n=" << dd[i].first
                      << " share=" << (dispBattle != 0u ? static_cast<double>(dd[i].first) * 100.0 / static_cast<double>(dispBattle) : 0.0)
                      << "%" << std::endl;
        }
        // RPC per-(client,rpcNum) traffic.
        struct RpcRow
        {
            uint64_t key;
            uint64_t calls;
            uint64_t ns;
        };
        std::vector<RpcRow> rows;
        uint64_t rpcTotalCalls = 0;
        uint64_t rpcTotalNs = 0;
        uint64_t rpcBattleCalls = 0;
        uint64_t rpcBattleNs = 0;
        {
            std::lock_guard<std::mutex> lock(gRpcMapMutex);
            for (const auto &kv : gRpcMap)
            {
                rpcTotalCalls += kv.second.calls;
                rpcTotalNs += kv.second.ns;
                uint64_t c = kv.second.calls;
                uint64_t n = kv.second.ns;
                if (marked)
                {
                    const auto it = gRpcMapBattle.find(kv.first);
                    if (it != gRpcMapBattle.end())
                    {
                        c -= it->second.calls;
                        n -= it->second.ns;
                    }
                }
                rpcBattleCalls += c;
                rpcBattleNs += n;
                rows.push_back({kv.first, c, n});
            }
        }
        std::sort(rows.begin(), rows.end(), [](const RpcRow &a, const RpcRow &b) { return a.calls > b.calls; });
        std::cerr << "[step-deep] rpc total_calls=" << rpcTotalCalls
                  << " total_ns=" << rpcTotalNs
                  << " battle_calls=" << rpcBattleCalls
                  << " battle_ns=" << rpcBattleNs
                  << " keys=" << rows.size()
                  << std::endl;
        const uint32_t rpcTop = std::min<uint32_t>(32u, static_cast<uint32_t>(rows.size()));
        for (uint32_t i = 0; i < rpcTop; ++i)
        {
            const RpcRow &r = rows[i];
            std::cerr << "[step-deep] rpc_top client=0x" << std::hex << (r.key >> 32)
                      << std::dec << " rpc=" << static_cast<uint32_t>(r.key)
                      << " calls=" << r.calls
                      << " avg_ns=" << (r.calls != 0u ? r.ns / r.calls : 0u)
                      << " share=" << (rpcBattleCalls != 0u ? static_cast<double>(r.calls) * 100.0 / static_cast<double>(rpcBattleCalls) : 0.0)
                      << "%" << std::endl;
        }
        // Dirty-page distribution (battle-window delta), top-64 + coverage.
        std::vector<std::pair<uint64_t, uint32_t>> dh(8192u);
        uint64_t dirtyBattle = 0;
        uint64_t dirtyCoverage = 0;
        for (uint32_t p = 0; p < 8192u; ++p)
        {
            const uint64_t cur = g_ps2StepDeepDirtyPageHist[p];
            const uint64_t d = marked ? (cur - gDirtyPageHistBattle[p]) : cur;
            dh[p] = {d, p};
            dirtyBattle += d;
            if (d != 0u)
                ++dirtyCoverage;
        }
        std::cerr << "[step-deep] dirty battle_marks=" << dirtyBattle
                  << " coverage_pages=" << dirtyCoverage
                  << " (of 8192)"
                  << std::endl;
        const uint32_t dTop = std::min<uint32_t>(64u, 8192u);
        std::nth_element(dh.begin(), dh.begin() + (dTop - 1u), dh.end(),
                         [](const std::pair<uint64_t, uint32_t> &a, const std::pair<uint64_t, uint32_t> &b)
                         { return a.first > b.first; });
        std::sort(dh.begin(), dh.begin() + dTop,
                  [](const std::pair<uint64_t, uint32_t> &a, const std::pair<uint64_t, uint32_t> &b)
                  { return a.first > b.first; });
        for (uint32_t i = 0; i < dTop; ++i)
        {
            if (dh[i].first == 0u)
                break;
            std::cerr << "[step-deep] dirty_top page=0x" << std::hex << (dh[i].second << 12)
                      << std::dec << " n=" << dh[i].first
                      << " share=" << (dirtyBattle != 0u ? static_cast<double>(dh[i].first) * 100.0 / static_cast<double>(dirtyBattle) : 0.0)
                      << "%" << std::endl;
        }
        // FRAME_PROF accumulators (only meaningful when PS2X_FRAME_PROF=1).
        if (enabled())
        {
            const uint64_t vifgif = gVifGifNs.load(std::memory_order_relaxed);
            const uint64_t gscaller = gGsCallerNs.load(std::memory_order_relaxed);
            std::cerr << "[step-deep] frame_prof vifgif_ns=" << vifgif
                      << " gscaller_ns=" << gscaller
                      << " (cumulative)" << std::endl;
            // P2: battle-window delta (boot/state-load excluded) -> the
            // transfer+GS point (runbook §2.1). point ms/F = total_ns/1e6/
            // battle_frames, computed by the analysis from runner-log frames.
            if (marked && (gPerfBattleVifGifNs != 0 || gPerfBattleGsCallerNs != 0))
            {
                const uint64_t bwVifGif = vifgif - gPerfBattleVifGifNs;
                const uint64_t bwGsCaller = gscaller - gPerfBattleGsCallerNs;
                std::cerr << "[step-deep] frame_prof_battle vifgif_ns=" << bwVifGif
                          << " gscaller_ns=" << bwGsCaller
                          << " total_ns=" << (bwVifGif + bwGsCaller)
                          << " (battle-delta)" << std::endl;
            }
        }
        // P1: scheduler dispatch vs idle phase sampling (PS2X_PERF_PROBE=1).
        // Raw counters; ms/F + width are computed by the analysis script from
        // the runner-log frame counts (runbook §2.5 / perf_probe_judge.py).
        if (perfProbeEnabled())
        {
            std::cerr << "[step-deep] perf_phase dispatch_ns=" << gPerfDispatchNs.load(std::memory_order_relaxed)
                      << " dispatch_samples=" << gPerfDispatchSamples.load(std::memory_order_relaxed)
                      << " dispatch_call_idx=" << gPerfDispatchCallIdx
                      << " idle_ns=" << gPerfIdleNs.load(std::memory_order_relaxed)
                      << " idle_samples=" << gPerfIdleSamples.load(std::memory_order_relaxed)
                      << " idle_call_idx=" << gPerfIdleCallIdx
                      << std::endl;
        }
    }
}