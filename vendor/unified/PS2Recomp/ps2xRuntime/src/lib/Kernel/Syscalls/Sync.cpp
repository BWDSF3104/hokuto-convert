#include "Common.h"
#include "Sync.h"
#include "runtime/ee_scheduler.h"
#include <array>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <set>

namespace ps2_syscalls
{
    namespace
    {
        constexpr uint32_t WEF_OR = 0x01u;
        constexpr uint32_t WEF_CLEAR = 0x10u;
        constexpr uint32_t WEF_CLEAR_ALL = 0x20u;
        constexpr uint32_t WEF_MODE_MASK = WEF_OR | WEF_CLEAR | WEF_CLEAR_ALL;
        constexpr uint32_t EA_MULTI = 0x02u;

        EeScheduler &scheduler(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
        {
            EeScheduler &result = runtime->eeScheduler();
            result.bindMainContextForSyscall(*ctx, rdram);
            return result;
        }

        bool mainSemaDiagEnabled()
        {
            static const bool enabled = std::getenv("PS2X_MAIN_SEMA_DIAG") != nullptr;
            return enabled;
        }

        uint64_t mainSemaDiagFromVblank()
        {
            static const uint64_t value = []()
            {
                const char *raw = std::getenv("PS2X_MAIN_SEMA_DIAG_FROM_VBLANK");
                return raw != nullptr ? std::strtoull(raw, nullptr, 10) : 0ull;
            }();
            return value;
        }

        constexpr int kMainSemaDiagIdSlots = 32;

        uint32_t mainSemaDiagSignalCap()
        {
            static const uint32_t value = []()
            {
                const char *raw = std::getenv("PS2X_MAIN_SEMA_DIAG_SIGNAL_MAX");
                return raw != nullptr ? static_cast<uint32_t>(std::strtoul(raw, nullptr, 10)) : 256u;
            }();
            return value != 0u ? value : 256u;
        }

        uint32_t mainSemaDiagOtherCap()
        {
            static const uint32_t value = []()
            {
                const char *raw = std::getenv("PS2X_MAIN_SEMA_DIAG_OTHER_MAX");
                return raw != nullptr ? static_cast<uint32_t>(std::strtoul(raw, nullptr, 10)) : 64u;
            }();
            return value != 0u ? value : 64u;
        }

        uint32_t mainSemaDiagSummaryEvery()
        {
            static const uint32_t value = []()
            {
                const char *raw = std::getenv("PS2X_MAIN_SEMA_DIAG_SUMMARY_EVERY");
                return raw != nullptr ? static_cast<uint32_t>(std::strtoul(raw, nullptr, 10)) : 256u;
            }();
            return value != 0u ? value : 256u;
        }

        uint32_t mainSemaDiagMaxSummaries()
        {
            static const uint32_t value = []()
            {
                const char *raw = std::getenv("PS2X_MAIN_SEMA_DIAG_MAX_SUMMARIES");
                return raw != nullptr ? static_cast<uint32_t>(std::strtoul(raw, nullptr, 10)) : 8u;
            }();
            return value != 0u ? value : 8u;
        }

        bool mainSemaDiagValidId(int id)
        {
            return id >= 0 && id < kMainSemaDiagIdSlots;
        }

        std::array<uint32_t, kMainSemaDiagIdSlots> &mainSemaDiagTotal()
        {
            static std::array<uint32_t, kMainSemaDiagIdSlots> total{};
            return total;
        }

        std::array<uint32_t, kMainSemaDiagIdSlots> &mainSemaDiagSignalTotal()
        {
            static std::array<uint32_t, kMainSemaDiagIdSlots> total{};
            return total;
        }

        std::array<uint32_t, kMainSemaDiagIdSlots> &mainSemaDiagSignalLogged()
        {
            static std::array<uint32_t, kMainSemaDiagIdSlots> logged{};
            return logged;
        }

        std::array<uint32_t, kMainSemaDiagIdSlots> &mainSemaDiagOtherLogged()
        {
            static std::array<uint32_t, kMainSemaDiagIdSlots> logged{};
            return logged;
        }

        std::array<uint32_t, kMainSemaDiagIdSlots> &mainSemaDiagTotalSummary()
        {
            static std::array<uint32_t, kMainSemaDiagIdSlots> summary{};
            return summary;
        }

        std::array<uint32_t, kMainSemaDiagIdSlots> &mainSemaDiagSignalSummary()
        {
            static std::array<uint32_t, kMainSemaDiagIdSlots> summary{};
            return summary;
        }

        // Aggregation for MAIN_SEMA_DIAG detail lines (observation only, no behavior
        // change): remember the recently-logged (op,pc,ra,count,waiters) patterns per
        // sema id so that repeated identical patterns (frequent ping-pong signal/wait)
        // are suppressed and counted, while first occurrences and transitions (new
        // patterns) are still logged. Keeps per-sema signal/wait totals and last caller.
        struct MainSemaDiagSeen
        {
            uint32_t pc;
            uint32_t ra;
            uint32_t count;
            uint32_t waiters;
            uint32_t opCat;
        };

        constexpr int kMainSemaDiagSeenSlots = 12;

        std::array<std::array<MainSemaDiagSeen, kMainSemaDiagSeenSlots>, kMainSemaDiagIdSlots> &mainSemaDiagSeen()
        {
            static std::array<std::array<MainSemaDiagSeen, kMainSemaDiagSeenSlots>, kMainSemaDiagIdSlots> seen{};
            return seen;
        }

        std::array<uint32_t, kMainSemaDiagIdSlots> &mainSemaDiagSeenCount()
        {
            static std::array<uint32_t, kMainSemaDiagIdSlots> count{};
            return count;
        }

        std::array<uint32_t, kMainSemaDiagIdSlots> &mainSemaDiagSuppressed()
        {
            static std::array<uint32_t, kMainSemaDiagIdSlots> suppressed{};
            return suppressed;
        }

        uint32_t mainSemaDiagOpCat(const char *op)
        {
            if (std::strncmp(op, "signal", 6u) == 0)
            {
                return std::strncmp(op, "signal-before", 13u) == 0 ? 0u : 1u;
            }
            if (std::strncmp(op, "wait", 4u) == 0)
            {
                return std::strncmp(op, "wait-before", 11u) == 0 ? 2u : 3u;
            }
            if (std::strncmp(op, "delete", 6u) == 0)
            {
                return std::strncmp(op, "delete-before", 13u) == 0 ? 4u : 5u;
            }
            return 6u;
        }

        bool mainSemaDiagWatchId(int id)
        {
            // I.73: id 5 added to the watch set (th1 wall-wait sema at the battle-entry
            // stall; discrimination for H1 signaler-stall vs H2 event-path-dead).
            return id == 4 || id == 5 || id == 9 || id == 10;
        }

        uint32_t readSemaDiagU32(uint8_t *rdram, uint32_t addr)
        {
            uint32_t out = 0u;
            if (rdram && addr + sizeof(out) <= PS2_RAM_SIZE)
            {
                std::memcpy(&out, rdram + addr, sizeof(out));
            }
            return out;
        }

        bool completionSemaDiagEnabled()
        {
            static const bool enabled = std::getenv("PS2X_COMPLETION_SEMA_DIAG") != nullptr;
            return enabled;
        }

        std::set<int> &completionSemaIds()
        {
            static std::set<int> ids;
            return ids;
        }

        uint32_t &completionSemaLogCount()
        {
            static uint32_t count = 0u;
            return count;
        }

        // Diag (a) 2026-12-08: env-configurable cap (PS2X_COMPLETION_SEMA_CAP). The fixed
        // 65536 cap was exhausted at ~vblank 29761, long before the stall points under
        // investigation (r087: 319549), leaving the completion timeline blank near the stall.
        uint32_t completionSemaLogCap()
        {
            static const uint32_t cap = []() -> uint32_t
            {
                const char *v = std::getenv("PS2X_COMPLETION_SEMA_CAP");
                if (v != nullptr && *v != '\0')
                {
                    const unsigned long parsed = std::strtoul(v, nullptr, 10);
                    if (parsed > 0ul)
                    {
                        return static_cast<uint32_t>(parsed);
                    }
                }
                return 65536u;
            }();
            return cap;
        }

        bool &completionSemaCapReachedLogged()
        {
            static bool logged = false;
            return logged;
        }

        // Completion sema lifecycle diagnostic (observation only, no behavior change).
        // Tracks semas created by sub_001037D8 (CreateSema caller ra within the
        // sub_001037D8 body 0x1037d8..0x1038a0) and logs create/signal/wait/delete with
        // caller thread/pc/ra, to identify the signaler of the request-completion sema at
        // the 12445 wall stall (task main-wall-sema-pump-scheduler-diag).
        // Gated by PS2X_COMPLETION_SEMA_DIAG; capped to bound log volume.
        void logCompletionSema(const char *op,
                               uint8_t *rdram,
                               R5900Context *ctx,
                               EeScheduler &ee,
                               int id,
                               bool interruptSafe,
                               bool hasResult,
                               int result)
        {
            if (!completionSemaDiagEnabled())
            {
                return;
            }
            const uint32_t cap = completionSemaLogCap();
            if (completionSemaLogCount() >= cap)
            {
                if (!completionSemaCapReachedLogged())
                {
                    completionSemaCapReachedLogged() = true;
                    std::cerr << "[completion-sema] CAP_REACHED cap=" << cap
                              << " vblank=" << ee.currentVSyncTick()
                              << " further completion-sema events dropped (log truncated)" << std::endl;
                }
                return;
            }
            ++completionSemaLogCount();
            const uint64_t vblank = ee.currentVSyncTick();
            const uint32_t pc = ctx->pc;
            const uint32_t ra = getRegU32(ctx, 31);
            const GuestThread *thread = ee.currentThread();
            const EeSemaphore *sema = ee.semaphore(id);
            std::cerr << "[completion-sema] op=" << op
                      << " id=" << id
                      << " vblank=" << vblank
                      << " thread=" << (thread ? thread->id : 0)
                      << " interruptSafe=" << (interruptSafe ? 1 : 0)
                      << " pc=0x" << std::hex << pc << " ra=0x" << ra << std::dec;
            if (sema)
            {
                std::cerr << " count=" << sema->count
                          << " max=" << sema->maxCount
                          << " init=" << sema->initCount
                          << " waiters=" << sema->waiters.size();
            }
            if (hasResult)
            {
                std::cerr << " result=" << result;
            }
            std::cerr << std::endl;
        }

        void logSemaDiag(const char *op,
                        uint8_t *rdram,
                        R5900Context *ctx,
                        EeScheduler &ee,
                        int id,
                        int result,
                        bool hasResult,
                        bool interruptSafe)
        {
            if (!mainSemaDiagEnabled() || !ctx || !mainSemaDiagValidId(id) || !mainSemaDiagWatchId(id))
            {
                return;
            }

            const uint64_t vblank = ee.currentVSyncTick();
            if (vblank < mainSemaDiagFromVblank())
            {
                return;
            }

            const bool signal = std::strncmp(op, "signal", 6u) == 0;
            uint32_t &idTotal = mainSemaDiagTotal()[static_cast<size_t>(id)];
            idTotal++;

            uint32_t *signalTotal = nullptr;
            if (signal)
            {
                signalTotal = &mainSemaDiagSignalTotal()[static_cast<size_t>(id)];
                ++*signalTotal;
            }

            // Pattern dedup: suppress repeated identical (op,pc,ra,count,waiters)
            // patterns per sema id so frequent ping-pong logging is aggregated. The
            // first occurrence and transitions (new patterns) are still logged.
            const uint32_t dedupPc = ctx->pc;
            const uint32_t dedupRa = getRegU32(ctx, 31);
            const EeSemaphore *dedupSema = ee.semaphore(id);
            const uint32_t dedupCount = dedupSema != nullptr ? dedupSema->count : 0u;
            const uint32_t dedupWaiters = dedupSema != nullptr ? static_cast<uint32_t>(dedupSema->waiters.size()) : 0u;
            const uint32_t dedupOpCat = mainSemaDiagOpCat(op);
            uint32_t &seenCount = mainSemaDiagSeenCount()[static_cast<size_t>(id)];
            bool isRepeatPattern = false;
            for (uint32_t p = 0; p < seenCount; ++p)
            {
                const MainSemaDiagSeen &seen = mainSemaDiagSeen()[static_cast<size_t>(id)][p];
                if (seen.pc == dedupPc && seen.ra == dedupRa && seen.count == dedupCount &&
                    seen.waiters == dedupWaiters && seen.opCat == dedupOpCat)
                {
                    isRepeatPattern = true;
                    break;
                }
            }
            if (isRepeatPattern)
            {
                ++mainSemaDiagSuppressed()[static_cast<size_t>(id)];
            }
            else if (seenCount < kMainSemaDiagSeenSlots)
            {
                mainSemaDiagSeen()[static_cast<size_t>(id)][seenCount] =
                    MainSemaDiagSeen{dedupPc, dedupRa, dedupCount, dedupWaiters, dedupOpCat};
                ++seenCount;
            }

            uint32_t &logged = signal ? mainSemaDiagSignalLogged()[static_cast<size_t>(id)]
                                      : mainSemaDiagOtherLogged()[static_cast<size_t>(id)];
            const uint32_t cap = signal ? mainSemaDiagSignalCap() : mainSemaDiagOtherCap();
            if (!isRepeatPattern && logged < cap)
            {
                ++logged;

                const uint32_t pc = ctx->pc;
                const uint32_t ra = getRegU32(ctx, 31);
                const uint32_t gp = getRegU32(ctx, 28);
                const GuestThread *thread = ee.currentThread();
                const EeSemaphore *sema = ee.semaphore(id);

                std::cerr << "[main-sema-diag] op=" << op
                          << " id=" << id
                          << " vblank=" << vblank
                          << " thread=" << (thread ? thread->id : 0)
                          << " interruptSafe=" << (interruptSafe ? 1 : 0)
                          << " id_total=" << idTotal
                          << " signal_total=" << (signalTotal ? *signalTotal : 0u)
                          << " suppressed=" << mainSemaDiagSuppressed()[static_cast<size_t>(id)]
                          << " pc=0x" << std::hex << pc
                          << " ra=0x" << ra
                          << " gp=0x" << gp
                          << std::dec;
                if (sema)
                {
                    std::cerr << " count=" << sema->count
                              << " max=" << sema->maxCount
                              << " init=" << sema->initCount
                              << " waiters=" << sema->waiters.size();
                }
                if (hasResult)
                {
                    std::cerr << " result=" << result;
                }
                if (gp >= 0x7DA0u)
                {
                    std::cerr << " gp-7DA0(signal_sema)=0x" << std::hex
                              << readSemaDiagU32(rdram, gp - 0x7DA0u)
                              << " gp-7D94(pump_sema)=0x" << readSemaDiagU32(rdram, gp - 0x7D94u)
                              << " gp-7D98(pump_thread)=0x" << readSemaDiagU32(rdram, gp - 0x7D98u)
                              << std::dec;
                }
                std::cerr << std::endl;
            }

            const uint32_t every = mainSemaDiagSummaryEvery();
            uint32_t &totalSummary = mainSemaDiagTotalSummary()[static_cast<size_t>(id)];
            if (every != 0u && idTotal % every == 0u && totalSummary < mainSemaDiagMaxSummaries())
            {
                ++totalSummary;
                std::cerr << "[main-sema-diag-summary] id=" << id
                          << " id_total=" << idTotal
                          << " signal_total=" << mainSemaDiagSignalTotal()[static_cast<size_t>(id)]
                          << std::endl;
            }

            if (signalTotal != nullptr)
            {
                uint32_t &signalSummary = mainSemaDiagSignalSummary()[static_cast<size_t>(id)];
                if (every != 0u && *signalTotal % every == 0u && signalSummary < mainSemaDiagMaxSummaries())
                {
                    ++signalSummary;
                    std::cerr << "[main-sema-diag-summary] id=" << id
                              << " signal_event_total=" << *signalTotal
                              << " id_total=" << idTotal
                              << std::endl;
                }
            }
        }

        bool mainSemaDiagShouldLogCall(EeScheduler &ee, int id)
        {
            return mainSemaDiagEnabled() && mainSemaDiagWatchId(id) &&
                   ee.currentVSyncTick() >= mainSemaDiagFromVblank();
        }

        void deleteSemaphoreImpl(uint8_t *rdram,
                                 R5900Context *ctx,
                                 PS2Runtime *runtime,
                                 bool interruptSafe)
        {
            EeScheduler &ee = scheduler(rdram, ctx, runtime);
            const int id = static_cast<int>(getRegU32(ctx, 4));
            const bool diag = mainSemaDiagShouldLogCall(ee, id);
            if (diag)
            {
                logSemaDiag("delete-before", rdram, ctx, ee, id, 0, false, interruptSafe);
            }
            if (completionSemaDiagEnabled() && completionSemaIds().count(id) != 0)
            {
                logCompletionSema("delete", rdram, ctx, ee, id, interruptSafe, false, 0);
                completionSemaIds().erase(id);
            }
            const int result = ee.deleteSemaphore(id, interruptSafe);
            if (diag)
            {
                logSemaDiag("delete-after", rdram, ctx, ee, id, result, true, interruptSafe);
            }
            setReturnS32(ctx, result);
            ee.transferIfRequested(interruptSafe);
        }

        void signalSemaphoreImpl(uint8_t *rdram,
                                 R5900Context *ctx,
                                 PS2Runtime *runtime,
                                 bool interruptSafe)
        {
            static const bool kSema4Diag = [] { const char *e = std::getenv("PS2X_SEMA_DIAG"); return e != nullptr && e[0] == '1'; }();
            const int semaId = static_cast<int>(getRegU32(ctx, 4));
            if (kSema4Diag && semaId == 4)
            {
                std::cerr << "[input-diag:sema4-signal-ee] pc=0x" << std::hex << ctx->pc
                          << " ra=0x" << getRegU32(ctx, 31) << std::dec
                          << " interruptSafe=" << interruptSafe << std::endl;
            }
            EeScheduler &ee = scheduler(rdram, ctx, runtime);
            const int id = static_cast<int>(getRegU32(ctx, 4));
            const bool diag = mainSemaDiagShouldLogCall(ee, id);
            if (diag)
            {
                logSemaDiag("signal-before", rdram, ctx, ee, id, 0, false, interruptSafe);
            }
            if (completionSemaDiagEnabled() && completionSemaIds().count(id) != 0)
            {
                logCompletionSema("signal", rdram, ctx, ee, id, interruptSafe, false, 0);
            }
            // Wall diagnostic B (2026-12-05, task main-wall-sema-pump-scheduler-diag):
            // observation only, no behavior change. Focused low-volume log of sema 9
            // (signal_sema) signal callers and last-signal vblank, to confirm the path by
            // which sema 9's waiter (thread3) stays unsignaled at the wall freeze.
            if (id == 9)
            {
                static const bool wallDiagBEnabled = std::getenv("PS2X_WALL_DIAG") != nullptr;
                static uint32_t wallDiagBSema9Full = 0u;
                static uint32_t wallDiagBSema9Total = 0u;
                static uint64_t wallDiagBSema9LastVblank = 0ull;
                if (wallDiagBEnabled)
                {
                    ++wallDiagBSema9Total;
                    const uint64_t wallBVblank = ee.currentVSyncTick();
                    wallDiagBSema9LastVblank = wallBVblank;
                    if (wallDiagBSema9Full < 24u)
                    {
                        ++wallDiagBSema9Full;
                        const uint32_t wallBPc = ctx->pc;
                        const uint32_t wallBRa = getRegU32(ctx, 31);
                        const EeSemaphore *wallBSema = ee.semaphore(id);
                        std::cerr << "[wall-diag-b-sema9] caller_pc=0x" << std::hex << wallBPc
                                  << " caller_ra=0x" << wallBRa
                                  << " vblank=" << std::dec << wallBVblank
                                  << " count=" << (wallBSema ? static_cast<int>(wallBSema->count) : -1)
                                  << " waiters=" << (wallBSema ? static_cast<int>(wallBSema->waiters.size()) : -1)
                                  << " total=" << wallDiagBSema9Total
                                  << " logged=" << wallDiagBSema9Full
                                  << std::endl;
                    }
                    else if (wallDiagBSema9Total % 256u == 0u)
                    {
                        std::cerr << "[wall-diag-b-sema9-summary] total=" << wallDiagBSema9Total
                                  << " last_vblank=" << wallDiagBSema9LastVblank << std::endl;
                    }
                }
            }
            const int result = ee.signalSemaphore(id, interruptSafe);
            if (diag)
            {
                logSemaDiag("signal-after", rdram, ctx, ee, id, result, true, interruptSafe);
            }
            setReturnS32(ctx, result);
            ee.transferIfRequested(interruptSafe);
        }

        void deleteEventFlagImpl(uint8_t *rdram,
                                 R5900Context *ctx,
                                 PS2Runtime *runtime,
                                 bool interruptSafe)
        {
            EeScheduler &ee = scheduler(rdram, ctx, runtime);
            const int result = ee.deleteEventFlag(static_cast<int>(getRegU32(ctx, 4)), interruptSafe);
            setReturnS32(ctx, result);
            ee.transferIfRequested(interruptSafe);
        }

        void setEventFlagImpl(uint8_t *rdram,
                              R5900Context *ctx,
                              PS2Runtime *runtime,
                              bool interruptSafe)
        {
            EeScheduler &ee = scheduler(rdram, ctx, runtime);
            const int result = ee.setEventFlag(static_cast<int>(getRegU32(ctx, 4)),
                                               getRegU32(ctx, 5),
                                               interruptSafe);
            setReturnS32(ctx, result);
            ee.transferIfRequested(interruptSafe);
        }
    }

    void CreateSema(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        const uint32_t address = getRegU32(ctx, 4);
        const auto *param = address == 0u ? nullptr : getEeGuestStruct<ee_sema_t>(rdram, address);
        if (!param)
        {
            setReturnS32(ctx, KE_ERROR);
            return;
        }

        // ee_sema_t from ps2sdk. The IOP attr/option/init/max ordering is not
        // accepted by the EE runtime.
        EeScheduler &ee = scheduler(rdram, ctx, runtime);
        const int result = ee.createSemaphore(param->init_count,
                                              param->max_count,
                                              param->attr,
                                              param->option);
        if (mainSemaDiagEnabled() && result > 0 && result <= 16)
        {
            logSemaDiag("create", rdram, ctx, ee, result, result, true, false);
            std::cerr << "[main-sema-diag] op=create-params id=" << result
                      << " init=" << param->init_count
                      << " max=" << param->max_count
                      << " attr=0x" << std::hex << param->attr
                      << " option=0x" << param->option << std::dec << std::endl;
        }
        if (completionSemaDiagEnabled() && result > 0 &&
            getRegU32(ctx, 31) >= 0x1037d8u && getRegU32(ctx, 31) <= 0x1038a0u)
        {
            completionSemaIds().insert(result);
            logCompletionSema("create", rdram, ctx, ee, result, false, true, result);
        }
        setReturnS32(ctx, result);
    }

    void DeleteSema(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        deleteSemaphoreImpl(rdram, ctx, runtime, false);
    }

    void iDeleteSema(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        deleteSemaphoreImpl(rdram, ctx, runtime, true);
    }

    void SignalSema(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        signalSemaphoreImpl(rdram, ctx, runtime, false);
    }

    void iSignalSema(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        signalSemaphoreImpl(rdram, ctx, runtime, true);
    }

    void WaitSema(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        EeScheduler &ee = scheduler(rdram, ctx, runtime);
        const int id = static_cast<int>(getRegU32(ctx, 4));
        if (mainSemaDiagShouldLogCall(ee, id))
        {
            logSemaDiag("wait-before", rdram, ctx, ee, id, 0, false, false);
        }
        if (completionSemaDiagEnabled() && completionSemaIds().count(id) != 0)
        {
            logCompletionSema("wait", rdram, ctx, ee, id, false, false, 0);
        }
        ee.waitSemaphore(id);
    }

    void PollSema(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        EeScheduler &ee = scheduler(rdram, ctx, runtime);
        const int id = static_cast<int>(getRegU32(ctx, 4));
        const bool diag = mainSemaDiagShouldLogCall(ee, id);
        if (diag)
        {
            logSemaDiag("poll-before", rdram, ctx, ee, id, 0, false, false);
        }
        const int result = ee.pollSemaphore(id);
        if (diag)
        {
            logSemaDiag("poll-after", rdram, ctx, ee, id, result, true, false);
        }
        setReturnS32(ctx, result);
    }

    void iPollSema(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        PollSema(rdram, ctx, runtime);
    }

    void ReferSemaStatus(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        EeScheduler &ee = scheduler(rdram, ctx, runtime);
        const int id = static_cast<int>(getRegU32(ctx, 4));
        if (mainSemaDiagShouldLogCall(ee, id))
        {
            logSemaDiag("refer", rdram, ctx, ee, id, 0, false, false);
        }
        const EeSemaphore *semaphore = ee.semaphore(id);
        if (!semaphore)
        {
            setReturnS32(ctx, KE_UNKNOWN_SEMID);
            return;
        }
        auto *status = getEeGuestStruct<ee_sema_t>(rdram, getRegU32(ctx, 5));
        if (!status)
        {
            setReturnS32(ctx, KE_ERROR);
            return;
        }
        status->count = semaphore->count;
        status->max_count = semaphore->maxCount;
        status->init_count = semaphore->initCount;
        status->wait_threads = static_cast<int>(semaphore->waiters.size());
        status->attr = semaphore->attr;
        status->option = semaphore->option;
        setReturnS32(ctx, KE_OK);
    }

    void iReferSemaStatus(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        ReferSemaStatus(rdram, ctx, runtime);
    }

    void CreateEventFlag(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        struct EeEventFlagParam
        {
            uint32_t attr;
            uint32_t option;
            uint32_t bits;
        };
        const uint32_t address = getRegU32(ctx, 4);
        const auto *param = address == 0u ? nullptr : getEeGuestStruct<EeEventFlagParam>(rdram, address);
        if (!param)
        {
            setReturnS32(ctx, KE_ERROR);
            return;
        }
        setReturnS32(ctx,
                     scheduler(rdram, ctx, runtime).createEventFlag(param->bits, param->attr, param->option));
    }

    void DeleteEventFlag(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        deleteEventFlagImpl(rdram, ctx, runtime, false);
    }

    void iDeleteEventFlag(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        deleteEventFlagImpl(rdram, ctx, runtime, true);
    }

    void SetEventFlag(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        setEventFlagImpl(rdram, ctx, runtime, false);
    }

    void iSetEventFlag(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        setEventFlagImpl(rdram, ctx, runtime, true);
    }

    void ClearEventFlag(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        setReturnS32(ctx,
                     scheduler(rdram, ctx, runtime)
                         .clearEventFlag(static_cast<int>(getRegU32(ctx, 4)), getRegU32(ctx, 5)));
    }

    void iClearEventFlag(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        ClearEventFlag(rdram, ctx, runtime);
    }

    void WaitEventFlag(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        const int id = static_cast<int>(getRegU32(ctx, 4));
        const uint32_t bits = getRegU32(ctx, 5);
        const uint32_t mode = getRegU32(ctx, 6);
        if ((mode & ~WEF_MODE_MASK) != 0u)
        {
            setReturnS32(ctx, KE_ILLEGAL_MODE);
            return;
        }
        if (bits == 0u)
        {
            setReturnS32(ctx, KE_EVF_ILPAT);
            return;
        }
        EeScheduler &ee = scheduler(rdram, ctx, runtime);
        const EeEventFlag *flag = ee.eventFlag(id);
        if (!flag)
        {
            setReturnS32(ctx, KE_UNKNOWN_EVFID);
            return;
        }
        if ((flag->attr & EA_MULTI) == 0u && !flag->waiters.empty())
        {
            setReturnS32(ctx, KE_EVF_MULTI);
            return;
        }
        const uint32_t resultAddress = getRegU32(ctx, 7);
        if (resultAddress != 0u && !getEeGuestStruct<uint32_t>(rdram, resultAddress))
        {
            setReturnS32(ctx, KE_ERROR);
            return;
        }
        ee.waitEventFlag(id, bits, mode, resultAddress);
    }

    void PollEventFlag(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        const int id = static_cast<int>(getRegU32(ctx, 4));
        const uint32_t bits = getRegU32(ctx, 5);
        const uint32_t mode = getRegU32(ctx, 6);
        if ((mode & ~WEF_MODE_MASK) != 0u)
        {
            setReturnS32(ctx, KE_ILLEGAL_MODE);
            return;
        }
        if (bits == 0u)
        {
            setReturnS32(ctx, KE_EVF_ILPAT);
            return;
        }
        EeScheduler &ee = scheduler(rdram, ctx, runtime);
        const EeEventFlag *flag = ee.eventFlag(id);
        if (!flag)
        {
            setReturnS32(ctx, KE_UNKNOWN_EVFID);
            return;
        }
        if ((flag->attr & EA_MULTI) == 0u && !flag->waiters.empty())
        {
            setReturnS32(ctx, KE_EVF_MULTI);
            return;
        }
        uint32_t *output = nullptr;
        if (getRegU32(ctx, 7) != 0u)
        {
            output = getEeGuestStruct<uint32_t>(rdram, getRegU32(ctx, 7));
            if (!output)
            {
                setReturnS32(ctx, KE_ERROR);
                return;
            }
        }
        uint32_t observed = 0;
        const int result = ee.pollEventFlag(id, bits, mode, observed);
        if (result == KE_OK && output)
        {
            *output = observed;
        }
        setReturnS32(ctx, result);
    }

    void iPollEventFlag(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        PollEventFlag(rdram, ctx, runtime);
    }

    void ReferEventFlagStatus(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        struct EeEventFlagStatus
        {
            uint32_t attr;
            uint32_t option;
            uint32_t initBits;
            uint32_t currentBits;
            int32_t waitThreads;
            int32_t reserved1;
            int32_t reserved2;
        };

        EeScheduler &ee = scheduler(rdram, ctx, runtime);
        const EeEventFlag *flag = ee.eventFlag(static_cast<int>(getRegU32(ctx, 4)));
        if (!flag)
        {
            setReturnS32(ctx, KE_UNKNOWN_EVFID);
            return;
        }
        auto *status = getEeGuestStruct<EeEventFlagStatus>(rdram, getRegU32(ctx, 5));
        if (!status)
        {
            setReturnS32(ctx, KE_ERROR);
            return;
        }
        *status = {flag->attr,
                   flag->option,
                   flag->initBits,
                   flag->bits,
                   static_cast<int32_t>(flag->waiters.size()),
                   0,
                   0};
        setReturnS32(ctx, KE_OK);
    }

    void iReferEventFlagStatus(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        ReferEventFlagStatus(rdram, ctx, runtime);
    }

    void SetAlarm(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        setReturnS32(ctx,
                     scheduler(rdram, ctx, runtime)
                         .setAlarm(static_cast<uint16_t>(getRegU32(ctx, 4)),
                                   getRegU32(ctx, 5),
                                   getRegU32(ctx, 6),
                                   getRegU32(ctx, 28),
                                   getRegU32(ctx, 29)));
    }

    void InitAlarm(uint8_t *, R5900Context *ctx, PS2Runtime *)
    {
        setReturnS32(ctx, KE_OK);
    }

    void iSetAlarm(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        SetAlarm(rdram, ctx, runtime);
    }

    void CancelAlarm(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        setReturnS32(ctx,
                     scheduler(rdram, ctx, runtime).cancelAlarm(static_cast<int>(getRegU32(ctx, 4))));
    }

    void iCancelAlarm(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        CancelAlarm(rdram, ctx, runtime);
    }

    void ReleaseAlarm(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        CancelAlarm(rdram, ctx, runtime);
    }

    void iReleaseAlarm(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        CancelAlarm(rdram, ctx, runtime);
    }
}
