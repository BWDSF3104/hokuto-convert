#pragma once

// IOP emulator state snapshot for save/restore (GGPO rollback + D3 determinism).
//
// These are self-contained POD mirrors of the ps2xIOP internal state. They must not
// reference any ps2x::iop::detail type, so the runtime can hold a snapshot by value in
// GameState without dragging in emulator internals. Every associative container is stored
// as a key-sorted vector so hashing and serialization are deterministic; restore rebuilds
// the container in the same order.
//
// Excluded on purpose (derived, diagnostic, or host resources):
//   - IopEmulator::activeCpu (working pointer, re-derived in runCpu), spu2Output, lastError.
//   - IopImportRegistry::m_decodedStubs (pure cache; invalidated via forgetDecodedStubs()).
//   - IopKernel::m_currentThread (derived; nullptr after restore, re-set on next dispatch).
//   - IopSpu2::m_iopRam (span aliasing IopMemory::m_ram; IopMemory restores m_ram in place).
//   - IopMemoryCard::m_file (host fstream; reopened via ensureOpen() when an image is present).
//   - IopMemory::m_hwWriterPc, IopSio2::m_callerPc (diagnostics).
//   - IopSubsystem routes (rebuilt via rebuildRoutes()), loadOutcomes/loggedLoadPaths/lastError.
//   - Core services (mcserv/dbcman/libsd) are stateless; only diagnostic counters live there.

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace ps2x::iop
{
    // ---- CPU / kernel ------------------------------------------------------------------

    struct IopCpuSnapshot
    {
        std::array<uint32_t, 32> gpr{};
        uint32_t hi = 0;
        uint32_t lo = 0;
        uint32_t pc = 0;
        std::array<uint32_t, 32> cop0{};
        uint32_t pendingLoadReg = 0;
        uint32_t pendingLoadValue = 0;
        bool pendingLoad = false;
        bool branchPending = false;
        uint32_t branchTarget = 0;
        bool stopped = false;
        bool yielded = false;
        bool exception = false;
    };

    struct IopThreadSnapshot
    {
        int32_t id = 0;
        uint8_t state = 0; // IopThreadState
        IopCpuSnapshot cpu;
        uint32_t entry = 0;
        uint32_t stackBase = 0;
        uint32_t stackSize = 0;
        uint32_t priority = 0x40;
        uint32_t initialPriority = 0x40;
        uint32_t option = 0;
        uint32_t attr = 0;
        uint64_t wakeCycle = 0;
        int32_t waitId = 0;
        uint32_t waitBits = 0;
        uint32_t waitMode = 0;
        uint32_t waitResultAddress = 0;
        int32_t wakeupCount = 0;
        bool sliceEnded = false;
        bool sliceEndedWithInterruptsOff = false;
    };

    struct IopSemaphoreSnapshot
    {
        int32_t id = 0;
        uint32_t attr = 0;
        uint32_t option = 0;
        int32_t current = 0;
        int32_t maximum = 1;
    };

    struct IopEventFlagSnapshot
    {
        int32_t id = 0;
        uint32_t bits = 0;
        uint32_t attr = 0;
        uint32_t option = 0;
    };

    struct IopKernelSnapshot
    {
        std::vector<IopThreadSnapshot> threads; // sorted by id
        bool maybeDeadThreads = false;
        std::vector<IopSemaphoreSnapshot> semaphores; // sorted by id
        std::vector<IopEventFlagSnapshot> eventFlags; // sorted by id
        uint32_t nextThreadId = 1;
        uint32_t nextSemaphoreId = 1;
        uint32_t nextEventFlagId = 1;
    };

    // ---- timers ------------------------------------------------------------------------

    struct IopTimerCallbackSnapshot
    {
        uint32_t function = 0;
        uint32_t common = 0;
        uint32_t gp = 0;
    };

    struct IopTimerSnapshot
    {
        uint32_t address = 0;
        uint8_t sources = 0;
        uint8_t width = 0;
        uint16_t maxPrescale = 0;
        uint8_t irq = 0;
        uint8_t users = 0;
        uint32_t source = 1;
        uint32_t prescale = 1;
        uint32_t setupMode = 0;
        uint32_t liveMode = 0;
        uint32_t counterBase = 0;
        uint32_t compare = 0;
        uint64_t counterBaseCycle = 0;
        uint64_t compareCycle = UINT64_MAX;
        uint64_t overflowCycle = UINT64_MAX;
        bool configured = false;
        bool running = false;
        IopTimerCallbackSnapshot compareCallback;
        IopTimerCallbackSnapshot overflowCallback;
    };

    struct IopTimrmanSnapshot
    {
        std::array<IopTimerSnapshot, 6> timers;
        uint32_t holdMode = 0;
        bool servicing = false;
    };

    // ---- interrupt manager ------------------------------------------------------------

    struct IopIntrHandlerSnapshot
    {
        uint32_t function = 0;
        uint32_t argument = 0;
        uint32_t gp = 0;
    };

    struct IopIntrmanSnapshot
    {
        std::vector<std::pair<int32_t, IopIntrHandlerSnapshot>> handlers; // sorted by irq
        std::vector<std::pair<int32_t, bool>> enabled;                    // sorted by irq
    };

    // ---- RPC bridge --------------------------------------------------------------------

    struct IopRpcServerSnapshot
    {
        uint32_t sid = 0;
        uint32_t serverData = 0;
        uint32_t function = 0;
        uint32_t gp = 0;
        uint32_t buffer = 0;
        uint32_t callback = 0;
        uint32_t callbackBuffer = 0;
        uint32_t queue = 0;
        int32_t priority = -1;
    };

    struct IopRpcSnapshot
    {
        std::vector<IopRpcServerSnapshot> servers; // sorted by sid
        uint32_t nextDmaId = 1;
        bool sifInitialized = false;
    };

    // ---- memory ------------------------------------------------------------------------

    struct IopAllocationSnapshot
    {
        uint32_t address = 0;
        uint32_t size = 0;
    };

    struct IopDmaStartSnapshot
    {
        int32_t irq = 0;
        uint64_t delayCycles = 0;
    };

    struct IopMemoryCardSnapshot
    {
        std::string path;
        std::string attachedPath;
        bool openFailed = false;
        std::vector<uint8_t> image; // empty when the card was never opened (lazy)
        size_t transferAddress = 0;
        uint8_t terminator = 0x55;
    };

    struct IopDualShock2Snapshot
    {
        bool analog = false;
        bool config = false;
        bool pressure = false;
        std::array<uint8_t, 6> vibrationMap{0x00, 0x01, 0xFF, 0xFF, 0xFF, 0xFF};
    };

    struct IopSio2Snapshot
    {
        std::array<uint32_t, 16> send3{};
        std::array<uint32_t, 4> send1{};
        std::array<uint32_t, 4> send2{};
        uint32_t ctrl = 0x3BC;
        uint32_t recv1 = 0x1D100;
        uint32_t recv2 = 0xF;
        uint32_t recv3 = 0;
        uint32_t unknown278 = 0;
        uint32_t unknown27c = 0;
        uint32_t istat = 0;
        bool interruptPending = false;
        std::vector<uint8_t> fifoIn;
        std::vector<uint8_t> fifoOut;
        size_t queuePosition = 0;
        size_t commandLength = 0;
        size_t dmaBlockSize = 0;
        uint32_t port = 0;
        bool queueRead = false;
        bool queueComplete = false;
        std::array<IopMemoryCardSnapshot, 2> cards;
        IopDualShock2Snapshot pad;
    };

    struct IopAdpcmHistorySnapshot
    {
        int32_t prev1 = 0;
        int32_t prev2 = 0;
    };

    struct IopSpu2VoiceSnapshot
    {
        uint16_t volumeLeftReg = 0;
        uint16_t volumeRightReg = 0;
        int32_t volumeLeft = 0;
        int32_t volumeRight = 0;
        uint16_t pitch = 0;
        uint16_t adsr1 = 0;
        uint16_t adsr2 = 0;
        int32_t envelope = 0;
        uint32_t envelopeCounter = 0;
        uint8_t phase = 0; // IopSpu2::Phase
        uint32_t startAddress = 0;
        uint32_t loopAddress = 0;
        uint32_t nextAddress = 0;
        uint32_t blockAddress = 0;
        bool customLoop = false;
        bool fresh = true;
        uint8_t blockFlags = 0;
        uint32_t pitchCounter = 0;
        uint32_t sampleIndex = 28;
        std::array<int16_t, 28> samples{};
        IopAdpcmHistorySnapshot history;
        int32_t previous = 0;
        int32_t current = 0;
    };

    struct IopSpu2AutoDmaSnapshot
    {
        bool active = false;
        uint32_t address = 0;
        uint32_t remaining = 0;
    };

    struct IopSpu2CoreSnapshot
    {
        std::array<IopSpu2VoiceSnapshot, 24> voices;
        std::array<uint16_t, 0x200> regs{};
        uint32_t irqAddress = 0;
        uint32_t transferAddress = 0;
        uint32_t endFlags = 0;
        uint16_t attr = 0;
        uint16_t admas = 0;
        uint16_t statx = 0;
        IopSpu2AutoDmaSnapshot adma;
        std::array<int16_t, 256> inputLeft{};
        std::array<int16_t, 256> inputRight{};
        uint32_t admaHalf = 0;
    };

    struct IopSpu2Snapshot
    {
        std::array<IopSpu2CoreSnapshot, 2> cores;
        std::array<uint16_t, 0x50> globals{};
        uint16_t irqInfo = 0;
        uint32_t admaFrame = 0;
        uint32_t events = 0;
        std::vector<uint16_t> ram; // 2 MB sound RAM (kRamWords 16-bit words)
    };

    struct IopMemorySnapshot
    {
        std::vector<uint8_t> ram;   // 2 MB physical IOP RAM (the real IOP RAM)
        // PS2X_IOP_RAM_PAGE_DIFF (in-memory only, never serialized to file dumps):
        // when non-empty, only the listed 4 KB pages are stored here (in order)
        // and `ram` is left empty; restore applies just those pages in place and
        // leaves the rest of live RAM untouched. Empty + empty ram = no dirty
        // pages at capture time (live RAM inherited, as with owned skip).
        std::vector<uint32_t> ramDirtyPages;
        std::vector<uint8_t> ramDeltaData; // 4096 bytes per entry of ramDirtyPages
        std::vector<uint8_t> owned; // 2 MB ownership bitmap (empty when a delta capture skipped it)
        // PS2X_REMAINDER_DELTA: owned bitmap changed since the last consuming
        // capture. Saved/restored state so rollback re-sim reproduces the same
        // skip decisions instead of reading a stale post-rollback flag.
        bool ownedDirty = false;
        std::vector<uint8_t> scratch; // 0x400 scratch window
        std::vector<std::pair<uint32_t, uint32_t>> hardware; // sorted by address
        std::vector<IopAllocationSnapshot> allocations;      // sorted by address (IOP heap)
        uint32_t interruptStatus = 0;
        uint32_t interruptMask = 0;
        uint32_t interruptControl = 1;
        std::vector<IopDmaStartSnapshot> dmaStarts;
        IopSio2Snapshot sio2;
        IopSpu2Snapshot spu2;
    };

    // ---- modules / imports / io ---------------------------------------------------------

    struct IopModuleSnapshot
    {
        int32_t id = 0;
        std::string path;
        std::string name;
        uint32_t base = 0;
        uint32_t size = 0;
        uint32_t entry = 0;
        uint32_t gp = 0;
        bool resident = false;
        bool reserved = false;
    };

    struct IopExportLibrarySnapshot
    {
        uint32_t tableAddress = 0;
        uint16_t version = 0;
        std::string name;
        std::vector<uint32_t> functions;
    };

    struct IopImportsSnapshot
    {
        std::vector<std::pair<uint32_t, IopExportLibrarySnapshot>> libraries; // sorted by tableAddress
    };

    struct IopDeviceSnapshot
    {
        uint32_t address = 0;
        uint32_t gp = 0;
        std::string name;
    };

    struct IopIomanSnapshot
    {
        std::vector<IopDeviceSnapshot> devices;
    };

    // ---- CDVD --------------------------------------------------------------------------

    struct IopCdvdCallbackSnapshot
    {
        uint32_t address = 0;
        uint32_t gp = 0;
    };

    struct IopCdvdCompletionSnapshot
    {
        uint32_t address = 0;
        uint32_t gp = 0;
        uint32_t reason = 0;
    };

    struct IopIsoNodeSnapshot
    {
        std::string hostPath;
        std::string identifier;
        size_t parent = 0;
        bool directory = false;
        uint32_t lsn = 0;
        uint32_t size = 0;
        uint32_t sectors = 0;
        uint64_t handle = 0; // host handle table persists across save/restore within a run
        std::vector<size_t> children;
    };

    struct IopCdvdSnapshot
    {
        IopCdvdCallbackSnapshot callback;
        bool hasCompletion = false;
        IopCdvdCompletionSnapshot completion;
        bool initialized = false;
        uint32_t mediaMode = 0;
        uint32_t currentLsn = 0;
        uint32_t lastError = 0;
        uint32_t streamFlag = 0;
        uint32_t lastReadTimeout = 0;
        int32_t interruptEventFlagId = 0;
        uint64_t imageHandle = 0;
        bool virtualIsoBuilt = false;
        bool virtualIsoValid = false;
        uint32_t volumeSectors = 0;
        // PS2X_IOP_CDVD_DELTA: staticPresent=false => nodes/metadataSectors
        // unchanged since last capture; restore inherits the live tables.
        bool staticPresent = true;
        std::vector<IopIsoNodeSnapshot> nodes;
        std::vector<std::pair<uint32_t, std::array<uint8_t, 2048>>> metadataSectors; // sorted by lsn
    };

    // ---- module manager -----------------------------------------------------------------

    struct IopModuleManagerRecordSnapshot
    {
        std::string key;
        uint32_t references = 0;
        bool physical = false;
    };

    struct IopModuleManagerSnapshot
    {
        std::vector<std::pair<int32_t, IopModuleManagerRecordSnapshot>> records; // sorted by id
        std::vector<std::pair<std::string, int32_t>> hleIdsByKey;                // sorted by key
        std::vector<std::pair<std::string, uint32_t>> loadedKeyReferences;       // sorted by key
        int32_t nextHleId = 0x40000000;
    };

    // ---- emulator aggregate --------------------------------------------------------------

    struct IopGuestCallbackSnapshot
    {
        uint32_t function = 0;
        uint32_t gp = 0;
        // ScheduledGuestCallback carries an argument; the GuestCallback handlers
        // (secrMc / checkKelfPath) have only {function, gp} and leave this 0.
        uint32_t argument = 0;
    };

    struct IopEmulatorSnapshot
    {
        IopMemorySnapshot memory;
        IopKernelSnapshot kernel;
        IopCdvdSnapshot cdvd;
        IopRpcSnapshot rpc;
        IopIntrmanSnapshot intrman;
        IopTimrmanSnapshot timrman;
        IopIomanSnapshot ioman;
        IopImportsSnapshot imports;
        std::vector<std::pair<int32_t, IopModuleSnapshot>> modules;           // sorted by id
        std::vector<std::pair<int32_t, uint64_t>> pendingDmaInterrupts;       // sorted by irq
        uint64_t earliestDmaInterrupt = UINT64_MAX;
        // Preserves multimap iteration order; equal-cycle entries keep their relative order
        // (std::multimap::insert appends within an equivalent key's range in insertion order).
        std::vector<std::pair<uint64_t, IopGuestCallbackSnapshot>> pendingGuestCallbacks;
        uint32_t nextModuleId = 1;
        uint64_t totalCycles = 0;
        uint64_t spu2Cycle = 0;
        uint64_t totalInstructions = 0;
        uint64_t eeCycleCarry = 0;
        bool servicingDmaInterrupts = false;
        bool servicingGuestCallbacks = false;
        uint32_t callDepth = 0;
        IopGuestCallbackSnapshot secrMcCommandHandler;
        IopGuestCallbackSnapshot secrMcDevIdHandler;
        IopGuestCallbackSnapshot checkKelfPathCallback;
    };

    struct IopStateSnapshot
    {
        IopEmulatorSnapshot emulator;
        IopModuleManagerSnapshot moduleManager;
    };
}