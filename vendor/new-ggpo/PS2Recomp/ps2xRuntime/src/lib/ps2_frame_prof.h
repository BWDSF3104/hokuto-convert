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

    // PS2X_STEP_DEEP=1: post-C1 step-decomposition probe (task
    // 2026-12-17-post-c1-step-prof-probe, 2026-12-17). Complements the
    // SAVE_PROFILE step-prof lines with (1) per-block dispatch histograms
    // (guest hot-path ranking), (2) per-(clientPtr,rpcNum) RPC count+time
    // (IOP-gate sizing), (3) per-page dirty distribution (semantic scope;
    // counters live in ps2_memory.cpp), (4) FRAME_PROF VIF/GIF + GS-caller ns
    // dump. Inert unless the env is set (one cached bool), so judgment runs
    // never see these counters. Probe-only; remove before any judgment
    // (Release LTCG) build, same policy as the SAVE_PROFILE block above.
    inline bool stepDeepEnabled()
    {
        static const bool v = []()
        {
            const char *e = std::getenv("PS2X_STEP_DEEP");
            return e != nullptr && e[0] != '\0' && e[0] != '0';
        }();
        return v;
    }

    // PS2X_PERF_PROBE=1: P2->P1->P3 perf-probe sampling (runbook
    // docs/ai/reference/semantic-evidence-probe-runbook.md §2). Complements the
    // STEP_DEEP/SAVE_PROFILE counters with (P1) scheduler dispatch vs idle phase
    // sampling. Inert unless the env is set (one cached bool); roll back = remove
    // instrumentation. Probe-only; remove before any judgment (Release LTCG) build.
    inline bool perfProbeEnabled()
    {
        static const bool v = []()
        {
            const char *e = std::getenv("PS2X_PERF_PROBE");
            return e != nullptr && e[0] != '\0' && e[0] != '0';
        }();
        return v;
    }

    // P1 phase sampling. Call indices are executor-thread-only writers (plain
    // non-atomic; used solely for the 1-of-61 sampling decision, ~12K dispatches
    // per frame so an atomic per call would breach the 3% overhead budget). The
    // ns/sample totals are relaxed atomics written only on sampled calls
    // (~1/61, cheap) and read once by the end-of-run dump.
    extern uint64_t gPerfDispatchCallIdx;
    extern std::atomic<uint64_t> gPerfDispatchNs;
    extern std::atomic<uint64_t> gPerfDispatchSamples;
    extern uint64_t gPerfIdleCallIdx;
    extern std::atomic<uint64_t> gPerfIdleNs;
    extern std::atomic<uint64_t> gPerfIdleSamples;

    // PS2X_PERF_PC_TIME=1: per-PC dispatch-time probe (task
    // 2026-12-18-dispatch-optimization-investigation, 2026-12-18). Times the
    // nested targetFn(...) call inside PS2Runtime::dispatchGuestBranch per guest
    // target PC (sampled 1-of-61), plus the dispatchGuestBranch pre-target
    // mechanism overhead (entry -> just before targetFn). Splits the step's
    // dominant dispatch phase into candidate B (dispatch/call mechanism) vs
    // candidate C (hot guest function). dispatchGuestBranch is the cross-function
    // call/jump chokepoint that executes the nested target via
    // lookupFunction(targetPc)+targetFn(...); the recompiled guest functions are
    // whole-function (internal branches are native goto), so the hot functions
    // ranked by the STEP_DEEP dispatch histogram are dispatchGuestBranch targets.
    // Inert unless the env is set (one cached bool). Per-PC arrays use plain
    // stores (game/executor-thread writer; benign races, distribution data only —
    // same policy as gStepDeepDispatchHist). Probe-only; remove before any
    // judgment (Release LTCG) build, same policy as the blocks above.
    inline bool perfPcTimeEnabled()
    {
        static const bool v = []()
        {
            const char *e = std::getenv("PS2X_PERF_PC_TIME");
            return e != nullptr && e[0] != '\0' && e[0] != '0';
        }();
        return v;
    }

    // PS2X_PERF_PC_TIME_EXCL=1 (diagnostic, default OFF): exclusive (child-
    // subtracted) targetFn time per PC. A thread_local stack in
    // dispatchGuestBranch tracks every nested call when the gate is on (2
    // nowNs per call, probe-only); accumulation stays 1-of-61 sampled
    // parents. Inert when unset (one cached bool).
    inline bool perfPcTimeExclEnabled()
    {
        static const bool v = []()
        {
            const char *e = std::getenv("PS2X_PERF_PC_TIME_EXCL");
            return e != nullptr && e[0] != '\0' && e[0] != '0';
        }();
        return v;
    }
    // Same ELF guest-code window as kStepDeepDispatchSlots (defined in the
    // dispatch-histogram block below); the expression is inlined here because
    // this block precedes that definition.
    constexpr uint32_t kPerfPcTimeSlots = (0x39B100u - 0x100000u) >> 2; // 683072
    extern uint64_t gPerfPcExclNs[kPerfPcTimeSlots];
    extern uint32_t gPerfPcExclSamples[kPerfPcTimeSlots];
    extern uint64_t gPerfPcExclNsBattle[kPerfPcTimeSlots];
    extern uint32_t gPerfPcExclSamplesBattle[kPerfPcTimeSlots];
    extern uint64_t gPerfBranchExclNs;
    extern uint32_t gPerfBranchExclSamples;
    // Inclusive targetFn(...) time per guest target PC (ns) and its sample count.
    extern uint64_t gPerfPcFnNs[kPerfPcTimeSlots];
    extern uint32_t gPerfPcFnSamples[kPerfPcTimeSlots];
    // Battle-entry snapshots (dump reports the battle-window delta).
    extern uint64_t gPerfPcFnNsBattle[kPerfPcTimeSlots];
    extern uint32_t gPerfPcFnSamplesBattle[kPerfPcTimeSlots];
    // dispatchGuestBranch mechanism overhead (entry -> pre-targetFn), global
    // (target-independent), sampled 1-of-61. Pre = candidate-B domain; the
    // targetFn time is the candidate-C domain (per-PC above).
    extern uint64_t gPerfBranchCallIdx;
    extern uint64_t gPerfBranchPreNs;
    extern uint32_t gPerfBranchPreSamples;
    extern uint64_t gPerfBranchFnNs;
    extern uint32_t gPerfBranchFnSamples;

    void markPerfPcTimeBattleEntry();
    void dumpPerfPcTime();

    // PS2X_LABEL_FREQ=1 (diagnostic, default OFF): dispatch-entry frequency
    // for the sub_00270A50 switch-dispatch function range
    // [0x270a50, 0x275ce0). Counts only entry PCs (internal goto labels are
    // not dispatched; this is the entry-label distribution, not internal
    // label visits). One cached-bool check per dispatch; OFF = no-op.
    inline bool perfLabelFreqEnabled()
    {
        static const bool v = []()
        {
            const char *e = std::getenv("PS2X_LABEL_FREQ");
            return e != nullptr && e[0] != '\0' && e[0] != '0';
        }();
        return v;
    }
    constexpr uint32_t kLabelFreqBase = 0x270a50u;
    constexpr uint32_t kLabelFreqEnd = 0x275ce0u;
    constexpr uint32_t kLabelFreqSlots = (kLabelFreqEnd - kLabelFreqBase) >> 2;
    extern uint32_t gLabelFreqCounts[kLabelFreqSlots];
    extern uint32_t gLabelFreqCountsBattle[kLabelFreqSlots];
    extern uint64_t gLabelFreqSamples;
    extern uint64_t gLabelFreqSamplesBattle;
    void markLabelFreqBattleEntry();
    void dumpLabelFreq();

    // Dispatch per-block histogram: slot = (pc - 0x100000) >> 2 over the ELF
    // guest-code window 0x100000..0x39B100. Plain stores (game-thread-only
    // writer; benign races, distribution data only). Out-of-range targets go
    // to gStepDeepDispatchOOR. Battle-entry copies live in the *Battle arrays
    // so the dump reports battle-window deltas (boot/state-load excluded).
    constexpr uint32_t kStepDeepDispatchSlots = (0x39B100u - 0x100000u) >> 2; // 683072
    extern uint32_t gStepDeepDispatchHist[kStepDeepDispatchSlots];
    extern uint32_t gStepDeepDispatchHistBattle[kStepDeepDispatchSlots];
    extern uint64_t gStepDeepDispatchOOR;
    extern uint64_t gStepDeepDispatchOORBattle;

    // Per-(clientPtr<<32|rpcNum) RPC traffic (map + mutex defined in
    // ps2_frame_prof.cpp). Full-call RAII timing: RPCs are low-frequency, so
    // every call is timed (no sampling). Inert (no clock reads) unless
    // stepDeepEnabled().
    void rpcAddNs(uint64_t key, uint64_t ns);
    struct ScopedRpcNs
    {
        const bool on;
        const uint64_t key;
        uint64_t t0;
        explicit ScopedRpcNs(uint64_t k) : on(stepDeepEnabled()), key(k), t0(0u)
        {
            if (on)
                t0 = nowNs();
        }
        ~ScopedRpcNs()
        {
            if (on)
                rpcAddNs(key, nowNs() - t0);
        }
    };

    // Battle-entry snapshot (call next to markSaveProfileBattleEntry) and the
    // one-shot end-of-run [step-deep] dump (call next to dumpSaveProfile).
    void markStepDeepBattleEntry();
    void dumpStepDeep();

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

    // P2 battle-entry snapshot of the FRAME_PROF transfer+GS accumulators
    // (gVifGifNs / gGsCallerNs), captured by markStepDeepBattleEntry so the
    // dump can report the battle-window delta (boot/state-load excluded) and
    // resolve the transfer+GS point instead of the whole-run bound. All-zero =
    // never marked. Written on the marking thread, read once by the dump.
    extern uint64_t gPerfBattleVifGifNs;
    extern uint64_t gPerfBattleGsCallerNs;

    // Windows CPU-time sampling (implemented in ps2_frame_prof.cpp so this
    // header and ps2_runtime.cpp stay free of windows.h). proc100ns/game100ns
    // are kernel+user 100ns units for the whole process / the game thread;
    // gameThread may be null (game100ns then stays 0).
    bool sampleCpu(uint64_t *proc100ns, uint64_t *game100ns, void *gameThread);
}

#define PS2X_PROF_VIFGIF ps2FrameProf::ScopedNs _ps2ProfVifGif(&ps2FrameProf::gVifGifNs, ps2FrameProf::tVifGifDepth)
#define PS2X_PROF_GS ps2FrameProf::ScopedNs _ps2ProfGs(&ps2FrameProf::gGsCallerNs, ps2FrameProf::tGsDepth)