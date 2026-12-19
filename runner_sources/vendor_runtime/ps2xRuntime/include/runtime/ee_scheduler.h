#pragma once

#include "ps2_runtime.h"

#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <unordered_map>
#include <variant>
#include <vector>

// This exception is the EE equivalent of a longjmp to the dispatcher.  It is
// not an error and must only be caught at EeScheduler::run().
struct EeDispatcherTransfer final
{
};

enum class EeThreadStatus : uint8_t
{
    Running,
    Ready,
    Waiting,
    WaitingSuspended,
    Suspended,
    Dormant,
};

enum class EeWaitReason : uint8_t
{
    None,
    Sleep,
    Semaphore,
    EventFlag,
    VSync,
    External,
    Mpeg,
};

struct EeSemaphoreWait
{
    int id = 0;
};

struct EeEventFlagWait
{
    int id = 0;
    uint32_t bits = 0;
    uint32_t mode = 0;
    uint32_t resultAddress = 0;
};

struct EeVSyncWait
{
    uint64_t afterTick = 0;
    int fixedResult = -1;
};

struct EeExternalWait
{
    uint32_t type = 0;
    uint64_t token = 0;
};

using EeWaitPayload = std::variant<std::monostate,
                                   EeSemaphoreWait,
                                   EeEventFlagWait,
                                   EeVSyncWait,
                                   EeExternalWait>;

struct EeWaitState
{
    EeWaitReason reason = EeWaitReason::None;
    EeWaitPayload payload{};
    std::function<void(R5900Context &)> completion;
};

enum class GuestInvocationKind : uint8_t
{
    Interrupt,
    Alarm,
    GsCallback,
    RpcCallback,
    SyscallOverride,
    ExitHandler,
    HleCall,
    SifCommand,
};

struct GuestInvocation
{
    GuestInvocationKind kind = GuestInvocationKind::Interrupt;
    uint64_t sequence = 0;
    uint64_t tag = 0;
    R5900Context context{};
    std::function<void(const R5900Context &, R5900Context &)> onComplete;
};

struct GuestThread
{
    int id = 0;
    R5900Context context{};
    uint32_t entry = 0;
    uint32_t stack = 0;
    uint32_t stackSize = 0;
    uint32_t gp = 0;
    uint32_t attr = 0;
    uint32_t option = 0;
    uint32_t arg = 0;
    int initialPriority = 0;
    int currentPriority = 0;
    EeThreadStatus status = EeThreadStatus::Dormant;
    int suspendCount = 0;
    uint32_t wakeupCount = 0;
    // Diag (Stage 3a): m_eeCycle recorded at the last enqueueReady() of this thread.
    uint64_t lastReadyCycle = 0;
    // Diag (2026-12-07 stall analysis): cycle/vblank when the thread entered its
    // current wait, and the total number of waits entered.
    uint64_t waitEnterCycle = 0;
    uint64_t waitEnterVblank = 0;
    uint32_t waitCount = 0;
    bool ownsStack = false;
    uint32_t tlsBase = 0;
    EeWaitState wait{};
    std::function<void(R5900Context &)> resumeCompletion;
    std::vector<GuestInvocation> invocations;

    [[nodiscard]] R5900Context &activeContext()
    {
        return invocations.empty() ? context : invocations.back().context;
    }

    [[nodiscard]] const R5900Context &activeContext() const
    {
        return invocations.empty() ? context : invocations.back().context;
    }
};

struct EeSemaphore
{
    int id = 0;
    int count = 0;
    int maxCount = 0;
    int initCount = 0;
    uint32_t attr = 0;
    uint32_t option = 0;
    std::deque<int> waiters;
    uint64_t lastSignalCycle = 0;
    uint64_t lastSignalVblank = 0;
    int32_t lastSignalerThreadId = -1;
    uint32_t signalCount = 0;
};

struct EeEventFlag
{
    int id = 0;
    uint32_t attr = 0;
    uint32_t option = 0;
    uint32_t initBits = 0;
    uint32_t bits = 0;
    std::deque<int> waiters;
};

struct EeAlarm
{
    int id = 0;
    uint16_t ticks = 0;
    uint32_t handler = 0;
    uint32_t argument = 0;
    uint32_t gp = 0;
    uint32_t sp = 0;
};

struct EeIrqHandler
{
    int id = 0;
    uint32_t cause = 0;
    uint32_t handler = 0;
    uint32_t argument = 0;
    uint32_t gp = 0;
    uint32_t sp = 0;
    bool enabled = true;
    int order = 0;
};

// Sema signal history event (file scope since 2026-12-07 so EeKernelSnapshot can carry it).
struct SemaSignalEvent
{
    uint64_t vblank = 0;
    uint64_t eeCycle = 0;
    int32_t threadId = 0;
    uint32_t semaId = 0;
};

struct EeThreadSnapshot
{
    int id = 0;
    uint32_t pc = 0;
    uint32_t ra = 0;
    uint32_t sp = 0;
    uint32_t contextGp = 0;
    uint32_t entry = 0;
    uint32_t stack = 0;
    uint32_t stackSize = 0;
    uint32_t gp = 0;
    int initialPriority = 0;
    int currentPriority = 0;
    EeThreadStatus status = EeThreadStatus::Dormant;
    EeWaitReason waitReason = EeWaitReason::None;
    int waitId = 0;
    int suspendCount = 0;
    uint32_t wakeupCount = 0;
    uint32_t invocationDepth = 0;
    uint64_t waitEnterCycle = 0;
    uint64_t waitEnterVblank = 0;
    uint32_t waitCount = 0;
    // Diag (2026-12-08 stall instrumentation (c)): ready-queue membership captured at
    // publish time, so the stall dump pairs status and queue membership from the same
    // live-state read (the r087 dump paired snapshot statuses with a separate live
    // readyQueueSummary() read, leaving the READY_ORPHAN verdict ambiguous).
    // readyQueuePriority stays out-of-range when the priority is invalid: such a thread
    // can never be selected by selectReady() (silent orphan).
    bool inReadyQueue = false;
    int readyQueuePriority = -1;
};

struct EeSemaphoreSnapshot
{
    int id = 0;
    int count = 0;
    int maxCount = 0;
    uint32_t waiters = 0;
    uint64_t lastSignalCycle = 0;
    uint64_t lastSignalVblank = 0;
    int32_t lastSignalerThreadId = -1;
    uint32_t signalCount = 0;
};

struct EeEventFlagSnapshot
{
    int id = 0;
    uint32_t bits = 0;
    uint32_t initBits = 0;
    uint32_t attr = 0;
    uint32_t waiters = 0;
};

struct EeKernelSnapshot
{
    uint64_t sequence = 0;
    uint64_t eeCycle = 0;
    uint64_t sliceEndCycle = 0;
    uint64_t nextEventCycle = 0;
    int runningThreadId = 0;
    std::vector<EeThreadSnapshot> threads;
    std::vector<EeSemaphoreSnapshot> semaphores;
    std::vector<EeEventFlagSnapshot> eventFlags;
    std::vector<SemaSignalEvent> semaSignalRing;
};

enum class EeEventType : uint8_t
{
    Stop,
    VBlankStart,
    VBlankEnd,
    Dmac,
    ExternalWake,
    Alarm,
};

struct EeEvent
{
    EeEventType type = EeEventType::ExternalWake;
    uint32_t id = 0;
    uint64_t value = 0;
};

struct EeThreadCreateParams
{
    uint32_t attr = 0;
    uint32_t entry = 0;
    uint32_t stack = 0;
    uint32_t stackSize = 0;
    uint32_t gp = 0;
    int priority = 0;
    uint32_t option = 0;
};

// I.76b diagnostics (observation only): one-shot event queue state for the stall
// dump. inspectEventQueue() try-locks m_eventMutex; held=true means the mutex was
// unavailable at snapshot time (possible deadlock with an external holder).
struct EeEventQueueInfo
{
    bool held = false;
    size_t eventsSize = 0;
    size_t deadlinesSize = 0;
    uint32_t cycleDueCount = 0;        // deadlines with deadlineCycle <= eeCycle
    int64_t minCycleDueHostAgeUs = 0;  // min hostDeadline of cycle-due minus now (us; negative=past)
    uint64_t nextDeadlineCycle = 0;
    uint64_t eeCycle = 0;
    bool checkpointPending = false;
    size_t pendingInvocationsSize = 0;
    bool stopRequested = false;
    bool deterministic = false;
};

// I.76c diagnostics (observation only): live guest dispatch state for the stall
// dump. pc/ra/sp are read cross-thread while the executor may be updating them;
// treat as point samples (benign for observation).
struct EeLiveGuestInfo
{
    int threadId = 0;
    bool executing = false;
    uint64_t dispatchSinceUs = 0;
    bool hasContext = false;
    uint32_t pc = 0;
    uint32_t ra = 0;
    uint32_t sp = 0;
};

class EeScheduler
{
public:
    static constexpr int kMainThreadId = 1;
    static constexpr int kFirstThreadId = 2;
    static constexpr int kLastThreadId = 255;
    static constexpr int kPriorityCount = 128;
    static constexpr uint64_t kEeClockHz = 294912000ull;
    static constexpr uint32_t kGeneratedCheckpointCycles = 32u;
    static constexpr uint32_t kGuestDispatchCycles = 8u;
    static constexpr uint64_t kDefaultTimeSliceCycles = 65536ull;
    // Guest checkpoints arrive every few dozen cycles; running the IOP that often spent more time
    // in its scheduler than in IRX code. One IOP time slice (256 IOP cycles) per batch keeps the
    // processors within a few microseconds of each other.
    static constexpr uint64_t kIopBatchEeCycles = 2048ull;

    explicit EeScheduler(PS2Runtime &runtime);
    ~EeScheduler();

    EeScheduler(const EeScheduler &) = delete;
    EeScheduler &operator=(const EeScheduler &) = delete;

    void reset(uint8_t *rdram, const R5900Context &mainContext);
    void run();
    void requestStop();
    void postEvent(EeEvent event);
    [[nodiscard]] bool checkpointDue(uint32_t cycles = kGeneratedCheckpointCycles) noexcept;
    // Advances EE time and runs the IOP up to it immediately.
    void accountCycles(uint32_t cycles) noexcept;
    [[nodiscard]] bool isExecutingGuest() const noexcept;

    // Kernel object API. All calls except postEvent/requestStop execute on the
    // EE executor and therefore need no host synchronization.
    void setupCurrentThread(uint32_t stack, uint32_t stackSize, uint32_t gp);
    int createThread(const EeThreadCreateParams &params);
    int deleteThread(int id, uint32_t &ownedStack);
    int startThread(int id, uint32_t arg, const R5900Context &caller, bool interruptSafe);
    [[noreturn]] void exitCurrent(bool deleteThread);
    int terminateThread(int id, uint32_t &ownedStack, bool interruptSafe);
    int suspendThread(int id, bool interruptSafe);
    int resumeThread(int id, bool interruptSafe);
    void sleepCurrent();
    int wakeupThread(int id, bool interruptSafe);
    int cancelWakeup(int id);
    int changePriority(int id, int priority, bool interruptSafe, int &oldPriority);
    int rotateReadyQueue(int priority, bool interruptSafe);
    int releaseWait(int id, bool interruptSafe);
    void transferIfRequested(bool interruptSafe);

    int createSemaphore(int initCount, int maxCount, uint32_t attr, uint32_t option);
    int deleteSemaphore(int id, bool interruptSafe);
    int signalSemaphore(int id, bool interruptSafe);
    int pollSemaphore(int id);
    void waitSemaphore(int id);

    int createEventFlag(uint32_t initialBits, uint32_t attr, uint32_t option);
    int deleteEventFlag(int id, bool interruptSafe);
    int setEventFlag(int id, uint32_t bits, bool interruptSafe);
    int clearEventFlag(int id, uint32_t mask);
    int pollEventFlag(int id, uint32_t bits, uint32_t mode, uint32_t &observedBits);
    void waitEventFlag(int id, uint32_t bits, uint32_t mode, uint32_t resultAddress);

    int setAlarm(uint16_t ticks, uint32_t handler, uint32_t argument, uint32_t gp, uint32_t sp);
    int cancelAlarm(int id);
    void queueInvocation(GuestInvocation invocation);
    [[noreturn]] void invokeCurrent(GuestInvocation invocation);
    [[noreturn]] void invokeCurrentSequence(std::vector<GuestInvocation> invocations);
    [[nodiscard]] bool hasInvocation(GuestInvocationKind kind, uint64_t tag) const;
    [[nodiscard]] uint32_t invocationStackTop();

    int addIrqHandler(bool dmac,
                      uint32_t cause,
                      uint32_t handler,
                      bool append,
                      uint32_t argument,
                      uint32_t gp,
                      uint32_t sp);
    int removeIrqHandler(bool dmac, uint32_t cause, int id);
    int setIrqHandlerEnabled(bool dmac, int id, bool enabled);
    int setIrqCauseEnabled(bool dmac, uint32_t cause, bool enabled);
    void dispatchIrq(bool dmac, uint32_t cause);
    void setVSyncFlag(uint32_t flagAddress, uint32_t tickAddress);
    [[nodiscard]] uint64_t currentVSyncTick() const noexcept;
    // I.76 diagnostics (observation only): last phase entered by the executor thread.
    // 0=not running, 1=run-loop top (before processPendingEvents), 2=processEvent entry,
    // 3=before pcsx2gs::vsync (VBlankStart), 4=dispatchIrq entry, 5=before waitForEvent
    // (idle path), 6=accountCycles (IOP flush), 7=before processDueDeadlines wait_until
    // (host pacing), 8=processDueDeadlines iteration top (before m_eventMutex lock).
    // Read by the wall-watchdog stall dump to locate executor blocks (frozen
    // seq/eeCycle/vblank => executor not cycling run()).
    [[nodiscard]] uint32_t executorPhase() const noexcept
    {
        return m_executorPhase.load(std::memory_order_relaxed);
    }
    // I.76b diagnostics (observation only): executor liveness + event queue inspection.
    [[nodiscard]] bool executorRunning() const noexcept { return m_running.load(std::memory_order_relaxed); }
    [[nodiscard]] uint64_t executorHeartbeat() const noexcept { return m_executorHeartbeat.load(std::memory_order_relaxed); }
    [[nodiscard]] uint64_t executorTidHash() const noexcept { return m_executorTidHash.load(std::memory_order_relaxed); }
    [[nodiscard]] uint64_t mainTidHash() const noexcept { return m_mainTidHash.load(std::memory_order_relaxed); }
    [[nodiscard]] uint64_t eventMutexOwnerHash() const noexcept { return m_eventMutexOwnerHash.load(std::memory_order_relaxed); }
    // Addendum-21 block-diag (observation only): guest pc of the current/last
    // top-level dispatch. Written by the run loop before each function() call
    // (PS2X_BLOCK_DIAG-gated); read by the wall-watchdog stall dump to identify
    // the crawl driver / frozen dispatch target.
    [[nodiscard]] uint32_t topDispatchPc() const noexcept
    {
        return m_topDispatchPc.load(std::memory_order_relaxed);
    }
    void noteMainThread();
    bool inspectEventQueue(EeEventQueueInfo &out);
    bool liveGuestInfo(EeLiveGuestInfo &out);
    uint32_t setGsVSyncCallback(uint32_t callback, uint32_t gp, uint32_t sp);

    [[noreturn]] void waitVSync(uint64_t afterTick, int fixedResult = -1, std::function<void(R5900Context &)> completion = {});
    void completeVSync(uint64_t tick);
    void completeExternalWait(uint32_t type, uint64_t token, int result);
    [[noreturn]] void waitExternal(EeWaitReason reason, uint32_t type, uint64_t token, std::function<void(R5900Context &)> completion = {});

    [[nodiscard]] GuestThread *thread(int id);
    [[nodiscard]] const GuestThread *thread(int id) const;
    [[nodiscard]] EeSemaphore *semaphore(int id);
    [[nodiscard]] const EeSemaphore *semaphore(int id) const;
    [[nodiscard]] EeEventFlag *eventFlag(int id);
    [[nodiscard]] const EeEventFlag *eventFlag(int id) const;
    [[nodiscard]] GuestThread *currentThread();
    [[nodiscard]] const GuestThread *currentThread() const;
    [[nodiscard]] int currentThreadId() const noexcept;
    [[nodiscard]] R5900Context *currentContext();
    [[nodiscard]] uint8_t *rdram() const noexcept;

    // Direct syscall tests use the same main-thread record without starting a
    // second executor. Production execution calls reset() before run().
    void bindMainContextForSyscall(R5900Context &ctx, uint8_t *rdram);

    [[nodiscard]] EeKernelSnapshot snapshot() const;
    void publishSnapshot();

    // P2-a determinism save/restore of the scheduler data state (no std::function
    // callbacks). Used by PS2Runtime::saveState/loadState and determinismReset.
    void saveState(EeSchedulerStateSnapshot &out) const;
    void loadState(const EeSchedulerStateSnapshot &in);

    // C1 build 2: recompute m_nextEeTimerDeadlineCycle from the current (possibly
    // stale) timer state plus deferred cycles (deadline = state cycle + distance).
    void recomputeEeTimerDeadline() noexcept;
    // C1 build 2 trace helper (stderr, capped, only when PS2X_EE_LAZY_TRACE).
    void eeTimerTracef(const char *format, ...) const noexcept;

    // P2-a determinism test support: stop the scheduler once vsyncTick reaches the target.
    // 0 (default) disables it, so normal runs (host-loop target-vblank stop) are unaffected.
    void setTargetVSyncTick(uint64_t tick) noexcept { m_targetVSyncTick = tick; }
    uint64_t targetVSyncTick() const noexcept { return m_targetVSyncTick; }
    // IOP gate (native-first step reduction, task 2026-12-19-native-first-audit-replan,
    // env PS2X_IOP_GATE default OFF): when frozen (set by the online loop at battle entry),
    // flushIopCycles skips IOP code execution (advanceIopEeCycles -> runEeCycles), gating
    // mechanical IOP reproduction to the scope the game actually uses during battle
    // (hypothesis: battle RPC is audio/host-handled; pad already host-injected). RPCs during
    // freeze get the existing handleIopRpc fallback. Bit-identical when OFF (default): the
    // freeze flag stays false, flushIopCycles takes the normal path. Determinism gate (rdram
    // checksum, fixed window 16496) verifies the hypothesis. Source-control: nested-repo patch,
    // reason/diff/determinism-impact/rollForward recorded in the task file.
    void setIopGateFreeze(bool freeze) noexcept { m_iopGateFreeze.store(freeze, std::memory_order_relaxed); }
    [[nodiscard]] bool iopGateFreeze() const noexcept { return m_iopGateFreeze.load(std::memory_order_relaxed); }
    // Step API support (ggpo-rollback-design §14.2): current vblank counter and
    // resume-after-target-stop. clearStopRequest is determinism (single-threaded)
    // use only: step() drives run() to target+1 repeatedly, and run() exits via
    // requestStop() when the target vblank is reached.
    uint64_t vsyncTick() const noexcept { return m_vsyncTick; }
    void clearStopRequest() noexcept { m_stopRequested.store(false, std::memory_order_release); }
    bool deterministicEnabled() const;

    // On-demand state hash (ram/ctx/sched) matching the [r011:state-hash] fields, for
    // D1/D4 in-process comparison without parsing logs.
    DeterminismFingerprint computeStateHashFingerprint() const;
    [[nodiscard]] std::string readyQueueSummary() const;
    // Stage 3(a) scheduler counters dump ([sched-counters] lines on stderr).
    void dumpSchedulerCounters() const noexcept;

private:
    struct ScheduledEvent
    {
        uint64_t deadlineCycle = 0;
        std::chrono::steady_clock::time_point hostDeadline{};
        EeEvent event{};
        uint64_t sequence = 0;
    };

    void assertExecutor() const;
    void advanceGuestCycles(uint32_t cycles) noexcept;
    void flushIopCycles() noexcept;
    [[nodiscard]] int allocateThreadId();
    GuestThread &acquireInvocationThread();
    void enqueueReady(GuestThread &thread, bool front = false);
    void removeReady(GuestThread &thread);
    [[nodiscard]] GuestThread *selectReady();
    void makeRunning(GuestThread &thread);
    void makeDormant(GuestThread &thread);
    void removeFromWaitObject(GuestThread &thread);
    [[noreturn]] void blockCurrent(EeWaitState wait);
    void makeReady(GuestThread &thread, int result, bool interruptSafe);
    void requestPreemptionIfHigher(const GuestThread &readyThread, bool interruptSafe);
    void applyPendingPreemption();
    void processPendingEvents();
    void processDueDeadlines();
    void processEvent(const EeEvent &event);
    void finishEventWaiters(EeEventFlag &flag, bool interruptSafe);
    [[nodiscard]] static bool eventCondition(uint32_t current, uint32_t requested, uint32_t mode);
    static int waitObjectId(const EeWaitState &wait);
    void writeGuestU32(uint32_t address, uint32_t value);
    void waitForEvent();
    void captureSemaDeadlockOnce();
    void scheduleEvent(uint64_t deadlineCycle, std::chrono::steady_clock::time_point hostDeadline, EeEvent event);
    void updateNextDeadline();
    [[nodiscard]] bool hasReadyAtOrAbovePriority(int priority) const;
    void logPriorityDiagIfNeeded(const GuestThread *running) const noexcept;
    void renewTimeSlice();
    void copyMainContextToRuntime();
    void publishDebugContext(const R5900Context &context);
    void publishIdleDebugContext();

    PS2Runtime &m_runtime;
    uint8_t *m_rdram = nullptr;
    std::array<std::deque<int>, kPriorityCount> m_readyQueues{};
    std::unordered_map<int, GuestThread> m_threads;
    std::unordered_map<int, EeSemaphore> m_semaphores;

    // Sema/deadlock investigation diag (2026-12-07): fixed-size SignalSema ring +
    // one-shot trigger capture. Observation only; gated by sema_deadlock_diag_enabled().
    // SemaSignalEvent is file-scope (carried by EeKernelSnapshot for r013 dumps).
    static constexpr uint32_t kSemaSignalRingCapacity = 64u;
    std::array<SemaSignalEvent, kSemaSignalRingCapacity> m_semaSignalRing{};
    uint32_t m_semaSignalRingNext = 0;
    uint32_t m_semaSignalRingCount = 0;
    bool m_semaDeadlockCaptured = false;
    // Persistence condition (user decision 2026-12-07, option (c)): the deadlock
    // condition (no runnable thread + every sema with waiters at count 0) must hold
    // for this many consecutive idle passes, with no thread run in between, before
    // the one-shot capture fires. Boot transient idle (vblank=2 single-shot) stays
    // far below the limit; a real deadlock persists >= 2400 idle passes (stall
    // detection window 20 samples x 120 ticks; target-terminated freezes reach
    // ~35600 vblank ticks), so the capture fires mid-freeze. The streak resets on
    // condition break and on any thread run (makeRunning / invocation dispatch).
    static constexpr uint32_t kSemaDeadlockIdleStreakLimit = 1024u;
    uint32_t m_semaDeadlockIdleStreak = 0;

    // Stage 3(a) scheduler counters (2026-12-07): plain uint64 counters touched on
    // the executor thread only; observation only. The Ready-orphan scan, its
    // one-shot capture, and the counter dump are gated by
    // sema_deadlock_diag_enabled(); the increments themselves are cheap integers.
    void captureReadyOrphanOnce(const GuestThread &item, int threadId);
    uint64_t m_cntEnqueueReady = 0;
    uint64_t m_cntEnqueueReadyFront = 0;
    uint64_t m_cntRemoveReady = 0;
    uint64_t m_cntSelectReadyHit = 0;
    uint64_t m_cntSelectReadyMiss = 0;
    uint64_t m_cntIdleNoReady = 0;
    // I.76 diagnostics (observation only): executor phase marker (see executorPhase()).
    std::atomic<uint32_t> m_executorPhase{0};
    // I.76b diagnostics (observation only).
    std::atomic<uint64_t> m_executorHeartbeat{0};
    std::atomic<uint64_t> m_executorTidHash{0};
    std::atomic<uint64_t> m_mainTidHash{0};
    // mutable: owner tag is recorded from const saveState() (same treatment as the
    // mutex it guards); observation only.
    mutable std::atomic<uint64_t> m_eventMutexOwnerHash{0};
    // I.76c diagnostics (observation only).
    std::atomic<uint64_t> m_guestDispatchSinceUs{0};
    // Addendum-21 block-diag (observation only): guest pc of the current/last
    // top-level dispatch (see topDispatchPc()).
    std::atomic<uint32_t> m_topDispatchPc{0};
    [[nodiscard]] uint64_t currentThreadOwnerHash() const;
    uint64_t m_cntMakeRunning = 0;
    uint64_t m_cntInvocationDispatch = 0;
    uint64_t m_cntMakeDormant = 0;
    uint64_t m_cntBlockCurrent = 0;
    uint64_t m_cntMakeReadyEnqueued = 0;
    uint64_t m_cntMakeReadySuspended = 0;
    uint64_t m_cntSignalSemaWakeup = 0;
    uint64_t m_cntReadyOrphanPasses = 0;
    // Diag (2026-12-08 stall instrumentation (c)): Ready threads with an out-of-range
    // priority are unschedulable but were skipped by the membership scan; count them
    // separately (silent orphans).
    uint64_t m_cntReadyOrphanInvalidPrio = 0;
    bool m_readyOrphanCaptured = false;
    std::unordered_map<int, EeEventFlag> m_eventFlags;
    std::unordered_map<int, EeAlarm> m_alarms;
    std::unordered_map<int, EeIrqHandler> m_intcHandlers;
    std::unordered_map<int, EeIrqHandler> m_dmacHandlers;
    int m_nextThreadId = kFirstThreadId;
    int m_nextInvocationThreadId = -1;
    int m_nextSemaphoreId = 1;
    int m_nextEventFlagId = 1;
    int m_nextAlarmId = 1;
    int m_nextIntcHandlerId = 1;
    int m_nextDmacHandlerId = 1;
    int m_intcHeadOrder = 0;
    int m_intcTailOrder = 1000;
    int m_dmacHeadOrder = 0;
    int m_dmacTailOrder = 1000;
    uint32_t m_enabledIntcMask = 0xFFFFFFFFu;
    uint32_t m_enabledDmacMask = 0xFFFFFFFFu;
    int m_currentThreadId = 0;
    bool m_rescheduleRequested = false;
    bool m_timeSliceExpired = false;
    bool m_insideInterrupt = false;
    uint32_t m_pendingEeTimerInterrupts = 0;
    uint64_t m_eeCycle = 0;
    uint64_t m_iopPendingEeCycles = 0;
    // C1 lazy-evaluation probe (PS2X_EE_TIMER_LAZY, default OFF): accumulated EE
    // timer cycles not yet fed to advanceEeTimers; flushed at processPendingEvents.
    uint64_t m_pendingEeTimerCycles = 0;
    bool m_eeTimerLazy = false;
    // C1 probe isolation scope (PS2X_EE_LAZY_SCOPE, only consulted when lazy):
    // 0=all (defer IPU/GIF+timers, default = original probe), 1=timers (defer only
    // the timer loop; IPU/GIF run per call), 2=ipugif (defer only IPU/GIF; the timer
    // loop runs per call). Used to attribute a determinism divergence to a component.
    int m_eeTimerLazyScope = 0;
    // C1 build 2 (parameterized flush mechanism, PS2X_EE_LAZY_FLUSH bitmask pushed
    // into PS2Memory at init; default 0 = original probe behaviour):
    uint32_t m_eeTimerLazyFlushMask = 0;
    uint64_t m_eeTimerLazyFlushEveryN = 0;   // forced flush every N deferrals (0=off)
    uint64_t m_eeTimerLazyStartCycles = 0;   // defer only from this m_eeCycle on (0=from start)
    bool m_eeTimerLazyTrace = false;         // PS2X_EE_LAZY_TRACE (rate-capped stderr trace)
    uint64_t m_eeTimerDeferCount = 0;        // deferral counter for every-N
    uint64_t m_nextEeTimerDeadlineCycle = 0; // DEADLINE bit: next timer IRQ cycle (0=none)
    uint64_t m_eeTimerVersionSeen = 0;       // last observed PS2Memory timer state version
    mutable uint64_t m_eeTimerTraceLines = 0; // trace line cap counter (const trace helper)
    uint64_t m_sliceEndCycle = kDefaultTimeSliceCycles;
    std::thread::id m_executorThread{};
    std::atomic<bool> m_running{false};
    std::atomic<bool> m_guestExecuting{false};
    std::atomic<bool> m_stopRequested{false};
    std::atomic<bool> m_checkpointPending{false};
    // IOP gate freeze flag (PS2X_IOP_GATE default OFF; set by online loop at battle entry).
    std::atomic<bool> m_iopGateFreeze{false};
    uint32_t m_debugPublishCountdown = 0u;

    mutable std::mutex m_eventMutex;
    std::condition_variable m_eventCv;
    std::deque<EeEvent> m_events;
    std::vector<ScheduledEvent> m_deadlines;
    std::deque<GuestInvocation> m_pendingInvocations;
    uint64_t m_eventSequence = 0;
    uint64_t m_invocationSequence = 0;
    uint64_t m_vsyncTick = 0;
    uint64_t m_targetVSyncTick = 0; // P2-a determinism test: stop at this vblank (0 = off).
    uint32_t m_vsyncFlagAddress = 0;
    uint32_t m_vsyncTickAddress = 0;
    uint32_t m_gsVSyncCallback = 0;
    uint32_t m_gsVSyncCallbackGp = 0;
    uint32_t m_gsVSyncCallbackSp = 0;
    std::unordered_map<uint64_t, uint32_t> m_invocationStackTops;
    std::atomic<uint64_t> m_nextDeadlineCycle{0};

    mutable std::mutex m_snapshotMutex;
    EeKernelSnapshot m_snapshot;
    uint64_t m_snapshotSequence = 0;
};
