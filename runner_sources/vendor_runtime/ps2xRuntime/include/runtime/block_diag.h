#pragma once
// PS2X_BLOCK_DIAG (default OFF; task 2026-12-09-ggpo-online-stage addendum-21):
// native block-point marker + aggregated counters for the battle-entry wall.
// Observation-only: relaxed atomics, no locks, no per-call logging below the
// duration threshold (slow-call log capped at 64 lines). The executor thread
// writes; the wall-watchdog observer thread reads on stall dumps. Disabled by
// default: every hook is a single static-bool check, so normal runs are
// unchanged. Guest-visible state, scheduling and cycle accounting are untouched.
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <iostream>

namespace ps2BlockDiag
{
    enum : uint8_t
    {
        kOpNone = 0,          // no hooked native op active (executor in guest code / between ops)
        kOpSceCdRead = 1,     // inside ps2_stubs::sceCdRead native call
        kOpReadHostRange = 2, // inside readHostRange host file I/O
        kOpSyscall = 3,       // inside PS2Runtime::handleSyscall
        kOpGuestBranch = 4    // inside dispatchGuestBranch target execution
    };

    inline bool enabled()
    {
        static const bool value = []
        {
            const char *v = std::getenv("PS2X_BLOCK_DIAG");
            return v != nullptr && v[0] != '\0' && v[0] != '0';
        }();
        return value;
    }

    inline uint64_t nowUs()
    {
        return static_cast<uint64_t>(
            std::chrono::duration_cast<std::chrono::microseconds>(
                std::chrono::steady_clock::now().time_since_epoch())
                .count());
    }

    inline uint64_t slowThresholdUs()
    {
        static const uint64_t value = []
        {
            const char *v = std::getenv("PS2X_BLOCK_DIAG_SLOW_MS");
            if (v == nullptr || v[0] == '\0')
            {
                return 50000ull;
            }
            const unsigned long parsed = std::strtoul(v, nullptr, 10);
            return parsed > 0ull ? parsed * 1000ull : 50000ull;
        }();
        return value;
    }

    struct Marker
    {
        std::atomic<uint8_t> op{kOpNone};
        std::atomic<uint64_t> entryUs{0};
        std::atomic<uint32_t> aux0{0};
        std::atomic<uint32_t> aux1{0};
        std::atomic<uint32_t> aux2{0};
        std::atomic<uint32_t> pc{0};
    };

    inline Marker &marker()
    {
        static Marker instance;
        return instance;
    }

    // RAII guard: publishes the innermost active native op; restores the
    // parent op on scope exit (nesting-safe: guest branch -> syscall/CD reads).
    class Guard
    {
    public:
        Guard(uint8_t opIn, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t pcIn)
            : active_(false)
        {
            if (!enabled())
            {
                return;
            }
            Marker &m = marker();
            prevOp_ = m.op.load(std::memory_order_relaxed);
            prevUs_ = m.entryUs.load(std::memory_order_relaxed);
            prevA0_ = m.aux0.load(std::memory_order_relaxed);
            prevA1_ = m.aux1.load(std::memory_order_relaxed);
            prevA2_ = m.aux2.load(std::memory_order_relaxed);
            prevPc_ = m.pc.load(std::memory_order_relaxed);
            m.op.store(opIn, std::memory_order_relaxed);
            m.entryUs.store(nowUs(), std::memory_order_relaxed);
            m.aux0.store(a0, std::memory_order_relaxed);
            m.aux1.store(a1, std::memory_order_relaxed);
            m.aux2.store(a2, std::memory_order_relaxed);
            m.pc.store(pcIn, std::memory_order_relaxed);
            active_ = true;
        }
        ~Guard()
        {
            if (!active_)
            {
                return;
            }
            Marker &m = marker();
            m.op.store(prevOp_, std::memory_order_relaxed);
            m.entryUs.store(prevUs_, std::memory_order_relaxed);
            m.aux0.store(prevA0_, std::memory_order_relaxed);
            m.aux1.store(prevA1_, std::memory_order_relaxed);
            m.aux2.store(prevA2_, std::memory_order_relaxed);
            m.pc.store(prevPc_, std::memory_order_relaxed);
        }
        Guard(const Guard &) = delete;
        Guard &operator=(const Guard &) = delete;

    private:
        bool active_;
        uint8_t prevOp_ = kOpNone;
        uint64_t prevUs_ = 0;
        uint32_t prevA0_ = 0;
        uint32_t prevA1_ = 0;
        uint32_t prevA2_ = 0;
        uint32_t prevPc_ = 0;
    };

    struct Agg
    {
        std::atomic<uint64_t> count{0};
        std::atomic<uint64_t> maxUs{0};
        std::atomic<uint64_t> totalUs{0};
    };

    // Sema family slots: 0x40..0x47 (8), iRefer/iPoll/iSignal (0xB8/0xBA/0xBD), other.
    inline std::array<Agg, 12> &syscallAgg()
    {
        static std::array<Agg, 12> instance;
        return instance;
    }

    inline uint32_t syscallSlot(uint32_t id)
    {
        if (id >= 0x40u && id <= 0x47u)
        {
            return id - 0x40u;
        }
        if (id == 0xB8u)
        {
            return 8u; // -0x48 iReferSemaStatus
        }
        if (id == 0xBAu)
        {
            return 9u; // -0x46 iPollSema
        }
        if (id == 0xBDu)
        {
            return 10u; // -0x43 iSignalSema
        }
        return 11u;
    }

    struct CdReadAgg
    {
        std::atomic<uint64_t> count{0};
        std::atomic<uint64_t> failCount{0};
        std::atomic<uint64_t> maxUs{0};
        std::atomic<uint64_t> totalUs{0};
        std::atomic<uint32_t> lastLbn{0};
        std::atomic<uint32_t> lastSectors{0};
        std::atomic<uint32_t> lastPc{0};
    };

    inline CdReadAgg &cdReadAgg()
    {
        static CdReadAgg instance;
        return instance;
    }

    struct ReadHostAgg
    {
        std::atomic<uint64_t> count{0};
        std::atomic<uint64_t> maxUs{0};
        std::atomic<uint64_t> totalUs{0};
        std::atomic<uint64_t> totalBytes{0};
        std::atomic<uint64_t> lastOffset{0};
        std::atomic<uint32_t> lastBytes{0};
    };

    inline ReadHostAgg &readHostAgg()
    {
        static ReadHostAgg instance;
        return instance;
    }

    // Last readHostRange path (observer-readable; the writer is the blocked
    // executor thread, so reads during a stall observe a settled buffer).
    inline std::atomic<uint32_t> &lastPathLen()
    {
        static std::atomic<uint32_t> len{0};
        return len;
    }

    inline char *lastPathBuf()
    {
        static char buf[260] = {};
        return buf;
    }

    // Guest-branch page counters for [0x29A000, 0x29E000): 64 pages of 0x100.
    // Covers the 0x29ab80 CD-read family and the 0x29be20-0x29c4xx crawl family.
    inline std::array<std::atomic<uint64_t>, 64> &branchPages()
    {
        static std::array<std::atomic<uint64_t>, 64> instance;
        return instance;
    }

    inline bool inBranchDiagRange(uint32_t pc)
    {
        return pc >= 0x29A000u && pc < 0x29E000u;
    }

    inline std::atomic<uint64_t> &branchTotal()
    {
        static std::atomic<uint64_t> total{0};
        return total;
    }

    inline std::atomic<uint64_t> &branchYield()
    {
        static std::atomic<uint64_t> yield{0};
        return yield;
    }

    inline std::atomic<uint32_t> &slowLogCount()
    {
        static std::atomic<uint32_t> count{0};
        return count;
    }

    inline void logSlow(const char *opName, uint64_t durUs, uint32_t a0, uint32_t a1, uint32_t a2)
    {
        if (slowLogCount().fetch_add(1, std::memory_order_relaxed) >= 64u)
        {
            return;
        }
        std::cerr << "[block-diag:slow] op=" << opName
                  << " dur_us=" << durUs
                  << " a0=0x" << std::hex << a0
                  << " a1=0x" << std::hex << a1
                  << " a2=0x" << std::hex << a2
                  << std::dec << std::endl;
    }

    // Addendum-21: two-part slow log (readHostRange open_us/read_us split).
    // p0/p1 labels are caller-defined; for readHostRange p0=open, p1=read.
    inline void logSlowParts(const char *opName, uint64_t part0Us, uint64_t part1Us, uint32_t a0, uint32_t a1)
    {
        if (slowLogCount().fetch_add(1, std::memory_order_relaxed) >= 64u)
        {
            return;
        }
        std::cerr << "[block-diag:slow] op=" << opName
                  << " dur_us=" << (part0Us + part1Us)
                  << " p0_us=" << part0Us
                  << " p1_us=" << part1Us
                  << " a0=0x" << std::hex << a0
                  << " a1=0x" << std::hex << a1
                  << std::dec << std::endl;
    }
}