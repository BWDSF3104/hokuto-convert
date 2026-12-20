#ifndef PS2_RUNTIME_H
#define PS2_RUNTIME_H

#include <cstring>
#include <cstdint>
#include <iostream>
#include <vector>
#include <string>
#include <string_view>
#include <functional>
#if defined(_MSC_VER)
#include <intrin.h>
#elif defined(USE_SSE2NEON)
#include "sse2neon.h"
#else
#include <immintrin.h> // For SSE/AVX instructions
#include <smmintrin.h> // For SSE4.1 instructions
#endif
#include <atomic>
#include <array>
#include <mutex>
#include <chrono>
#include <filesystem>
#include <memory>
#include <unordered_map>
#include <unordered_set>
#include <utility>

#include "ps2_log.h"
#include "runtime/ps2_address.h"
#include "runtime/gs/ps2_gif_arbiter.h"
#include "runtime/ps2_memory.h"
#include "runtime/gs/gs_frontend.h"
#include "runtime/ps2_vu1.h"
#include "runtime/ps2_audio.h"
#include "runtime/ps2_pad.h"
#include "runtime/ps2_rom_device.h"
#include "runtime/ps2_vfs.h"
#include "runtime/ps2_subsystem_state.h"
#include "ps2x/iop/iop_state.h"
#include "ps2x/iop/iop_types.h"

namespace ps2x::iop
{
    class IopSubsystem;
}

class PS2IopHostAdapter;
class PS2IopTransport;
class EeScheduler;
struct EeEvent;

enum PS2Exception
{
    EXCEPTION_TLB_REFILL = 0x02,          // TLB refill/load exception
    EXCEPTION_ADDRESS_ERROR_LOAD = 0x04,  // Address error on load
    EXCEPTION_ADDRESS_ERROR_STORE = 0x05, // Address error on store
    EXCEPTION_SYSCALL = 0x08,             // SYSCALL instruction
    EXCEPTION_BREAKPOINT = 0x09,          // BREAK instruction
    EXCEPTION_RESERVED_INSTRUCTION = 0x0A,
    EXCEPTION_INTEGER_OVERFLOW = 0x0C, // From MIPS spec
    EXCEPTION_TRAP = 0x0D,             // Trap instruction condition met
};

// PS2 CPU context (R5900)
struct alignas(16) R5900Context
{
    // General Purpose Registers (128-bit)
    __m128i r[32]; // Main registers

    // Control registers
    uint32_t pc;         // Program counter
    uint64_t insn_count; // Instruction counter
    uint64_t hi, lo;     // HI/LO registers for mult/div results
    uint64_t hi1, lo1;   // Secondary HI/LO registers for MULT1/DIV1
    uint32_t sa;         // Shift amount register

    // VU0 registers (when used in macro mode)
    __m128 vu0_vf[32];        // VU0 vector float registers
    uint16_t vi[16];          // VU0 vector integer registers
    float vu0_q;              // VU0 Q register (quotient)
    float vu0_p;              // VU0 P register (EFU result)
    float vu0_i;              // VU0 I register (integer value)
    __m128 vu0_r;             // VU0 R register
    __m128 vu0_acc;           // VU0 ACC accumulator register
    uint16_t vu0_status;      // VU0 status register
    uint32_t vu0_mac_flags;   // VU0 MAC flags
    uint32_t vu0_clip_flags;  // VU0 clipping flags
    uint32_t vu0_clip_flags2; // VU0 clipping flags
    uint32_t vu0_cmsar0;      // VU0 microprogram start address
    uint32_t vu0_cmsar1;      // VU0 microprogram start address
    uint32_t vu0_cmsar2;      // VU0 microprogram start address
    uint32_t vu0_cmsar3;      // VU0 microprogram start address
    uint32_t vu0_vpu_stat;
    uint32_t vu0_vpu_stat2; // extra VPU status (used by CR_VPU_STAT2)
    uint32_t vu0_vpu_stat3; // extra VPU status 3
    uint32_t vu0_vpu_stat4; // extra VPU status 4
    uint32_t vu0_tpc;       // TPC (VU0 PC)
    uint32_t vu0_tpc2;      // second TPC
    uint32_t vu0_fbrst;     // VIF/VU reset register
    uint32_t vu0_fbrst2;    // FBRST2
    uint32_t vu0_fbrst3;    // FBRST3
    uint32_t vu0_fbrst4;    // FBRST4
    uint32_t vu0_itop;
    uint32_t vu0_top;
    uint32_t vu0_info;
    uint32_t vu0_xitop; // VU0 XITOP - input ITOP for VIF/VU sync
    uint32_t vu0_pc;

    float vu0_cf[4]; // VU0 FMAC control floating-point registers

    // COP0 System control registers
    uint32_t cop0_index;
    uint32_t cop0_random;
    uint32_t cop0_entrylo0;
    uint32_t cop0_entrylo1;
    uint32_t cop0_context;
    uint32_t cop0_pagemask;
    uint32_t cop0_wired;
    uint32_t cop0_badvaddr;
    uint32_t cop0_count;
    uint32_t cop0_entryhi;
    uint32_t cop0_compare;
    uint32_t cop0_status;
    uint32_t cop0_cause;
    uint32_t cop0_epc;
    uint32_t cop0_prid;
    uint32_t cop0_config;
    uint32_t cop0_badpaddr;
    uint32_t cop0_debug;
    uint32_t cop0_perf;
    uint32_t cop0_taglo;
    uint32_t cop0_taghi;
    uint32_t cop0_errorepc;

    // LL/SC reservation state (not part of COP0 Status bits).
    uint32_t llbit;
    uint32_t lladdr;

    // Delay slot state tracking
    bool in_delay_slot;
    uint32_t branch_pc;

    // COP2 control registers (VU0 integer + control)
    uint32_t cop2_ccr[32];

    // FPU registers (COP1)
    float f[32];
    float f_acc;    // FPU accumulator
    uint32_t fcr31; // Control/status register

    R5900Context()
    {
        std::memset(this, 0, sizeof(*this));

        // Initialize VU0 registers
        vu0_q = 1.0f; // Q register usually initialized to 1.0

        // Reset COP0 registers
        cop0_random = 47; // Start at maximum value
        // Status as the EE kernel leaves it at handoff. IE (bit 0) and EIE
        // (bit 16) are separate enables and guest code reads both; libkernel's
        // StartThread refuses to run while IE is clear.
        cop0_status = 0x00010001; // EIE | IE
        cop0_prid = 0x00002e20; // CPU ID for R5900

        in_delay_slot = false;
        branch_pc = 0;
    }

    void dump() const
    {
        std::ios_base::fmtflags flags = std::cout.flags();
        std::cout << std::hex << std::setfill('0');
        std::cout << "--- R5900 Context Dump ---\n";
        std::cout << "PC: 0x" << std::setw(8) << pc << "\n";
        std::cout << "HI: 0x" << std::setw(8) << hi << " LO: 0x" << std::setw(8) << lo << "\n";
        std::cout << "HI1:0x" << std::setw(8) << hi1 << " LO1:0x" << std::setw(8) << lo1 << "\n";
        std::cout << "SA: 0x" << std::setw(8) << sa << "\n";
        for (int i = 0; i < 32; ++i)
        {
            std::cout << "R" << std::setw(2) << std::dec << i << ": 0x" << std::hex
                      << std::setw(8) << static_cast<uint32_t>(_mm_extract_epi32(r[i], 3))
                      << std::setw(8) << static_cast<uint32_t>(_mm_extract_epi32(r[i], 2)) << "_"
                      << std::setw(8) << static_cast<uint32_t>(_mm_extract_epi32(r[i], 1))
                      << std::setw(8) << static_cast<uint32_t>(_mm_extract_epi32(r[i], 0)) << "\n";
        }
        std::cout << "Status: 0x" << std::setw(8) << cop0_status
                  << " Cause: 0x" << std::setw(8) << cop0_cause
                  << " EPC: 0x" << std::setw(8) << cop0_epc << "\n";
        std::cout << "--- End Context Dump ---\n";
        std::cout.flags(flags); // Restore format flags
    }

    ~R5900Context() = default;
};

inline uint32_t getRegU32(const R5900Context *ctx, int reg)
{
    // Check if reg is valid (0-31)
    if (reg < 0 || reg > 31)
        return 0;
    if (reg == 0)
        return 0;
    return static_cast<uint32_t>(_mm_extract_epi32(ctx->r[reg], 0));
}

inline void setReturnU32(R5900Context *ctx, uint32_t value)
{
    // R5900 sign-extends 32-bit results into 64-bit GPR, even for unsigned values.
    ctx->r[2] = _mm_set_epi64x(0, static_cast<int64_t>(static_cast<int32_t>(value))); // $v0
}

inline void setReturnS32(R5900Context *ctx, int32_t value)
{
    // Signed 32-bit return should be sign-extended when observed as 64-bit.
    ctx->r[2] = _mm_set_epi64x(0, static_cast<int64_t>(value)); // $v0
}

inline void setReturnU64(R5900Context *ctx, uint64_t value)
{
    // Keep both conventions: full 64-bit value in $v0 and high 32-bit in $v1.
    ctx->r[2] = _mm_set_epi64x(0, static_cast<int64_t>(value));
    ctx->r[3] = _mm_set_epi64x(0, static_cast<int64_t>(static_cast<uint32_t>(value >> 32)));
}

inline constexpr uint32_t PS2_PATH_WATCH_ADDR = 0x01EFFFA0u;
inline constexpr uint32_t PS2_PATH_WATCH_BYTES = 0x200u;

inline uint32_t ps2PathWatchPhysAddr()
{
    return PS2_PATH_WATCH_ADDR & PS2_RAM_MASK;
}

inline uint8_t ps2PathWatchExtractByteFromWrite(uint32_t writeAddr, uint32_t watchAddr, uint64_t valueLo, uint64_t valueHi)
{
    const uint32_t byteIndex = watchAddr - writeAddr;
    if (byteIndex < 8u)
    {
        return static_cast<uint8_t>((valueLo >> (byteIndex * 8u)) & 0xFFu);
    }
    return static_cast<uint8_t>((valueHi >> ((byteIndex - 8u) * 8u)) & 0xFFu);
}

// Buffered y-watch (supplement 14o, KI-46 pattern): range hits append to a fixed memory
// buffer and are written out in bulk at the kill-safety valve (every kValve appends) and at
// process exit (buffer destructor). No per-hit cerr/endl/flush/synchronous I/O and no
// per-hit allocation. Overflow drops further hits and records the dropped count (loss is
// recorded, not silent). Namespace scope: MSVC rejects static data members of a
// locally-defined (function-scope) class (C2246 - 14o build failure, 2026-12-17).
struct TraceGprBuffer
{
    static constexpr size_t kCap = 262144u;   // ~11.5 MiB BSS
    static constexpr size_t kValve = 256u;    // kill-safety valve interval
    uint32_t addr[kCap];
    uint32_t size[kCap];
    const char *op[kCap];
    uint64_t value[kCap];
    uint32_t pc[kCap];
    uint32_t ra[kCap];
    uint32_t sp[kCap];
    uint64_t totalStored = 0u;
    uint32_t count = 0u;
    uint32_t dropped = 0u;
    bool overflow = false;
    bool summaryPrinted = false;
    void flush(bool final)
    {
        if (count == 0u && !(final && dropped > 0u && !summaryPrinted))
        {
            return;
        }
        for (size_t i = 0; i < count; ++i)
        {
            std::cerr << "[trace:gpr] addr=0x" << std::hex << addr[i]
                      << " size=" << std::dec << size[i]
                      << " op=" << op[i]
                      << " value=0x" << std::hex << value[i]
                      << " pc=0x" << std::hex << pc[i]
                      << " ra=0x" << std::hex << ra[i]
                      << " sp=0x" << std::hex << sp[i]
                      << std::dec << "\n";
        }
        count = 0u;
        if (final && !summaryPrinted)
        {
            summaryPrinted = true;
            std::cerr << "[trace:gpr:summary] cap=" << kCap
                      << " total_stored=" << std::dec << totalStored
                      << " dropped=" << dropped
                      << " overflow=" << (overflow ? 1 : 0)
                      << std::endl;
        }
        std::cerr << std::flush;
    }
    ~TraceGprBuffer()
    {
        flush(true);
    }
};

// Frame-gated aggregated y-watch (supplement 14r, user decision 2026-12-17 23:59
// JST): window-limited (PS2X_TRACE_GPR_WIN="start,end"), side-limited
// (PS2X_TRACE_GPR_SIDE=p1|p2), aggregated per (addr,pc,ra) into count/first/last/
// min/max in a FIXED array. The hook performs integer writes only - no string
// formatting, no dynamic allocation, no flush, no mutex - and output happens once
// at process exit (destructor). Overflow drops and records the dropped count.
// g_ps2TraceGprFrame is incremented once per successful PS2Runtime::step (observe
// only; no determinism impact). Default OFF: with none of these envs set the
// behavior is unchanged.
struct TraceGprAggSlot
{
    uint32_t addr;
    uint32_t pc;
    uint32_t ra;
    uint64_t count;
    uint64_t first;
    uint64_t last;
    uint64_t mn;
    uint64_t mx;
};
struct TraceGprAgg
{
    static constexpr uint32_t kSlots = 512u;
    TraceGprAggSlot slots[kSlots];
    uint32_t used = 0u;
    uint64_t dropped = 0u;
    bool printed = false;
    void record(uint32_t a, uint64_t v, uint32_t p, uint32_t r)
    {
        for (uint32_t i = 0; i < used; ++i)
        {
            TraceGprAggSlot &s = slots[i];
            if (s.addr == a && s.pc == p && s.ra == r)
            {
                ++s.count;
                s.last = v;
                if (v < s.mn) { s.mn = v; }
                if (v > s.mx) { s.mx = v; }
                return;
            }
        }
        if (used >= kSlots) { ++dropped; return; }
        TraceGprAggSlot &s = slots[used++];
        s.addr = a; s.pc = p; s.ra = r;
        s.count = 1u; s.first = v; s.last = v; s.mn = v; s.mx = v;
    }
    void print()
    {
        if (printed) { return; }
        printed = true;
        std::cerr << "[trace:gpr:agg] slots=" << std::dec << used
                  << " dropped=" << dropped << std::endl;
        for (uint32_t i = 0; i < used; ++i)
        {
            const TraceGprAggSlot &s = slots[i];
            std::cerr << "[trace:gpr:agg] addr=0x" << std::hex << s.addr
                      << " pc=0x" << s.pc << " ra=0x" << s.ra << std::dec
                      << " count=" << s.count
                      << " first=0x" << std::hex << s.first
                      << " last=0x" << s.last
                      << " min=0x" << s.mn << " max=0x" << s.mx
                      << std::dec << std::endl;
        }
    }
    ~TraceGprAgg() { print(); }
};
extern TraceGprAgg g_ps2TraceGprAgg;
extern uint64_t g_ps2TraceGprFrame;

inline void ps2TraceGuestWrite(uint8_t *rdram,
                               uint32_t guestAddr,
                               uint32_t size,
                               uint64_t valueLo,
                               uint64_t valueHi,
                                const char *op,
                                const R5900Context *ctx)
{
    // Actor-block guest store watch (semantic-state-extraction-probe supplemental 14f runtime
    // integrated measurement). Observation-only (the actual write is performed by the caller);
    // opt-in via PS2X_TRACE_GPR (default off -> emits no [trace:gpr] lines and changes no
    // behavior; cached-bool gate matches the existing watch pattern, zero cost when off). Logs
    // (addr, value bits, size, op, pc, ra, sp) for guest stores landing in the tight per-player
    // actor block ranges (P1 y/x @ 0x01E76A18-/A78-, P2 y/x @ 0x01E76EA8-/F08-; the inter-player
    // gap is skipped to keep the log focused). Purpose: resolve register-computed store offsets
    // at runtime (the 14c cause of static y-field undecidability) - which guest address receives
    // the jump dip value and from which guest pc/ra. Separate mechanism from the VEH-based
    // PS2X_RDRAM_WRITE_TRACE, so it does not contend with the jump-flag write-trace range.
    static const bool traceGprEnabled = std::getenv("PS2X_TRACE_GPR") != nullptr;
    if (traceGprEnabled)
    {
        static constexpr uint32_t kP1BlkLow = 0x01E76A00u, kP1BlkHigh = 0x01E76AC0u;
        static constexpr uint32_t kP2BlkLow = 0x01E76E80u, kP2BlkHigh = 0x01E76F50u;
        static TraceGprBuffer s_traceGprBuf;  // single instance (namespace-scope type; function-local static in inline fn); dtor flushes at exit
        const bool inP1 = guestAddr < kP1BlkHigh && kP1BlkLow < guestAddr + size;
        const bool inP2 = guestAddr < kP2BlkHigh && kP2BlkLow < guestAddr + size;
        if (inP1 || inP2)
        {
            if (s_traceGprBuf.count < TraceGprBuffer::kCap)
            {
                s_traceGprBuf.addr[s_traceGprBuf.count] = guestAddr;
                s_traceGprBuf.size[s_traceGprBuf.count] = size;
                s_traceGprBuf.op[s_traceGprBuf.count] = op;
                s_traceGprBuf.value[s_traceGprBuf.count] = valueLo;
                s_traceGprBuf.pc[s_traceGprBuf.count] = ctx ? ctx->pc : 0u;
                s_traceGprBuf.ra[s_traceGprBuf.count] = ctx ? static_cast<uint32_t>(_mm_extract_epi32(ctx->r[31], 0)) : 0u;
                s_traceGprBuf.sp[s_traceGprBuf.count] = ctx ? static_cast<uint32_t>(_mm_extract_epi32(ctx->r[29], 0)) : 0u;
                ++s_traceGprBuf.count;
                ++s_traceGprBuf.totalStored;
                if (s_traceGprBuf.count % TraceGprBuffer::kValve == 0u)
                {
                    s_traceGprBuf.flush(false);  // kill-safety valve: bulk write, not per-hit
                }
            }
            else
            {
                s_traceGprBuf.overflow = true;
                ++s_traceGprBuf.dropped;
            }
        }
    }
    // Frame-gated aggregated y-watch (supplement 14r): window + side limited,
    // integer-only aggregation, exit-only output. Independent of the detail mode
    // (PS2X_TRACE_GPR); use one or the other, not both.
    static const bool aggEnabled = std::getenv("PS2X_TRACE_GPR_AGG") != nullptr;
    if (aggEnabled)
    {
        static const char *const aggWinC = std::getenv("PS2X_TRACE_GPR_WIN");
        static const char *const aggSideC = std::getenv("PS2X_TRACE_GPR_SIDE");
        if (aggWinC != nullptr && aggSideC != nullptr)
        {
            static const uint64_t aggWinStart = std::strtoull(aggWinC, nullptr, 10);
            static const char *const aggComma = std::strchr(aggWinC, ',');
            static const uint64_t aggWinEnd = aggComma != nullptr ? std::strtoull(aggComma + 1, nullptr, 10) : aggWinStart;
            static constexpr uint32_t kAggP1Lo = 0x01E76A00u, kAggP1Hi = 0x01E76AC0u;
            static constexpr uint32_t kAggP2Lo = 0x01E76E80u, kAggP2Hi = 0x01E76F50u;
            const uint64_t aggFrame = g_ps2TraceGprFrame;
            if (aggFrame >= aggWinStart && aggFrame <= aggWinEnd)
            {
                const bool inP1 = guestAddr < kAggP1Hi && kAggP1Lo < guestAddr + size;
                const bool inP2 = guestAddr < kAggP2Hi && kAggP2Lo < guestAddr + size;
                const bool sideP1 = (aggSideC[0] == 'p' && aggSideC[1] == '1');
                if ((sideP1 && inP1) || (!sideP1 && inP2))
                {
                    const uint32_t aggPc = ctx != nullptr ? ctx->pc : 0u;
                    const uint32_t aggRa = ctx != nullptr ? static_cast<uint32_t>(_mm_extract_epi32(ctx->r[31], 0)) : 0u;
                    g_ps2TraceGprAgg.record(guestAddr, valueLo, aggPc, aggRa);
                }
            }
        }
    }
    // Stack-range write watch (saved-ra / low stack). Observation-only (the actual write
    // is performed by the caller); opt-in via PS2X_WATCH_STACK_DIAG (default off) so the
    // default main-side runner emits no [watch:write-stack-range] lines.
    // Base-struct diag (supplement 14s route 5, user autonomy directive 2026-12-18): at
    // P1/P2-block store time inside the window, log the entity-base pointer ($s0 = GPR 16
    // = sub_0013AB40 arg a1, live in a register through the store loop) + base floats.
    // Purpose: separate the pose-coupled bone field (A1C/EAC = base + int16 delta) from the
    // base field's own dynamics (world-y physics candidate). Env-gated (PS2X_TRACE_GPR_BASELOG),
    // window+side limited like the agg watch, once per frame, observation-only.
    static const bool baseLogEnabled = std::getenv("PS2X_TRACE_GPR_BASELOG") != nullptr;
    if (baseLogEnabled)
    {
        static const char *const blWinC = std::getenv("PS2X_TRACE_GPR_WIN");
        static const char *const blSideC = std::getenv("PS2X_TRACE_GPR_SIDE");
        if (blWinC != nullptr && blSideC != nullptr)
        {
            static const uint64_t blWinStart = std::strtoull(blWinC, nullptr, 10);
            static const char *const blComma = std::strchr(blWinC, ',');
            static const uint64_t blWinEnd = blComma != nullptr ? std::strtoull(blComma + 1, nullptr, 10) : blWinStart;
            static constexpr uint32_t kBlP1Lo = 0x01E76A00u, kBlP1Hi = 0x01E76AC0u;
            static constexpr uint32_t kBlP2Lo = 0x01E76E80u, kBlP2Hi = 0x01E76F50u;
            const uint64_t blFrame = g_ps2TraceGprFrame;
            if (blFrame >= blWinStart && blFrame <= blWinEnd)
            {
                const bool inP1 = guestAddr < kBlP1Hi && kBlP1Lo < guestAddr + size;
                const bool inP2 = guestAddr < kBlP2Hi && kBlP2Lo < guestAddr + size;
                const bool sideP1 = (blSideC[0] == 'p' && blSideC[1] == '1');
                if ((sideP1 && inP1) || (!sideP1 && inP2))
                {
                    static uint64_t blLastFrame = 0xFFFFFFFFFFFFFFFFull;
                    if (blFrame != blLastFrame)
                    {
                        blLastFrame = blFrame;
                        const uint32_t basePtr = ctx != nullptr
                            ? static_cast<uint32_t>(_mm_extract_epi32(ctx->r[16], 0))
                            : 0u;
                        std::cerr << "[trace:base] frame=" << blFrame
                                  << " base=0x" << std::hex << basePtr << std::dec << " vals=";
                        for (uint32_t o = 0; o <= 0x14; o += 4)
                        {
                            float fv = 0.0f;
                            if (basePtr != 0u && rdram != nullptr)
                            {
                                uint32_t bits = 0;
                                std::memcpy(&bits, rdram + basePtr + o, sizeof(bits));
                                std::memcpy(&fv, &bits, sizeof(fv));
                            }
                            std::cerr << std::fixed << fv << " ";
                        }
                        std::cerr << std::defaultfloat << std::endl;
                    }
                }
            }
        }
    }
    static const bool watchStackDiagEnabled = std::getenv("PS2X_WATCH_STACK_DIAG") != nullptr;
    if (!watchStackDiagEnabled)
    {
        // Slot-write watch (P2-a drift investigation, 2026-12-09): log guest writes to the
        // drifting addresses observed in D1 (5 BSS slots + 1 heap dword) with the writing
        // PC/RA/value, to identify the guest code path and its host-derived input. Opt-in
        // via PS2X_DETERMINISM_RAM_DIFF (same diagnostic family). Observation-only: the
        // actual write is performed by the caller.
        static const bool slotWatchEnabled = std::getenv("PS2X_DETERMINISM_RAM_DIFF") != nullptr;
        if (slotWatchEnabled)
        {
            static constexpr uint32_t kWatchSlots[] = {0x360184u, 0x3601d4u, 0x3601fcu,
                                                       0x360224u, 0x3873c4u, 0x1f10200u};
            static uint32_t s_slotWatchLogCount = 0u;
            for (uint32_t w : kWatchSlots)
            {
                if (w >= guestAddr && w < guestAddr + size)
                {
                    if (s_slotWatchLogCount < 512u)
                    {
                        std::cerr << "[watch:slot-write] addr=0x" << std::hex << w
                                  << " writeAddr=0x" << guestAddr << " size=" << std::dec << size
                                  << " op=" << op << " valueLo=0x" << std::hex << valueLo
                                  << " pc=0x" << (ctx ? ctx->pc : 0u)
                                  << " ra=0x" << (ctx ? static_cast<uint32_t>(_mm_extract_epi32(ctx->r[31], 0)) : 0u)
                                  << " sp=0x" << (ctx ? static_cast<uint32_t>(_mm_extract_epi32(ctx->r[29], 0)) : 0u)
                                  << std::dec << std::endl;
                        ++s_slotWatchLogCount;
                    }
                    break;
                }
            }
        }
        return;
    }
    (void)rdram;
    (void)valueHi;
    static constexpr uint32_t kWatchStackLow = 0x01FEFC80u;
    static constexpr uint32_t kWatchStackHigh = 0x01FEFCB0u;
    static constexpr uint32_t kWatchSavedRaLow = 0x01FEFF80u;
    static constexpr uint32_t kWatchSavedRaHigh = 0x01FEFF88u;
    static uint32_t s_stackWatchLogCount = 0u;
    static uint32_t s_savedRaWatchLogCount = 0u;
    const bool stackHit = guestAddr < kWatchStackHigh && kWatchStackLow < guestAddr + size;
    const bool savedRaHit = guestAddr < kWatchSavedRaHigh && kWatchSavedRaLow < guestAddr + size;
    if (savedRaHit && s_savedRaWatchLogCount < 4096u)
    {
        std::cerr << "[watch:write-stack-range] range=saved-ra"
                  << " addr=0x" << std::hex << guestAddr
                  << " size=0x" << size << " op=" << op
                  << " valueLo=0x" << valueLo
                  << " valueHi=0x" << valueHi
                  << " pc=0x" << (ctx ? ctx->pc : 0u)
                  << " ra=0x" << (ctx ? static_cast<uint32_t>(_mm_extract_epi32(ctx->r[31], 0)) : 0u)
                  << " sp=0x" << (ctx ? static_cast<uint32_t>(_mm_extract_epi32(ctx->r[29], 0)) : 0u)
                  << std::dec << std::endl;
        ++s_savedRaWatchLogCount;
    }
    else if (stackHit && s_stackWatchLogCount < 512u)
    {
        std::cerr << "[watch:write-stack-range] range=low"
                  << " addr=0x" << std::hex << guestAddr
                  << " size=0x" << size << " op=" << op
                  << " valueLo=0x" << valueLo
                  << " valueHi=0x" << valueHi
                  << " pc=0x" << (ctx ? ctx->pc : 0u)
                  << " ra=0x" << (ctx ? static_cast<uint32_t>(_mm_extract_epi32(ctx->r[31], 0)) : 0u)
                  << " sp=0x" << (ctx ? static_cast<uint32_t>(_mm_extract_epi32(ctx->r[29], 0)) : 0u)
                  << std::dec << std::endl;
        ++s_stackWatchLogCount;
    }
}

inline void ps2TraceGuestRangeWrite(uint8_t *rdram,
                                    uint32_t guestAddr,
                                    uint32_t size,
                                    const char *op,
                                    const R5900Context *ctx)
{
    (void)rdram;
    // Slot-range watch (P2-a drift investigation, 2026-12-09): host-side range writes
    // (libc copy stubs / syscalls / IOP host / SIF / GS image paths) bypass
    // ps2TraceGuestWrite, so log the ones overlapping the drifting D1 addresses to
    // identify which path writes the guest-visible values. Observation-only; opt-in
    // via PS2X_DETERMINISM_RAM_DIFF (same diagnostic family).
    static const bool slotRangeWatchEnabled = std::getenv("PS2X_DETERMINISM_RAM_DIFF") != nullptr;
    if (!slotRangeWatchEnabled)
        return;
    static constexpr uint32_t kRangeWatchSlots[] = {0x360184u, 0x3601d4u, 0x3601fcu,
                                                    0x360224u, 0x3873c4u, 0x1f10200u};
    static uint32_t s_slotRangeWatchLogCount = 0u;
    for (uint32_t w : kRangeWatchSlots)
    {
        if (w >= guestAddr && w < guestAddr + size)
        {
            if (s_slotRangeWatchLogCount < 512u)
            {
                std::cerr << "[watch:slot-range-write] addr=0x" << std::hex << w
                          << " range=0x" << guestAddr << "+0x" << std::dec << size
                          << " op=" << op
                          << " pc=0x" << std::hex << (ctx ? ctx->pc : 0u)
                          << " ra=0x" << (ctx ? static_cast<uint32_t>(_mm_extract_epi32(ctx->r[31], 0)) : 0u)
                          << std::dec << std::endl;
                ++s_slotRangeWatchLogCount;
            }
            break;
        }
    }
}

// ---------------------------------------------------------------------------
// Save/restore snapshot types (ggpo-rollback-design §5 / §12.1, P2-a).
//
// These are POD, serializable snapshots of the deterministic guest state that the
// [r011:state-hash] instrumentation measures (ram / ctx / sched / heapEnd + parts)
// plus the guest-visible RNG state. std::function callbacks (thread completion /
// resume, invocation onComplete) are deliberately NOT captured: restoring a mid-run
// scheduler loses them. D1 (determinismReset) rebuilds the scheduler via
// EeScheduler::reset(), so callbacks are reconstructed there; D4 verifies
// captured-state losslessness without re-running. Full callback serialization is a
// follow-up required for GGPO rollback re-execution from a mid-run state.
// ---------------------------------------------------------------------------

struct EeInvocationStateSnapshot
{
    uint8_t kind = 0; // GuestInvocationKind as uint8
    uint64_t sequence = 0;
    uint64_t tag = 0;
    R5900Context context{};
};

struct EeThreadStateSnapshot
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
    uint8_t status = 0; // EeThreadStatus as uint8
    int suspendCount = 0;
    uint32_t wakeupCount = 0;
    uint64_t lastReadyCycle = 0;
    uint64_t waitEnterCycle = 0;
    uint64_t waitEnterVblank = 0;
    uint32_t waitCount = 0;
    bool ownsStack = false;
    uint32_t tlsBase = 0;
    uint8_t waitReason = 0; // EeWaitReason as uint8
    // Wait payload (flattened; the std::variant completion callback is not captured).
    int waitSemaId = 0;
    uint32_t waitEvflagId = 0;
    uint32_t waitEvflagBits = 0;
    uint32_t waitEvflagMode = 0;
    uint32_t waitEvflagResultAddress = 0;
    uint64_t waitVsyncAfterTick = 0;
    int waitVsyncFixedResult = -1;
    uint32_t waitExternalType = 0;
    uint64_t waitExternalToken = 0;
    std::vector<EeInvocationStateSnapshot> invocations;
};

struct EeSemaStateSnapshot
{
    int id = 0;
    int count = 0;
    int maxCount = 0;
    int initCount = 0;
    uint32_t attr = 0;
    uint32_t option = 0;
    std::vector<int> waiters;
    uint64_t lastSignalCycle = 0;
    uint64_t lastSignalVblank = 0;
    int32_t lastSignalerThreadId = -1;
    uint32_t signalCount = 0;
};

struct EeEvflagStateSnapshot
{
    int id = 0;
    uint32_t attr = 0;
    uint32_t option = 0;
    uint32_t initBits = 0;
    uint32_t bits = 0;
    std::vector<int> waiters;
};

struct EeAlarmStateSnapshot
{
    int id = 0;
    uint16_t ticks = 0;
    uint32_t handler = 0;
    uint32_t argument = 0;
    uint32_t gp = 0;
    uint32_t sp = 0;
};

struct EeIrqStateSnapshot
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

struct EeDeadlineStateSnapshot
{
    uint64_t deadlineCycle = 0;
    uint8_t eventType = 0;
    uint32_t eventId = 0;
    uint64_t eventValue = 0;
    uint64_t sequence = 0;
};

struct EeSchedulerStateSnapshot
{
    uint64_t eeCycle = 0;
    uint64_t sliceEndCycle = 0;
    uint64_t nextEventCycle = 0;
    int currentThreadId = 0;
    uint64_t vsyncTick = 0;
    int nextThreadId = 0;
    int nextInvocationThreadId = -1;
    int nextSemaphoreId = 1;
    int nextEventFlagId = 1;
    int nextAlarmId = 1;
    int nextIntcHandlerId = 1;
    int nextDmacHandlerId = 1;
    int intcHeadOrder = 0;
    int intcTailOrder = 1000;
    int dmacHeadOrder = 0;
    int dmacTailOrder = 1000;
    uint32_t enabledIntcMask = 0xFFFFFFFFu;
    uint32_t enabledDmacMask = 0xFFFFFFFFu;
    uint64_t eventSequence = 0;
    uint64_t invocationSequence = 0;
    uint32_t vsyncFlagAddress = 0;
    uint32_t vsyncTickAddress = 0;
    uint32_t gsVSyncCallback = 0;
    uint32_t gsVSyncCallbackGp = 0;
    uint32_t gsVSyncCallbackSp = 0;
    std::vector<EeThreadStateSnapshot> threads;
    std::vector<EeSemaStateSnapshot> semaphores;
    std::vector<EeEvflagStateSnapshot> eventFlags;
    std::vector<EeAlarmStateSnapshot> alarms;
    std::vector<EeIrqStateSnapshot> intcHandlers;
    std::vector<EeIrqStateSnapshot> dmacHandlers;
    std::vector<std::vector<int>> readyQueues; // size EeScheduler::kPriorityCount
    std::vector<EeDeadlineStateSnapshot> deadlines;
    std::vector<EeInvocationStateSnapshot> pendingInvocations;
    // P2-b: invocation stack top cache ((threadId<<32|depth) key -> reserved SP).
    // A mid-run re-run must reuse the same invocation stack SPs as the continuous
    // run; stale or missing entries make callbacks run at different stack pointers
    // and diverge guest RAM writes (see the EeScheduler::reset() note).
    std::vector<std::pair<uint64_t, uint32_t>> invocationStackTops;
    // C1 build 2: deferred EE-timer state (judgment #5 — no loss / no double-add on
    // rollback). Saved as-is and restored as-is; the derived next-deadline cycle is
    // recomputed after restore (version mismatch forces it). Only nonzero under the
    // lazy probe; the non-lazy path always carries zeros.
    uint64_t eeTimerDeferredCycles = 0;
    uint32_t eeTimerFlushedMaskUndispatched = 0;
    uint32_t eeTimerPendingInterrupts = 0;
};

// POD copies of PS2Memory / PS2Runtime private bookkeeping types (kept serializable
// without exposing the host classes' internals).
struct EeTimerStateSnapshot
{
    uint32_t count = 0;
    uint32_t mode = 0;
    uint32_t compare = 0;
    uint32_t hold = 0;
    uint64_t clockRemainder = 0;
};

struct TlbEntryStateSnapshot
{
    uint32_t vpn = 0;
    uint32_t pfn = 0;
    uint32_t mask = 0;
    bool valid = false;
};

struct GuestHeapBlockStateSnapshot
{
    uint32_t addr = 0;
    uint32_t size = 0;
    bool free = true;
};

// Serializable snapshots of PS2Memory transient transfer state (ggpo-rollback-
// design §14.2 transient consistency). Independent POD copies so GameState stays
// serializable without exposing PS2Memory internals.
struct PendingTransferSnapshot
{
    bool fromScratchpad = false;
    uint32_t srcAddr = 0;
    uint32_t qwc = 0;
    std::vector<uint8_t> chainData;
};

struct GifArbiterPacketSnapshot
{
    uint8_t pathId = 0; // GifPathId (1/2/3)
    bool path2DirectHl = false;
    bool path3Image = false;
    std::vector<uint8_t> data;
};

struct GameState
{
    // Guest memory (byte copies).
    std::vector<uint8_t> rdram;      // PS2_RAM_SIZE
    std::vector<uint8_t> scratchpad; // PS2_SCRATCHPAD_SIZE
    std::vector<uint8_t> iopRam;     // IOP RAM (legacy PS2Memory::iop_ram mirror — a dead buffer, never written by emulation; see iopState)
    // P2-b stage 3: full IOP emulator state. This is the real IOP rewind target
    // (IopMemory::m_ram + kernel/CDVD/RPC/SPU2/SIO2/timers/imports/modules + cycle scalars);
    // the iopRam mirror above is always zero, so iopState carries the actual IOP RAM.
    ps2x::iop::IopStateSnapshot iopState{};
    std::vector<uint8_t> gsVram;     // PS2_GS_VRAM_SIZE
    // Hardware registers.
    GSRegisters gs{};
    VIFRegisters vif0{};
    VIFRegisters vif1{};
    DMARegisters dma[10]{};
    // EE timers + TLB.
    std::array<EeTimerStateSnapshot, 4> eeTimers{};
    std::vector<TlbEntryStateSnapshot> tlb;
    // PS2Memory I/O register map: DMAC channel state (MADR/QWC/TADR/ASR), D_CTRL,
    // GIF STAT and other IO registers the guest writes. Drives DMA processing, so it
    // must be restored for a deterministic re-run.
    std::unordered_map<uint32_t, uint32_t> ioRegisters;
    // VU microprogram memory (boot-read constant; ggpo-rollback-design §12.1).
    std::vector<uint8_t> vu0Code;
    std::vector<uint8_t> vu0Data;
    std::vector<uint8_t> vu1Code;
    std::vector<uint8_t> vu1Data;
    // Code-region self-modifying-code tracking (modified bitmap per region).
    struct CodeRegionSnapshot
    {
        uint32_t start = 0;
        uint32_t end = 0;
        std::vector<bool> modified;
    };
    std::vector<CodeRegionSnapshot> codeRegions;
    // Guest-visible RNG state (host static, LibC.cpp g_newlibRandNext).
    uint64_t rng = 1u;
    // CPU context (runtime main context).
    R5900Context cpu{};
    // Guest heap bookkeeping.
    uint32_t guestHeapBase = 0;
    uint32_t guestHeapEnd = 0;
    uint32_t guestHeapLimit = 0;
    uint32_t guestHeapSuggestedBase = 0;
    bool guestHeapConfigured = false;
    uint32_t asyncCallbackStackFloor = 0;
    uint32_t asyncCallbackStackTop = 0;
    std::vector<GuestHeapBlockStateSnapshot> guestHeapBlocks;
    // EE scheduler data state.
    EeSchedulerStateSnapshot scheduler;
    // P2-b stage 1 (§13.3 missing-save rows, §14.4 D3): RPC/SIF/audio host state
    // that lives outside the EE/GS/VU-code snapshot; loadState rewinds it so a
    // mid-run restore resumes the subsystems at the save point, not N+K frames.
    ps2_subsystem_state::RpcHostSnapshot rpc{};
    ps2_subsystem_state::SifHostSnapshot sif{};
    ps2_subsystem_state::AudioStubSnapshot audio{};
    // P2-b stage 2 (§13.3 VU row): VU0/VU1 interpreter execution state (registers
    // + pipelines + xgkick buffer); the decoded-instruction cache is excluded and
    // invalidated on restore (rebuilds from the saved VU code memory).
    VU1Interpreter::StateSnapshot vu0Interpreter{};
    VU1Interpreter::StateSnapshot vu1Interpreter{};
    // §14.1-A delta rdram encoding (saveStateDelta output; save OUTPUT, not
    // runtime state — deliberately excluded from PS2_GAME_STATE_FIELDS).
    bool rdramDeltaEncoded = false;
    std::vector<uint32_t> rdramDirtyPages;   // 4KB page indices
    std::vector<uint8_t> rdramDirtyData;     // pages concatenated (4KB each)
    // PS2X_REMAINDER_DELTA: remainder delta-ification mask (save OUTPUT, like
    // rdramDeltaEncoded — deliberately excluded from PS2_GAME_STATE_FIELDS).
    // bit0: the iopState owned bitmap was skipped at capture (empty vector);
    // loadStateDelta / restoreStateExceptRdram inherit the live bitmap instead
    // of restoring it. Stays 0 when the feature is OFF.
    uint64_t remDeltaMask = 0;
    // PS2X_CODEREGION_DELTA: unchanged-section mask (save OUTPUT, same
    // exclusion). Bit 32 = codeRegions present; clear = inherit live state
    // on restore. Default 0xFF (restore everything).
    uint64_t remSectMask = 0xFFu;
    // §14.2 transient-consistency capture (mid-run save/restore, D3): guest-visible
    // transfer state; loadState restores it instead of clearing (the initial boot
    // capture stores empty vectors, which subsumes the old clear-only behavior).
    std::vector<PendingTransferSnapshot> pendingGifTransfers;
    std::vector<PendingTransferSnapshot> pendingVif0Transfers;
    std::vector<PendingTransferSnapshot> pendingVif1Transfers;
    std::vector<uint32_t> completedDmacCauses;
    bool path3Masked = false;
    std::vector<std::vector<uint8_t>> path3MaskedFifo;
    uint32_t vif1PendingPath2ImageQwc = 0;
    bool vif1PendingPath2DirectHl = false;
    uint32_t stalledDrainChannel = 0;
    std::vector<GifArbiterPacketSnapshot> gifArbiterQueue;
};

// Single enumeration source for save-target hash coverage (ggpo-rollback-design
// §14.3): tools/analysis/ggpo_hash_coverage_check.py compares the GameState field
// names above against this list. rdram is hashed through the ram=/ram_N fields;
// the delta-encoding fields are save OUTPUT and deliberately excluded.
#define PS2_GAME_STATE_FIELDS(X)                  \
    X(rdram) X(scratchpad) X(iopRam) X(iopState) X(gsVram) \
    X(gs) X(vif0) X(vif1) X(dma)                 \
    X(eeTimers) X(tlb) X(ioRegisters)            \
    X(vu0Code) X(vu0Data) X(vu1Code) X(vu1Data)  \
    X(codeRegions) X(rng) X(cpu)                 \
    X(guestHeapBase) X(guestHeapEnd)             \
    X(guestHeapLimit) X(guestHeapSuggestedBase)  \
    X(guestHeapConfigured)                       \
    X(asyncCallbackStackFloor)                   \
    X(asyncCallbackStackTop)                     \
    X(guestHeapBlocks) X(scheduler)              \
    X(rpc) X(sif) X(audio)                       \
    X(vu0Interpreter) X(vu1Interpreter)          \
    X(pendingGifTransfers)                       \
    X(pendingVif0Transfers)                      \
    X(pendingVif1Transfers)                      \
    X(completedDmacCauses)                       \
    X(path3Masked) X(path3MaskedFifo)            \
    X(vif1PendingPath2ImageQwc)                  \
    X(vif1PendingPath2DirectHl)                  \
    X(stalledDrainChannel) X(gifArbiterQueue)

// On-demand determinism fingerprint (ram/ctx/sched hashes matching the
// [r011:state-hash] fields) plus the guest-visible RNG, for D1/D4 in-process
// comparison. rng is reported separately because it is not part of the current
// state hash (ggpo-rollback-design §12.5 hash-extension follow-up).
struct DeterminismFingerprint
{
    uint64_t ramHash = 0;
    uint64_t ctxHash = 0;
    uint64_t schedHash = 0;
    uint64_t eeCycle = 0;
    uint64_t vsyncTick = 0;
    uint64_t rng = 0;
};

// Per-subsystem parts of the full save-target hash (ggpo-rollback-design §14.3).
// rdram is covered by the existing ram=/ram_N fields and deliberately excluded;
// every other GameState save target is covered. aggregate folds all parts.
struct SaveStatePartsHash
{
    uint64_t aggregate = 0;
    uint64_t memBlocks = 0; // scratchpad + iopRam + gsVram (64KB chunks)
    uint64_t memRegs = 0;   // GS + VIF0/VIF1 + DMA regs + EE timers + TLB + ioRegisters
    uint64_t vuAndCode = 0; // VU0/VU1 code+data + codeRegions
    uint64_t heap = 0;      // heap scalars + blocks
    uint64_t transient = 0; // pending transfers + completed dmac + path3 + vif1 pending + stalled drain + gif arbiter queue
    uint64_t subsystem = 0; // RPC host + SIF host + audio stub (P2-b stage 1, §14.4)
    uint64_t rng = 0;
};

class PS2Runtime
{
public:
    struct IoPaths
    {
        std::filesystem::path elfPath;
        std::filesystem::path elfDirectory;
        std::filesystem::path hostRoot;
        std::filesystem::path cdRoot;
        std::filesystem::path mcRoot;
        std::filesystem::path cdImage;
    };

    PS2Runtime();
    ~PS2Runtime();

    bool initialize(const char *title = "PS2 Game");
    bool syncCoreSubsystems();
    bool loadELF(const std::string &elfPath);
    void run();

    // Raster backend init (GPU pcsx2gs default; CPU only explicit; fatal on GPU
    // init failure). run() calls it on the default path; main.cpp calls it for
    // GGPO modes, which drive step() directly and never enter run().
    void initializeRasterBackend();

    // Connection-mode badge for online matches (user requirement 2026-12-11:
    // never fall back to relay silently). Empty text hides the badge; shown as
    // a small click-through corner overlay while a match is active.
    void setConnectionBadge(const char *text);

    // P2-a determinism save/restore (ggpo-rollback-design §5 / §12.1, §12.3).
    // saveState/loadState serialize the deterministic guest state measured by the
    // [r011:state-hash] instrumentation plus the guest-visible RNG. captureInitialState
    // records the post-loadELF state; determinismReset() restores it (D1 reset primitive).
    void saveState(GameState &out);
    void loadState(const GameState &in);
    void captureInitialState();
    void determinismReset();
    bool initialStateCaptured() const { return m_initialStateCaptured; }

    // P2-a determinism test driver (D1 / D4). Runs the simulation-only path (no GS
    // presentation) repeatedly with reset between iterations and compares state-hash
    // fingerprints. kind: "D1" (compare iterations pairwise) or "D4" (compare each to
    // a reference). Gated by PS2X_DETERMINISM_TEST in main.cpp; never invoked normally.
    void runDeterminismTest(const std::string &kind, uint32_t iterations, uint64_t targetVblank);

    // §14.1-C save buffer pool: pre-allocated rotating buffers eliminate the
    // per-save cold allocation (~7ms). A future GGPO save_game_state wrapper
    // acquires through here.
    void preallocateSaveBuffers();
    GameState &acquireSaveBuffer();
    // §14.1-A delta save/load: rdram as a dirty-page list (bitmap since the last
    // delta save / tracking reset) + always-full remainder. loadStateDelta
    // contract: the caller guarantees the current rdram equals the delta's base
    // state (Stage-2 base chain handles arbitrary-frame rollback, §14.1-E).
    void saveStateDelta(GameState &out);
    // applyRemainder=false: rdram dirty pages only (PS2X_LOAD_CHAIN_FINAL_REMAINDER
    // intermediate chain deltas; the caller restores the IOP subsystem
    // separately and applies the full remainder once from the target frame).
    void loadStateDelta(const GameState &in, bool applyRemainder = true);
    // IOP subsystem only (remDeltaMask bit0 honored, as restoreStateExceptRdram).
    void restoreIopSubsystemOnly(const GameState &in);
    // IOP memory RAM only (PS2X_LOAD_CHAIN_IOP_FINAL intermediate deltas).
    void restoreIopRamOnly(const GameState &in);
    void resetRdramDirtyTracking(); // baseline reset (boot / base-save point)
    uint32_t rdramDirtyPageCount() const;
    // Remainder breakdown probe (PS2X_REMAINDER_PROF=<N>, default OFF; user
    // decision 2026-12-16 remainder-delta verification item 1): per-section
    // byte footprint + per-save changed bytes vs the previous save. Final dump
    // rides printTimingSummary; inert (no allocation, no comparison) when the
    // env is unset/0, so default behavior is bit-identical.
    void dumpRemainderProfile() const;
    // §14.2 step API: deterministic single-frame advance. Requires
    // PS2X_SCHED_DETERMINISTIC=1 and an initialized scheduler (determinism
    // context); runs to vsyncTick+1 and resumes via clearStopRequest.
    struct FrameInput
    {
        uint64_t frameNumber = 0;
        uint32_t buttons = 0xFFFFu; // released (matches the realtime default); P1 (pad port 0)
        // Per-port input (item 1, 2026-12-14): 2-player GGPO sessions drive P2
        // (pad port 1) with `buttons2` when useButtons2 is set, so both seats
        // simulate the full confirmed input set (seat s <-> queue s-1). Unset
        // (default) keeps the historical single-mask behavior: `buttons`
        // applies to every port (synctest / determinism / auto-op unchanged).
        uint16_t buttons2 = 0xFFFFu;
        bool useButtons2 = false;
    };
    bool step(const FrameInput &frame);
    // Simulation-only boot for step-driven execution (GGPO driver loop, §4.2):
    // performs the initialization run() does before its host loop (stub resets +
    // EE kernel init + cpu context) and resets the EE scheduler, so step() can
    // run headless without run(). Mirrors runDeterminismTest's boot sequence;
    // call once after loadELF and before the first step().
    void prepareSimulationBoot();
    // §14.3 full-coverage save-target hash (diagnostics; never invoked from
    // saveState — §14.1-D save/hash separation). Non-const: hashes the
    // mutex-protected completedDmacCauses under lock.
    void computeSaveStatePartsHash(SaveStatePartsHash &out);
    // Gap-verification driver (D3/STEP/DELTA kinds of PS2X_DETERMINISM_TEST;
    // ggpo-rollback-design §14). Runs after the simulation-only boot in
    // runDeterminismTest and returns; the D1/D4 loop is untouched.
    void runGapTest(const std::string &kind, uint32_t iterations, uint64_t targetVblank);

    [[nodiscard]] ps2x::iop::ModuleLoadResult loadIopModule(std::string_view path, const void *arguments = nullptr, uint32_t argumentSize = 0);
    [[nodiscard]] ps2x::iop::ModuleLoadResult loadIopModuleBuffer(uint32_t guestAddress, const void *arguments = nullptr, uint32_t argumentSize = 0);
    [[nodiscard]] bool stopIopModule(int32_t moduleId, int32_t *result = nullptr);
    [[nodiscard]] int32_t findIopModuleByAddress(uint32_t iopAddress) const noexcept;
    [[nodiscard]] ps2x::iop::DebugSnapshot iopDebugSnapshot() const;
    uint32_t allocateIopMemory(uint32_t size, uint32_t alignment = 16u);
    bool freeIopMemory(uint32_t address);
    bool readIopMemory(uint32_t address, void *destination, size_t size) const;
    bool writeIopMemory(uint32_t address, const void *source, size_t size);
    bool zeroIopMemory(uint32_t address, size_t size);
    bool isIopMemoryRange(uint32_t address, size_t size) const;

    using DebugUiCallback = void (*)(PS2Runtime &runtime, void *userData);
    void setDebugUiCallbacks(DebugUiCallback initCallback,
                             DebugUiCallback drawCallback,
                             DebugUiCallback shutdownCallback,
                             void *userData);

    using RecompiledFunction = void (*)(uint8_t *, R5900Context *, PS2Runtime *);

    enum class GuestBranchKind
    {
        DirectJump,
        DirectCall,
        IndirectJump,
        IndirectCall,
        Return,
    };

    enum class MissingFunctionPolicy : uint32_t
    {
        // Strict mode for tests/CI: log the bad target and request the runtime to stop.
        Stop = 0,

        // Debug mode: log once, leave ctx->pc on the bad target, and let the caller unwind.
        ContinueToTarget = 1,

        // Debug mode: same as ContinueToTarget, but triggers a debugger break once on MSVC.
        BreakOnce = 2,

        // Escape hatch only: skip missing calls by returning to fallthrough (it can hide guest bugs)
        SkipCallDebug = 3,
    };

    bool replaceFunction(uint32_t address, RecompiledFunction func);
    // TODO remove this later need to update all tests
    bool registerFunction(uint32_t address, RecompiledFunction func);
    RecompiledFunction lookupFunction(uint32_t address);
    bool hasFunction(uint32_t address) const;
    bool dispatchGuestBranch(uint8_t *rdram,
                             R5900Context *ctx,
                             uint32_t targetPc,
                             uint32_t sourcePc,
                             uint32_t fallthroughPc,
                             GuestBranchKind kind,
                             const char *debugName);
    void reportMissingFunction(uint8_t *rdram,
                               R5900Context *ctx,
                               uint32_t targetPc,
                               uint32_t sourcePc,
                               GuestBranchKind kind,
                               const char *debugName);
    void setMissingFunctionPolicy(MissingFunctionPolicy policy);
    MissingFunctionPolicy missingFunctionPolicy() const;
    void resetMissingFunctionReportOnce();

    // R004 diagnostic: when >0, missing-target reports are collected and the runtime is asked to
    // stop after this many distinct reports, instead of spinning. 0 keeps normal behavior.
    void setDiagnosticMissingStopLimit(uint32_t n);
    bool diagnosticCollectActive() const;
    uint32_t diagnosticMissingStopLimit() const;

    // R010 diagnostic: heap allocation watermark vs async callback stack top. Observation only.
    void logHeapCallbackMarginSummary() const;

    static const IoPaths &getIoPaths();
    static void setIoPaths(const IoPaths &paths);
    static void configureIoPathsFromElf(const std::string &elfPath);

    void SignalException(R5900Context *ctx, PS2Exception exception);

    void executeVU0Microprogram(uint8_t *rdram, R5900Context *ctx, uint32_t address);
    void vu0StartMicroProgram(uint8_t *rdram, R5900Context *ctx, uint32_t address);

public:
    void handleSyscall(uint8_t *rdram, R5900Context *ctx);
    void handleSyscall(uint8_t *rdram, R5900Context *ctx, uint32_t encodedSyscallId);
    void handleBreak(uint8_t *rdram, R5900Context *ctx);

    void handleTrap(uint8_t *rdram, R5900Context *ctx);
    void handleTLBR(uint8_t *rdram, R5900Context *ctx);
    void handleTLBWI(uint8_t *rdram, R5900Context *ctx);
    void handleTLBWR(uint8_t *rdram, R5900Context *ctx);
    void handleTLBP(uint8_t *rdram, R5900Context *ctx);
    void clearLLBit(R5900Context *ctx);
    void configureGuestHeap(uint32_t guestBase, uint32_t guestLimit = PS2_RAM_SIZE);
    uint32_t guestMalloc(uint32_t size, uint32_t alignment = 16u);
    uint32_t guestCalloc(uint32_t count, uint32_t size, uint32_t alignment = 16u);
    uint32_t guestRealloc(uint32_t guestAddr, uint32_t newSize, uint32_t alignment = 16u);
    void guestFree(uint32_t guestAddr);
    uint32_t guestHeapBase() const;
    uint32_t guestHeapEnd() const;
    uint32_t guestHeapLimit() const;
    uint32_t reserveAsyncCallbackStack(uint32_t size, uint32_t alignment = 16u);
    // Keeps async callback stacks out of [base, end), e.g. a main-thread stack placed at the top of RAM.
    void excludeAsyncCallbackStackRange(uint32_t base, uint32_t end);

    void drainCompletedDmacHandlers(uint8_t *rdram);

    void requestStop();
    bool isStopRequested() const;

    // Collapse watchdog state REMOVED 2026-12-12 (see ps2_runtime.cpp step()):
    // its presence correlated with a deterministic online boot-stuck that a clean
    // rebuild did not fix; elimination-based revert to the pre-watchdog state.

    EeScheduler &eeScheduler();
    const EeScheduler &eeScheduler() const;
    void postEeEvent(EeEvent event);
    bool eeCheckpointDue(uint32_t cycles = 32u) noexcept;
    [[noreturn]] void eeWaitVSyncTicks(uint32_t ticks, uint32_t resumePc);

    struct EeExitHandlerRegistration
    {
        uint32_t function = 0;
        uint32_t argument = 0;
    };
    void addEeExitHandler(int threadId, uint32_t function, uint32_t argument);
    std::vector<EeExitHandlerRegistration> takeEeExitHandlers(int threadId);
    void removeEeExitHandlers(int threadId);
    bool findEeSyscallOverride(uint32_t syscallNumber, uint32_t &handler) const;
    void setEeSyscallOverride(uint8_t *rdram, uint32_t syscallNumber, uint32_t handler);
    void initializeEeKernelState(uint8_t *rdram);

    uint8_t Load8(uint8_t *rdram, R5900Context *ctx, uint32_t vaddr);
    uint16_t Load16(uint8_t *rdram, R5900Context *ctx, uint32_t vaddr);
    uint32_t Load32(uint8_t *rdram, R5900Context *ctx, uint32_t vaddr);
    uint64_t Load64(uint8_t *rdram, R5900Context *ctx, uint32_t vaddr);
    __m128i Load128(uint8_t *rdram, R5900Context *ctx, uint32_t vaddr);

    void Store8(uint8_t *rdram, R5900Context *ctx, uint32_t vaddr, uint8_t value);
    void Store16(uint8_t *rdram, R5900Context *ctx, uint32_t vaddr, uint16_t value);
    void Store32(uint8_t *rdram, R5900Context *ctx, uint32_t vaddr, uint32_t value);
    void Store64(uint8_t *rdram, R5900Context *ctx, uint32_t vaddr, uint64_t value);
    void Store128(uint8_t *rdram, R5900Context *ctx, uint32_t vaddr, __m128i value);
    void kickGifDmaChainFromMMIO(uint8_t *rdram,
                                 R5900Context *ctx,
                                 uint32_t dPcrValue,
                                 uint32_t dStatValue,
                                 uint32_t tadr,
                                 uint32_t chcr);

    static inline bool isSpecialAddress(uint32_t addr)
    {
        return Ps2IsSpecialAddress(addr);
    }

public:
    inline R5900Context &cpu() { return m_cpuContext; }
    inline const R5900Context &cpu() const { return m_cpuContext; }

    inline PS2Memory &memory() { return m_memory; }
    inline const PS2Memory &memory() const { return m_memory; }

    inline GS &gs() { return m_gs; }
    inline const GS &gs() const { return m_gs; }
    inline GifArbiter &gifArbiter() { return m_gifArbiter; }
    inline const GifArbiter &gifArbiter() const { return m_gifArbiter; }
    inline VU1Interpreter &vu0() { return m_vu0; }
    inline const VU1Interpreter &vu0() const { return m_vu0; }
    inline VU1Interpreter &vu1() { return m_vu1; }
    inline const VU1Interpreter &vu1() const { return m_vu1; }

    inline PS2AudioBackend &audioBackend() { return m_audioBackend; }
    inline const PS2AudioBackend &audioBackend() const { return m_audioBackend; }
    inline PSPadBackend &padBackend() { return m_padBackend; }
    inline const PSPadBackend &padBackend() const { return m_padBackend; }
    inline PS2RomDevice &romDevice() { return m_romDevice; }
    inline const PS2RomDevice &romDevice() const { return m_romDevice; }
    inline PS2Vfs &vfs() { return m_vfs; }
    inline const PS2Vfs &vfs() const { return m_vfs; }

private:
    struct GuestHeapBlock
    {
        uint32_t addr = 0;
        uint32_t size = 0;
        bool free = true;
    };

    static uint32_t alignGuestHeapValue(uint32_t value, uint32_t alignment);
    static bool isGuestHeapAlignmentValid(uint32_t alignment);
    static uint32_t normalizeGuestHeapAlignment(uint32_t alignment);
    uint32_t clampGuestHeapBase(uint32_t guestBase) const;
    uint32_t clampGuestHeapLimit(uint32_t guestLimit) const;
    void resetGuestHeapLocked(uint32_t guestBase, uint32_t guestLimit);
    void ensureGuestHeapInitializedLocked();
    int32_t findGuestHeapBlockIndexLocked(uint32_t guestAddr) const;
    uint32_t allocateGuestBlockLocked(uint32_t size, uint32_t alignment);
    void freeGuestBlockLocked(uint32_t guestAddr);
    void coalesceGuestHeapLocked();
    void HandleIntegerOverflow(R5900Context *ctx);

    [[nodiscard]] ps2x::iop::RpcAbi selectIopRpcAbi(const ps2x::iop::RpcAbiRequest &request) const;
    [[nodiscard]] bool canBindIopRpc(uint32_t sid) const noexcept;
    [[nodiscard]] ps2x::iop::RpcResult handleIopRpc(uint8_t *rdram, R5900Context *ctx, ps2x::iop::RpcRequest request);
    void notifyIopSifTransfer(uint8_t *rdram, const ps2x::iop::SifTransfer &transfer);
    void advanceIopEeCycles(uint64_t eeCycles) noexcept;
    void resetIop();

    friend class PS2IopTransport;
    friend class EeScheduler;

private:
    PS2Memory m_memory;
    GifArbiter m_gifArbiter;
    GS m_gs;
    std::unique_ptr<PS2IopHostAdapter> m_iopHost;
    std::unique_ptr<ps2x::iop::IopSubsystem> m_iopSubsystem;
    PS2AudioBackend m_audioBackend;
    PSPadBackend m_padBackend;
    PS2RomDevice m_romDevice;
    PS2Vfs m_vfs;
    VU1Interpreter m_vu0{VU1Interpreter::Unit::VU0};
    VU1Interpreter m_vu1{VU1Interpreter::Unit::VU1};
    R5900Context m_cpuContext;
    std::unique_ptr<EeScheduler> m_eeScheduler;
    mutable std::mutex m_eeKernelStateMutex;
    std::unordered_map<int, std::vector<EeExitHandlerRegistration>> m_eeExitHandlers;
    std::unordered_map<uint32_t, uint32_t> m_eeSyscallOverrides;
    std::unordered_set<uint32_t> m_eeSyscallMirrorAddresses;
    mutable std::mutex m_guestHeapMutex;
    mutable std::mutex m_asyncCallbackStackMutex;
    std::vector<GuestHeapBlock> m_guestHeapBlocks;
    uint32_t m_guestHeapBase = 0x00100000u;
    uint32_t m_guestHeapEnd = 0x00100000u;
    uint32_t m_guestHeapLimit = PS2_RAM_SIZE;
    uint32_t m_guestHeapSuggestedBase = 0x00100000u;
    bool m_guestHeapConfigured = false;
    uint32_t m_asyncCallbackStackFloor = 0x01F00000u;
    uint32_t m_asyncCallbackStackTop = PS2_RAM_SIZE;

    // R010 diagnostic watermarks. guestMalloc() / guestFree() / reserveAsyncCallbackStack() are reachable
    // from the EE, GS and IOP threads, so these cross-thread counters are atomic while the owning state
    // stays behind m_guestHeapMutex / m_asyncCallbackStackMutex. PS2X_CALLBACK_STACK_DIAG gates the logs.
    std::atomic<uint32_t> m_diagCallbackTop{PS2_RAM_SIZE};
    std::atomic<uint32_t> m_diagMinCallbackTop{PS2_RAM_SIZE};
    std::atomic<uint32_t> m_diagMaxAllocEnd{0u};
    std::atomic<int64_t> m_diagMinGap{0};
    std::atomic<bool> m_diagMinGapSet{false};
    std::atomic<uint32_t> m_diagGuardHits{0u};
    std::atomic<uint32_t> m_diagGuardSkips{0u};
    std::atomic<uint32_t> m_diagAllocCount{0u};
    std::atomic<uint32_t> m_diagAllocFailCount{0u};

    bool guestHeapCallbackGuardEnabled() const;
    bool asyncCallbackStackOverlapsHeapBlocksLocked(uint32_t start, uint32_t end) const;
    void updateCallbackStackDiagLocked(uint32_t top);
    void observeGuestHeapAllocDiagLocked(uint32_t alignedAddr, uint32_t allocSize, uint64_t allocEnd, bool countAllocation);
    bool tryJumpinDiscoverSkip(uint8_t *rdram,
                               R5900Context *ctx,
                               uint32_t targetPc,
                               uint32_t sourcePc,
                               GuestBranchKind kind,
                               const char *debugName,
                               int &reason) const;

    std::atomic<uint32_t> m_missingFunctionPolicy{static_cast<uint32_t>(MissingFunctionPolicy::ContinueToTarget)};
    std::atomic<uint32_t> m_missingFunctionReports{0};
    std::atomic<uint32_t> m_diagMissingStopLimit{0u};
    std::atomic<bool> m_stopRequested{false};
    DebugUiCallback m_debugUiInitCallback = nullptr;
    DebugUiCallback m_debugUiDrawCallback = nullptr;
    DebugUiCallback m_debugUiShutdownCallback = nullptr;
    void *m_debugUiUserData = nullptr;
    bool m_debugUiInitialized = false;

public:
    std::atomic<uint32_t> m_debugPc{0};
    std::atomic<uint32_t> m_debugRa{0};
    std::atomic<uint32_t> m_debugSp{0};
    std::atomic<uint32_t> m_debugGp{0};

private:
    struct LoadedModule
    {
        std::string name;
        uint32_t baseAddress;
        size_t size;
        bool active;
    };

    std::vector<LoadedModule> m_loadedModules;
    uint8_t *m_boundRdram = nullptr;
    uint8_t *m_boundGSVram = nullptr;

    // P2-a determinism: initial-state snapshot captured after loadELF (before the first
    // scheduler run); determinismReset() restores it for D1.
    GameState m_initialState;
    bool m_initialStateCaptured = false;
    // §14.1-C save buffer pool (rotating, lazily pre-allocated).
    std::array<GameState, 2> m_saveBufferPool{};
    uint32_t m_saveBufferNext = 0;
    bool m_saveBuffersPreallocated = false;
    // §14.1/§14.2 shared save/load segments and transient capture/restore helpers.
    void saveStateRemainder(GameState &out);
    void restoreStateExceptRdram(const GameState &in);
    void captureTransientState(GameState &out);
    void restoreTransientState(PS2Memory &mem, const GameState &in);
};

// Generated by ps2xRecomp in ps2xRuntime/src/runner/register_functions.cpp.
extern const uint32_t g_ps2RecompiledFunctionTableBase;
extern const uint32_t g_ps2RecompiledFunctionTableEnd;
extern const uint32_t g_ps2RecompiledFunctionTableSlotCount;
extern PS2Runtime::RecompiledFunction g_ps2RecompiledFunctionTable[];

#endif // PS2_RUNTIME_H
