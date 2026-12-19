#include "runtime/ee_scheduler.h"

#include "ps2_log.h"
#include "ps2_runtime_macros.h"
#include "runtime/block_diag.h"
#include "runtime/gs/gs_pcsx2_gs.h"
#include "runtime/ps2_stall_diag.h"
#include "../ps2_frame_prof.h"

#include <algorithm>
#include <cassert>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <system_error>
#include <vector>

namespace
{
    // R011 determinism-audit state hash (emitted only with PS2X_STATE_HASH=<interval>; no overhead when unset).
    // Hashes all guest RAM, the running-context scalars, and the EE kernel scheduler state.
    // Excludes IOP / GS registers / DMA queues (treated as unmeasured).
    uint64_t r011Fnv1a(const void *data, size_t size, uint64_t seed)
    {
        const uint8_t *p = static_cast<const uint8_t *>(data);
        uint64_t h = seed;
        for (size_t i = 0; i < size; ++i)
        {
            h ^= static_cast<uint64_t>(p[i]);
            h *= 0x100000001b3ull;
        }
        return h;
    }

    uint64_t r011StateHashInterval()
    {
        static const uint64_t interval = []()
        {
            const char *value = std::getenv("PS2X_STATE_HASH");
            return value != nullptr ? std::strtoull(value, nullptr, 10) : 0ull;
        }();
        return interval;
    }

    // C1 lazy-evaluation probe (PS2X_EE_TIMER_LAZY). ADOPTED (user decision
    // 2026-12-16, decisions/2026-12-16-c1-adoption-default-on.md): default ON with
    // the Build 2 flush mechanism; explicit PS2X_EE_TIMER_LAZY=0 disables (escape
    // hatch preserved). When ON, advanceGuestCycles accumulates EE-timer cycles and
    // advanceEeTimers is deferred to the flush points selected by PS2X_EE_LAZY_FLUSH.
    bool eeTimerLazyEnabled()
    {
        static const bool v = []()
        {
            const char *e = std::getenv("PS2X_EE_TIMER_LAZY");
            if (e == nullptr)
            {
                return true; // adopted default: ON
            }
            return !(e[0] == '0'); // explicit 0 disables
        }();
        return v;
    }

    // C1 probe isolation scope (PS2X_EE_LAZY_SCOPE): "timers"->1, "ipugif"->2,
    // anything else (incl. "all"/unset)->0. Cached once; only consulted when
    // PS2X_EE_TIMER_LAZY is on. First-char match is enough to separate the three.
    int eeTimerLazyScope()
    {
        static const int v = []()
        {
            const char *e = std::getenv("PS2X_EE_LAZY_SCOPE");
            if (e == nullptr)
            {
                return 0;
            }
            if (e[0] == 't' || e[0] == 'T')
            {
                return 1;
            }
            if (e[0] == 'i' || e[0] == 'I')
            {
                return 2;
            }
            return 0;
        }();
        return v;
    }

    // C1 build 2 (PS2X_EE_LAZY_FLUSH bitmask, decimal). ADOPTED default (user
    // decision 2026-12-16): 31 = all flush points (READ=1 flush before COUNT/MODE
    // reads, WRITE=2 flush before any timer write + deadline recompute, QUERY=4
    // flush before the next-deadline query, VBLANK=8 flush at processPendingEvents
    // top, DEADLINE=16 integrate the next timer deadline into checkpointDue).
    // Explicit env overrides the default; mask 0 = legacy probe behaviour.
    uint32_t eeTimerLazyFlushMask()
    {
        static const uint32_t v = []()
        {
            const char *e = std::getenv("PS2X_EE_LAZY_FLUSH");
            if (e == nullptr)
            {
                return 31u; // adopted default: all flush points
            }
            return static_cast<uint32_t>(std::strtoul(e, nullptr, 0));
        }();
        return v;
    }
    uint64_t eeTimerLazyFlushEveryN()
    {
        static const uint64_t v = []()
        {
            const char *e = std::getenv("PS2X_EE_LAZY_FLUSH_EVERY_N");
            return e != nullptr ? std::strtoull(e, nullptr, 10) : 0ull;
        }();
        return v;
    }
    uint64_t eeTimerLazyStartCycles()
    {
        static const uint64_t v = []()
        {
            const char *e = std::getenv("PS2X_EE_LAZY_START_CYCLES");
            return e != nullptr ? std::strtoull(e, nullptr, 10) : 0ull;
        }();
        return v;
    }
    bool eeTimerLazyTraceEnabled()
    {
        static const bool v = []()
        {
            const char *e = std::getenv("PS2X_EE_LAZY_TRACE");
            return e != nullptr && e[0] != '\0' && e[0] != '0';
        }();
        return v;
    }

    bool schedulerDeterministicEnabled()
    {
        static const bool enabled = []()
        {
            const char *value = std::getenv("PS2X_SCHED_DETERMINISTIC");
            return value != nullptr && value[0] == '1';
        }();
        return enabled;
    }

    bool r011StateRamChunksEnabled()
    {
        static const bool enabled = []()
        {
            const char *value = std::getenv("PS2X_STATE_RAM_CHUNKS");
            return value != nullptr && value[0] == '1';
        }();
        return enabled;
    }

    // Dummy-pause isolation knob (Step 2 boot-stuck tree, 2026-12-12): pauses the
    // vblank handler WITHOUT state-hash work to separate pause-length timing effects
    // from hash-work side effects. 0 (env unset) = off, behavior unchanged.
    uint64_t r011DummyPauseMs()
    {
        static const uint64_t ms = []()
        {
            const char *value = std::getenv("PS2X_DUMMY_PAUSE_MS");
            return value != nullptr ? std::strtoull(value, nullptr, 10) : 0ull;
        }();
        return ms;
    }

    // Hash-emission profiling flag (KI-44, 2026-12-12): PS2X_STATE_HASH_PROF=1 enables
    // per-phase wall-time marks inside the state-hash emission block. 0/unset = off.
    bool r011StateHashProfEnabled()
    {
        static const bool enabled = []()
        {
            const char *value = std::getenv("PS2X_STATE_HASH_PROF");
            return value != nullptr && value[0] != '\0' && value[0] != '0';
        }();
        return enabled;
    }

    bool mainPriorityDiagEnabled()
    {
        static const bool enabled = std::getenv("PS2X_MAIN_PRIORITY_DIAG") != nullptr;
        return enabled;
    }

    uint64_t mainPriorityDiagFromVblank()
    {
        static const uint64_t value = []()
        {
            const char *raw = std::getenv("PS2X_MAIN_PRIORITY_DIAG_FROM_VBLANK");
            return raw != nullptr ? std::strtoull(raw, nullptr, 10) : 0ull;
        }();
        return value;
    }

    uint32_t mainPriorityDiagMaxReports()
    {
        static const uint32_t value = []()
        {
            const char *raw = std::getenv("PS2X_MAIN_PRIORITY_DIAG_MAX");
            return raw != nullptr ? static_cast<uint32_t>(std::strtoul(raw, nullptr, 10)) : 200u;
        }();
        return value;
    }

    uint64_t r011HashU32(uint64_t h, uint32_t value)
    {
        return r011Fnv1a(&value, sizeof(value), h);
    }

    uint64_t r011HashI32(uint64_t h, int value)
    {
        return r011Fnv1a(&value, sizeof(value), h);
    }

    uint64_t r011HashU64(uint64_t h, uint64_t value)
    {
        return r011Fnv1a(&value, sizeof(value), h);
    }

    uint64_t r011HashBool(uint64_t h, bool value)
    {
        const uint32_t normalized = value ? 1u : 0u;
        return r011HashU32(h, normalized);
    }

    uint64_t r011HashGpr128(const R5900Context &ctx, uint64_t h)
    {
        for (int reg = 0; reg < 32; ++reg)
        {
            const __m128i &regValue = ctx.r[reg];
            h = r011Fnv1a(&regValue, sizeof(regValue), h);
        }
        return h;
    }

    uint64_t r011HashCop0(const R5900Context &ctx, uint64_t h)
    {
        h = r011HashU32(h, ctx.cop0_index);
        h = r011HashU32(h, ctx.cop0_random);
        h = r011HashU32(h, ctx.cop0_entrylo0);
        h = r011HashU32(h, ctx.cop0_entrylo1);
        h = r011HashU32(h, ctx.cop0_context);
        h = r011HashU32(h, ctx.cop0_pagemask);
        h = r011HashU32(h, ctx.cop0_wired);
        h = r011HashU32(h, ctx.cop0_badvaddr);
        h = r011HashU32(h, ctx.cop0_count);
        h = r011HashU32(h, ctx.cop0_entryhi);
        h = r011HashU32(h, ctx.cop0_compare);
        h = r011HashU32(h, ctx.cop0_status);
        h = r011HashU32(h, ctx.cop0_cause);
        h = r011HashU32(h, ctx.cop0_epc);
        h = r011HashU32(h, ctx.cop0_prid);
        h = r011HashU32(h, ctx.cop0_config);
        h = r011HashU32(h, ctx.cop0_badpaddr);
        h = r011HashU32(h, ctx.cop0_debug);
        h = r011HashU32(h, ctx.cop0_perf);
        h = r011HashU32(h, ctx.cop0_taglo);
        h = r011HashU32(h, ctx.cop0_taghi);
        h = r011HashU32(h, ctx.cop0_errorepc);
        return h;
    }

    uint64_t r011HashCop1(const R5900Context &ctx, uint64_t h)
    {
        for (int reg = 0; reg < 32; ++reg)
        {
            const float &f = ctx.f[reg];
            h = r011Fnv1a(&f, sizeof(f), h);
        }
        const float &acc = ctx.f_acc;
        h = r011Fnv1a(&acc, sizeof(acc), h);
        return r011HashU32(h, ctx.fcr31);
    }

    uint64_t r011HashCop2(const R5900Context &ctx, uint64_t h)
    {
        for (int reg = 0; reg < 32; ++reg)
        {
            h = r011HashU32(h, ctx.cop2_ccr[reg]);
        }
        return h;
    }

    uint64_t r011HashVU0(const R5900Context &ctx, uint64_t h)
    {
        for (int reg = 0; reg < 32; ++reg)
        {
            const __m128 &vf = ctx.vu0_vf[reg];
            h = r011Fnv1a(&vf, sizeof(vf), h);
        }
        for (int reg = 0; reg < 16; ++reg)
        {
            h = r011HashU32(h, static_cast<uint32_t>(ctx.vi[reg]));
        }
        h = r011Fnv1a(&ctx.vu0_q, sizeof(ctx.vu0_q), h);
        h = r011Fnv1a(&ctx.vu0_p, sizeof(ctx.vu0_p), h);
        h = r011Fnv1a(&ctx.vu0_i, sizeof(ctx.vu0_i), h);
        h = r011Fnv1a(&ctx.vu0_r, sizeof(ctx.vu0_r), h);
        h = r011Fnv1a(&ctx.vu0_acc, sizeof(ctx.vu0_acc), h);
        h = r011HashU32(h, static_cast<uint32_t>(ctx.vu0_status));
        h = r011HashU32(h, ctx.vu0_mac_flags);
        h = r011HashU32(h, ctx.vu0_clip_flags);
        h = r011HashU32(h, ctx.vu0_clip_flags2);
        h = r011HashU32(h, ctx.vu0_cmsar0);
        h = r011HashU32(h, ctx.vu0_cmsar1);
        h = r011HashU32(h, ctx.vu0_cmsar2);
        h = r011HashU32(h, ctx.vu0_cmsar3);
        h = r011HashU32(h, ctx.vu0_vpu_stat);
        h = r011HashU32(h, ctx.vu0_vpu_stat2);
        h = r011HashU32(h, ctx.vu0_vpu_stat3);
        h = r011HashU32(h, ctx.vu0_vpu_stat4);
        h = r011HashU32(h, ctx.vu0_tpc);
        h = r011HashU32(h, ctx.vu0_tpc2);
        h = r011HashU32(h, ctx.vu0_fbrst);
        h = r011HashU32(h, ctx.vu0_fbrst2);
        h = r011HashU32(h, ctx.vu0_fbrst3);
        h = r011HashU32(h, ctx.vu0_fbrst4);
        h = r011HashU32(h, ctx.vu0_itop);
        h = r011HashU32(h, ctx.vu0_top);
        h = r011HashU32(h, ctx.vu0_info);
        h = r011HashU32(h, ctx.vu0_xitop);
        h = r011HashU32(h, ctx.vu0_pc);
        for (int reg = 0; reg < 4; ++reg)
        {
            const float &cf = ctx.vu0_cf[reg];
            h = r011Fnv1a(&cf, sizeof(cf), h);
        }
        return h;
    }

    uint64_t r011HashDelayState(const R5900Context &ctx, uint64_t h)
    {
        h = r011HashBool(h, ctx.in_delay_slot);
        return r011HashU32(h, ctx.branch_pc);
    }

    uint64_t r011HashLLState(const R5900Context &ctx, uint64_t h)
    {
        h = r011HashU32(h, ctx.llbit);
        return r011HashU32(h, ctx.lladdr);
    }

    uint64_t r011HashContextFull(const R5900Context &ctx, uint64_t h)
    {
        h = r011HashU32(h, ctx.pc);
        h = r011HashU64(h, ctx.insn_count);
        h = r011HashU64(h, ctx.hi);
        h = r011HashU64(h, ctx.lo);
        h = r011HashU64(h, ctx.hi1);
        h = r011HashU64(h, ctx.lo1);
        h = r011HashU32(h, ctx.sa);
        h = r011HashGpr128(ctx, h);
        h = r011HashLLState(ctx, h);
        h = r011HashDelayState(ctx, h);
        h = r011HashCop0(ctx, h);
        h = r011HashCop1(ctx, h);
        h = r011HashCop2(ctx, h);
        return r011HashVU0(ctx, h);
    }

    uint64_t r011HashThreadSnapshot(const EeThreadSnapshot &ts, uint64_t h)
    {
        h = r011HashI32(h, ts.id);
        h = r011HashU32(h, ts.pc);
        h = r011HashU32(h, ts.ra);
        h = r011HashU32(h, ts.sp);
        h = r011HashU32(h, ts.contextGp);
        h = r011HashU32(h, ts.entry);
        h = r011HashU32(h, ts.stack);
        h = r011HashU32(h, ts.stackSize);
        h = r011HashU32(h, ts.gp);
        h = r011HashI32(h, ts.initialPriority);
        h = r011HashI32(h, ts.currentPriority);
        h = r011HashU32(h, static_cast<uint32_t>(ts.status));
        h = r011HashU32(h, static_cast<uint32_t>(ts.waitReason));
        h = r011HashI32(h, ts.waitId);
        h = r011HashI32(h, ts.suspendCount);
        h = r011HashU32(h, ts.wakeupCount);
        return r011HashU32(h, ts.invocationDepth);
    }

    uint64_t r011HashSemaphoreSnapshot(const EeSemaphoreSnapshot &ss, uint64_t h)
    {
        h = r011HashI32(h, ss.id);
        h = r011HashI32(h, ss.count);
        h = r011HashI32(h, ss.maxCount);
        return r011HashU32(h, ss.waiters);
    }

    uint64_t r011HashEventFlagSnapshot(const EeEventFlagSnapshot &es, uint64_t h)
    {
        h = r011HashI32(h, es.id);
        h = r011HashU32(h, es.bits);
        h = r011HashU32(h, es.initBits);
        h = r011HashU32(h, es.attr);
        return r011HashU32(h, es.waiters);
    }

    uint64_t r011HashAlarm(const EeAlarm &alarm, uint64_t h)
    {
        h = r011HashI32(h, alarm.id);
        h = r011HashU32(h, static_cast<uint32_t>(alarm.ticks));
        h = r011HashU32(h, alarm.handler);
        h = r011HashU32(h, alarm.argument);
        h = r011HashU32(h, alarm.gp);
        return r011HashU32(h, alarm.sp);
    }

    uint64_t r011HashEvent(const EeEvent &event, uint64_t h)
    {
        h = r011HashU32(h, static_cast<uint32_t>(event.type));
        h = r011HashU32(h, event.id);
        return r011HashU64(h, event.value);
    }

    uint64_t r011HashPendingInvocation(const GuestInvocation &invocation, uint64_t h)
    {
        h = r011HashU32(h, static_cast<uint32_t>(invocation.kind));
        h = r011HashU64(h, invocation.sequence);
        h = r011HashU64(h, invocation.tag);
        h = r011HashU32(h, invocation.context.pc);
        h = r011HashU32(h, getRegU32(&invocation.context, 31));
        h = r011HashU32(h, getRegU32(&invocation.context, 29));
        return r011HashU32(h, getRegU32(&invocation.context, 28));
    }

    constexpr int KE_OK = 0;
    constexpr int KE_ERROR = -1;
    constexpr int KE_ILLEGAL_PRIORITY = -403;
    constexpr int KE_ILLEGAL_THID = -406;
    constexpr int KE_UNKNOWN_THID = -407;
    constexpr int KE_UNKNOWN_SEMID = -408;
    constexpr int KE_UNKNOWN_EVFID = -409;
    constexpr int KE_DORMANT = -413;
    constexpr int KE_NOT_DORMANT = -414;
    constexpr int KE_NOT_SUSPEND = -415;
    constexpr int KE_NOT_WAIT = -416;
    constexpr int KE_RELEASE_WAIT = -418;
    constexpr int KE_SEMA_ZERO = -419;
    constexpr int KE_SEMA_OVF = -420;
    constexpr int KE_EVF_COND = -421;
    constexpr int KE_WAIT_DELETE = -425;

    constexpr uint32_t WEF_OR = 0x01u;
    constexpr uint32_t WEF_CLEAR = 0x10u;
    constexpr uint32_t WEF_CLEAR_ALL = 0x20u;
    constexpr auto kVBlankPeriod = std::chrono::microseconds(16667);
    constexpr auto kVBlankDuration = std::chrono::microseconds(500);
    constexpr uint64_t kAlarmTickMicroseconds = 64u;
    constexpr uint32_t kDebugPublishDispatchInterval = 4096u;

    constexpr uint64_t microsecondsToEeCycles(uint64_t microseconds)
    {
        return (microseconds * EeScheduler::kEeClockHz + 999999ull) / 1000000ull;
    }

    std::chrono::nanoseconds eeCyclesToHostDuration(uint64_t cycles)
    {
        constexpr uint64_t kNanosecondsPerSecond = 1000000000ull;
        const uint64_t wholeSeconds = cycles / EeScheduler::kEeClockHz;
        const uint64_t remainingCycles = cycles % EeScheduler::kEeClockHz;
        const uint64_t remainingNanoseconds = (remainingCycles * kNanosecondsPerSecond + EeScheduler::kEeClockHz - 1u) / EeScheduler::kEeClockHz;
        return std::chrono::seconds(wholeSeconds) + std::chrono::nanoseconds(remainingNanoseconds);
    }

    constexpr uint64_t kVBlankPeriodCycles = microsecondsToEeCycles(16667u);
    constexpr uint64_t kVBlankDurationCycles = microsecondsToEeCycles(500u);
    constexpr uint64_t kAlarmTickCycles = microsecondsToEeCycles(kAlarmTickMicroseconds);

    template <typename Map>
    int allocatePositiveId(int &nextId, const Map &objects)
    {
        const int first = std::max(1, nextId);
        int candidate = first;
        do
        {
            if (!objects.contains(candidate))
            {
                nextId = (candidate == std::numeric_limits<int>::max()) ? 1 : candidate + 1;
                return candidate;
            }
            candidate = (candidate == std::numeric_limits<int>::max()) ? 1 : candidate + 1;
        } while (candidate != first);
        return 0;
    }

    const char *describeInvocationKind(GuestInvocationKind kind)
    {
        switch (kind)
        {
        case GuestInvocationKind::Interrupt: return "Interrupt";
        case GuestInvocationKind::Alarm: return "Alarm";
        case GuestInvocationKind::GsCallback: return "GsCallback";
        case GuestInvocationKind::RpcCallback: return "RpcCallback";
        case GuestInvocationKind::SyscallOverride: return "SyscallOverride";
        case GuestInvocationKind::ExitHandler: return "ExitHandler";
        case GuestInvocationKind::HleCall: return "HleCall";
        case GuestInvocationKind::SifCommand: return "SifCommand";
        default: return "Unknown";
        }
    }

    void logCallbackInvocation(const char *event, int threadId, const GuestInvocation &invocation)
    {
        if (!ps2_log::callback_stack_diag_enabled())
        {
            return;
        }
        static uint32_t s_invocationLogCount = 0u;
        if (s_invocationLogCount >= 512u)
        {
            return;
        }
        std::cerr << "[callback-stack:" << event
                  << "] thread=" << threadId
                  << " kind=" << describeInvocationKind(invocation.kind)
                  << " seq=" << invocation.sequence
                  << " tag=0x" << std::hex << invocation.tag
                  << " pc=0x" << invocation.context.pc
                  << " ra=0x" << static_cast<uint32_t>(_mm_extract_epi32(invocation.context.r[31], 0))
                  << " sp=0x" << static_cast<uint32_t>(_mm_extract_epi32(invocation.context.r[29], 0))
                  << " gp=0x" << static_cast<uint32_t>(_mm_extract_epi32(invocation.context.r[28], 0))
                  << " a0=0x" << static_cast<uint32_t>(_mm_extract_epi32(invocation.context.r[4], 0))
                  << std::dec << std::endl;
        ++s_invocationLogCount;
    }
}

EeScheduler::EeScheduler(PS2Runtime &runtime)
    : m_runtime(runtime)
{
}

EeScheduler::~EeScheduler()
{
    requestStop();
}

void EeScheduler::reset(uint8_t *rdram, const R5900Context &mainContext)
{
    m_executorThread = std::this_thread::get_id();
    m_rdram = rdram;
    m_readyQueues = {};
    m_threads.clear();
    m_semaphores.clear();
    m_eventFlags.clear();
    m_alarms.clear();
    m_intcHandlers.clear();
    m_dmacHandlers.clear();
    m_nextThreadId = kFirstThreadId;
    m_nextInvocationThreadId = -1;
    m_nextSemaphoreId = 1;
    m_nextEventFlagId = 1;
    m_nextAlarmId = 1;
    m_nextIntcHandlerId = 1;
    m_nextDmacHandlerId = 1;
    m_intcHeadOrder = 0;
    m_intcTailOrder = 1000;
    m_dmacHeadOrder = 0;
    m_dmacTailOrder = 1000;
    m_enabledIntcMask = 0xFFFFFFFFu;
    m_enabledDmacMask = 0xFFFFFFFFu;
    m_currentThreadId = 0;
    m_rescheduleRequested = false;
    m_timeSliceExpired = false;
    m_insideInterrupt = false;
    m_pendingEeTimerInterrupts = 0u;
    m_eeCycle = 0u;
    m_iopPendingEeCycles = 0u;
    m_pendingEeTimerCycles = 0u;
    m_eeTimerLazy = eeTimerLazyEnabled();
    m_eeTimerLazyScope = eeTimerLazyScope();
    // C1 build 2: parameterized flush config (only consulted when lazy; mask pushed
    // into PS2Memory so the MMIO read/write paths can flush on their own).
    m_eeTimerLazyFlushMask = m_eeTimerLazy ? eeTimerLazyFlushMask() : 0u;
    m_eeTimerLazyFlushEveryN = m_eeTimerLazy ? eeTimerLazyFlushEveryN() : 0ull;
    m_eeTimerLazyStartCycles = m_eeTimerLazy ? eeTimerLazyStartCycles() : 0ull;
    m_eeTimerLazyTrace = m_eeTimerLazy && eeTimerLazyTraceEnabled();
    m_eeTimerDeferCount = 0;
    m_nextEeTimerDeadlineCycle = 0;
    m_eeTimerVersionSeen = 0;
    m_eeTimerTraceLines = 0;
    m_runtime.memory().setEeTimerFlushMask(m_eeTimerLazyFlushMask);
    // reset() restarts m_eeCycle from 0, so the memory-side deferred state must be
    // cleared with it (otherwise stale deferred cycles would apply after the reset).
    m_runtime.memory().setEeTimerDeferredCycles(0);
    m_runtime.memory().setEeTimerFlushedMask(0);
    m_sliceEndCycle = kDefaultTimeSliceCycles;
    m_stopRequested.store(false, std::memory_order_release);
    m_checkpointPending.store(false, std::memory_order_release);
    m_debugPublishCountdown = 0u;
    m_cntEnqueueReady = 0;
    m_cntEnqueueReadyFront = 0;
    m_cntRemoveReady = 0;
    m_cntSelectReadyHit = 0;
    m_cntSelectReadyMiss = 0;
    m_cntIdleNoReady = 0;
    m_cntMakeRunning = 0;
    m_cntInvocationDispatch = 0;
    m_cntMakeDormant = 0;
    m_cntBlockCurrent = 0;
    m_cntMakeReadyEnqueued = 0;
    m_cntMakeReadySuspended = 0;
    m_cntSignalSemaWakeup = 0;
    m_cntReadyOrphanPasses = 0;
    m_readyOrphanCaptured = false;
    {
        std::lock_guard lock(m_eventMutex);
        m_events.clear();
        m_deadlines.clear();
        m_pendingInvocations.clear();
    }
    m_eventSequence = 0;
    m_invocationSequence = 0;
    // Invocation stack tops are a per-run cache keyed by (thread, depth). They must not
    // survive a reset: a stale cache makes the next run reuse prior invocation stack
    // addresses while the runtime callback-stack top has been restored, so callbacks at
    // non-cached depths run at different stack pointers and diverge guest RAM writes.
    m_invocationStackTops.clear();
    m_vsyncTick = 0;
    m_vsyncFlagAddress = 0;
    m_vsyncTickAddress = 0;
    m_gsVSyncCallback = 0;
    m_gsVSyncCallbackGp = 0;
    m_gsVSyncCallbackSp = 0;
    m_runtime.memory().gs().vsyncTick.store(0u, std::memory_order_release);
    pcsx2gs::reset();
    m_runtime.memory().resetEeTimers();

    GuestThread main{};
    main.id = kMainThreadId;
    main.context = mainContext;
    main.entry = mainContext.pc;
    // $sp is live execution state, not the stable initial stack descriptor
    // returned by ReferThreadStatus. SetupThread records that metadata.
    main.stack = 0u;
    main.gp = getRegU32(&mainContext, 28);
    main.initialPriority = 0;
    main.currentPriority = 0;
    main.status = EeThreadStatus::Ready;
    m_threads.emplace(main.id, std::move(main));
    m_readyQueues[0].push_back(kMainThreadId);
    scheduleEvent(m_eeCycle + kVBlankPeriodCycles,
                  std::chrono::steady_clock::now() + kVBlankPeriod,
                  EeEvent{EeEventType::VBlankStart, 0, 0});
    publishSnapshot();
}

// P2-a determinism save/restore (ggpo-rollback-design §5 / §12.1). Captures the
// scheduler data state that the [r011:state-hash] instrumentation measures. The
// std::function callbacks (thread wait completion / resume, invocation onComplete)
// and the host-clock hostDeadline are NOT captured: deterministic event selection is
// cycle-based, and D1 rebuilds the scheduler via reset() (callbacks reconstructed).
// Must be called while the scheduler is idle (not running).
void EeScheduler::saveState(EeSchedulerStateSnapshot &out) const
{
    out.eeCycle = m_eeCycle;
    out.sliceEndCycle = m_sliceEndCycle;
    out.nextEventCycle = m_nextDeadlineCycle.load(std::memory_order_acquire);
    out.currentThreadId = m_currentThreadId;
    out.vsyncTick = m_vsyncTick;
    out.nextThreadId = m_nextThreadId;
    out.nextInvocationThreadId = m_nextInvocationThreadId;
    out.nextSemaphoreId = m_nextSemaphoreId;
    out.nextEventFlagId = m_nextEventFlagId;
    out.nextAlarmId = m_nextAlarmId;
    out.nextIntcHandlerId = m_nextIntcHandlerId;
    out.nextDmacHandlerId = m_nextDmacHandlerId;
    out.intcHeadOrder = m_intcHeadOrder;
    out.intcTailOrder = m_intcTailOrder;
    out.dmacHeadOrder = m_dmacHeadOrder;
    out.dmacTailOrder = m_dmacTailOrder;
    out.enabledIntcMask = m_enabledIntcMask;
    out.enabledDmacMask = m_enabledDmacMask;
    out.eventSequence = m_eventSequence;
    out.invocationSequence = m_invocationSequence;
    out.vsyncFlagAddress = m_vsyncFlagAddress;
    out.vsyncTickAddress = m_vsyncTickAddress;
    out.gsVSyncCallback = m_gsVSyncCallback;
    out.gsVSyncCallbackGp = m_gsVSyncCallbackGp;
    out.gsVSyncCallbackSp = m_gsVSyncCallbackSp;
    // C1 build 2: deferred EE-timer state captured as-is (judgment #5 — no loss,
    // no double-add on rollback). The derived next-deadline cycle is recomputed
    // after restore (version mismatch forces it).
    out.eeTimerDeferredCycles = m_runtime.memory().peekEeTimerDeferredCycles();
    out.eeTimerFlushedMaskUndispatched = m_runtime.memory().peekEeTimerFlushedMask();
    out.eeTimerPendingInterrupts = m_pendingEeTimerInterrupts;

    out.threads.clear();
    out.threads.reserve(m_threads.size());
    for (const auto &[id, item] : m_threads)
    {
        // P2-b: capture invocation dispatcher threads (id < 0) as well. A mid-run
        // restore must reuse the same invocation-thread ids — and therefore the same
        // cached invocation-stack SPs (keyed by threadId<<32|depth) — as the
        // continuous run. Skipping them made loadState drop the pool, so the re-run
        // minted a fresh id (e.g. -2) and reserved an extra stack, leaving the
        // original thread's stack stale and diverging the callback-stack region (D3).
        EeThreadStateSnapshot ts{};
        ts.id = id;
        ts.context = item.context;
        ts.entry = item.entry;
        ts.stack = item.stack;
        ts.stackSize = item.stackSize;
        ts.gp = item.gp;
        ts.attr = item.attr;
        ts.option = item.option;
        ts.arg = item.arg;
        ts.initialPriority = item.initialPriority;
        ts.currentPriority = item.currentPriority;
        ts.status = static_cast<uint8_t>(item.status);
        ts.suspendCount = item.suspendCount;
        ts.wakeupCount = item.wakeupCount;
        ts.lastReadyCycle = item.lastReadyCycle;
        ts.waitEnterCycle = item.waitEnterCycle;
        ts.waitEnterVblank = item.waitEnterVblank;
        ts.waitCount = item.waitCount;
        ts.ownsStack = item.ownsStack;
        ts.tlsBase = item.tlsBase;
        ts.waitReason = static_cast<uint8_t>(item.wait.reason);
        const auto &payload = item.wait.payload;
        switch (payload.index())
        {
        case 1:
        {
            const auto &p = std::get<EeSemaphoreWait>(payload);
            ts.waitSemaId = p.id;
            break;
        }
        case 2:
        {
            const auto &p = std::get<EeEventFlagWait>(payload);
            ts.waitEvflagId = p.id;
            ts.waitEvflagBits = p.bits;
            ts.waitEvflagMode = p.mode;
            ts.waitEvflagResultAddress = p.resultAddress;
            break;
        }
        case 3:
        {
            const auto &p = std::get<EeVSyncWait>(payload);
            ts.waitVsyncAfterTick = p.afterTick;
            ts.waitVsyncFixedResult = p.fixedResult;
            break;
        }
        case 4:
        {
            const auto &p = std::get<EeExternalWait>(payload);
            ts.waitExternalType = p.type;
            ts.waitExternalToken = p.token;
            break;
        }
        default:
            break;
        }
        for (const auto &invocation : item.invocations)
        {
            EeInvocationStateSnapshot is{};
            is.kind = static_cast<uint8_t>(invocation.kind);
            is.sequence = invocation.sequence;
            is.tag = invocation.tag;
            is.context = invocation.context;
            ts.invocations.push_back(is);
        }
        out.threads.push_back(std::move(ts));
    }
    std::sort(out.threads.begin(), out.threads.end(),
              [](const auto &a, const auto &b)
              { return a.id < b.id; });

    out.semaphores.clear();
    out.semaphores.reserve(m_semaphores.size());
    for (const auto &[id, item] : m_semaphores)
    {
        EeSemaStateSnapshot ss{};
        ss.id = id;
        ss.count = item.count;
        ss.maxCount = item.maxCount;
        ss.initCount = item.initCount;
        ss.attr = item.attr;
        ss.option = item.option;
        ss.waiters.assign(item.waiters.begin(), item.waiters.end());
        ss.lastSignalCycle = item.lastSignalCycle;
        ss.lastSignalVblank = item.lastSignalVblank;
        ss.lastSignalerThreadId = item.lastSignalerThreadId;
        ss.signalCount = item.signalCount;
        out.semaphores.push_back(std::move(ss));
    }
    std::sort(out.semaphores.begin(), out.semaphores.end(),
              [](const auto &a, const auto &b)
              { return a.id < b.id; });

    out.eventFlags.clear();
    out.eventFlags.reserve(m_eventFlags.size());
    for (const auto &[id, item] : m_eventFlags)
    {
        EeEvflagStateSnapshot es{};
        es.id = id;
        es.attr = item.attr;
        es.option = item.option;
        es.initBits = item.initBits;
        es.bits = item.bits;
        es.waiters.assign(item.waiters.begin(), item.waiters.end());
        out.eventFlags.push_back(std::move(es));
    }
    std::sort(out.eventFlags.begin(), out.eventFlags.end(),
              [](const auto &a, const auto &b)
              { return a.id < b.id; });

    out.alarms.clear();
    out.alarms.reserve(m_alarms.size());
    for (const auto &[id, item] : m_alarms)
    {
        EeAlarmStateSnapshot as{};
        as.id = id;
        as.ticks = item.ticks;
        as.handler = item.handler;
        as.argument = item.argument;
        as.gp = item.gp;
        as.sp = item.sp;
        out.alarms.push_back(std::move(as));
    }
    std::sort(out.alarms.begin(), out.alarms.end(),
              [](const auto &a, const auto &b)
              { return a.id < b.id; });

    auto saveIrq = [](const std::unordered_map<int, EeIrqHandler> &handlers)
    {
        std::vector<EeIrqStateSnapshot> result;
        result.reserve(handlers.size());
        for (const auto &[id, item] : handlers)
        {
            EeIrqStateSnapshot rs{};
            rs.id = id;
            rs.cause = item.cause;
            rs.handler = item.handler;
            rs.argument = item.argument;
            rs.gp = item.gp;
            rs.sp = item.sp;
            rs.enabled = item.enabled;
            rs.order = item.order;
            result.push_back(std::move(rs));
        }
        std::sort(result.begin(), result.end(),
                  [](const auto &a, const auto &b)
                  { return a.id < b.id; });
        return result;
    };
    out.intcHandlers = saveIrq(m_intcHandlers);
    out.dmacHandlers = saveIrq(m_dmacHandlers);

    out.readyQueues.assign(static_cast<size_t>(kPriorityCount), {});
    for (int q = 0; q < kPriorityCount; ++q)
    {
        const auto &queue = m_readyQueues[static_cast<size_t>(q)];
        out.readyQueues[static_cast<size_t>(q)].assign(queue.begin(), queue.end());
    }

    {
        std::lock_guard lock(m_eventMutex);
        m_eventMutexOwnerHash.store(currentThreadOwnerHash(), std::memory_order_relaxed);
        out.deadlines.clear();
        out.deadlines.reserve(m_deadlines.size());
        for (const auto &item : m_deadlines)
        {
            EeDeadlineStateSnapshot ds{};
            ds.deadlineCycle = item.deadlineCycle;
            ds.eventType = static_cast<uint8_t>(item.event.type);
            ds.eventId = item.event.id;
            ds.eventValue = item.event.value;
            ds.sequence = item.sequence;
            out.deadlines.push_back(std::move(ds));
        }
        out.pendingInvocations.clear();
        out.pendingInvocations.reserve(m_pendingInvocations.size());
        for (const auto &item : m_pendingInvocations)
        {
            EeInvocationStateSnapshot is{};
            is.kind = static_cast<uint8_t>(item.kind);
            is.sequence = item.sequence;
            is.tag = item.tag;
            is.context = item.context;
            out.pendingInvocations.push_back(std::move(is));
        }
        m_eventMutexOwnerHash.store(0u, std::memory_order_relaxed);
    }

    // P2-b: invocation stack top cache — captured so a mid-run restore reuses the
    // same invocation stack SPs as the continuous run (sorted by key: map order is
    // nondeterministic).
    out.invocationStackTops.clear();
    out.invocationStackTops.reserve(m_invocationStackTops.size());
    for (const auto &[key, top] : m_invocationStackTops)
    {
        out.invocationStackTops.emplace_back(key, top);
    }
    std::sort(out.invocationStackTops.begin(), out.invocationStackTops.end());
}

void EeScheduler::loadState(const EeSchedulerStateSnapshot &in)
{
    m_eeCycle = in.eeCycle;
    m_sliceEndCycle = in.sliceEndCycle;
    m_nextDeadlineCycle.store(in.nextEventCycle, std::memory_order_release);
    m_currentThreadId = in.currentThreadId;
    m_vsyncTick = in.vsyncTick;
    m_nextThreadId = in.nextThreadId;
    m_nextInvocationThreadId = in.nextInvocationThreadId;
    m_nextSemaphoreId = in.nextSemaphoreId;
    m_nextEventFlagId = in.nextEventFlagId;
    m_nextAlarmId = in.nextAlarmId;
    m_nextIntcHandlerId = in.nextIntcHandlerId;
    m_nextDmacHandlerId = in.nextDmacHandlerId;
    m_intcHeadOrder = in.intcHeadOrder;
    m_intcTailOrder = in.intcTailOrder;
    m_dmacHeadOrder = in.dmacHeadOrder;
    m_dmacTailOrder = in.dmacTailOrder;
    m_enabledIntcMask = in.enabledIntcMask;
    m_enabledDmacMask = in.enabledDmacMask;
    m_eventSequence = in.eventSequence;
    m_invocationSequence = in.invocationSequence;
    m_vsyncFlagAddress = in.vsyncFlagAddress;
    m_vsyncTickAddress = in.vsyncTickAddress;
    m_gsVSyncCallback = in.gsVSyncCallback;
    m_gsVSyncCallbackGp = in.gsVSyncCallbackGp;
    m_gsVSyncCallbackSp = in.gsVSyncCallbackSp;
    m_rescheduleRequested = false;
    m_timeSliceExpired = false;
    m_insideInterrupt = false;
    // C1 build 2: deferred EE-timer state restored as-is (judgment #5); the derived
    // deadline recomputes at the next checkpointDue (version mismatch forces it).
    m_pendingEeTimerInterrupts = in.eeTimerPendingInterrupts;
    m_iopPendingEeCycles = 0u;
    m_pendingEeTimerCycles = 0u;
    m_runtime.memory().setEeTimerDeferredCycles(in.eeTimerDeferredCycles);
    m_runtime.memory().setEeTimerFlushedMask(in.eeTimerFlushedMaskUndispatched);
    m_nextEeTimerDeadlineCycle = 0u;
    m_eeTimerVersionSeen = 0u;

    m_threads.clear();
    for (const auto &ts : in.threads)
    {
        GuestThread item{};
        item.id = ts.id;
        item.context = ts.context;
        item.entry = ts.entry;
        item.stack = ts.stack;
        item.stackSize = ts.stackSize;
        item.gp = ts.gp;
        item.attr = ts.attr;
        item.option = ts.option;
        item.arg = ts.arg;
        item.initialPriority = ts.initialPriority;
        item.currentPriority = ts.currentPriority;
        item.status = static_cast<EeThreadStatus>(ts.status);
        item.suspendCount = ts.suspendCount;
        item.wakeupCount = ts.wakeupCount;
        item.lastReadyCycle = ts.lastReadyCycle;
        item.waitEnterCycle = ts.waitEnterCycle;
        item.waitEnterVblank = ts.waitEnterVblank;
        item.waitCount = ts.waitCount;
        item.ownsStack = ts.ownsStack;
        item.tlsBase = ts.tlsBase;
        item.wait.reason = static_cast<EeWaitReason>(ts.waitReason);
        switch (ts.waitReason)
        {
        case static_cast<uint8_t>(EeWaitReason::Semaphore):
            item.wait.payload = EeSemaphoreWait{ts.waitSemaId};
            break;
        case static_cast<uint8_t>(EeWaitReason::EventFlag):
            item.wait.payload = EeEventFlagWait{static_cast<int>(ts.waitEvflagId),
                                                ts.waitEvflagBits,
                                                ts.waitEvflagMode,
                                                ts.waitEvflagResultAddress};
            break;
        case static_cast<uint8_t>(EeWaitReason::VSync):
            item.wait.payload = EeVSyncWait{ts.waitVsyncAfterTick, ts.waitVsyncFixedResult};
            break;
        case static_cast<uint8_t>(EeWaitReason::External):
            item.wait.payload = EeExternalWait{ts.waitExternalType, ts.waitExternalToken};
            break;
        default:
            item.wait.payload = std::monostate{};
            break;
        }
        // item.wait.completion / item.resumeCompletion are not restored (std::function).
        for (const auto &is : ts.invocations)
        {
            GuestInvocation invocation{};
            invocation.kind = static_cast<GuestInvocationKind>(is.kind);
            invocation.sequence = is.sequence;
            invocation.tag = is.tag;
            invocation.context = is.context;
            // invocation.onComplete is not restored (std::function).
            item.invocations.push_back(std::move(invocation));
        }
        m_threads.emplace(item.id, std::move(item));
    }

    m_semaphores.clear();
    for (const auto &ss : in.semaphores)
    {
        EeSemaphore item{};
        item.id = ss.id;
        item.count = ss.count;
        item.maxCount = ss.maxCount;
        item.initCount = ss.initCount;
        item.attr = ss.attr;
        item.option = ss.option;
        item.waiters.assign(ss.waiters.begin(), ss.waiters.end());
        item.lastSignalCycle = ss.lastSignalCycle;
        item.lastSignalVblank = ss.lastSignalVblank;
        item.lastSignalerThreadId = ss.lastSignalerThreadId;
        item.signalCount = ss.signalCount;
        m_semaphores.emplace(item.id, std::move(item));
    }

    m_eventFlags.clear();
    for (const auto &es : in.eventFlags)
    {
        EeEventFlag item{};
        item.id = es.id;
        item.attr = es.attr;
        item.option = es.option;
        item.initBits = es.initBits;
        item.bits = es.bits;
        item.waiters.assign(es.waiters.begin(), es.waiters.end());
        m_eventFlags.emplace(item.id, std::move(item));
    }

    m_alarms.clear();
    for (const auto &as : in.alarms)
    {
        EeAlarm item{};
        item.id = as.id;
        item.ticks = as.ticks;
        item.handler = as.handler;
        item.argument = as.argument;
        item.gp = as.gp;
        item.sp = as.sp;
        m_alarms.emplace(item.id, std::move(item));
    }

    auto loadIrq = [](const std::vector<EeIrqStateSnapshot> &snapshots,
                      std::unordered_map<int, EeIrqHandler> &target)
    {
        target.clear();
        for (const auto &rs : snapshots)
        {
            EeIrqHandler item{};
            item.id = rs.id;
            item.cause = rs.cause;
            item.handler = rs.handler;
            item.argument = rs.argument;
            item.gp = rs.gp;
            item.sp = rs.sp;
            item.enabled = rs.enabled;
            item.order = rs.order;
            target.emplace(item.id, std::move(item));
        }
    };
    loadIrq(in.intcHandlers, m_intcHandlers);
    loadIrq(in.dmacHandlers, m_dmacHandlers);

    m_readyQueues = {};
    for (size_t q = 0; q < in.readyQueues.size() && q < static_cast<size_t>(kPriorityCount); ++q)
    {
        m_readyQueues[q].assign(in.readyQueues[q].begin(), in.readyQueues[q].end());
    }

    {
        std::lock_guard lock(m_eventMutex);
        m_eventMutexOwnerHash.store(currentThreadOwnerHash(), std::memory_order_relaxed);
        m_deadlines.clear();
        m_pendingInvocations.clear();
        m_events.clear();
        // hostDeadline is not meaningfully restored: deterministic selection is
        // cycle-based (deadlineCycle <= m_eeCycle). Anchor to now so a stale host
        // deadline cannot make the non-deterministic host gate fire past events.
        const auto now = std::chrono::steady_clock::now();
        for (const auto &ds : in.deadlines)
        {
            ScheduledEvent item{};
            item.deadlineCycle = ds.deadlineCycle;
            item.hostDeadline = now;
            item.event.type = static_cast<EeEventType>(ds.eventType);
            item.event.id = ds.eventId;
            item.event.value = ds.eventValue;
            item.sequence = ds.sequence;
            m_deadlines.push_back(item);
        }
        for (const auto &is : in.pendingInvocations)
        {
            GuestInvocation invocation{};
            invocation.kind = static_cast<GuestInvocationKind>(is.kind);
            invocation.sequence = is.sequence;
            invocation.tag = is.tag;
            invocation.context = is.context;
            m_pendingInvocations.push_back(std::move(invocation));
        }
        m_eventMutexOwnerHash.store(0u, std::memory_order_relaxed);
    }

    // P2-b: invocation stack top cache restore — pairs the guest-heap callback
    // stack state restored in GameState (asyncCallbackStackFloor/Top + blocks),
    // so the re-run reserves/reuses the same invocation stack SPs.
    m_invocationStackTops.clear();
    m_invocationStackTops.reserve(in.invocationStackTops.size());
    for (const auto &[key, top] : in.invocationStackTops)
    {
        m_invocationStackTops.emplace(key, top);
    }
}

// On-demand state hash mirroring the [r011:state-hash] ram/ctx/sched fields, for
// D1/D4 in-process comparison. rng is left 0 here; PS2Runtime fills it from the
// guest-visible RNG state. Must be called while the scheduler is idle.
DeterminismFingerprint EeScheduler::computeStateHashFingerprint() const
{
    DeterminismFingerprint fp{};
    fp.eeCycle = m_eeCycle;
    fp.vsyncTick = m_vsyncTick;

    if (m_rdram != nullptr)
    {
        uint64_t ramHash = 0xcbf29ce484222325ull;
        for (uint32_t off = 0; off < PS2_RAM_SIZE; off += 0x10000u)
        {
            const size_t chunk = static_cast<size_t>(std::min<uint32_t>(0x10000u, PS2_RAM_SIZE - off));
            ramHash = r011Fnv1a(m_rdram + off, chunk, ramHash);
        }
        fp.ramHash = ramHash;
    }

    const auto hashThreadIt = m_threads.find(m_currentThreadId);
    const R5900Context &hashCtx = hashThreadIt != m_threads.end()
                                     ? hashThreadIt->second.activeContext()
                                     : m_runtime.cpu();
    uint64_t ctxHash = 0xcbf29ce484222325ull;
    const uint32_t hashPc = static_cast<uint32_t>(hashCtx.pc);
    ctxHash = r011Fnv1a(&hashPc, sizeof(hashPc), ctxHash);
    for (int reg = 0; reg < 32; ++reg)
    {
        const uint32_t word = getRegU32(&hashCtx, reg);
        ctxHash = r011Fnv1a(&word, sizeof(word), ctxHash);
    }
    fp.ctxHash = ctxHash;

    std::vector<uint64_t> scalars;
    scalars.push_back(m_eeCycle);
    scalars.push_back(m_sliceEndCycle);
    scalars.push_back(m_nextDeadlineCycle.load(std::memory_order_acquire));
    scalars.push_back(static_cast<uint64_t>(m_currentThreadId));
    scalars.push_back(m_vsyncTick);
    scalars.push_back(static_cast<uint64_t>(m_nextThreadId));
    scalars.push_back(static_cast<uint64_t>(m_nextSemaphoreId));
    scalars.push_back(static_cast<uint64_t>(m_nextEventFlagId));
    scalars.push_back(static_cast<uint64_t>(m_nextAlarmId));
    scalars.push_back(m_deadlines.size());
    scalars.push_back(m_pendingInvocations.size());
    scalars.push_back(m_semaphores.size());
    scalars.push_back(m_eventFlags.size());
    scalars.push_back(m_alarms.size());
    for (int q = 0; q < kPriorityCount; ++q)
    {
        scalars.push_back(m_readyQueues[static_cast<size_t>(q)].size());
    }
    uint64_t schedHash = r011Fnv1a(scalars.data(), scalars.size() * sizeof(uint64_t), 0xcbf29ce484222325ull);

    std::vector<int> threadIds;
    threadIds.reserve(m_threads.size());
    for (const auto &[id, item] : m_threads)
    {
        if (id >= 0)
        {
            threadIds.push_back(id);
        }
    }
    std::sort(threadIds.begin(), threadIds.end());
    for (int id : threadIds)
    {
        const GuestThread &item = m_threads.find(id)->second;
        const R5900Context &context = item.activeContext();
        const uint64_t tid = static_cast<uint64_t>(id);
        const uint32_t pc32 = static_cast<uint32_t>(context.pc);
        const uint32_t status = static_cast<uint32_t>(item.status);
        const int priority = item.currentPriority;
        const uint32_t waitReason = static_cast<uint32_t>(item.wait.reason);
        schedHash = r011Fnv1a(&tid, sizeof(tid), schedHash);
        schedHash = r011Fnv1a(&pc32, sizeof(pc32), schedHash);
        schedHash = r011Fnv1a(&status, sizeof(status), schedHash);
        schedHash = r011Fnv1a(&priority, sizeof(priority), schedHash);
        schedHash = r011Fnv1a(&waitReason, sizeof(waitReason), schedHash);
    }

    std::vector<int> semaIds;
    semaIds.reserve(m_semaphores.size());
    for (const auto &[id, item] : m_semaphores)
    {
        semaIds.push_back(id);
    }
    std::sort(semaIds.begin(), semaIds.end());
    for (int id : semaIds)
    {
        const EeSemaphore &item = m_semaphores.find(id)->second;
        const uint64_t buf[3] = {static_cast<uint64_t>(id),
                                 static_cast<uint64_t>(item.count),
                                 item.waiters.size()};
        schedHash = r011Fnv1a(buf, sizeof(buf), schedHash);
    }

    std::vector<int> evflagIds;
    evflagIds.reserve(m_eventFlags.size());
    for (const auto &[id, item] : m_eventFlags)
    {
        evflagIds.push_back(id);
    }
    std::sort(evflagIds.begin(), evflagIds.end());
    for (int id : evflagIds)
    {
        const EeEventFlag &item = m_eventFlags.find(id)->second;
        const uint64_t buf[2] = {static_cast<uint64_t>(id), item.bits};
        schedHash = r011Fnv1a(buf, sizeof(buf), schedHash);
    }

    fp.schedHash = schedHash;
    return fp;
}

void EeScheduler::run()
{
    assertExecutor();
    m_running.store(true, std::memory_order_release);
    m_executorTidHash.store(std::hash<std::thread::id>{}(std::this_thread::get_id()), std::memory_order_relaxed);

    while (!m_stopRequested.load(std::memory_order_acquire))
    {
        m_executorPhase.store(1u, std::memory_order_relaxed);
        m_executorHeartbeat.fetch_add(1u, std::memory_order_relaxed);
        processPendingEvents();
        if (m_stopRequested.load(std::memory_order_acquire))
        {
            break;
        }

        if (m_currentThreadId == 0)
        {
            GuestThread *next = selectReady();
            if (!next && m_pendingInvocations.empty())
            {
                copyMainContextToRuntime();
                publishIdleDebugContext();
                publishSnapshot();
                ++m_cntIdleNoReady;
                // Stage 3(a) Ready-orphan scan: a thread with status == Ready that is
                // absent from m_readyQueues violates the scheduler invariant and would
                // never be dispatched (r074 stall signature: thread1 Ready, queues
                // empty, running_thread=0). Detection is O(threads); capture is
                // one-shot. Gated by sema_deadlock_diag_enabled().
                if (ps2_log::sema_deadlock_diag_enabled())
                {
                    for (const auto &[tid, item] : m_threads)
                    {
                        if (tid < 0 || item.status != EeThreadStatus::Ready)
                        {
                            continue;
                        }
                        if (item.currentPriority < 0 || item.currentPriority >= kPriorityCount)
                        {
                            // Ready with out-of-range priority: selectReady() iterates valid
                            // priorities only, so this thread can never be dispatched - a silent
                            // orphan the membership check below would skip. Count and capture once.
                            ++m_cntReadyOrphanInvalidPrio;
                            if (!m_readyOrphanCaptured)
                            {
                                captureReadyOrphanOnce(item, tid);
                            }
                            break;
                        }
                        const auto &queue = m_readyQueues[item.currentPriority];
                        if (std::find(queue.begin(), queue.end(), tid) == queue.end())
                        {
                            ++m_cntReadyOrphanPasses;
                            if (!m_readyOrphanCaptured)
                            {
                                captureReadyOrphanOnce(item, tid);
                            }
                            break;
                        }
                    }
                }
                if (ps2_log::sema_deadlock_diag_enabled() && !m_semaDeadlockCaptured)
                {
                    // Deadlock condition (user decision 2026-12-07): no runnable thread
                    // (implied here: selectReady() returned null) and every sema with
                    // waiters is at count 0 (no signal in flight). Integer comparison only.
                    uint32_t semaWaiters = 0u;
                    bool waitedSemaHasCount = false;
                    for (const auto &[semaId, sema] : m_semaphores)
                    {
                        if (!sema.waiters.empty())
                        {
                            ++semaWaiters;
                            if (sema.count != 0)
                            {
                                waitedSemaHasCount = true;
                            }
                        }
                    }
                    if (semaWaiters > 0u && !waitedSemaHasCount)
                    {
                        // Persistence condition (user decision 2026-12-07, option (c)):
                        // fire only after kSemaDeadlockIdleStreakLimit consecutive
                        // matching idle passes with no thread run in between. Boot
                        // transient idle stays far below the limit; a real deadlock
                        // persists >= 2400 passes, so this fires mid-freeze.
                        ++m_semaDeadlockIdleStreak;
                        if (m_semaDeadlockIdleStreak >= kSemaDeadlockIdleStreakLimit)
                        {
                            captureSemaDeadlockOnce();
                        }
                    }
                    else
                    {
                        m_semaDeadlockIdleStreak = 0u;
                    }
                }
                m_executorPhase.store(5u, std::memory_order_relaxed);
                // P1 perf probe (PS2X_PERF_PROBE, default OFF): idle/wait phase
                // sampling, 1 of 61 (call idx is executor-thread-only plain;
                // ns/sample totals are relaxed atomics on sampled calls only).
                const bool ppIdleSample = ps2FrameProf::perfProbeEnabled() &&
                    ((++ps2FrameProf::gPerfIdleCallIdx) % 61u == 0u);
                const uint64_t ppIdleT0 = ppIdleSample ? ps2FrameProf::nowNs() : 0u;
                waitForEvent();
                if (ppIdleSample)
                {
                    ps2FrameProf::gPerfIdleNs.fetch_add(ps2FrameProf::nowNs() - ppIdleT0, std::memory_order_relaxed);
                    ps2FrameProf::gPerfIdleSamples.fetch_add(1u, std::memory_order_relaxed);
                }
                continue;
            }
            if (next)
            {
                makeRunning(*next);
                // Any thread run breaks the idle streak (persistence condition).
                if (ps2_log::sema_deadlock_diag_enabled())
                {
                    m_semaDeadlockIdleStreak = 0u;
                }
            }
            else
            {
                GuestThread *owner = &acquireInvocationThread();
                GuestInvocation invocation = std::move(m_pendingInvocations.front());
                m_pendingInvocations.pop_front();
                owner->status = EeThreadStatus::Running;
                m_currentThreadId = owner->id;
                ++m_cntInvocationDispatch;
                renewTimeSlice();
                if (getRegU32(&invocation.context, 29) == 0u)
                {
                    SET_GPR_U32(&invocation.context, 29, invocationStackTop());
                }
                logCallbackInvocation("start", owner->id, invocation);
                owner->invocations.push_back(std::move(invocation));
                // Invocation dispatch also breaks the idle streak.
                if (ps2_log::sema_deadlock_diag_enabled())
                {
                    m_semaDeadlockIdleStreak = 0u;
                }
            }
        }

        GuestThread *running = currentThread();
        assert(running != nullptr);
        if (running->resumeCompletion)
        {
            auto completion = std::move(running->resumeCompletion);
            running->resumeCompletion = {};
            try
            {
                completion(running->activeContext());
            }
            catch (const EeDispatcherTransfer &)
            {
            }
            if (m_currentThreadId == 0)
            {
                continue;
            }
        }
        R5900Context &context = running->activeContext();
        if (m_debugPublishCountdown == 0u)
        {
            copyMainContextToRuntime();
            publishSnapshot();
            m_debugPublishCountdown = kDebugPublishDispatchInterval - 1u;
        }
        else
        {
            --m_debugPublishCountdown;
        }

        publishDebugContext(context);

        if (context.pc == 0u)
        {
            if (!running->invocations.empty())
            {
                GuestInvocation completed = std::move(running->invocations.back());
                running->invocations.pop_back();
                if (completed.onComplete)
                {
                    try
                    {
                        completed.onComplete(completed.context, running->activeContext());
                    }
                    catch (const EeDispatcherTransfer &)
                    {
                    }
                }
                continue;
            }
            // Returning from the entry point is a normal exit, but a null call or corrupt $ra lands here too.
            if (running->id > 0)
                std::cerr << "[EeScheduler] thread " << running->id << " reached pc=0 from branch_pc=0x" << std::hex
                      << context.branch_pc << " ra=0x" << getRegU32(&context, 31) << std::dec
                      << "; treating as thread exit" << std::endl;
            makeDormant(*running);
            m_currentThreadId = 0;
            copyMainContextToRuntime();
            publishIdleDebugContext();
            publishSnapshot();
            continue;
        }

        if (!m_pendingInvocations.empty() && running->invocations.empty())
        {
            GuestInvocation invocation = std::move(m_pendingInvocations.front());
            m_pendingInvocations.pop_front();
            if (getRegU32(&invocation.context, 29) == 0u)
            {
                SET_GPR_U32(&invocation.context, 29, invocationStackTop());
            }
            logCallbackInvocation("start", running->id, invocation);
            running->invocations.push_back(std::move(invocation));
            continue;
        }

        if (!m_runtime.hasFunction(context.pc))
        {
            if (!running->invocations.empty())
            {
                context.pc = 0u;
            }
            else
            {
                // Body 2 (approved 2026-12-05, task 2026-12-05-main-wall-sema-pump-scheduler-diag):
                // a missing-target whose runtime first word is `jr $ra` (0x03E00008) is an
                // empty-handler / return stub. Emulate its return (pc = $ra) so execution
                // resumes instead of killing the thread. Guards: the word must be readable,
                // $ra must be non-zero and must differ from the missing pc (a degenerate
                // self-spin falls through to the conventional handling below). Every other
                // missing target keeps the conventional makeDormant path unchanged.
                const uint64_t gracefulAddr = static_cast<uint64_t>(context.pc);
                const bool gracefulReadable = (gracefulAddr + 4u <= PS2_RAM_SIZE);
                uint32_t gracefulWord = 0u;
                if (gracefulReadable)
                {
                    std::memcpy(&gracefulWord, m_rdram + gracefulAddr, sizeof(gracefulWord));
                }
                const uint32_t gracefulRa = getRegU32(&context, 31);
                if (gracefulReadable && gracefulWord == 0x03E00008u &&
                    gracefulRa != 0u && gracefulRa != context.pc)
                {
                    std::cerr << "[missing-target:graceful-return] thread=" << running->id
                              << " pc=0x" << std::hex << context.pc
                              << " word=0x" << gracefulWord
                              << " ra=0x" << gracefulRa
                              << " entry=0x" << running->entry
                              << " vblank=" << std::dec << currentVSyncTick()
                              << std::endl;
                    context.pc = gracefulRa;
                    continue;
                }
                std::cerr << "[EeScheduler:missing-target] thread=" << running->id
                          << " entry=0x" << std::hex << running->entry
                          << " pc=0x" << context.pc
                          << " branch_pc=0x" << context.branch_pc
                          << " ra=0x" << getRegU32(&context, 31)
                          << " sp=0x" << getRegU32(&context, 29)
                          << " gp=0x" << getRegU32(&context, 28);
                const uint32_t sp = getRegU32(&context, 29);
                for (int off = -0x40; off < 0x40; off += 4)
                {
                    uint32_t word = 0u;
                    const int addr = static_cast<int>(sp) + off;
                    if (addr >= 0 && static_cast<uint32_t>(addr) + 4u <= PS2_RAM_SIZE)
                    {
                        std::memcpy(&word, m_rdram + addr, sizeof(word));
                    }
                    std::cerr << " sp[" << std::dec << off << "]=0x" << std::hex << word;
                }
                if (m_runtime.diagnosticCollectActive())
                {
                    const uint32_t s1v = getRegU32(&context, 17);
                    std::cerr << std::dec;
                    for (int off = 0x30; off < 0x130; off += 4)
                    {
                        uint32_t word = 0u;
                        const uint64_t addr = static_cast<uint64_t>(s1v) + static_cast<uint64_t>(off);
                        if (addr + 4u <= PS2_RAM_SIZE)
                        {
                            std::memcpy(&word, m_rdram + addr, sizeof(word));
                        }
                        std::cerr << " s1tbl[0x" << std::hex << off << "]=0x" << std::hex << word;
                    }
                    std::cerr << std::dec;

                    // $s4-based scheduler handler table. The confirmed run88 path is:
                    //   $s4+0x68 -> pointer -> [pointer+0] -> jalr
                    // Treat +0x68 as primary. Other offsets are exploratory probes only and
                    // must not be considered the same confidence as the confirmed handler table.
                    const uint32_t s4v = getRegU32(&context, 20);

                    struct S4Read {
                        bool ok;
                        uint32_t value;
                        const char* reason;
                    };
                    auto readAt = [&](uint64_t addr) -> S4Read {
                        if (addr > 0xFFFFFFFFull)
                            return {false, 0u, "OVERFLOW32"};
                        if (addr + 4ull > PS2_RAM_SIZE)
                            return {false, 0u, "OUT_OF_RANGE"};
                        uint32_t w = 0u;
                        std::memcpy(&w, m_rdram + static_cast<size_t>(addr), sizeof(w));
                        return {true, w, "OK"};
                    };
                    auto printS4Read = [&](const char* kind, int off, int derefOff, bool deref, const S4Read& r) {
                        if (deref)
                            std::cerr << " s4" << kind << "_hnd[0x" << std::hex << off << "+0x" << derefOff << "]=" << std::dec;
                        else
                            std::cerr << " s4" << kind << "_obj[0x" << std::hex << off << "]=" << std::dec;
                        if (r.ok)
                            std::cerr << "READ_OK:0x" << std::hex << r.value << std::dec;
                        else
                            std::cerr << "READ_FAIL:" << r.reason;
                    };

                    std::cerr << " s4=0x" << std::hex << s4v << std::dec;

                    const uint64_t primaryObjAddr = static_cast<uint64_t>(s4v) + 0x68ull;
                    const auto primaryObj = readAt(primaryObjAddr);
                    printS4Read("primary", 0x68, 0, false, primaryObj);
                    if (primaryObj.ok)
                    {
                        const uint64_t primaryPtr = primaryObj.value;
                        if (primaryPtr == 0u)
                            std::cerr << " s4primary_deref_skip[0x68]=POINTER_ZERO";
                        else
                        {
                            for (const int d : {0x0, 0x4, 0x8, 0xC})
                            {
                                const auto hnd = readAt(primaryPtr + static_cast<uint64_t>(d));
                                printS4Read("primary", 0x68, d, true, hnd);
                            }
                        }
                    }

                    for (const int off : {0x60, 0x64, 0x70})
                    {
                        const uint64_t probeObjAddr = static_cast<uint64_t>(s4v) + static_cast<uint64_t>(off);
                        const auto probeObj = readAt(probeObjAddr);
                        printS4Read("probe", off, 0, false, probeObj);
                        if (!probeObj.ok)
                            continue;
                        const uint64_t probePtr = probeObj.value;
                        if (probePtr == 0u)
                        {
                            std::cerr << " s4probe_deref_skip[0x" << std::hex << off << "]=POINTER_ZERO" << std::dec;
                            continue;
                        }
                        for (const int d : {0x0, 0x4, 0x8, 0xC})
                        {
                            const auto hnd = readAt(probePtr + static_cast<uint64_t>(d));
                            printS4Read("probe", off, d, true, hnd);
                        }
                    }
                }
                std::cerr << std::dec << std::endl;
                if (m_runtime.diagnosticCollectActive())
                {
                    static uint32_t s_diagSchedulerMissing = 0u;
                    ++s_diagSchedulerMissing;
                    if (s_diagSchedulerMissing >= m_runtime.diagnosticMissingStopLimit())
                    {
                        std::cerr << "[r004:diag] scheduler-collect-complete reports="
                                  << s_diagSchedulerMissing
                                  << " last_pc=0x" << std::hex << context.pc << std::dec << std::endl;
                        std::cerr.flush();
                        m_runtime.requestStop();
                    }
                }
                m_runtime.reportMissingFunction(m_rdram,
                                                &context,
                                                context.pc,
                                                context.pc,
                                                PS2Runtime::GuestBranchKind::DirectJump,
                                                "EE scheduler");
                makeDormant(*running);
                m_currentThreadId = 0;
            }
            continue;
        }
        PS2Runtime::RecompiledFunction function = m_runtime.lookupFunction(context.pc);

        if (ps2_log::callback_stack_diag_enabled() && (context.pc == 0x29fe20u || context.pc == 0x29fea0u || context.pc == 0x15db30u || context.pc == 0x286420u || context.pc == 0x2862a0u || context.pc == 0x287010u || context.pc == 0x286a90u || context.pc == 0x29a5b0u || context.pc == 0x286d00u || context.pc == 0x288f00u || context.pc == 0x1443b0u || context.pc == 0x1435c0u || context.pc == 0x1434d0u || context.pc == 0x1433e0u || context.pc == 0x23cbb0u || context.pc == 0x247330u || context.pc == 0x24f830u || context.pc == 0x23a2d0u || context.pc == 0x23a150u)) {
            static uint32_t schedulerExecReports = 0;
            if (schedulerExecReports < 64) {
                ++schedulerExecReports;
                std::cerr << "[r004:scheduler-exec] pc=0x" << std::hex << context.pc
                          << " entry=0x" << running->entry
                          << " ra=0x" << getRegU32(&context, 31)
                          << std::dec << std::endl;
            }
        }

        if (checkpointDue(kGuestDispatchCycles))
        {
            continue;
        }

        // P1 perf probe (PS2X_PERF_PROBE, default OFF): guest-dispatch phase
        // sampling, 1 of 61 calls (call idx executor-thread-only plain). t0 here;
        // accumulated after the try/catch (rethrowing catches skip it).
        const bool ppDispatchSample = ps2FrameProf::perfProbeEnabled() &&
            ((++ps2FrameProf::gPerfDispatchCallIdx) % 61u == 0u);
        const uint64_t ppDispatchT0 = ppDispatchSample ? ps2FrameProf::nowNs() : 0u;
        try
        {
            m_insideInterrupt = !running->invocations.empty() && running->invocations.back().kind == GuestInvocationKind::Interrupt;
            m_guestExecuting.store(true, std::memory_order_release);
            // I.76c diagnostics (observation only): guest dispatch elapsed probe —
            // a freeze with guestExec=1 + huge age means the executor is stuck
            // inside this dispatch (guest spin or a blocking native call).
            m_guestDispatchSinceUs.store(static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(
                std::chrono::steady_clock::now().time_since_epoch()).count()), std::memory_order_relaxed);
            // Addendum-21 block-diag (observation only): record the top-level
            // dispatch target so the stall dump can identify the frozen/crawl driver.
            if (ps2BlockDiag::enabled())
            {
                m_topDispatchPc.store(context.pc, std::memory_order_relaxed);
            }
            function(m_rdram, &context, &m_runtime);
            m_guestDispatchSinceUs.store(0u, std::memory_order_relaxed);
            m_guestExecuting.store(false, std::memory_order_release);
            m_insideInterrupt = false;
        }
        catch (const EeDispatcherTransfer &)
        {
            m_guestDispatchSinceUs.store(0u, std::memory_order_relaxed);
            m_guestExecuting.store(false, std::memory_order_release);
            m_insideInterrupt = false;
        }
        catch (const std::system_error &e)
        {
            // Stall diagnosis (2026-12-08): log the std::system_error (e.g. the stochastic
            // EDEADLK) with the VECH-captured throw-site stack, then rethrow unchanged.
            m_guestDispatchSinceUs.store(0u, std::memory_order_relaxed);
            m_guestExecuting.store(false, std::memory_order_release);
            m_running.store(false, std::memory_order_release);
            publishSnapshot();
            std::cerr << "[ee-scheduler:system-error] code=" << e.code().value()
                      << " category=" << e.code().category().name()
                      << " what=" << e.what()
                      << " thread=" << m_currentThreadId
                      << " dbgPc=0x" << std::hex << context.pc << std::dec << std::endl;
            ps2StallDiag::logLastThrowSite("ee-scheduler-dispatch");
            throw;
        }
        catch (...)
        {
            m_guestDispatchSinceUs.store(0u, std::memory_order_relaxed);
            m_guestExecuting.store(false, std::memory_order_release);
            m_running.store(false, std::memory_order_release);
            publishSnapshot();
            throw;
        }

        if (ppDispatchSample)
        {
            ps2FrameProf::gPerfDispatchNs.fetch_add(ps2FrameProf::nowNs() - ppDispatchT0, std::memory_order_relaxed);
            ps2FrameProf::gPerfDispatchSamples.fetch_add(1u, std::memory_order_relaxed);
        }

        processPendingEvents();
        if (m_rescheduleRequested && m_currentThreadId != 0)
        {
            GuestThread *preempted = currentThread();
            assert(preempted != nullptr);
            enqueueReady(*preempted, !m_timeSliceExpired);
            m_currentThreadId = 0;
            m_rescheduleRequested = false;
            m_timeSliceExpired = false;
        }
    }

    m_guestExecuting.store(false, std::memory_order_release);
    m_running.store(false, std::memory_order_release);
    copyMainContextToRuntime();
    publishSnapshot();
    if (ps2_log::sema_deadlock_diag_enabled() && m_targetVSyncTick == 0u)
    {
        dumpSchedulerCounters();
    }
}

uint64_t EeScheduler::currentThreadOwnerHash() const
{
    return std::hash<std::thread::id>{}(std::this_thread::get_id());
}

void EeScheduler::noteMainThread()
{
    m_mainTidHash.store(std::hash<std::thread::id>{}(std::this_thread::get_id()), std::memory_order_relaxed);
}

bool EeScheduler::inspectEventQueue(EeEventQueueInfo &out)
{
    std::unique_lock<std::mutex> lock(m_eventMutex, std::try_to_lock);
    if (!lock.owns_lock())
    {
        out.held = true;
        return false;
    }
    out.held = false;
    out.eventsSize = m_events.size();
    out.deadlinesSize = m_deadlines.size();
    out.cycleDueCount = 0u;
    out.minCycleDueHostAgeUs = 0;
    const auto now = std::chrono::steady_clock::now();
    bool firstCycleDue = true;
    for (const auto &item : m_deadlines)
    {
        if (item.deadlineCycle <= m_eeCycle)
        {
            ++out.cycleDueCount;
            const int64_t ageUs = static_cast<int64_t>(
                std::chrono::duration_cast<std::chrono::microseconds>(now - item.hostDeadline).count());
            if (firstCycleDue || ageUs < out.minCycleDueHostAgeUs)
            {
                out.minCycleDueHostAgeUs = ageUs;
                firstCycleDue = false;
            }
        }
    }
    out.nextDeadlineCycle = m_nextDeadlineCycle.load(std::memory_order_acquire);
    out.eeCycle = m_eeCycle;
    out.checkpointPending = m_checkpointPending.load(std::memory_order_acquire);
    out.pendingInvocationsSize = m_pendingInvocations.size();
    out.stopRequested = m_stopRequested.load(std::memory_order_acquire);
    out.deterministic = schedulerDeterministicEnabled();
    return true;
}

void EeScheduler::requestStop()
{
    m_stopRequested.store(true, std::memory_order_release);
    m_checkpointPending.store(true, std::memory_order_release);
    m_eventCv.notify_all();
}

bool EeScheduler::deterministicEnabled() const
{
    return schedulerDeterministicEnabled();
}

void EeScheduler::postEvent(EeEvent event)
{
    if (event.type == EeEventType::Stop)
    {
        requestStop();
        return;
    }

    {
        std::lock_guard lock(m_eventMutex);
        m_eventMutexOwnerHash.store(currentThreadOwnerHash(), std::memory_order_relaxed);
        m_events.push_back(event);
        m_checkpointPending.store(true, std::memory_order_release);
        m_eventMutexOwnerHash.store(0u, std::memory_order_relaxed);
    }
    m_eventCv.notify_one();
}

bool EeScheduler::checkpointDue(uint32_t cycles) noexcept
{
    // PS2X_SAVE_PROFILE probe (perf item1): call-frequency counters only.
    if (ps2FrameProf::saveProfileEnabled())
    {
        ps2FrameProf::gCheckpointDueCalls.fetch_add(1u, std::memory_order_relaxed);
    }
    advanceGuestCycles(cycles);
    if (m_iopPendingEeCycles >= kIopBatchEeCycles)
    {
        flushIopCycles();
    }

    if (m_checkpointPending.load(std::memory_order_acquire) ||
        m_stopRequested.load(std::memory_order_acquire))
    {
        return true;
    }

    // C1 build 2: checkpoint linkage restoration for deferred timers (judgment #1).
    // (a) an MMIO/query-flushed mask needs a checkpoint for dispatch — mirrors the
    //     OFF semantics "mask != 0 -> checkpointPending"; (b) DEADLINE bit: recompute
    //     the next timer deadline when the memory state version changed (MMIO write /
    //     reset / flush) and yield on the true guest cycle.
    if (m_eeTimerLazy)
    {
        PS2Memory &mem = m_runtime.memory();
        if (mem.hasEeTimerFlushedMask())
        {
            m_checkpointPending.store(true, std::memory_order_release);
            return true;
        }
        if ((m_eeTimerLazyFlushMask & PS2Memory::kEeTimerFlushDeadlineBit) != 0u)
        {
            if (mem.eeTimerStateVersion() != m_eeTimerVersionSeen)
            {
                m_eeTimerVersionSeen = mem.eeTimerStateVersion();
                recomputeEeTimerDeadline();
            }
            if (m_nextEeTimerDeadlineCycle != 0u && m_eeCycle >= m_nextEeTimerDeadlineCycle)
            {
                if (m_eeTimerLazyTrace)
                {
                    eeTimerTracef("deadline checkpoint: eeCycle=%llu deadline=%llu overshot=%llu\n",
                                  static_cast<unsigned long long>(m_eeCycle),
                                  static_cast<unsigned long long>(m_nextEeTimerDeadlineCycle),
                                  static_cast<unsigned long long>(m_eeCycle - m_nextEeTimerDeadlineCycle));
                }
                m_checkpointPending.store(true, std::memory_order_release);
                return true;
            }
        }
    }

    const uint64_t nextEventCycle = m_nextDeadlineCycle.load(std::memory_order_acquire);
    if (nextEventCycle != 0u && m_eeCycle >= nextEventCycle)
    {
        m_checkpointPending.store(true, std::memory_order_release);
        return true;
    }

    if (m_eeCycle < m_sliceEndCycle)
    {
        return false;
    }

    const GuestThread *running = currentThread();
    logPriorityDiagIfNeeded(running);
    if (running != nullptr && hasReadyAtOrAbovePriority(running->currentPriority))
    {
        m_rescheduleRequested = true;
        m_timeSliceExpired = true;
        return true;
    }

    renewTimeSlice();
    return false;
}

// C1 build 2: next timer IRQ deadline from the current (possibly stale) timer state
// plus the deferred cycles. The timer state is "as of" the last advance/flush; the
// deferred cycles moved m_eeCycle by exactly the same amount, so
// stateCycle = m_eeCycle - deferred and deadline = stateCycle + distance. With the
// WRITE flush bit on, MMIO writes land on fresh state (deferred == 0 at that point)
// and the version bump forces this recompute at the next checkpointDue.
void EeScheduler::recomputeEeTimerDeadline() noexcept
{
    PS2Memory &mem = m_runtime.memory();
    const uint64_t dist = mem.cyclesUntilNextEeTimerInterrupt();
    if (dist == std::numeric_limits<uint64_t>::max())
    {
        m_nextEeTimerDeadlineCycle = 0u;
        return;
    }
    const uint64_t deferred = mem.peekEeTimerDeferredCycles();
    const uint64_t stateCycle = m_eeCycle > deferred ? m_eeCycle - deferred : 0u;
    m_nextEeTimerDeadlineCycle = stateCycle + dist;
}

void EeScheduler::eeTimerTracef(const char *format, ...) const noexcept
{
    if (m_eeTimerTraceLines >= 256u)
    {
        return;
    }
    ++m_eeTimerTraceLines;
    va_list args;
    va_start(args, format);
    std::fprintf(stderr, "[ee-lazy-trace] ");
    std::vfprintf(stderr, format, args);
    std::fflush(stderr);
    va_end(args);
}

void EeScheduler::accountCycles(uint32_t cycles) noexcept
{
    m_executorPhase.store(6u, std::memory_order_relaxed);
    advanceGuestCycles(cycles);
    flushIopCycles();
}

void EeScheduler::advanceGuestCycles(uint32_t cycles) noexcept
{
    const uint64_t elapsed = std::max<uint64_t>(1u, cycles);
    m_eeCycle += elapsed;
    // PS2X_SAVE_PROFILE probe (perf item1): call-frequency + cycle-sum counters.
    if (ps2FrameProf::saveProfileEnabled())
    {
        ps2FrameProf::gAdvanceGuestCycleCalls.fetch_add(1u, std::memory_order_relaxed);
        ps2FrameProf::gAdvanceGuestCycleSum.fetch_add(elapsed, std::memory_order_relaxed);
    }
    if (m_eeTimerLazy && m_eeCycle >= m_eeTimerLazyStartCycles)
    {
        PS2Memory &mem = m_runtime.memory();
        // C1 build 2: timer deferral is owned by PS2Memory (m_eeTimerDeferredCycles)
        // so the MMIO read/write/query flush points can apply it; IPU/GIF deferral
        // (scope=ipugif) stays scheduler-side in m_pendingEeTimerCycles.
        // START_CYCLES gate: below the threshold the full path runs (isolates
        // frame-0 initialization-write residue, hypothesis B).
        if (m_eeTimerLazyScope == 1)
        {
            mem.advanceIpuCycles(elapsed);
            mem.clearGifFqc();
            mem.deferEeTimerCycles(elapsed);
        }
        else if (m_eeTimerLazyScope == 2)
        {
            m_pendingEeTimerInterrupts |= mem.advanceTimerCounters(elapsed);
            m_pendingEeTimerCycles += elapsed;
        }
        else
        {
            // scope=all: timers defer memory-side; the IPU/GIF part stays in the
            // scheduler accumulator (flushed with advanceIpuCycles+clearGifFqc in
            // processPendingEvents, in the original IPU->GIF->timers order).
            mem.deferEeTimerCycles(elapsed);
            m_pendingEeTimerCycles += elapsed;
        }
        // EVERY_N: forced flush for bisection (mask feeds the dispatch queue and the
        // checkpoint trigger directly, like the non-lazy path).
        if (m_eeTimerLazyScope != 2 && m_eeTimerLazyFlushEveryN != 0ull &&
            (++m_eeTimerDeferCount % m_eeTimerLazyFlushEveryN) == 0ull)
        {
            m_pendingEeTimerInterrupts |= mem.flushEeTimerCycles(PS2Memory::kEeTimerFlushEveryN);
        }
    }
    else
    {
        m_pendingEeTimerInterrupts |= m_runtime.memory().advanceEeTimers(elapsed);
    }
    m_iopPendingEeCycles += elapsed;
    if (m_pendingEeTimerInterrupts != 0u)
    {
        m_checkpointPending.store(true, std::memory_order_release);
    }
}

void EeScheduler::flushIopCycles() noexcept
{
    if (m_iopPendingEeCycles == 0u)
    {
        return;
    }
    // IOP gate (PS2X_IOP_GATE default OFF, task 2026-12-19-native-first-audit-replan):
    // when frozen (set by the online loop at battle entry), skip IOP code execution
    // (advanceIopEeCycles -> runEeCycles) and discard the pending EE cycles — IOP freeze
    // for the battle window (no catch-up spike at battle end). Saves iopFlush (~0.369 ms/F
    // post-C1). Bit-identical when OFF (flag false -> normal path below). RPCs during freeze
    // get the existing handleIopRpc fallback (unhandled -> copy/zero); determinism gate (rdram
    // checksum, fixed window 16496) verifies the battle-RPC-is-host-handled hypothesis.
    if (m_iopGateFreeze.load(std::memory_order_relaxed))
    {
        m_iopPendingEeCycles = 0u;
        return;
    }
    const uint64_t pending = m_iopPendingEeCycles;
    m_iopPendingEeCycles = 0u;
    // PS2X_SAVE_PROFILE probe (step-decomposition): IOP-flush sampled cost
    // (1 of 61 calls). Inert when the env is unset.
    const bool sp = ps2FrameProf::saveProfileEnabled();
    const uint64_t spIdx = sp ? ps2FrameProf::gIopFlushCalls.fetch_add(1u, std::memory_order_relaxed) + 1u : 0u;
    const bool spSample = sp && (spIdx % 61u) == 0u;
    const uint64_t spT0 = spSample ? ps2FrameProf::nowNs() : 0u;
    m_runtime.advanceIopEeCycles(pending);
    if (spSample)
    {
        ps2FrameProf::gIopFlushNs.fetch_add(ps2FrameProf::nowNs() - spT0, std::memory_order_relaxed);
        ps2FrameProf::gIopFlushSamples.fetch_add(1u, std::memory_order_relaxed);
    }
}

bool EeScheduler::isExecutingGuest() const noexcept
{
    return m_guestExecuting.load(std::memory_order_acquire);
}

void EeScheduler::setupCurrentThread(uint32_t stack, uint32_t stackSize, uint32_t gp)
{
    assertExecutor();
    GuestThread *target = currentThread();
    if (!target)
    {
        return;
    }

    target->stack = stack;
    target->stackSize = stackSize;
    target->gp = gp;
    publishSnapshot();
}

int EeScheduler::createThread(const EeThreadCreateParams &params)
{
    assertExecutor();
    if (params.priority < 1 || params.priority >= kPriorityCount)
    {
        return KE_ILLEGAL_PRIORITY;
    }

    const int id = allocateThreadId();
    if (id == 0)
    {
        return KE_ERROR;
    }

    GuestThread thread{};
    thread.id = id;
    thread.entry = params.entry;
    thread.stack = params.stack;
    thread.stackSize = params.stackSize;
    thread.gp = params.gp;
    thread.attr = params.attr;
    thread.option = params.option;
    thread.initialPriority = params.priority;
    thread.currentPriority = params.priority;
    thread.status = EeThreadStatus::Dormant;
    m_threads.emplace(id, std::move(thread));
    publishSnapshot();
    return id;
}

int EeScheduler::deleteThread(int id, uint32_t &ownedStack)
{
    assertExecutor();
    ownedStack = 0;
    if (id <= kMainThreadId)
    {
        return KE_ILLEGAL_THID;
    }
    auto it = m_threads.find(id);
    if (it == m_threads.end())
    {
        return KE_UNKNOWN_THID;
    }
    if (it->second.status != EeThreadStatus::Dormant)
    {
        return KE_NOT_DORMANT;
    }
    if (it->second.ownsStack)
    {
        ownedStack = it->second.stack;
    }
    m_threads.erase(it);
    publishSnapshot();
    return KE_OK;
}

int EeScheduler::startThread(int id, uint32_t arg, const R5900Context &caller, bool interruptSafe)
{
    assertExecutor();
    GuestThread *target = thread(id);
    if (!target)
    {
        return KE_UNKNOWN_THID;
    }
    if (target->status != EeThreadStatus::Dormant)
    {
        return KE_NOT_DORMANT;
    }

    target->context = R5900Context{};
    target->context.pc = target->entry;
    target->arg = arg;
    target->suspendCount = 0;
    target->wakeupCount = 0;
    target->wait = {};
    SET_GPR_U32(&target->context, 4, arg);
    SET_GPR_U32(&target->context, 28, target->gp != 0u ? target->gp : getRegU32(&caller, 28));
    const uint32_t stackTop = target->stack != 0u
                                  ? (target->stack + target->stackSize) & ~0xFu
                                  : getRegU32(&caller, 29);
    SET_GPR_U32(&target->context, 29, stackTop);
    SET_GPR_U32(&target->context, 31, 0u);
    enqueueReady(*target);
    requestPreemptionIfHigher(*target, interruptSafe);
    publishSnapshot();
    return KE_OK;
}

[[noreturn]] void EeScheduler::exitCurrent(bool deleteThreadRecord)
{
    assertExecutor();
    GuestThread *exiting = currentThread();
    assert(exiting != nullptr);
    const int id = exiting->id;
    const uint32_t ownedStack = deleteThreadRecord && exiting->ownsStack ? exiting->stack : 0u;
    makeDormant(*exiting);
    m_currentThreadId = 0;
    if (deleteThreadRecord && id != kMainThreadId)
    {
        m_threads.erase(id);
    }
    if (ownedStack != 0u)
    {
        m_runtime.guestFree(ownedStack);
    }
    publishSnapshot();
    throw EeDispatcherTransfer{};
}

int EeScheduler::terminateThread(int id, uint32_t &ownedStack, bool interruptSafe)
{
    assertExecutor();
    ownedStack = 0;
    if (id == 0 || id == m_currentThreadId)
    {
        return KE_ILLEGAL_THID;
    }
    GuestThread *target = thread(id);
    if (!target)
    {
        return KE_UNKNOWN_THID;
    }
    if (target->status == EeThreadStatus::Dormant)
    {
        return KE_DORMANT;
    }
    if (target->ownsStack)
    {
        ownedStack = target->stack;
        target->ownsStack = false;
    }
    makeDormant(*target);
    (void)interruptSafe;
    publishSnapshot();
    return KE_OK;
}

int EeScheduler::suspendThread(int id, bool interruptSafe)
{
    assertExecutor();
    if (id == 0)
    {
        id = m_currentThreadId;
    }
    GuestThread *target = thread(id);
    if (!target)
    {
        return KE_UNKNOWN_THID;
    }
    if (target->status == EeThreadStatus::Dormant)
    {
        return KE_DORMANT;
    }

    ++target->suspendCount;
    switch (target->status)
    {
    case EeThreadStatus::Running:
        target->status = EeThreadStatus::Suspended;
        m_currentThreadId = 0;
        m_rescheduleRequested = true;
        break;
    case EeThreadStatus::Ready:
        removeReady(*target);
        target->status = EeThreadStatus::Suspended;
        break;
    case EeThreadStatus::Waiting:
        target->status = EeThreadStatus::WaitingSuspended;
        break;
    case EeThreadStatus::WaitingSuspended:
    case EeThreadStatus::Suspended:
        break;
    case EeThreadStatus::Dormant:
        break;
    }
    if (interruptSafe && m_insideInterrupt)
    {
        m_rescheduleRequested = true;
    }
    publishSnapshot();
    return KE_OK;
}

int EeScheduler::resumeThread(int id, bool interruptSafe)
{
    assertExecutor();
    if (id == 0)
    {
        return KE_ILLEGAL_THID;
    }
    GuestThread *target = thread(id);
    if (!target)
    {
        return KE_UNKNOWN_THID;
    }
    if (target->suspendCount == 0)
    {
        return KE_NOT_SUSPEND;
    }
    --target->suspendCount;
    if (target->suspendCount != 0)
    {
        return KE_OK;
    }
    if (target->status == EeThreadStatus::WaitingSuspended)
    {
        target->status = EeThreadStatus::Waiting;
    }
    else if (target->status == EeThreadStatus::Suspended)
    {
        enqueueReady(*target);
        requestPreemptionIfHigher(*target, interruptSafe);
    }
    publishSnapshot();
    return KE_OK;
}

void EeScheduler::sleepCurrent()
{
    assertExecutor();
    GuestThread *self = currentThread();
    assert(self != nullptr);
    if (self->wakeupCount != 0u)
    {
        --self->wakeupCount;
        setReturnS32(&self->activeContext(), KE_OK);
        return;
    }
    blockCurrent(EeWaitState{EeWaitReason::Sleep, std::monostate{}});
}

int EeScheduler::wakeupThread(int id, bool interruptSafe)
{
    assertExecutor();
    if (id == 0 || id == m_currentThreadId)
    {
        return KE_ILLEGAL_THID;
    }
    GuestThread *target = thread(id);
    if (!target)
    {
        return KE_UNKNOWN_THID;
    }
    if (target->status == EeThreadStatus::Dormant)
    {
        return KE_DORMANT;
    }
    if ((target->status == EeThreadStatus::Waiting || target->status == EeThreadStatus::WaitingSuspended) &&
        target->wait.reason == EeWaitReason::Sleep)
    {
        makeReady(*target, KE_OK, interruptSafe);
    }
    else
    {
        ++target->wakeupCount;
    }
    publishSnapshot();
    return KE_OK;
}

int EeScheduler::cancelWakeup(int id)
{
    assertExecutor();
    if (id == 0)
    {
        id = m_currentThreadId;
    }
    GuestThread *target = thread(id);
    if (!target)
    {
        return KE_UNKNOWN_THID;
    }
    const int old = static_cast<int>(target->wakeupCount);
    target->wakeupCount = 0;
    publishSnapshot();
    return old;
}

int EeScheduler::changePriority(int id, int priority, bool interruptSafe, int &oldPriority)
{
    assertExecutor();
    if (priority < 1 || priority >= kPriorityCount)
    {
        return KE_ILLEGAL_PRIORITY;
    }
    if (id == 0)
    {
        id = m_currentThreadId;
    }
    GuestThread *target = thread(id);
    if (!target)
    {
        return KE_UNKNOWN_THID;
    }
    oldPriority = target->currentPriority;
    if (target->status == EeThreadStatus::Ready)
    {
        removeReady(*target);
        target->currentPriority = priority;
        enqueueReady(*target);
        requestPreemptionIfHigher(*target, interruptSafe);
    }
    else
    {
        target->currentPriority = priority;
        if (target->status == EeThreadStatus::Running)
        {
            for (int p = 0; p < target->currentPriority; ++p)
            {
                if (!m_readyQueues[p].empty())
                {
                    m_rescheduleRequested = true;
                    break;
                }
            }
        }
    }
    publishSnapshot();
    return KE_OK;
}

int EeScheduler::rotateReadyQueue(int priority, bool interruptSafe)
{
    assertExecutor();
    if (priority == 0)
    {
        const GuestThread *self = currentThread();
        priority = self ? self->currentPriority : 0;
    }
    if (priority < 0 || priority >= kPriorityCount)
    {
        return KE_ILLEGAL_PRIORITY;
    }

    GuestThread *self = currentThread();
    if (self && self->currentPriority == priority)
    {
        enqueueReady(*self);
        m_currentThreadId = 0;
        m_rescheduleRequested = true;
    }
    else
    {
        auto &queue = m_readyQueues[priority];
        if (queue.size() > 1u)
        {
            const int head = queue.front();
            queue.pop_front();
            queue.push_back(head);
        }
    }
    (void)interruptSafe;
    publishSnapshot();
    return KE_OK;
}

int EeScheduler::releaseWait(int id, bool interruptSafe)
{
    assertExecutor();
    if (id == 0)
    {
        return KE_ILLEGAL_THID;
    }
    GuestThread *target = thread(id);
    if (!target)
    {
        return KE_UNKNOWN_THID;
    }
    if (target->status != EeThreadStatus::Waiting && target->status != EeThreadStatus::WaitingSuspended)
    {
        return KE_NOT_WAIT;
    }
    removeFromWaitObject(*target);
    makeReady(*target, KE_RELEASE_WAIT, interruptSafe);
    publishSnapshot();
    return KE_OK;
}

void EeScheduler::transferIfRequested(bool interruptSafe)
{
    assertExecutor();
    if (interruptSafe || m_insideInterrupt || !m_rescheduleRequested)
    {
        return;
    }
    if (m_currentThreadId != 0)
    {
        GuestThread *self = currentThread();
        assert(self != nullptr);
        enqueueReady(*self, true);
        m_currentThreadId = 0;
    }
    m_rescheduleRequested = false;
    m_timeSliceExpired = false;
    publishSnapshot();
    throw EeDispatcherTransfer{};
}

int EeScheduler::createSemaphore(int initCount, int maxCount, uint32_t attr, uint32_t option)
{
    assertExecutor();
    if (maxCount <= 0 || initCount < 0 || initCount > maxCount)
    {
        return KE_ERROR;
    }
    const int id = allocatePositiveId(m_nextSemaphoreId, m_semaphores);
    if (id == 0)
    {
        return KE_ERROR;
    }
    EeSemaphore semaphore{};
    semaphore.id = id;
    semaphore.count = initCount;
    semaphore.maxCount = maxCount;
    semaphore.initCount = initCount;
    semaphore.attr = attr;
    semaphore.option = option;
    m_semaphores.emplace(id, std::move(semaphore));
    publishSnapshot();
    return id;
}

int EeScheduler::deleteSemaphore(int id, bool interruptSafe)
{
    assertExecutor();
    auto it = m_semaphores.find(id);
    if (it == m_semaphores.end())
    {
        return KE_UNKNOWN_SEMID;
    }
    std::deque<int> waiters = std::move(it->second.waiters);
    m_semaphores.erase(it);
    for (const int threadId : waiters)
    {
        if (GuestThread *waiter = thread(threadId))
        {
            makeReady(*waiter, KE_WAIT_DELETE, interruptSafe);
        }
    }
    publishSnapshot();
    return id;
}

    int EeScheduler::signalSemaphore(int id, bool interruptSafe)
    {
        assertExecutor();
        static const bool kSema4Diag = [] { const char *e = std::getenv("PS2X_SEMA_DIAG"); return e != nullptr && e[0] == '1'; }();
        if (kSema4Diag && id == 4)
        {
            EeSemaphore *diagObj = semaphore(id);
            std::cerr << "[input-diag:sema4-signal] id=" << id
                      << " interruptSafe=" << interruptSafe
                      << " waiters_before=" << (diagObj ? diagObj->waiters.size() : 0u)
                      << std::endl;
        }
        if (ps2_log::sema_deadlock_diag_enabled())
        {
            m_semaSignalRing[m_semaSignalRingNext] =
                SemaSignalEvent{currentVSyncTick(), m_eeCycle, m_currentThreadId, static_cast<uint32_t>(id)};
            m_semaSignalRingNext = (m_semaSignalRingNext + 1u) % kSemaSignalRingCapacity;
            if (m_semaSignalRingCount < kSemaSignalRingCapacity)
            {
                ++m_semaSignalRingCount;
            }
        }
        EeSemaphore *object = semaphore(id);
    if (!object)
    {
        return KE_UNKNOWN_SEMID;
    }
    object->lastSignalCycle = m_eeCycle;
    object->lastSignalVblank = currentVSyncTick();
    object->lastSignalerThreadId = m_currentThreadId;
    ++object->signalCount;
    if (!object->waiters.empty())
    {
        const int waiterId = object->waiters.front();
        object->waiters.pop_front();
        GuestThread *waiter = thread(waiterId);
        assert(waiter != nullptr);
        ++m_cntSignalSemaWakeup;
        makeReady(*waiter, id, interruptSafe);
        publishSnapshot();
        return id;
    }
    if (object->count == object->maxCount)
    {
        return KE_SEMA_OVF;
    }
    ++object->count;
    publishSnapshot();
    return id;
}

int EeScheduler::pollSemaphore(int id)
{
    assertExecutor();
    EeSemaphore *object = semaphore(id);
    if (!object)
    {
        return KE_UNKNOWN_SEMID;
    }
    if (object->count == 0)
    {
        return KE_SEMA_ZERO;
    }
    --object->count;
    publishSnapshot();
    return id;
}

void EeScheduler::waitSemaphore(int id)
{
    assertExecutor();
    EeSemaphore *object = semaphore(id);
    if (!object)
    {
        GuestThread *self = currentThread();
        assert(self != nullptr);
        setReturnS32(&self->activeContext(), KE_UNKNOWN_SEMID);
        return;
    }
    if (object->count != 0)
    {
        --object->count;
        GuestThread *self = currentThread();
        assert(self != nullptr);
        setReturnS32(&self->activeContext(), id);
        publishSnapshot();
        return;
    }
    GuestThread *self = currentThread();
    assert(self != nullptr);
    object->waiters.push_back(self->id);
    blockCurrent(EeWaitState{EeWaitReason::Semaphore, EeSemaphoreWait{id}});
}

void EeScheduler::captureSemaDeadlockOnce()
{
    // One-shot deadlock capture (user decision 2026-12-07, task 2026-12-05-main-wall).
    // Observation only: integer state dump + SignalSema ring; no behavior change.
    // Feeds the jump-in stop-point classification (sema wait vs spin vs loop).
    m_semaDeadlockCaptured = true;
    std::cerr << "[sema-deadlock:trigger] vblank=" << currentVSyncTick()
              << " threads=" << m_threads.size()
              << " streak=" << m_semaDeadlockIdleStreak << std::endl;
    for (const auto &[id, item] : m_threads)
    {
        if (id < 0)
        {
            continue;
        }
        const R5900Context &context = item.activeContext();
        int waitSema = -1;
        if (item.wait.reason == EeWaitReason::Semaphore)
        {
            waitSema = std::get<EeSemaphoreWait>(item.wait.payload).id;
        }
        std::cerr << "[sema-deadlock:thread] id=" << id
                  << " status=" << static_cast<int>(item.status)
                  << " wait_reason=" << static_cast<int>(item.wait.reason)
                  << " wait_sema=" << waitSema
                  << " pc=0x" << std::hex << context.pc
                  << " ra=0x" << static_cast<uint32_t>(getRegU32(&context, 31))
                  << std::dec << std::endl;
    }
    const uint32_t count = m_semaSignalRingCount;
    for (uint32_t i = 0; i < count; ++i)
    {
        const uint32_t slot =
            (m_semaSignalRingNext + kSemaSignalRingCapacity - 1u - i) % kSemaSignalRingCapacity;
        const SemaSignalEvent &event = m_semaSignalRing[slot];
        std::cerr << "[sema-deadlock:signal] age=" << i
                  << " vblank=" << event.vblank
                  << " thread=" << event.threadId
                  << " sema=" << event.semaId << std::endl;
    }
    dumpSchedulerCounters();
    std::cerr.flush();
}

void EeScheduler::dumpSchedulerCounters() const noexcept
{
    std::cerr << "[sched-counters] enqueue=" << m_cntEnqueueReady
              << " enqueue_front=" << m_cntEnqueueReadyFront
              << " remove=" << m_cntRemoveReady
              << " select_hit=" << m_cntSelectReadyHit
              << " select_miss=" << m_cntSelectReadyMiss
              << " idle_no_ready=" << m_cntIdleNoReady
              << " make_running=" << m_cntMakeRunning
              << " invocation_dispatch=" << m_cntInvocationDispatch
              << " make_dormant=" << m_cntMakeDormant
              << " block=" << m_cntBlockCurrent
              << " make_ready_enq=" << m_cntMakeReadyEnqueued
              << " make_ready_susp=" << m_cntMakeReadySuspended
              << " sema_wake=" << m_cntSignalSemaWakeup
              << " orphan_passes=" << m_cntReadyOrphanPasses
              << " orphan_invalid_prio=" << m_cntReadyOrphanInvalidPrio
              << std::endl;
}

void EeScheduler::captureReadyOrphanOnce(const GuestThread &item, int threadId)
{
    // One-shot capture of the invariant violation: status == Ready but the thread
    // id is absent from m_readyQueues[currentPriority]. Integer state only.
    m_readyOrphanCaptured = true;
    const R5900Context &context = item.activeContext();
    int waitSema = -1;
    if (item.wait.reason == EeWaitReason::Semaphore)
    {
        waitSema = std::get<EeSemaphoreWait>(item.wait.payload).id;
    }
    std::cerr << "[ready-orphan:trigger] vblank=" << currentVSyncTick()
              << " ee_cycle=" << m_eeCycle
              << " thread=" << threadId
              << " priority=" << item.currentPriority
              << " suspend=" << item.suspendCount
              << " wakeup=" << item.wakeupCount
              << " last_ready_cycle=" << item.lastReadyCycle
              << " invocation_depth=" << item.invocations.size()
              << " wait_reason=" << static_cast<int>(item.wait.reason)
              << " wait_sema=" << waitSema
              << " pc=0x" << std::hex << context.pc
              << " ra=0x" << static_cast<uint32_t>(getRegU32(&context, 31))
              << " sp=0x" << static_cast<uint32_t>(getRegU32(&context, 29))
              << std::dec << std::endl;
    dumpSchedulerCounters();
    std::cerr.flush();
}

int EeScheduler::createEventFlag(uint32_t initialBits, uint32_t attr, uint32_t option)
{
    assertExecutor();
    const int id = allocatePositiveId(m_nextEventFlagId, m_eventFlags);
    if (id == 0)
    {
        return KE_ERROR;
    }
    EeEventFlag flag{};
    flag.id = id;
    flag.attr = attr;
    flag.option = option;
    flag.initBits = initialBits;
    flag.bits = initialBits;
    m_eventFlags.emplace(id, std::move(flag));
    publishSnapshot();
    return id;
}

int EeScheduler::deleteEventFlag(int id, bool interruptSafe)
{
    assertExecutor();
    auto it = m_eventFlags.find(id);
    if (it == m_eventFlags.end())
    {
        return KE_UNKNOWN_EVFID;
    }
    std::deque<int> waiters = std::move(it->second.waiters);
    m_eventFlags.erase(it);
    for (const int threadId : waiters)
    {
        if (GuestThread *waiter = thread(threadId))
        {
            makeReady(*waiter, KE_WAIT_DELETE, interruptSafe);
        }
    }
    publishSnapshot();
    return KE_OK;
}

int EeScheduler::setEventFlag(int id, uint32_t bits, bool interruptSafe)
{
    assertExecutor();
    EeEventFlag *flag = eventFlag(id);
    if (!flag)
    {
        return KE_UNKNOWN_EVFID;
    }
    flag->bits |= bits;
    finishEventWaiters(*flag, interruptSafe);
    publishSnapshot();
    return KE_OK;
}

int EeScheduler::clearEventFlag(int id, uint32_t mask)
{
    assertExecutor();
    EeEventFlag *flag = eventFlag(id);
    if (!flag)
    {
        return KE_UNKNOWN_EVFID;
    }
    flag->bits &= mask;
    publishSnapshot();
    return KE_OK;
}

int EeScheduler::pollEventFlag(int id, uint32_t bits, uint32_t mode, uint32_t &observedBits)
{
    assertExecutor();
    EeEventFlag *flag = eventFlag(id);
    if (!flag)
    {
        return KE_UNKNOWN_EVFID;
    }
    if (!eventCondition(flag->bits, bits, mode))
    {
        return KE_EVF_COND;
    }
    observedBits = flag->bits;
    if ((mode & WEF_CLEAR_ALL) != 0u)
    {
        flag->bits = 0;
    }
    else if ((mode & WEF_CLEAR) != 0u)
    {
        flag->bits &= ~bits;
    }
    publishSnapshot();
    return KE_OK;
}

void EeScheduler::waitEventFlag(int id, uint32_t bits, uint32_t mode, uint32_t resultAddress)
{
    assertExecutor();
    EeEventFlag *flag = eventFlag(id);
    GuestThread *self = currentThread();
    assert(self != nullptr);
    if (!flag)
    {
        setReturnS32(&self->activeContext(), KE_UNKNOWN_EVFID);
        return;
    }
    if (eventCondition(flag->bits, bits, mode))
    {
        const uint32_t observed = flag->bits;
        writeGuestU32(resultAddress, observed);
        if ((mode & WEF_CLEAR_ALL) != 0u)
        {
            flag->bits = 0;
        }
        else if ((mode & WEF_CLEAR) != 0u)
        {
            flag->bits &= ~bits;
        }
        setReturnS32(&self->activeContext(), KE_OK);
        publishSnapshot();
        return;
    }
    flag->waiters.push_back(self->id);
    blockCurrent(EeWaitState{EeWaitReason::EventFlag,
                             EeEventFlagWait{id, bits, mode, resultAddress}});
}

int EeScheduler::setAlarm(uint16_t ticks,
                          uint32_t handler,
                          uint32_t argument,
                          uint32_t gp,
                          uint32_t sp)
{
    assertExecutor();
    if (handler == 0u || !m_runtime.hasFunction(handler))
    {
        return KE_ERROR;
    }
    const int id = allocatePositiveId(m_nextAlarmId, m_alarms);
    if (id == 0)
    {
        return KE_ERROR;
    }
    m_alarms.emplace(id, EeAlarm{id, ticks, handler, argument, gp, sp});
    const uint64_t tickCount = ticks == 0u ? 1u : static_cast<uint64_t>(ticks);
    scheduleEvent(m_eeCycle + tickCount * kAlarmTickCycles,
                  std::chrono::steady_clock::now() + std::chrono::microseconds(tickCount * kAlarmTickMicroseconds),
                  EeEvent{EeEventType::Alarm, static_cast<uint32_t>(id), 0});
    return id;
}

int EeScheduler::cancelAlarm(int id)
{
    assertExecutor();
    if (m_alarms.erase(id) == 0u)
    {
        return KE_ERROR;
    }
    {
        std::lock_guard lock(m_eventMutex);
        std::erase_if(m_deadlines, [id](const ScheduledEvent &scheduled)
                      { return scheduled.event.type == EeEventType::Alarm &&
                               scheduled.event.id == static_cast<uint32_t>(id); });
        updateNextDeadline();
    }
    return KE_OK;
}

void EeScheduler::queueInvocation(GuestInvocation invocation)
{
    assertExecutor();
    invocation.sequence = ++m_invocationSequence;
    logCallbackInvocation("queue", m_currentThreadId, invocation);
    m_pendingInvocations.push_back(std::move(invocation));
    m_checkpointPending.store(true, std::memory_order_release);
}

[[noreturn]] void EeScheduler::invokeCurrent(GuestInvocation invocation)
{
    assertExecutor();
    GuestThread *owner = currentThread();
    assert(owner != nullptr);
    if (getRegU32(&invocation.context, 29) == 0u)
    {
        SET_GPR_U32(&invocation.context, 29, invocationStackTop());
    }
    invocation.sequence = ++m_invocationSequence;
    logCallbackInvocation("invoke-current", owner->id, invocation);
    owner->invocations.push_back(std::move(invocation));
    publishSnapshot();
    throw EeDispatcherTransfer{};
}

[[noreturn]] void EeScheduler::invokeCurrentSequence(std::vector<GuestInvocation> invocations)
{
    assertExecutor();
    GuestThread *owner = currentThread();
    assert(owner != nullptr);
    assert(!invocations.empty());
    for (auto it = invocations.rbegin(); it != invocations.rend(); ++it)
    {
        if (getRegU32(&it->context, 29) == 0u)
        {
            SET_GPR_U32(&it->context, 29, invocationStackTop());
        }
        it->sequence = ++m_invocationSequence;
        logCallbackInvocation("invoke-current-sequence", owner->id, *it);
        owner->invocations.push_back(std::move(*it));
    }
    publishSnapshot();
    throw EeDispatcherTransfer{};
}

bool EeScheduler::hasInvocation(GuestInvocationKind kind, uint64_t tag) const
{
    const GuestThread *owner = currentThread();
    if (!owner)
    {
        return false;
    }
    return std::any_of(owner->invocations.begin(), owner->invocations.end(),
                       [kind, tag](const GuestInvocation &invocation)
                       {
                           return invocation.kind == kind && invocation.tag == tag;
                       });
}

uint32_t EeScheduler::invocationStackTop()
{
    assertExecutor();
    const GuestThread *owner = currentThread();
    if (!owner)
    {
        throw std::logic_error("EE invocation stack requested without a current guest context");
    }
    const size_t depth = owner ? owner->invocations.size() : 0u;
    const uint64_t key = (static_cast<uint64_t>(static_cast<uint32_t>(owner->id)) << 32u) |
                         static_cast<uint32_t>(depth);
    const auto existing = m_invocationStackTops.find(key);
    if (existing != m_invocationStackTops.end())
    {
        if (ps2_log::callback_stack_diag_enabled())
        {
            static uint32_t s_invocationStackReuseLogCount = 0u;
            if (s_invocationStackReuseLogCount < 128u)
            {
                std::cerr << "[callback-stack:invocation-reuse] thread=" << owner->id
                          << " depth=" << depth
                          << " top=0x" << std::hex << existing->second
                          << std::dec << std::endl;
                ++s_invocationStackReuseLogCount;
            }
        }
        return existing->second;
    }
    constexpr uint32_t kInvocationStackSize = 0x4000u;
    const uint32_t top = m_runtime.reserveAsyncCallbackStack(kInvocationStackSize, 16u);
    if (top == 0u)
    {
        throw std::runtime_error("EE invocation stack space exhausted");
    }
    if (ps2_log::callback_stack_diag_enabled())
    {
        static uint32_t s_invocationStackLogCount = 0u;
        if (s_invocationStackLogCount < 128u)
        {
            std::cerr << "[callback-stack:invocation-reserve] thread=" << owner->id
                      << " depth=" << depth
                      << " size=0x" << std::hex << kInvocationStackSize
                      << " returnedSp=0x" << top
                      << std::dec << std::endl;
            ++s_invocationStackLogCount;
        }
    }
    m_invocationStackTops.emplace(key, top);
    return top;
}

int EeScheduler::addIrqHandler(bool dmac,
                               uint32_t cause,
                               uint32_t handler,
                               bool append,
                               uint32_t argument,
                               uint32_t gp,
                               uint32_t sp)
{
    assertExecutor();
    auto &handlers = dmac ? m_dmacHandlers : m_intcHandlers;
    int &nextId = dmac ? m_nextDmacHandlerId : m_nextIntcHandlerId;
    const int id = allocatePositiveId(nextId, handlers);
    if (id == 0)
    {
        return KE_ERROR;
    }
    int &head = dmac ? m_dmacHeadOrder : m_intcHeadOrder;
    int &tail = dmac ? m_dmacTailOrder : m_intcTailOrder;
    handlers.emplace(id,
                     EeIrqHandler{id,
                                  cause,
                                  handler,
                                  argument,
                                  gp,
                                  sp,
                                  true,
                                  append ? ++tail : --head});
    return id;
}

int EeScheduler::removeIrqHandler(bool dmac, uint32_t cause, int id)
{
    assertExecutor();
    auto &handlers = dmac ? m_dmacHandlers : m_intcHandlers;
    auto it = handlers.find(id);
    if (it != handlers.end() && it->second.cause == cause)
    {
        handlers.erase(it);
    }
    return KE_OK;
}

int EeScheduler::setIrqHandlerEnabled(bool dmac, int id, bool enabled)
{
    assertExecutor();
    auto &handlers = dmac ? m_dmacHandlers : m_intcHandlers;
    auto it = handlers.find(id);
    if (it != handlers.end())
    {
        it->second.enabled = enabled;
    }
    return KE_OK;
}

int EeScheduler::setIrqCauseEnabled(bool dmac, uint32_t cause, bool enabled)
{
    assertExecutor();
    if (cause < 32u)
    {
        uint32_t &mask = dmac ? m_enabledDmacMask : m_enabledIntcMask;
        if (enabled)
        {
            mask |= 1u << cause;
        }
        else
        {
            mask &= ~(1u << cause);
        }
    }
    return KE_OK;
}

void EeScheduler::dispatchIrq(bool dmac, uint32_t cause)
{
    assertExecutor();
    m_executorPhase.store(4u, std::memory_order_relaxed);
    const uint32_t mask = dmac ? m_enabledDmacMask : m_enabledIntcMask;
    if (cause < 32u && (mask & (1u << cause)) == 0u)
    {
        return;
    }
    const auto &handlers = dmac ? m_dmacHandlers : m_intcHandlers;
    std::vector<EeIrqHandler> matching;
    for (const auto &[id, handler] : handlers)
    {
        (void)id;
        if (handler.enabled && handler.cause == cause && handler.handler != 0u &&
            m_runtime.hasFunction(handler.handler))
        {
            matching.push_back(handler);
        }
    }
    std::sort(matching.begin(), matching.end(), [](const EeIrqHandler &left, const EeIrqHandler &right)
              { return left.order < right.order; });
    for (const EeIrqHandler &handler : matching)
    {
        GuestInvocation invocation{};
        invocation.kind = GuestInvocationKind::Interrupt;
        invocation.context.pc = handler.handler;
        SET_GPR_U32(&invocation.context, 4, cause);
        SET_GPR_U32(&invocation.context, 5, handler.argument);
        SET_GPR_U32(&invocation.context, 28, handler.gp);
        SET_GPR_U32(&invocation.context, 29, 0u);
        SET_GPR_U32(&invocation.context, 31, 0u);
        queueInvocation(std::move(invocation));
    }
}

void EeScheduler::setVSyncFlag(uint32_t flagAddress, uint32_t tickAddress)
{
    assertExecutor();
    m_vsyncFlagAddress = flagAddress;
    m_vsyncTickAddress = tickAddress;
    writeGuestU32(flagAddress, 0u);
    if (tickAddress != 0u)
    {
        const uint32_t physical = tickAddress & 0x1FFFFFFFu;
        if (m_rdram && physical <= PS2_RAM_SIZE - sizeof(uint64_t))
        {
            const uint64_t zero = 0u;
            std::memcpy(m_rdram + physical, &zero, sizeof(zero));
            // §14.1-A defensive marking (setVSyncFlag tick zero-init; boot-time in
            // practice, but a mid-run re-init would otherwise leak past tracking).
            ps2MarkRdramDirty(physical, sizeof(zero));
        }
    }
}

uint64_t EeScheduler::currentVSyncTick() const noexcept
{
    return m_vsyncTick;
}

uint32_t EeScheduler::setGsVSyncCallback(uint32_t callback, uint32_t gp, uint32_t sp)
{
    assertExecutor();
    (void)sp;
    const uint32_t previous = m_gsVSyncCallback;
    m_gsVSyncCallback = callback;
    m_gsVSyncCallbackGp = gp;
    m_gsVSyncCallbackSp = 0u;
    return previous;
}

[[noreturn]] void EeScheduler::waitVSync(uint64_t afterTick, int fixedResult, std::function<void(R5900Context &)> completion)
{
    blockCurrent(EeWaitState{
        EeWaitReason::VSync,
        EeVSyncWait{afterTick, fixedResult},
        std::move(completion)});
}

void EeScheduler::completeVSync(uint64_t tick)
{
    assertExecutor();
    std::vector<int> completed;
    for (const auto &[id, candidate] : m_threads)
    {
        if ((candidate.status == EeThreadStatus::Waiting || candidate.status == EeThreadStatus::WaitingSuspended) &&
            candidate.wait.reason == EeWaitReason::VSync &&
            std::get<EeVSyncWait>(candidate.wait.payload).afterTick < tick)
        {
            completed.push_back(id);
        }
    }
    std::sort(completed.begin(), completed.end());
    for (const int id : completed)
    {
        GuestThread *waiter = thread(id);
        assert(waiter != nullptr);
        const EeVSyncWait wait = std::get<EeVSyncWait>(waiter->wait.payload);
        const int result = wait.fixedResult >= 0
                               ? wait.fixedResult
                               : static_cast<int>((tick - 1u) & 1u);
        makeReady(*waiter, result, false);
    }
    publishSnapshot();
}

void EeScheduler::completeExternalWait(uint32_t type, uint64_t token, int result)
{
    assertExecutor();
    std::vector<int> completed;
    for (const auto &[id, candidate] : m_threads)
    {
        if ((candidate.status != EeThreadStatus::Waiting && candidate.status != EeThreadStatus::WaitingSuspended) ||
            (candidate.wait.reason != EeWaitReason::External &&
             candidate.wait.reason != EeWaitReason::Mpeg))
        {
            continue;
        }
        const auto &external = std::get<EeExternalWait>(candidate.wait.payload);
        if (external.type == type && external.token == token)
        {
            completed.push_back(id);
        }
    }
    std::sort(completed.begin(), completed.end());
    for (const int id : completed)
    {
        GuestThread *waiter = thread(id);
        assert(waiter != nullptr);
        makeReady(*waiter, result, false);
    }
    publishSnapshot();
}

[[noreturn]] void EeScheduler::waitExternal(EeWaitReason reason,
                                            uint32_t type,
                                            uint64_t token,
                                            std::function<void(R5900Context &)> completion)
{
    EeWaitState wait{reason, EeExternalWait{type, token}, std::move(completion)};
    blockCurrent(std::move(wait));
}

GuestThread *EeScheduler::thread(int id)
{
    auto it = m_threads.find(id);
    return it == m_threads.end() ? nullptr : &it->second;
}

const GuestThread *EeScheduler::thread(int id) const
{
    auto it = m_threads.find(id);
    return it == m_threads.end() ? nullptr : &it->second;
}

EeSemaphore *EeScheduler::semaphore(int id)
{
    auto it = m_semaphores.find(id);
    return it == m_semaphores.end() ? nullptr : &it->second;
}

const EeSemaphore *EeScheduler::semaphore(int id) const
{
    auto it = m_semaphores.find(id);
    return it == m_semaphores.end() ? nullptr : &it->second;
}

EeEventFlag *EeScheduler::eventFlag(int id)
{
    auto it = m_eventFlags.find(id);
    return it == m_eventFlags.end() ? nullptr : &it->second;
}

const EeEventFlag *EeScheduler::eventFlag(int id) const
{
    auto it = m_eventFlags.find(id);
    return it == m_eventFlags.end() ? nullptr : &it->second;
}

GuestThread *EeScheduler::currentThread()
{
    return thread(m_currentThreadId);
}

const GuestThread *EeScheduler::currentThread() const
{
    return thread(m_currentThreadId);
}

int EeScheduler::currentThreadId() const noexcept
{
    return m_currentThreadId;
}

R5900Context *EeScheduler::currentContext()
{
    GuestThread *self = currentThread();
    return self ? &self->activeContext() : nullptr;
}

bool EeScheduler::liveGuestInfo(EeLiveGuestInfo &out)
{
    out.threadId = m_currentThreadId;
    out.executing = m_guestExecuting.load(std::memory_order_relaxed);
    out.dispatchSinceUs = m_guestDispatchSinceUs.load(std::memory_order_relaxed);
    out.hasContext = false;
    if (m_currentThreadId != 0)
    {
        GuestThread *self = currentThread();
        if (self != nullptr)
        {
            R5900Context &ctx = self->activeContext();
            out.pc = ctx.pc;
            out.ra = getRegU32(&ctx, 31);
            out.sp = getRegU32(&ctx, 29);
            out.hasContext = true;
        }
    }
    return true;
}

uint8_t *EeScheduler::rdram() const noexcept
{
    return m_rdram;
}

void EeScheduler::bindMainContextForSyscall(R5900Context &ctx, uint8_t *rdram)
{
    if (m_executorThread == std::thread::id{})
    {
        reset(rdram, ctx);
        GuestThread *main = selectReady();
        assert(main != nullptr);
        makeRunning(*main);
        return;
    }
    assertExecutor();
    m_rdram = rdram;
    if (m_currentThreadId == 0)
    {
        GuestThread *main = thread(kMainThreadId);
        assert(main != nullptr);
        assert(main->status == EeThreadStatus::Ready);
        removeReady(*main);
        makeRunning(*main);
    }
}

EeKernelSnapshot EeScheduler::snapshot() const
{
    std::lock_guard lock(m_snapshotMutex);
    return m_snapshot;
}

void EeScheduler::publishSnapshot()
{
    EeKernelSnapshot next{};
    next.sequence = ++m_snapshotSequence;
    next.eeCycle = m_eeCycle;
    next.sliceEndCycle = m_sliceEndCycle;
    next.nextEventCycle = m_nextDeadlineCycle.load(std::memory_order_acquire);
    next.runningThreadId = m_currentThreadId;
    next.threads.reserve(m_threads.size());
    for (const auto &[id, item] : m_threads)
    {
        if (id < 0)
        {
            continue;
        }
        EeThreadSnapshot snapshot{};
        snapshot.id = id;
        const R5900Context &context = item.activeContext();
        snapshot.pc = context.pc;
        snapshot.ra = getRegU32(&context, 31);
        snapshot.sp = getRegU32(&context, 29);
        snapshot.contextGp = getRegU32(&context, 28);
        snapshot.entry = item.entry;
        snapshot.stack = item.stack;
        snapshot.stackSize = item.stackSize;
        snapshot.gp = item.gp;
        snapshot.initialPriority = item.initialPriority;
        snapshot.currentPriority = item.currentPriority;
        snapshot.status = item.status;
        snapshot.waitReason = item.wait.reason;
        snapshot.waitId = waitObjectId(item.wait);
        snapshot.suspendCount = item.suspendCount;
        snapshot.wakeupCount = item.wakeupCount;
        snapshot.invocationDepth = static_cast<uint32_t>(item.invocations.size());
        snapshot.waitEnterCycle = item.waitEnterCycle;
        snapshot.waitEnterVblank = item.waitEnterVblank;
        snapshot.waitCount = item.waitCount;
        snapshot.readyQueuePriority = item.currentPriority;
        if (item.currentPriority >= 0 && item.currentPriority < kPriorityCount)
        {
            const auto &queue = m_readyQueues[static_cast<size_t>(item.currentPriority)];
            snapshot.inReadyQueue = std::find(queue.begin(), queue.end(), id) != queue.end();
        }
        next.threads.push_back(snapshot);
    }
    std::sort(next.threads.begin(), next.threads.end(), [](const auto &left, const auto &right)
              { return left.id < right.id; });
    next.semaphores.reserve(m_semaphores.size());
    for (const auto &[id, item] : m_semaphores)
    {
        EeSemaphoreSnapshot semaSnap{id,
                                      item.count,
                                      item.maxCount,
                                      static_cast<uint32_t>(item.waiters.size())};
        semaSnap.lastSignalCycle = item.lastSignalCycle;
        semaSnap.lastSignalVblank = item.lastSignalVblank;
        semaSnap.lastSignalerThreadId = item.lastSignalerThreadId;
        semaSnap.signalCount = item.signalCount;
        next.semaphores.push_back(semaSnap);
    }
    std::sort(next.semaphores.begin(), next.semaphores.end(), [](const auto &left, const auto &right)
              { return left.id < right.id; });
    next.eventFlags.reserve(m_eventFlags.size());
    for (const auto &[id, item] : m_eventFlags)
    {
        next.eventFlags.push_back(EeEventFlagSnapshot{id,
                                                      item.bits,
                                                      item.initBits,
                                                      item.attr,
                                                      static_cast<uint32_t>(item.waiters.size())});
    }
    std::sort(next.eventFlags.begin(), next.eventFlags.end(), [](const auto &left, const auto &right)
              { return left.id < right.id; });
    if (m_semaSignalRingCount > 0u)
    {
        next.semaSignalRing.reserve(m_semaSignalRingCount);
        const uint32_t ringStart =
            (m_semaSignalRingNext + kSemaSignalRingCapacity - m_semaSignalRingCount) % kSemaSignalRingCapacity;
        for (uint32_t i = 0u; i < m_semaSignalRingCount; ++i)
        {
            next.semaSignalRing.push_back(m_semaSignalRing[(ringStart + i) % kSemaSignalRingCapacity]);
        }
    }
    {
        std::lock_guard lock(m_snapshotMutex);
        m_snapshot = std::move(next);
    }
}

void EeScheduler::assertExecutor() const
{
    assert(m_executorThread == std::this_thread::get_id());
}

int EeScheduler::allocateThreadId()
{
    for (int attempts = 0; attempts <= kLastThreadId - kFirstThreadId; ++attempts)
    {
        const int candidate = m_nextThreadId;
        m_nextThreadId = candidate == kLastThreadId ? kFirstThreadId : candidate + 1;
        if (!m_threads.contains(candidate))
        {
            return candidate;
        }
    }
    return 0;
}

GuestThread &EeScheduler::acquireInvocationThread()
{
    for (auto &[id, candidate] : m_threads)
    {
        if (id < 0 && candidate.status == EeThreadStatus::Dormant && candidate.invocations.empty())
        {
            return candidate;
        }
    }

    GuestThread dispatcher{};
    dispatcher.id = m_nextInvocationThreadId--;
    dispatcher.initialPriority = 0;
    dispatcher.currentPriority = 0;
    dispatcher.status = EeThreadStatus::Dormant;
    return m_threads.emplace(dispatcher.id, std::move(dispatcher)).first->second;
}

void EeScheduler::enqueueReady(GuestThread &item, bool front)
{
    assert(item.currentPriority >= 0 && item.currentPriority < kPriorityCount);
    item.status = EeThreadStatus::Ready;
    item.lastReadyCycle = m_eeCycle;
    ++m_cntEnqueueReady;
    auto &queue = m_readyQueues[item.currentPriority];
    if (front)
    {
        queue.push_front(item.id);
        ++m_cntEnqueueReadyFront;
    }
    else
    {
        queue.push_back(item.id);
    }
}

void EeScheduler::removeReady(GuestThread &item)
{
    if (item.status != EeThreadStatus::Ready)
    {
        return;
    }
    auto &queue = m_readyQueues[item.currentPriority];
    auto it = std::find(queue.begin(), queue.end(), item.id);
    assert(it != queue.end());
    queue.erase(it);
    ++m_cntRemoveReady;
}

GuestThread *EeScheduler::selectReady()
{
    for (auto &queue : m_readyQueues)
    {
        if (queue.empty())
        {
            continue;
        }
        const int id = queue.front();
        queue.pop_front();
        GuestThread *selected = thread(id);
        assert(selected != nullptr);
        assert(selected->status == EeThreadStatus::Ready);
        ++m_cntSelectReadyHit;
        return selected;
    }
    ++m_cntSelectReadyMiss;
    return nullptr;
}

void EeScheduler::makeRunning(GuestThread &item)
{
    assert(m_currentThreadId == 0);
    assert(item.status == EeThreadStatus::Ready);
    item.status = EeThreadStatus::Running;
    m_currentThreadId = item.id;
    ++m_cntMakeRunning;
    renewTimeSlice();
}

void EeScheduler::makeDormant(GuestThread &item)
{
    ++m_cntMakeDormant;
    removeReady(item);
    removeFromWaitObject(item);
    item.status = EeThreadStatus::Dormant;
    item.wait = {};
    item.resumeCompletion = {};
    item.suspendCount = 0;
    item.wakeupCount = 0;
    item.invocations.clear();
}

void EeScheduler::removeFromWaitObject(GuestThread &item)
{
    const int id = item.id;
    if (item.wait.reason == EeWaitReason::Semaphore)
    {
        const int objectId = std::get<EeSemaphoreWait>(item.wait.payload).id;
        if (EeSemaphore *object = semaphore(objectId))
        {
            auto it = std::find(object->waiters.begin(), object->waiters.end(), id);
            if (it != object->waiters.end())
            {
                object->waiters.erase(it);
            }
        }
    }
    else if (item.wait.reason == EeWaitReason::EventFlag)
    {
        const int objectId = std::get<EeEventFlagWait>(item.wait.payload).id;
        if (EeEventFlag *object = eventFlag(objectId))
        {
            auto it = std::find(object->waiters.begin(), object->waiters.end(), id);
            if (it != object->waiters.end())
            {
                object->waiters.erase(it);
            }
        }
    }
    item.wait = {};
}

void EeScheduler::blockCurrent(EeWaitState wait)
{
    GuestThread *self = currentThread();
    assert(self != nullptr);
    self->wait = std::move(wait);
    self->waitEnterCycle = m_eeCycle;
    self->waitEnterVblank = currentVSyncTick();
    ++self->waitCount;
    self->status = self->suspendCount == 0 ? EeThreadStatus::Waiting : EeThreadStatus::WaitingSuspended;
    m_currentThreadId = 0;
    ++m_cntBlockCurrent;
    publishSnapshot();
    throw EeDispatcherTransfer{};
}

void EeScheduler::makeReady(GuestThread &item, int result, bool interruptSafe)
{
    auto completion = std::move(item.wait.completion);
    item.wait = {};
    setReturnS32(&item.activeContext(), result);
    item.resumeCompletion = std::move(completion);
    if (item.suspendCount != 0)
    {
        item.status = EeThreadStatus::Suspended;
        ++m_cntMakeReadySuspended;
        return;
    }
    ++m_cntMakeReadyEnqueued;
    enqueueReady(item);
    requestPreemptionIfHigher(item, interruptSafe);
}

void EeScheduler::requestPreemptionIfHigher(const GuestThread &readyThread, bool interruptSafe)
{
    const GuestThread *running = currentThread();
    if (!running || readyThread.currentPriority >= running->currentPriority)
    {
        return;
    }
    m_rescheduleRequested = true;
    if (interruptSafe || m_insideInterrupt)
    {
        m_checkpointPending.store(true, std::memory_order_release);
    }
}

void EeScheduler::applyPendingPreemption()
{
    if (!m_rescheduleRequested)
    {
        return;
    }
    if (m_currentThreadId == 0)
    {
        m_rescheduleRequested = false;
        m_timeSliceExpired = false;
        return;
    }
    GuestThread *self = currentThread();
    assert(self != nullptr);
    enqueueReady(*self, !m_timeSliceExpired);
    m_currentThreadId = 0;
    m_rescheduleRequested = false;
    m_timeSliceExpired = false;
}

void EeScheduler::processPendingEvents()
{
    assertExecutor();
    if (m_eeTimerLazy)
    {
        // C1 build 2 VBLANK bit: flush the deferred timer cycles BEFORE
        // processDueDeadlines so deadline callbacks observe fresh state
        // (judgment #4). Bit off -> the flush keeps the legacy position
        // (after processDueDeadlines) = original probe ordering.
        const bool vblankFlush = (m_eeTimerLazyFlushMask & PS2Memory::kEeTimerFlushVblankBit) != 0u;
        if (vblankFlush)
        {
            m_runtime.memory().flushEeTimerCycles(PS2Memory::kEeTimerFlushVblank);
        }
        processDueDeadlines();
        // IPU/GIF deferral (scope=ipugif) flush: scheduler-side accumulator.
        if (m_pendingEeTimerCycles != 0u)
        {
            m_runtime.memory().advanceIpuCycles(m_pendingEeTimerCycles);
            m_runtime.memory().clearGifFqc();
            m_pendingEeTimerCycles = 0u;
        }
        if (!vblankFlush)
        {
            m_runtime.memory().flushEeTimerCycles(PS2Memory::kEeTimerFlushProcess);
        }
        // Drain the memory-side undispatched mask (raised by READ/WRITE/QUERY
        // flushes during guest-code execution, or by the flushes above) into
        // the dispatch queue. OR semantics make the drain idempotent.
        m_pendingEeTimerInterrupts |= m_runtime.memory().takeEeTimerFlushedMask();
    }
    else
    {
        processDueDeadlines();
    }
    const uint32_t timerInterrupts = m_pendingEeTimerInterrupts;
    m_pendingEeTimerInterrupts = 0u;
    for (uint32_t timer = 0u; timer < 4u; ++timer)
    {
        if ((timerInterrupts & (1u << timer)) != 0u)
        {
            dispatchIrq(false, 9u + timer);
        }
    }
    std::deque<EeEvent> pending;
    {
        std::lock_guard lock(m_eventMutex);
        pending.swap(m_events);
    }
    for (const EeEvent &event : pending)
    {
        processEvent(event);
    }

    {
        std::lock_guard lock(m_eventMutex);
        const uint64_t nextEventCycle = m_nextDeadlineCycle.load(std::memory_order_acquire);
        const bool cycleEventDue = nextEventCycle != 0u && m_eeCycle >= nextEventCycle;
        const bool pendingWork = !m_events.empty() || cycleEventDue || m_stopRequested.load(std::memory_order_acquire);
        m_checkpointPending.store(pendingWork, std::memory_order_release);
    }
    applyPendingPreemption();
}

void EeScheduler::processDueDeadlines()
{
    for (;;)
    {
        m_executorPhase.store(8u, std::memory_order_relaxed);
        std::vector<ScheduledEvent> due;
        {
            std::unique_lock lock(m_eventMutex);
            if (schedulerDeterministicEnabled())
            {
                auto firstFuture = std::partition(m_deadlines.begin(), m_deadlines.end(),
                                                  [this](const ScheduledEvent &item)
                                                  { return item.deadlineCycle <= m_eeCycle; });
                due.insert(due.end(),
                           std::make_move_iterator(m_deadlines.begin()),
                           std::make_move_iterator(firstFuture));
                m_deadlines.erase(m_deadlines.begin(), firstFuture);
                updateNextDeadline();
            }
            else
            {
                std::chrono::steady_clock::time_point pacingDeadline{};
                const auto now = std::chrono::steady_clock::now();
                for (const ScheduledEvent &item : m_deadlines)
                {
                    if (item.deadlineCycle <= m_eeCycle &&
                        (pacingDeadline == std::chrono::steady_clock::time_point{} ||
                         item.hostDeadline < pacingDeadline))
                    {
                        pacingDeadline = item.hostDeadline;
                    }
                }

                if (pacingDeadline == std::chrono::steady_clock::time_point{})
                {
                    updateNextDeadline();
                    return;
                }

                if (now < pacingDeadline)
                {
                    m_executorPhase.store(7u, std::memory_order_relaxed);
                    m_eventCv.wait_until(lock, pacingDeadline, [this]()
                                         { return !m_events.empty() ||
                                                  m_stopRequested.load(std::memory_order_acquire); });
                    if (!m_events.empty() || m_stopRequested.load(std::memory_order_acquire))
                    {
                        updateNextDeadline();
                        return;
                    }
                }

                const auto pacedNow = std::chrono::steady_clock::now();
                auto firstFuture = std::partition(m_deadlines.begin(), m_deadlines.end(),
                                                  [this, pacedNow](const ScheduledEvent &item)
                                                  { return item.deadlineCycle <= m_eeCycle &&
                                                           item.hostDeadline <= pacedNow; });
                due.insert(due.end(),
                           std::make_move_iterator(m_deadlines.begin()),
                           std::make_move_iterator(firstFuture));
                m_deadlines.erase(m_deadlines.begin(), firstFuture);
                updateNextDeadline();
            }
        }

        std::sort(due.begin(), due.end(), [](const ScheduledEvent &left, const ScheduledEvent &right)
                  {
                      if (left.deadlineCycle != right.deadlineCycle)
                      {
                          return left.deadlineCycle < right.deadlineCycle;
                      }
                      if (left.event.type != right.event.type)
                      {
                          return left.event.type < right.event.type;
                      }
                      if (left.event.id != right.event.id)
                      {
                          return left.event.id < right.event.id;
                      }
                      return left.sequence < right.sequence; });

        if (due.empty())
        {
            return;
        }

        for (ScheduledEvent &scheduled : due)
        {
            if (scheduled.event.type == EeEventType::VBlankStart)
            {
                if (schedulerDeterministicEnabled())
                {
                    scheduleEvent(scheduled.deadlineCycle + kVBlankDurationCycles,
                                  scheduled.hostDeadline + kVBlankDuration,
                                  EeEvent{EeEventType::VBlankEnd, 0, m_vsyncTick + 1u});
                    scheduleEvent(scheduled.deadlineCycle + kVBlankPeriodCycles,
                                  scheduled.hostDeadline + kVBlankPeriod,
                                  EeEvent{EeEventType::VBlankStart, 0, 0});
                }
                else
                {
                    // A vblank that fired more than a period late (the GS or EE fell behind real
                    // time) is re-anchored to now. Chaining from the missed deadline would leave a
                    // backlog of past deadlines that fire back-to-back once the load drops, running
                    // the game faster than real time until the debt is repaid.
                    const auto now = std::chrono::steady_clock::now();
                    const auto hostBase = (now - scheduled.hostDeadline > kVBlankPeriod) ? now : scheduled.hostDeadline;
                    scheduleEvent(scheduled.deadlineCycle + kVBlankDurationCycles,
                                  hostBase + kVBlankDuration,
                                  EeEvent{EeEventType::VBlankEnd, 0, m_vsyncTick + 1u});
                    scheduleEvent(scheduled.deadlineCycle + kVBlankPeriodCycles,
                                  hostBase + kVBlankPeriod,
                                  EeEvent{EeEventType::VBlankStart, 0, 0});
                }
            }
            processEvent(scheduled.event);
        }
    }
}

void EeScheduler::processEvent(const EeEvent &event)
{
    m_executorPhase.store(2u, std::memory_order_relaxed);
    switch (event.type)
    {
    case EeEventType::Stop:
        requestStop();
        break;
    case EeEventType::VBlankStart:
        ++m_vsyncTick;
        m_runtime.memory().gs().vsyncTick.store(m_vsyncTick, std::memory_order_release);
        // P2-a determinism test stop: end the run once the target vblank is reached.
        // Disabled (0) in normal runs, so the host-loop target-vblank stop is unaffected.
        if (m_targetVSyncTick != 0u && m_vsyncTick >= m_targetVSyncTick)
        {
            requestStop();
        }
        if ((m_vsyncTick & 1u) != 0u)
        {
            m_runtime.memory().gs().csr.fetch_or(0x2000ull, std::memory_order_acq_rel);
        }
        else
        {
            m_runtime.memory().gs().csr.fetch_and(~0x2000ull, std::memory_order_acq_rel);
        }
        writeGuestU32(m_vsyncFlagAddress, 1u);
        if (m_vsyncTickAddress != 0u)
        {
            const uint32_t physical = m_vsyncTickAddress & 0x1FFFFFFFu;
            if (m_rdram && physical <= PS2_RAM_SIZE - sizeof(uint64_t))
            {
                std::memcpy(m_rdram + physical, &m_vsyncTick, sizeof(m_vsyncTick));
                // §14.1-A dirty-page marking (vsyncTick counter write).
                ps2MarkRdramDirty(physical, sizeof(m_vsyncTick));
            }
        }
        m_vsyncFlagAddress = 0u;
        m_vsyncTickAddress = 0u;

        m_executorPhase.store(3u, std::memory_order_relaxed);
        pcsx2gs::vsync(m_runtime.memory().gs());

        {
        // Dummy-pause isolation (Step 2 tree, 2026-12-12): PS2X_DUMMY_PAUSE_MS>0 sleeps
        // this many ms every 250 vblank at the exact state-hash emission position WITHOUT
        // hash compute/emission. Default off (env unset = 0): existing behavior unchanged.
        const uint64_t dummyPauseMs = r011DummyPauseMs();
        if (dummyPauseMs > 0u && m_rdram != nullptr && (m_vsyncTick % 250u) == 0u)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(dummyPauseMs));
        }
        const uint64_t hashEvery = r011StateHashInterval();
        if (dummyPauseMs == 0u && hashEvery != 0u && m_rdram != nullptr && (m_vsyncTick % hashEvery) == 0u)
        {
            // Hash profiling (PS2X_STATE_HASH_PROF=1, default OFF): per-phase wall time of
            // the emission, to locate the dominant part of the KI-44 stall (~46s online /
            // ~23s single). Observation only: hash values and emitted content unchanged.
            // When off: one clock read per emission + bool check per mark (this block only
            // runs on emission ticks -> no other-path overhead).
            const bool prof = r011StateHashProfEnabled();
            const auto profBlockStart = std::chrono::steady_clock::now();
            auto profT0 = profBlockStart;
            auto profMark = [&](const char *phase)
            {
                if (!prof)
                {
                    return;
                }
                const auto profNow = std::chrono::steady_clock::now();
                std::cerr << "[r011:hash-prof] vblank=" << m_vsyncTick << " phase=" << phase
                          << " ms=" << std::chrono::duration<double, std::milli>(profNow - profT0).count()
                          << std::endl;
                profT0 = profNow;
            };
            uint64_t ramHash = 0xcbf29ce484222325ull;
            for (uint32_t off = 0u; off < PS2_RAM_SIZE; off += 0x10000u)
            {
                const size_t chunk = static_cast<size_t>(std::min<uint32_t>(0x10000u, PS2_RAM_SIZE - off));
                ramHash = r011Fnv1a(m_rdram + off, chunk, ramHash);
            }
            profMark("ram32mb");

            std::vector<uint64_t> ramChunkHashes;
            if (r011StateRamChunksEnabled())
            {
                ramChunkHashes.reserve(PS2_RAM_SIZE / 0x100000u);
                for (uint32_t off = 0u; off < PS2_RAM_SIZE; off += 0x100000u)
                {
                    const size_t chunk = static_cast<size_t>(std::min<uint32_t>(0x100000u, PS2_RAM_SIZE - off));
                    ramChunkHashes.push_back(r011Fnv1a(m_rdram + off, chunk, 0xcbf29ce484222325ull));
                }
            }
            profMark("ram_chunks");
            const auto hashThreadIt = m_threads.find(m_currentThreadId);
            const R5900Context &hashCtx = hashThreadIt != m_threads.end()
                                             ? hashThreadIt->second.activeContext()
                                             : m_runtime.cpu();
            uint64_t ctxHash = 0xcbf29ce484222325ull;
            const uint32_t hashPc = static_cast<uint32_t>(hashCtx.pc);
            ctxHash = r011Fnv1a(&hashPc, sizeof(hashPc), ctxHash);
            for (int reg = 0; reg < 32; ++reg)
            {
                const uint32_t word = getRegU32(&hashCtx, reg);
                ctxHash = r011Fnv1a(&word, sizeof(word), ctxHash);
            }
            profMark("ctx_scalars");

            publishSnapshot();
            const EeKernelSnapshot snap = snapshot();
            std::vector<uint64_t> scalars;
            scalars.push_back(snap.eeCycle);
            scalars.push_back(snap.sliceEndCycle);
            scalars.push_back(snap.nextEventCycle);
            scalars.push_back(static_cast<uint64_t>(snap.runningThreadId));
            scalars.push_back(m_vsyncTick);
            scalars.push_back(static_cast<uint64_t>(m_nextThreadId));
            scalars.push_back(static_cast<uint64_t>(m_nextSemaphoreId));
            scalars.push_back(static_cast<uint64_t>(m_nextEventFlagId));
            scalars.push_back(static_cast<uint64_t>(m_nextAlarmId));
            scalars.push_back(m_deadlines.size());
            scalars.push_back(m_pendingInvocations.size());
            scalars.push_back(m_semaphores.size());
            scalars.push_back(m_eventFlags.size());
            scalars.push_back(m_alarms.size());
            for (int q = 0; q < kPriorityCount; ++q)
            {
                scalars.push_back(m_readyQueues[static_cast<size_t>(q)].size());
            }
            uint64_t schedHash = r011Fnv1a(scalars.data(), scalars.size() * sizeof(uint64_t), 0xcbf29ce484222325ull);
            profMark("sched_scalars");
            for (const EeThreadSnapshot &ts : snap.threads)
            {
                schedHash = r011Fnv1a(&ts, sizeof(ts), schedHash);
            }
            for (const EeSemaphoreSnapshot &ss : snap.semaphores)
            {
                schedHash = r011Fnv1a(&ss, sizeof(ss), schedHash);
            }
            for (const EeEventFlagSnapshot &es : snap.eventFlags)
            {
                schedHash = r011Fnv1a(&es, sizeof(es), schedHash);
            }
            profMark("sched_structs");

            const uint64_t gpr128Hash = r011HashGpr128(hashCtx, 0xcbf29ce484222325ull);
            const uint64_t cpuFullHash = r011HashContextFull(hashCtx, 0xcbf29ce484222325ull);
            const uint64_t cop0Hash = r011HashCop0(hashCtx, 0xcbf29ce484222325ull);
            const uint64_t cop1Hash = r011HashCop1(hashCtx, 0xcbf29ce484222325ull);
            const uint64_t cop2Hash = r011HashCop2(hashCtx, 0xcbf29ce484222325ull);
            const uint64_t vu0Hash = r011HashVU0(hashCtx, 0xcbf29ce484222325ull);
            const uint64_t delayHash = r011HashDelayState(hashCtx, 0xcbf29ce484222325ull);
            profMark("ctx_parts");

            uint64_t schedPartsHash = 0xcbf29ce484222325ull;
            schedPartsHash = r011HashU64(schedPartsHash, snap.eeCycle);
            schedPartsHash = r011HashU64(schedPartsHash, snap.sliceEndCycle);
            schedPartsHash = r011HashU64(schedPartsHash, snap.nextEventCycle);
            schedPartsHash = r011HashI32(schedPartsHash, snap.runningThreadId);
            schedPartsHash = r011HashU64(schedPartsHash, m_vsyncTick);
            schedPartsHash = r011HashI32(schedPartsHash, m_nextThreadId);
            schedPartsHash = r011HashI32(schedPartsHash, m_nextSemaphoreId);
            schedPartsHash = r011HashI32(schedPartsHash, m_nextEventFlagId);
            schedPartsHash = r011HashI32(schedPartsHash, m_nextAlarmId);
            schedPartsHash = r011HashU64(schedPartsHash, m_deadlines.size());
            schedPartsHash = r011HashU64(schedPartsHash, m_pendingInvocations.size());
            schedPartsHash = r011HashU64(schedPartsHash, snap.threads.size());
            schedPartsHash = r011HashU64(schedPartsHash, snap.semaphores.size());
            schedPartsHash = r011HashU64(schedPartsHash, snap.eventFlags.size());
            schedPartsHash = r011HashU64(schedPartsHash, m_alarms.size());
            for (const EeThreadSnapshot &ts : snap.threads)
            {
                schedPartsHash = r011HashThreadSnapshot(ts, schedPartsHash);
            }
            for (const EeSemaphoreSnapshot &ss : snap.semaphores)
            {
                schedPartsHash = r011HashSemaphoreSnapshot(ss, schedPartsHash);
            }
            for (const EeEventFlagSnapshot &es : snap.eventFlags)
            {
                schedPartsHash = r011HashEventFlagSnapshot(es, schedPartsHash);
            }
            profMark("sched_parts");

            std::vector<int> alarmIds;
            alarmIds.reserve(m_alarms.size());
            for (const auto &[alarmId, alarm] : m_alarms)
            {
                (void)alarm;
                alarmIds.push_back(alarmId);
            }
            std::sort(alarmIds.begin(), alarmIds.end());
            for (const int alarmId : alarmIds)
            {
                const auto it = m_alarms.find(alarmId);
                if (it != m_alarms.end())
                {
                    schedPartsHash = r011HashAlarm(it->second, schedPartsHash);
                }
            }

            uint64_t readyHash = 0xcbf29ce484222325ull;
            for (int q = 0; q < kPriorityCount; ++q)
            {
                const auto &queue = m_readyQueues[static_cast<size_t>(q)];
                readyHash = r011HashI32(readyHash, q);
                readyHash = r011HashU64(readyHash, queue.size());
                for (const int threadId : queue)
                {
                    readyHash = r011HashI32(readyHash, threadId);
                }
            }

            uint64_t pendingHash = 0xcbf29ce484222325ull;
            for (const GuestInvocation &invocation : m_pendingInvocations)
            {
                pendingHash = r011HashPendingInvocation(invocation, pendingHash);
            }

            uint64_t alarmHash = 0xcbf29ce484222325ull;
            for (const int alarmId : alarmIds)
            {
                const auto it = m_alarms.find(alarmId);
                if (it != m_alarms.end())
                {
                    alarmHash = r011HashAlarm(it->second, alarmHash);
                }
            }

            uint64_t deadlineHash = 0xcbf29ce484222325ull;
            for (const auto &item : m_deadlines)
            {
                deadlineHash = r011HashU64(deadlineHash, item.deadlineCycle);
                deadlineHash = r011HashEvent(item.event, deadlineHash);
                deadlineHash = r011HashU64(deadlineHash, item.sequence);
            }
            profMark("alarms_ready_pending_deadlines");

            // §14.3 save-target coverage extension (ggpo-rollback-design): full
            // per-thread CPU context, PS2Runtime save-subsystem parts (all saved
            // state except rdram, which ram=/ram_N cover), and the scheduler
            // remainder (sequences, IRQ handler maps, vsync addresses, GS callback,
            // enabled masks). unordered_map iteration is nondeterministic, so the
            // handler maps are hashed in sorted-id order.
            uint64_t tctxHash = 0xcbf29ce484222325ull;
            for (const auto &[tid, item] : m_threads)
            {
                if (tid < 0)
                {
                    continue;
                }
                tctxHash = r011HashContextFull(item.activeContext(), tctxHash);
            }
            profMark("tctx");
            SaveStatePartsHash saveParts{};
            m_runtime.computeSaveStatePartsHash(saveParts);
            profMark("save_parts");
            uint64_t schedExtraHash = 0xcbf29ce484222325ull;
            schedExtraHash = r011HashU64(schedExtraHash, m_eventSequence);
            schedExtraHash = r011HashU64(schedExtraHash, m_invocationSequence);
            schedExtraHash = r011HashU64(schedExtraHash, static_cast<uint64_t>(static_cast<int64_t>(m_intcHeadOrder)));
            schedExtraHash = r011HashU64(schedExtraHash, static_cast<uint64_t>(static_cast<int64_t>(m_intcTailOrder)));
            schedExtraHash = r011HashU64(schedExtraHash, static_cast<uint64_t>(static_cast<int64_t>(m_dmacHeadOrder)));
            schedExtraHash = r011HashU64(schedExtraHash, static_cast<uint64_t>(static_cast<int64_t>(m_dmacTailOrder)));
            schedExtraHash = r011HashU64(schedExtraHash, m_enabledIntcMask);
            schedExtraHash = r011HashU64(schedExtraHash, m_enabledDmacMask);
            schedExtraHash = r011HashU64(schedExtraHash, m_vsyncFlagAddress);
            schedExtraHash = r011HashU64(schedExtraHash, m_vsyncTickAddress);
            schedExtraHash = r011HashU64(schedExtraHash, m_gsVSyncCallback);
            schedExtraHash = r011HashU64(schedExtraHash, m_gsVSyncCallbackGp);
            schedExtraHash = r011HashU64(schedExtraHash, m_gsVSyncCallbackSp);
            schedExtraHash = r011HashU64(schedExtraHash, m_intcHandlers.size());
            schedExtraHash = r011HashU64(schedExtraHash, m_dmacHandlers.size());
            {
                std::vector<int> handlerIds;
                handlerIds.reserve(m_intcHandlers.size());
                for (const auto &[hid, handler] : m_intcHandlers)
                {
                    handlerIds.push_back(hid);
                }
                std::sort(handlerIds.begin(), handlerIds.end());
                for (const int hid : handlerIds)
                {
                    const EeIrqHandler &handler = m_intcHandlers[static_cast<size_t>(hid)];
                    schedExtraHash = r011HashI32(schedExtraHash, handler.id);
                    schedExtraHash = r011HashU64(schedExtraHash, handler.cause);
                    schedExtraHash = r011HashU64(schedExtraHash, handler.handler);
                    schedExtraHash = r011HashU64(schedExtraHash, handler.argument);
                    schedExtraHash = r011HashU64(schedExtraHash, handler.gp);
                    schedExtraHash = r011HashU64(schedExtraHash, handler.sp);
                    schedExtraHash = r011HashI32(schedExtraHash, handler.enabled ? 1 : 0);
                }
            }
            {
                std::vector<int> handlerIds;
                handlerIds.reserve(m_dmacHandlers.size());
                for (const auto &[hid, handler] : m_dmacHandlers)
                {
                    handlerIds.push_back(hid);
                }
                std::sort(handlerIds.begin(), handlerIds.end());
                for (const int hid : handlerIds)
                {
                    const EeIrqHandler &handler = m_dmacHandlers[static_cast<size_t>(hid)];
                    schedExtraHash = r011HashI32(schedExtraHash, handler.id);
                    schedExtraHash = r011HashU64(schedExtraHash, handler.cause);
                    schedExtraHash = r011HashU64(schedExtraHash, handler.handler);
                    schedExtraHash = r011HashU64(schedExtraHash, handler.argument);
                    schedExtraHash = r011HashU64(schedExtraHash, handler.gp);
                    schedExtraHash = r011HashU64(schedExtraHash, handler.sp);
                    schedExtraHash = r011HashI32(schedExtraHash, handler.enabled ? 1 : 0);
                }
            }
            profMark("sched_extra");

            // KI-44: buffer the emission into one string and write it once. std::cerr is unitbuf,
            // so the previous per-field writes flushed ~97 times per emission (the dominant stall).
            // Byte-identical output (same computed hashes, same line text); only the flush count drops.
            {
                std::ostringstream emission;
                emission << "[r011:state-hash] vblank=" << m_vsyncTick
                         << " eeCycle=" << snap.eeCycle
                         << " heapEnd=0x" << std::hex << m_runtime.guestHeapEnd()
                         << " ram=0x" << ramHash
                         << " ctx=0x" << ctxHash
                         << " sched=0x" << schedHash
                         << " rng=0x" << saveParts.rng
                         << std::dec << std::endl;
                emission << "[r011:state-parts] vblank=" << m_vsyncTick
                         << " heapEnd=0x" << std::hex << m_runtime.guestHeapEnd()
                         << " cpu=0x" << cpuFullHash
                         << " gpr128=0x" << gpr128Hash
                         << " cop0=0x" << cop0Hash
                         << " cop1=0x" << cop1Hash
                         << " cop2=0x" << cop2Hash
                         << " vu0=0x" << vu0Hash
                         << " delay=0x" << delayHash
                         << " sched=0x" << schedPartsHash
                         << " ready=0x" << readyHash
                         << " pending=0x" << pendingHash
                         << " alarm=0x" << alarmHash
                         << " deadline=0x" << deadlineHash
                         << " save=0x" << saveParts.aggregate
                         << " tctx=0x" << tctxHash
                         << " sextra=0x" << schedExtraHash
                         << " saveIopGs=0x" << saveParts.memBlocks
                         << " saveMemRegs=0x" << saveParts.memRegs
                         << " saveVuCode=0x" << saveParts.vuAndCode
                         << " saveHeap=0x" << saveParts.heap
                         << " saveTr=0x" << saveParts.transient
                         << " saveSub=0x" << saveParts.subsystem
                         << " rng=0x" << saveParts.rng
                         << " ram=0x" << ramHash;
                for (size_t chunkIndex = 0; chunkIndex < ramChunkHashes.size(); ++chunkIndex)
                {
                    emission << " ram_" << chunkIndex << "=0x" << std::hex << ramChunkHashes[chunkIndex];
                }
                emission << std::dec << std::endl;
                std::cerr << emission.str();
            }
            profMark("emit");
            if (prof)
            {
                std::cerr << "[r011:hash-prof] vblank=" << m_vsyncTick << " phase=total ms="
                          << std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - profBlockStart).count()
                          << std::endl;
            }
        }
        }

        completeVSync(m_vsyncTick);
        if (m_gsVSyncCallback != 0u && m_runtime.hasFunction(m_gsVSyncCallback))
        {
            GuestInvocation invocation{};
            invocation.kind = GuestInvocationKind::GsCallback;
            invocation.context.pc = m_gsVSyncCallback;
            SET_GPR_U32(&invocation.context, 4, static_cast<uint32_t>(m_vsyncTick));
            SET_GPR_U32(&invocation.context, 28, m_gsVSyncCallbackGp);
            SET_GPR_U32(&invocation.context, 29, m_gsVSyncCallbackSp);
            SET_GPR_U32(&invocation.context, 31, 0u);
            queueInvocation(std::move(invocation));
        }
        dispatchIrq(false, 2u);
        break;
    case EeEventType::ExternalWake:
        completeExternalWait(event.id, event.value, KE_OK);
        break;
    case EeEventType::VBlankEnd:
        dispatchIrq(false, 3u);
        break;
    case EeEventType::Dmac:
        break;
    case EeEventType::Alarm:
    {
        auto it = m_alarms.find(static_cast<int>(event.id));
        if (it == m_alarms.end())
        {
            break;
        }
        const EeAlarm alarm = it->second;
        m_alarms.erase(it);
        GuestInvocation invocation{};
        invocation.kind = GuestInvocationKind::Alarm;
        invocation.context.pc = alarm.handler;
        SET_GPR_U32(&invocation.context, 4, static_cast<uint32_t>(alarm.id));
        SET_GPR_U32(&invocation.context, 5, static_cast<uint32_t>(alarm.ticks));
        SET_GPR_U32(&invocation.context, 6, alarm.argument);
        SET_GPR_U32(&invocation.context, 28, alarm.gp);
        SET_GPR_U32(&invocation.context, 29, 0u);
        SET_GPR_U32(&invocation.context, 31, 0u);
        queueInvocation(std::move(invocation));
        break;
    }
    }
}

void EeScheduler::finishEventWaiters(EeEventFlag &flag, bool interruptSafe)
{
    for (auto it = flag.waiters.begin(); it != flag.waiters.end();)
    {
        GuestThread *waiter = thread(*it);
        assert(waiter != nullptr);
        const EeEventFlagWait wait = std::get<EeEventFlagWait>(waiter->wait.payload);
        if (!eventCondition(flag.bits, wait.bits, wait.mode))
        {
            ++it;
            continue;
        }
        const uint32_t observed = flag.bits;
        writeGuestU32(wait.resultAddress, observed);
        if ((wait.mode & WEF_CLEAR_ALL) != 0u)
        {
            flag.bits = 0;
        }
        else if ((wait.mode & WEF_CLEAR) != 0u)
        {
            flag.bits &= ~wait.bits;
        }
        it = flag.waiters.erase(it);
        makeReady(*waiter, KE_OK, interruptSafe);
    }
}

bool EeScheduler::eventCondition(uint32_t current, uint32_t requested, uint32_t mode)
{
    return (mode & WEF_OR) != 0u ? (current & requested) != 0u
                                 : (current & requested) == requested;
}

int EeScheduler::waitObjectId(const EeWaitState &wait)
{
    switch (wait.reason)
    {
    case EeWaitReason::Semaphore:
        return std::get<EeSemaphoreWait>(wait.payload).id;
    case EeWaitReason::EventFlag:
        return std::get<EeEventFlagWait>(wait.payload).id;
    default:
        return 0;
    }
}

void EeScheduler::writeGuestU32(uint32_t address, uint32_t value)
{
    if (address == 0u)
    {
        return;
    }
    const uint32_t physical = address & 0x1FFFFFFFu;
    if (!m_rdram || physical > PS2_RAM_SIZE - sizeof(value))
    {
        return;
    }
    std::memcpy(m_rdram + physical, &value, sizeof(value));
    // §14.1-A dirty-page marking: scheduler vsync/semaphore-result writes bypass
    // the recompiled-code fast-write chokepoints.
    ps2MarkRdramDirty(physical, sizeof(value));
}

void EeScheduler::waitForEvent()
{
    std::unique_lock lock(m_eventMutex);
    if (!m_events.empty() || m_stopRequested.load(std::memory_order_acquire))
    {
        return;
    }
    // C1 build 2 QUERY bit: flush the deferred timer cycles before the next-deadline
    // query so the prediction includes pending cycles + clock remainder (judgment
    // #3) and the deterministic guest-time ordering below gets fresh timerCycles.
    // The flushed mask stays memory-side and is drained at processPendingEvents.
    if (m_eeTimerLazy && (m_eeTimerLazyFlushMask & PS2Memory::kEeTimerFlushQueryBit) != 0u)
    {
        m_runtime.memory().flushEeTimerCycles(PS2Memory::kEeTimerFlushQuery);
    }
    const uint64_t timerCycles = m_runtime.memory().cyclesUntilNextEeTimerInterrupt();
    const bool hasTimerDeadline = timerCycles != std::numeric_limits<uint64_t>::max();
    if (m_deadlines.empty() && !hasTimerDeadline)
    {
        m_eventCv.wait(lock, [this]()
                       { return !m_events.empty() || m_stopRequested.load(std::memory_order_acquire); });
        return;
    }

    if (schedulerDeterministicEnabled())
    {
        uint64_t deadlineCycle = std::numeric_limits<uint64_t>::max();
        if (!m_deadlines.empty())
        {
            const auto next = std::min_element(m_deadlines.begin(), m_deadlines.end(),
                                               [](const ScheduledEvent &left, const ScheduledEvent &right)
                                               {
                                                   if (left.deadlineCycle != right.deadlineCycle)
                                                   {
                                                       return left.deadlineCycle < right.deadlineCycle;
                                                   }
                                                   return left.sequence < right.sequence;
                                               });
            deadlineCycle = next->deadlineCycle;
        }
        if (hasTimerDeadline)
        {
            const uint64_t timerCycle = m_eeCycle + timerCycles;
            if (timerCycle < deadlineCycle)
            {
                deadlineCycle = timerCycle;
            }
        }

        const uint64_t elapsed = deadlineCycle != std::numeric_limits<uint64_t>::max() &&
                                         deadlineCycle > m_eeCycle
                                     ? deadlineCycle - m_eeCycle
                                     : 0u;
        lock.unlock();
        uint64_t remaining = elapsed;
        while (remaining > 0u)
        {
            const uint32_t step = static_cast<uint32_t>(std::min<uint64_t>(remaining, std::numeric_limits<uint32_t>::max()));
            accountCycles(step);
            remaining -= step;
        }
        m_checkpointPending.store(true, std::memory_order_release);
        return;
    }

    uint64_t deadlineCycle = 0u;
    auto hostDeadline = std::chrono::steady_clock::time_point::max();
    if (!m_deadlines.empty())
    {
        const auto next = std::min_element(m_deadlines.begin(), m_deadlines.end(),
                                           [](const ScheduledEvent &left, const ScheduledEvent &right)
                                           {
                                               if (left.deadlineCycle != right.deadlineCycle)
                                               {
                                                   return left.deadlineCycle < right.deadlineCycle;
                                               }
                                               return left.sequence < right.sequence;
                                           });
        deadlineCycle = next->deadlineCycle;
        hostDeadline = next->hostDeadline;
    }
    if (hasTimerDeadline)
    {
        const auto timerHostDeadline = std::chrono::steady_clock::now() + eeCyclesToHostDuration(timerCycles);
        if (timerHostDeadline < hostDeadline)
        {
            deadlineCycle = m_eeCycle + timerCycles;
            hostDeadline = timerHostDeadline;
        }
    }

    const bool signaled = m_eventCv.wait_until(lock, hostDeadline, [this]()
                                               { return !m_events.empty() ||
                                                        m_stopRequested.load(std::memory_order_acquire); });
    if (!signaled)
    {
        const uint64_t elapsed = deadlineCycle > m_eeCycle ? deadlineCycle - m_eeCycle : 0u;
        lock.unlock();
        uint64_t remaining = elapsed;
        while (remaining > 0u)
        {
            const uint32_t step = static_cast<uint32_t>(std::min<uint64_t>(remaining, std::numeric_limits<uint32_t>::max()));
            accountCycles(step);
            remaining -= step;
        }
        m_checkpointPending.store(true, std::memory_order_release);
    }
}

void EeScheduler::scheduleEvent(uint64_t deadlineCycle,
                                std::chrono::steady_clock::time_point hostDeadline,
                                EeEvent event)
{
    {
        std::lock_guard lock(m_eventMutex);
        m_eventMutexOwnerHash.store(currentThreadOwnerHash(), std::memory_order_relaxed);
        m_deadlines.push_back(ScheduledEvent{deadlineCycle, hostDeadline, event, ++m_eventSequence});
        updateNextDeadline();
        m_eventMutexOwnerHash.store(0u, std::memory_order_relaxed);
    }
    m_eventCv.notify_one();
}

void EeScheduler::updateNextDeadline()
{
    if (m_deadlines.empty())
    {
        m_nextDeadlineCycle.store(0u, std::memory_order_release);
        return;
    }
    const auto it = std::min_element(m_deadlines.begin(), m_deadlines.end(),
                                     [](const ScheduledEvent &left, const ScheduledEvent &right)
                                     {
                                         if (left.deadlineCycle != right.deadlineCycle)
                                         {
                                             return left.deadlineCycle < right.deadlineCycle;
                                         }
                                         return left.sequence < right.sequence;
                                     });
    m_nextDeadlineCycle.store(it->deadlineCycle, std::memory_order_release);
}

bool EeScheduler::hasReadyAtOrAbovePriority(int priority) const
{
    const int last = std::clamp(priority, 0, kPriorityCount - 1);
    for (int p = 0; p <= last; ++p)
    {
        if (!m_readyQueues[static_cast<size_t>(p)].empty())
        {
            return true;
        }
    }
    return false;
}

std::string EeScheduler::readyQueueSummary() const
{
    std::string out;
    for (int p = 0; p < kPriorityCount; ++p)
    {
        const auto &queue = m_readyQueues[static_cast<size_t>(p)];
        if (queue.empty())
        {
            continue;
        }
        if (!out.empty())
        {
            out += ' ';
        }
        out += "q";
        out += std::to_string(p);
        out += "(";
        out += std::to_string(queue.size());
        out += ")=[";
        size_t shown = 0;
        for (const int threadId : queue)
        {
            if (shown != 0u)
            {
                out += ",";
            }
            out += std::to_string(threadId);
            if (++shown >= 8u)
            {
                if (shown < queue.size())
                {
                    out += ",...";
                }
                break;
            }
        }
        out += ']';
    }
    return out.empty() ? std::string("none") : out;
}

void EeScheduler::logPriorityDiagIfNeeded(const GuestThread *running) const noexcept
{
    if (!mainPriorityDiagEnabled() || running == nullptr || m_vsyncTick < mainPriorityDiagFromVblank())
    {
        return;
    }

    static uint32_t reports = 0u;
    if (reports >= mainPriorityDiagMaxReports())
    {
        return;
    }
    ++reports;

    uint64_t readyCount = 0u;
    for (int p = 0; p < kPriorityCount; ++p)
    {
        readyCount += m_readyQueues[static_cast<size_t>(p)].size();
    }

    const bool highReady = hasReadyAtOrAbovePriority(running->currentPriority);
    const bool mainRunning = running->id == kMainThreadId;
    const bool sliceExpired = m_eeCycle >= m_sliceEndCycle;
    const R5900Context &ctx = running->activeContext();

    std::cerr << "[r010:priority-diag] vblank=" << m_vsyncTick
              << " running=" << running->id
              << " main=" << (mainRunning ? 1 : 0)
              << " prio=" << running->initialPriority << "/" << running->currentPriority
              << " status=" << static_cast<int>(running->status)
              << " pc=0x" << std::hex << ctx.pc
              << " ra=0x" << getRegU32(&ctx, 31) << std::dec
              << " sliceExpired=" << (sliceExpired ? 1 : 0)
              << " sliceEnd=" << m_sliceEndCycle
              << " eeCycle=" << m_eeCycle
              << " highReady=" << (highReady ? 1 : 0)
              << " readyCount=" << readyCount
              << " rescheduleRequested=" << (m_rescheduleRequested ? 1 : 0)
              << " timeSliceExpired=" << (m_timeSliceExpired ? 1 : 0);

    for (int p = 0; p < kPriorityCount; ++p)
    {
        const auto &queue = m_readyQueues[static_cast<size_t>(p)];
        if (queue.empty())
        {
            continue;
        }
        std::cerr << " q" << p << "(" << queue.size() << ")=[";
        size_t shown = 0u;
        for (const int threadId : queue)
        {
            if (shown != 0u)
            {
                std::cerr << ",";
            }
            std::cerr << threadId;
            if (++shown >= 8u)
            {
                if (shown < queue.size())
                {
                    std::cerr << ",...";
                }
                break;
            }
        }
        std::cerr << "]";
    }

    std::cerr << std::endl;
}

void EeScheduler::renewTimeSlice()
{
    m_sliceEndCycle = m_eeCycle + kDefaultTimeSliceCycles;
    m_timeSliceExpired = false;
}

void EeScheduler::copyMainContextToRuntime()
{
    const GuestThread *main = thread(kMainThreadId);
    if (main)
    {
        m_runtime.m_cpuContext = main->context;
    }
}

void EeScheduler::publishDebugContext(const R5900Context &context)
{
    m_runtime.m_debugPc.store(context.pc, std::memory_order_relaxed);
    m_runtime.m_debugRa.store(getRegU32(&context, 31), std::memory_order_relaxed);
    m_runtime.m_debugSp.store(getRegU32(&context, 29), std::memory_order_relaxed);
    m_runtime.m_debugGp.store(getRegU32(&context, 28), std::memory_order_relaxed);
}

void EeScheduler::publishIdleDebugContext()
{
    // Temporary IRQ/RPC/alarm invocations deliberately return to PC=0. Once
    // the scheduler is idle, show a real EE thread context instead of leaving
    // the debugger pinned to that completed dispatcher frame.
    const GuestThread *selected = thread(kMainThreadId);
    if (!selected)
    {
        for (const auto &[id, candidate] : m_threads)
        {
            if (id > 0 && candidate.status != EeThreadStatus::Dormant)
            {
                selected = &candidate;
                break;
            }
        }
    }

    if (selected)
    {
        publishDebugContext(selected->activeContext());
    }
}
