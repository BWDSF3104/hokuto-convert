// ps2_rdram_write_trace.cpp — KI-42 rdram write capture (VEH + page protection).
// See include/runtime/ps2_rdram_write_trace.h for the contract and env gate.
//
// Windows-only diagnostic TU: includes windows.h (VirtualProtect / VEH), so it must
// stay out of the unity build (min/max macro conflicts — same reason as
// src/runner/ggpo_wsa.cpp). Comments in English per the global rule.
#include "runtime/ps2_rdram_write_trace.h"

#ifndef _WIN32
// Non-Windows platforms: no-op stubs (page protection / VEH are Win32 concepts;
// the KI-42 diagnostic is Windows-only). Keeps ps2_runtime linkable everywhere.
void ps2RdramWriteTraceStart(const uint8_t *, uint64_t)
{
}
void ps2RdramWriteTraceStop()
{
}
void ps2RdramWriteTraceDump()
{
}
void ps2RdramWriteTraceResetWindow()
{
}
void ps2RdramWriteTraceSetWindowActive(bool)
{
}
#else

#include <windows.h>

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>

// Dirty-bitmap mirror (runtime/ps2_memory.h g_ps2RdramDirtyBitmap/g_ps2RdramDirtyTracking):
// read-only query of the page-mark state at trap time so the dump can flag writes that
// landed while the page was NOT marked (the delta-completeness gap discriminator: a page
// written-but-unmarked never reaches saveStateDelta). Declared locally (not via the
// header) because ps2_memory.h pulls GS/IPU headers that conflict with windows.h macros
// in this non-unity TU. Types must match ps2_memory.h exactly.
extern uint8_t *g_ps2RdramDirtyBitmap;
extern bool g_ps2RdramDirtyTracking;

namespace
{
    struct TraceEntry
    {
        uint64_t count = 0;
        uint64_t firstSeq = 0;
        uint64_t lastSeq = 0;
        uint8_t bytes[16] = {};
        bool hasBytes = false;
        // Caller candidates: exe offsets of return-address-like words found on the
        // stack at the first trap. The faulting RIP is in an external module (CRT
        // memcpy/memset doing the bulk write); the caller that invoked it is in the
        // exe/guest code, which is what KI-42 needs to locate the unmarked write.
        uint32_t callerCount = 0;
        uint64_t callers[4] = {};
        // Mark-state discriminator: dirty-bitmap state at trap time. firstTrapMarked =
        // state at the first trap of this (page,rip); unmarkedTraps = traps where the
        // page was NOT marked when the trap fired. unmarked>0 flags candidate writers
        // that bypassed marking (note: host paths that mark AFTER the write also count
        // here — audit the caller to tell them apart).
        bool firstTrapMarked = false;
        uint64_t unmarkedTraps = 0;
    };

    bool g_active = false;
    // KI-42 phase correlation: aggregation window gate. The DELTA test brackets the
    // segment window (base->check vblank); protection/replay stay active regardless.
    bool g_captureWindow = true;
    const uint8_t *g_rdramBase = nullptr;
    uint64_t g_rangeStart = 0;        // guest rdram offsets (exact aggregation range)
    uint64_t g_rangeEnd = 0;
    uintptr_t g_protectBase = 0;      // page-aligned host superset actually protected
    size_t g_protectSize = 0;
    uintptr_t g_moduleBase = 0;
    uintptr_t g_exeSize = 0;         // exe SizeOfImage (upper bound for caller-range filter)
    void *g_vehHandle = nullptr;
    CRITICAL_SECTION g_lock;
    bool g_lockInit = false;
    // key: (guestPageOffset << 32) | ripModuleOffset32
    std::map<uint64_t, TraceEntry> g_entries;
    uint64_t g_seq = 0;
    uint64_t g_totalTraps = 0;
    uintptr_t g_pendingRestorePage = 0; // page awaiting RO restore after the TF replay
    // Diagnostics for the single-step replay path (first capture run 2026-12-10
    // crashed with an unhandled STATUS_SINGLE_STEP): how #DBs were consumed.
    std::atomic<unsigned long long> g_dbPendingCount{0};  // #DB consumed with a pending restore
    std::atomic<unsigned long long> g_dbFallbackCount{0}; // #DB with TF but no pending (fallback consume)

    void dumpLocked()
    {
        std::fprintf(stderr,
                     "[rdram-trace] dump total_traps=%llu distinct=%llu range=0x%llx-0x%llx moduleBase=0x%llx\n",
                     static_cast<unsigned long long>(g_totalTraps),
                     static_cast<unsigned long long>(g_entries.size()),
                     static_cast<unsigned long long>(g_rangeStart),
                     static_cast<unsigned long long>(g_rangeEnd),
                     static_cast<unsigned long long>(g_moduleBase));
        std::fprintf(stderr,
                     "[rdram-trace] db_pending=%llu db_fallback=%llu\n",
                     static_cast<unsigned long long>(g_dbPendingCount.load(std::memory_order_relaxed)),
                     static_cast<unsigned long long>(g_dbFallbackCount.load(std::memory_order_relaxed)));
        for (const auto &pair : g_entries)
        {
            const TraceEntry &e = pair.second;
            std::fprintf(stderr,
                         "[rdram-trace] page=0x%llx rip=0x%llx count=%llu first=%llu last=%llu callers=",
                         static_cast<unsigned long long>(pair.first >> 32),
                         static_cast<unsigned long long>(pair.first & 0xFFFFFFFFu),
                         static_cast<unsigned long long>(e.count),
                         static_cast<unsigned long long>(e.firstSeq),
                         static_cast<unsigned long long>(e.lastSeq));
            for (uint32_t i = 0; i < e.callerCount; ++i)
            {
                std::fprintf(stderr, i == 0 ? "%llx" : ",%llx", static_cast<unsigned long long>(e.callers[i]));
            }
            std::fprintf(stderr, " markedFirst=%u unmarked=%llu bytes=",
                         e.firstTrapMarked ? 1u : 0u,
                         static_cast<unsigned long long>(e.unmarkedTraps));
            for (int i = 0; i < 16; ++i)
            {
                std::fprintf(stderr, "%02x", e.bytes[i]);
            }
            std::fprintf(stderr, "\n");
        }
        std::fflush(stderr);
    }

    // Scan the stack for exe-range words (return-address-like) at trap time. The
    // faulting RIP is in an external module (CRT memcpy/memset); the caller that
    // reached it is in the exe/guest code. noinline keeps this out of
    // vectoredHandler (which has map operations that may unwind); __try guards the
    // stack read. Words are stored as exe offsets (w - moduleBase) = RVA for MAP lookup.
    __declspec(noinline) void scanStackCallers(uintptr_t rsp, uint64_t *outCalls, uint32_t &outCount)
    {
        outCount = 0;
        if (rsp == 0 || g_exeSize == 0)
        {
            return;
        }
        const uintptr_t exeLo = g_moduleBase;
        const uintptr_t exeHi = g_moduleBase + g_exeSize;
        __try
        {
            const uintptr_t *const p = reinterpret_cast<const uintptr_t *>(rsp);
            for (int i = 0; i < 64 && outCount < 4; ++i)
            {
                const uintptr_t w = p[i];
                if (w >= exeLo && w < exeHi)
                {
                    outCalls[outCount++] = static_cast<uint64_t>(w - g_moduleBase);
                }
            }
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            // Stack read faulted; keep whatever was collected.
        }
    }

    LONG CALLBACK vectoredHandler(PEXCEPTION_POINTERS ep)
    {
        if (!g_active || ep == nullptr || ep->ExceptionRecord == nullptr || ep->ContextRecord == nullptr)
        {
            return EXCEPTION_CONTINUE_SEARCH;
        }
        EXCEPTION_RECORD *const rec = ep->ExceptionRecord;

        if (rec->ExceptionCode == EXCEPTION_SINGLE_STEP)
        {
            // TF trap after the replayed store completed: restore read-only and
            // consume the trap. Robustness (first capture run 2026-12-10
            // ki42_trace_run_1 crashed with an unhandled STATUS_SINGLE_STEP right
            // after the first traced write): when a replay is pending, ALWAYS
            // consume the #DB even if the TF bit is not visible in the delivered
            // context; a TF-set #DB with no pending replay is also consumed (clear
            // TF). Worst case a page stays writable (missed captures on it), which
            // beats crashing the run. Only a #DB with neither TF nor a pending
            // replay (a foreign hardware breakpoint) is passed on.
            if (g_pendingRestorePage != 0)
            {
                DWORD oldProtect = 0;
                VirtualProtect(reinterpret_cast<void *>(g_pendingRestorePage), 4096, PAGE_READONLY, &oldProtect);
                g_pendingRestorePage = 0;
                g_dbPendingCount.fetch_add(1, std::memory_order_relaxed);
                if ((ep->ContextRecord->EFlags & 0x100) != 0)
                {
                    ep->ContextRecord->EFlags &= ~static_cast<DWORD_PTR>(0x100);
                }
                return EXCEPTION_CONTINUE_EXECUTION;
            }
            if ((ep->ContextRecord->EFlags & 0x100) != 0)
            {
                g_dbFallbackCount.fetch_add(1, std::memory_order_relaxed);
                ep->ContextRecord->EFlags &= ~static_cast<DWORD_PTR>(0x100);
                return EXCEPTION_CONTINUE_EXECUTION;
            }
            return EXCEPTION_CONTINUE_SEARCH;
        }

        if (rec->ExceptionCode != EXCEPTION_ACCESS_VIOLATION || rec->NumberParameters < 2 ||
            rec->ExceptionInformation[0] != 1) // 1 = write access violation
        {
            return EXCEPTION_CONTINUE_SEARCH;
        }

        const uintptr_t faultAddr = static_cast<uintptr_t>(rec->ExceptionInformation[1]);
        if (faultAddr < g_protectBase || faultAddr >= g_protectBase + g_protectSize)
        {
            return EXCEPTION_CONTINUE_SEARCH;
        }
        const uintptr_t pageBase = faultAddr & ~static_cast<uintptr_t>(0xFFF);
        const uint64_t guestOffset = static_cast<uint64_t>(
            faultAddr - reinterpret_cast<uintptr_t>(g_rdramBase));

        // Mark state at trap time (dirty bitmap; PS2_RAM_DIRTY_PAGE_SHIFT=12, bitmap is
        // 8192 entries for 32MB — guestOffset is within rdram by the protect range).
        // Guest fast-write paths mark BEFORE the store (marked=1 at trap); host paths
        // that never mark show 0 (the delta-gap discriminator).
        const bool markedNow = g_ps2RdramDirtyTracking && g_ps2RdramDirtyBitmap != nullptr &&
                               g_ps2RdramDirtyBitmap[guestOffset >> 12] != 0u;

        EnterCriticalSection(&g_lock);
        ++g_totalTraps;
        const uint64_t seq = g_seq++;
        if (g_captureWindow && guestOffset >= g_rangeStart && guestOffset < g_rangeEnd)
        {
            const uint64_t ripOffset = static_cast<uint64_t>(
                static_cast<uintptr_t>(ep->ContextRecord->Rip) - g_moduleBase);
            const uint64_t key = ((guestOffset >> 12) << 32) | (ripOffset & 0xFFFFFFFFu);
            TraceEntry &e = g_entries[key];
            if (e.count == 0)
            {
                e.firstSeq = seq;
                e.firstTrapMarked = markedNow;
                e.hasBytes = true;
                // Instruction snapshot for offline disassembly (RIP is exe code, committed).
                const uint8_t *const rip = reinterpret_cast<const uint8_t *>(ep->ContextRecord->Rip);
                std::memcpy(e.bytes, rip, 16);
                // Caller candidates from the stack: the RIP above is an external
                // module; the caller that reached it is in the exe/guest code.
                scanStackCallers(static_cast<uintptr_t>(ep->ContextRecord->Rsp), e.callers, e.callerCount);
            }
            if (!markedNow)
            {
                ++e.unmarkedTraps;
            }
            e.count++;
            e.lastSeq = seq;
        }
        LeaveCriticalSection(&g_lock);

        // Replay the store: page -> writable, single-step it, the TF trap above
        // restores read-only. If the flip fails, do not replay (the store would
        // just fault again); let the AV surface instead.
        DWORD oldProtect = 0;
        if (!VirtualProtect(reinterpret_cast<void *>(pageBase), 4096, PAGE_READWRITE, &oldProtect))
        {
            return EXCEPTION_CONTINUE_SEARCH;
        }
        g_pendingRestorePage = pageBase;
        ep->ContextRecord->EFlags |= static_cast<DWORD_PTR>(0x100);
        return EXCEPTION_CONTINUE_EXECUTION;
    }

    bool parseRange(const std::string &text, uint64_t &start, uint64_t &end)
    {
        const size_t dash = text.find('-');
        if (dash == std::string::npos || dash == 0 || dash + 1 >= text.size())
        {
            return false;
        }
        char *endStart = nullptr;
        char *endEnd = nullptr;
        const uint64_t s = std::strtoull(text.substr(0, dash).c_str(), &endStart, 16);
        const uint64_t e = std::strtoull(text.substr(dash + 1).c_str(), &endEnd, 16);
        if (e <= s)
        {
            return false;
        }
        start = s;
        end = e;
        return true;
    }
} // namespace

void ps2RdramWriteTraceStart(const uint8_t *rdramBase, uint64_t rdramSize)
{
    if (g_active || rdramBase == nullptr || rdramSize == 0)
    {
        return;
    }
    const char *gate = std::getenv("PS2X_RDRAM_WRITE_TRACE");
    if (gate == nullptr || std::strcmp(gate, "1") != 0)
    {
        return; // default OFF
    }

    uint64_t start = 0x8d2000u; // KI-42 boot-window gap extent
    uint64_t end = 0x91c000u;
    const char *rangeEnv = std::getenv("PS2X_RDRAM_WRITE_TRACE_RANGE");
    if (rangeEnv != nullptr && !parseRange(rangeEnv, start, end))
    {
        std::fprintf(stderr, "[rdram-trace] bad range env '%s', using default 0x8d2000-0x91c000\n", rangeEnv);
    }
    if (end > rdramSize)
    {
        end = rdramSize;
    }
    if (start >= end)
    {
        return;
    }

    g_rdramBase = rdramBase;
    g_rangeStart = start;
    g_rangeEnd = end;
    g_moduleBase = static_cast<uintptr_t>(reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr)));
    // Exe SizeOfImage for the caller-range filter (stack words within the exe are
    // return-address candidates; the faulting RIP itself is in an external module).
    {
        const auto *const dos = reinterpret_cast<const IMAGE_DOS_HEADER *>(g_moduleBase);
        if (dos->e_magic == IMAGE_DOS_SIGNATURE)
        {
            const auto *const nt = reinterpret_cast<const IMAGE_NT_HEADERS *>(g_moduleBase + dos->e_lfanew);
            if (nt->Signature == IMAGE_NT_SIGNATURE)
            {
                g_exeSize = nt->OptionalHeader.SizeOfImage;
            }
        }
    }

    const uintptr_t hostStart = reinterpret_cast<uintptr_t>(rdramBase) + start;
    const uintptr_t hostEnd = reinterpret_cast<uintptr_t>(rdramBase) + end;
    g_protectBase = hostStart & ~static_cast<uintptr_t>(0xFFF);
    g_protectSize = ((hostEnd + 0xFFF) & ~static_cast<uintptr_t>(0xFFF)) - g_protectBase;

    InitializeCriticalSection(&g_lock);
    g_lockInit = true;
    // Activate before protecting: the handler must be live when the first write traps.
    g_active = true;
    g_vehHandle = AddVectoredExceptionHandler(1, vectoredHandler);
    if (g_vehHandle == nullptr)
    {
        g_active = false;
        DeleteCriticalSection(&g_lock);
        g_lockInit = false;
        g_rdramBase = nullptr;
        std::fprintf(stderr, "[rdram-trace] AddVectoredExceptionHandler failed, capture disabled\n");
        return;
    }

    DWORD oldProtect = 0;
    if (!VirtualProtect(reinterpret_cast<void *>(g_protectBase), g_protectSize, PAGE_READONLY, &oldProtect))
    {
        RemoveVectoredExceptionHandler(g_vehHandle);
        g_vehHandle = nullptr;
        g_active = false;
        DeleteCriticalSection(&g_lock);
        g_lockInit = false;
        g_rdramBase = nullptr;
        std::fprintf(stderr, "[rdram-trace] VirtualProtect(RO) failed err=%lu protect=0x%llx+0x%llx, capture disabled\n",
                     GetLastError(),
                     static_cast<unsigned long long>(g_protectBase),
                     static_cast<unsigned long long>(g_protectSize));
        return;
    }

    std::fprintf(stderr,
                 "[rdram-trace] enabled range=0x%llx-0x%llx protectHost=0x%llx+0x%llx pages=%llu moduleBase=0x%llx\n",
                 static_cast<unsigned long long>(start),
                 static_cast<unsigned long long>(end),
                 static_cast<unsigned long long>(g_protectBase),
                 static_cast<unsigned long long>(g_protectSize),
                 static_cast<unsigned long long>(g_protectSize >> 12),
                 static_cast<unsigned long long>(g_moduleBase));
    std::fflush(stderr);
}

void ps2RdramWriteTraceStop()
{
    if (!g_active && !g_lockInit)
    {
        return;
    }
    g_active = false;
    if (g_vehHandle != nullptr)
    {
        RemoveVectoredExceptionHandler(g_vehHandle);
        g_vehHandle = nullptr;
    }
    if (g_protectSize != 0)
    {
        // Restore writability before the rdram buffer is freed (delete[]/heap
        // metadata writes must not fault on the traced pages).
        DWORD oldProtect = 0;
        VirtualProtect(reinterpret_cast<void *>(g_protectBase), g_protectSize, PAGE_READWRITE, &oldProtect);
        g_protectSize = 0;
    }
    if (g_lockInit)
    {
        EnterCriticalSection(&g_lock);
        dumpLocked();
        LeaveCriticalSection(&g_lock);
        DeleteCriticalSection(&g_lock);
        g_lockInit = false;
    }
    g_entries.clear();
    g_totalTraps = 0;
    g_seq = 0;
    g_pendingRestorePage = 0;
    g_dbPendingCount.store(0, std::memory_order_relaxed);
    g_dbFallbackCount.store(0, std::memory_order_relaxed);
    g_rdramBase = nullptr;
    std::fprintf(stderr, "[rdram-trace] stopped\n");
    std::fflush(stderr);
}

void ps2RdramWriteTraceDump()
{
    if (!g_lockInit)
    {
        return;
    }
    EnterCriticalSection(&g_lock);
    dumpLocked();
    LeaveCriticalSection(&g_lock);
}

void ps2RdramWriteTraceResetWindow()
{
    // KI-42 phase correlation: clear the aggregate table + sequence so the DELTA test
    // can bracket the segment window (base vblank -> check vblank). Page protection and
    // replay stay active; only the recorded aggregates reset.
    if (!g_lockInit)
    {
        return;
    }
    EnterCriticalSection(&g_lock);
    g_entries.clear();
    g_seq = 0;
    g_totalTraps = 0;
    g_dbPendingCount.store(0, std::memory_order_relaxed);
    g_dbFallbackCount.store(0, std::memory_order_relaxed);
    LeaveCriticalSection(&g_lock);
}

void ps2RdramWriteTraceSetWindowActive(bool active)
{
    // Gate aggregation only (protection/replay remain active): the DELTA test enables
    // the window for the base->check segment and disables it afterward, so boot-era and
    // speed-loop writes do not pollute the windowed capture.
    g_captureWindow = active;
}

#endif // _WIN32
