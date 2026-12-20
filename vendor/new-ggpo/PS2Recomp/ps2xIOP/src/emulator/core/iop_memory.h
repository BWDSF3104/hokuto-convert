#pragma once

#include "iop_sio2.h"
#include "iop_spu2.h"
#include "ps2x/iop/iop_state.h"

#include <deque>
#include <string>

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <optional>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>

namespace ps2x::iop::detail
{
    class IopMemory
    {
    public:
        static constexpr uint32_t RamSize = 2u * 1024u * 1024u;
        static constexpr uint32_t PhysicalMask = 0x1FFFFFFFu;
        static constexpr uint32_t ScratchBase = 0x1F800000u;
        static constexpr uint32_t ScratchSize = 0x400u;
        static constexpr uint32_t HardwareBase = 0x1F801000u;
        static constexpr uint32_t HardwareEnd = 0x1F900000u;
        static constexpr uint32_t Spu2Base = 0x1F900000u;
        static constexpr uint32_t Spu2End = 0x1FA00000u;
        static constexpr uint32_t SifBase = 0x1D000000u;
        static constexpr uint32_t SifEnd = 0x1D001000u;
        // Modules and heap blocks share one arena, as under sysmem; a fixed split starved games that load
        // few modules but allocate large IOP buffers (CRI PSJ asks for 0x41040 bytes after 13 IRX).
        static constexpr uint32_t HeapBase = 0x00010000u;
        static constexpr uint32_t HeapLimit = 0x001F0000u;

        struct Allocation
        {
            uint32_t address = 0;
            uint32_t size = 0;
        };

        struct DmaStart
        {
            int irq = 0;
            uint64_t delayCycles = 0;
        };

        IopMemory();

        void reset();

        // RAM accesses are inlined: the interpreter makes several per instruction and the call overhead dominated.
        [[nodiscard]] uint8_t read8(uint32_t address) const
        {
            const uint32_t phys = address & PhysicalMask;
            return phys < RamSize ? m_ram[phys] : read8Slow(address);
        }
        [[nodiscard]] uint16_t read16(uint32_t address) const
        {
            const uint32_t phys = address & PhysicalMask;
            if (phys + 1u < RamSize)
            {
                uint16_t value;
                std::memcpy(&value, m_ram.data() + phys, sizeof(value));
                return value;
            }
            return read16Slow(address);
        }
        [[nodiscard]] uint32_t read32(uint32_t address) const
        {
            const uint32_t phys = address & PhysicalMask;
            if ((phys & 3u) == 0u && phys + 3u < RamSize)
            {
                uint32_t value;
                std::memcpy(&value, m_ram.data() + phys, sizeof(value));
                return value;
            }
            return read32Slow(address);
        }
        // PS2X_IOP_RAM_PAGE_PROBE=1 (presence; default OFF): count writes per
        // 4KB page since the last captureState for the e-2 page-diff probe.
        // Observation only: counters are host-side diagnostics, never saved or
        // restored, so determinism is unaffected.
        void notePageWrite(uint32_t phys) const
        {
            static const bool enabled = std::getenv("PS2X_IOP_RAM_PAGE_PROBE") != nullptr;
            if (enabled && m_pageProbeCounts.size() == RamSize / 4096u)
            {
                ++m_pageProbeCounts[phys >> 12u];
                ++m_pageProbeTotalWrites;
            }
        }
        // PS2X_IOP_RAM_PAGE_DIFF: default ON since 2026-12-20 (rollback =0).
        // Mark the 4 KB page containing phys dirty so captureState copies only
        // dirty pages. Consumed (cleared) by captureState; restore resets the
        // set, keeping save decisions deterministic under re-sim.
        void notePageDirty(uint32_t phys) const
        {
            static const bool enabled = []()
            {
                const char *v = std::getenv("PS2X_IOP_RAM_PAGE_DIFF");
                return !(v != nullptr && v[0] == '0' && v[1] == '\0');
            }();
            if (enabled && m_pageDirty.size() == RamSize / 4096u)
            {
                const uint32_t page = phys >> 12u;
                if (!m_pageDirty[page])
                {
                    m_pageDirty[page] = 1u;
                    ++m_pageDirtyCount;
                }
            }
        }
        // PS2X_REMAINDER_F1 fast-path twin of markOwned (default ON since
        // user decision 2026-12-20 21:00 JST): set m_ownedDirty only on an
        // actual 0->1 bitmap transition; =0 keeps the unconditional flag
        // (bit-identical legacy behavior).
        void markOwnedFast(uint32_t phys, size_t n)
        {
            static const bool f1 = [] {
                const char *e = std::getenv("PS2X_REMAINDER_F1");
                return !(e != nullptr && e[0] == '0' && e[1] == '\0');
            }();
            if (f1)
            {
                uint8_t *const beg = m_owned.data() + phys;
                bool changed = false;
                for (size_t i = 0; i < n; ++i)
                {
                    if (beg[i] != 1u)
                    {
                        beg[i] = 1u;
                        changed = true;
                    }
                }
                if (changed)
                {
                    m_ownedDirty = true;
                }
            }
            else
            {
                std::memset(m_owned.data() + phys, 1, n);
                m_ownedDirty = true;
            }
        }
        void write8(uint32_t address, uint8_t value)
        {
            const uint32_t phys = address & PhysicalMask;
            if (phys < RamSize)
            {
                m_ram[phys] = value;
                markOwnedFast(phys, 1u);
                notePageWrite(phys);
                notePageDirty(phys);
                return;
            }
            write8Slow(address, value);
        }
        void write16(uint32_t address, uint16_t value)
        {
            const uint32_t phys = address & PhysicalMask;
            if (phys + 1u < RamSize)
            {
                std::memcpy(m_ram.data() + phys, &value, sizeof(value));
                markOwnedFast(phys, 2u);
                notePageWrite(phys);
                notePageDirty(phys);
                return;
            }
            write16Slow(address, value);
        }
        void write32(uint32_t address, uint32_t value)
        {
            const uint32_t phys = address & PhysicalMask;
            if ((phys & 3u) == 0u && phys + 3u < RamSize)
            {
                std::memcpy(m_ram.data() + phys, &value, sizeof(value));
                markOwnedFast(phys, 4u);
                notePageWrite(phys);
                notePageDirty(phys);
                return;
            }
            write32Slow(address, value);
        }

        [[nodiscard]] bool readRam(uint32_t address, void *destination, size_t size) const;
        [[nodiscard]] bool writeRam(uint32_t address, const void *source, size_t size);
        [[nodiscard]] bool zeroRam(uint32_t address, size_t size);
        [[nodiscard]] bool ownsRamRange(uint32_t address, size_t size) const;
        [[nodiscard]] bool isHardwareAddress(uint32_t address) const;
        [[nodiscard]] std::string readString(uint32_t address, size_t limit = 1024u) const;

        [[nodiscard]] uint32_t allocate(uint32_t size, uint32_t alignment = 16u, std::optional<uint32_t> fixed = std::nullopt);
        [[nodiscard]] bool freeAllocation(uint32_t address);
        [[nodiscard]] uint32_t maxFreeMemory() const;
        [[nodiscard]] std::optional<Allocation> allocationContaining(uint32_t address) const;

        [[nodiscard]] uint32_t interruptStatus() const noexcept { return m_interruptStatus; }
        [[nodiscard]] uint32_t interruptMask() const noexcept { return m_interruptMask; }
        [[nodiscard]] uint32_t interruptControl() const noexcept { return m_interruptControl; }
        void setInterruptStatus(uint32_t value) noexcept { m_interruptStatus = value; }
        void setInterruptMask(uint32_t value) noexcept { m_interruptMask = value; }
        void setInterruptControl(uint32_t value) noexcept { m_interruptControl = value & 1u; }

        [[nodiscard]] std::optional<DmaStart> takeDmaStart() noexcept;
        [[nodiscard]] bool hasDmaStart() const noexcept { return !m_dmaStarts.empty(); }
        // Mixes SPU2 output in emulated time and queues the IRQs and AutoDMA completions it caused.
        void mixSpu2(uint32_t frames, std::vector<int16_t> &out);
        [[nodiscard]] uint32_t spu2FramesUntilBlock() const noexcept { return m_spu2.framesUntilBlock(); }
        [[nodiscard]] IopSpu2 &spu2() noexcept { return m_spu2; }
        // Attaches a raw memory card image to a SIO2 port; a missing file is created blank on first access.
        bool attachMemoryCard(size_t port, const std::string &path);
        // Wires the host-side pad input source to the SIO2 DualShock 2 (port 0).
        void setHost(IopHost *host) noexcept { m_sio2.setHost(host); }
        [[nodiscard]] std::span<const uint8_t> ram() const noexcept { return m_ram; }
        // State snapshot for save/restore. m_ram/m_owned/m_scratch are restored in place (fixed
        // size) so IopSpu2::m_iopRam's alias stays valid; m_hwWriterPc is diagnostic and skipped.
        // skipOwned (PS2X_REMAINDER_DELTA): capture leaves out.owned empty when the bitmap is
        // unchanged (m_ownedDirty false) and consumes the flag when it copies; restore skips the
        // owned copy (inherits the live bitmap) and an empty owned vector is never assigned.
        // ownedDirty is always captured/restored (resim determinism).
        void captureState(IopMemorySnapshot &out, bool skipOwned = false) const;
        void restoreState(const IopMemorySnapshot &in, bool skipOwned = false);
        // PS2X_LOAD_CHAIN_IOP_FINAL intermediate chain deltas: apply only the
        // sequential RAM state (page-diff dirty pages / full ram) + owned
        // bitmap + ownedDirty. Scratch/hardware/allocations/sio2/spu2 are
        // absolute restores left to the final delta's full restoreState.
        void restoreRamOnly(const IopMemorySnapshot &in, bool skipOwned = false);
        // PC of the IOP instruction currently executing; stamped onto sio2 command diagnostics to attribute the poller module.
        void setHwWriterPc(uint32_t pc) noexcept { m_hwWriterPc = pc; }
        [[nodiscard]] uint32_t hwWriterPc() const noexcept { return m_hwWriterPc; }

        [[nodiscard]] static uint32_t physicalAddress(uint32_t address) noexcept;

    private:
        [[nodiscard]] uint8_t read8Slow(uint32_t address) const;
        [[nodiscard]] uint16_t read16Slow(uint32_t address) const;
        [[nodiscard]] uint32_t read32Slow(uint32_t address) const;
        void write8Slow(uint32_t address, uint8_t value);
        void write16Slow(uint32_t address, uint16_t value);
        void write32Slow(uint32_t address, uint32_t value);
        [[nodiscard]] uint32_t readHardware32(uint32_t address) const;
        void writeHardware32(uint32_t address, uint32_t value);
        void markOwned(uint32_t address, size_t size);
        void writeSio2(uint32_t address, uint32_t value);
        void runSio2Dma(uint32_t chcrAddress, uint32_t chcr);
        void queueInterrupt(int irq, uint64_t delayCycles);

        std::vector<uint8_t> m_ram;
        std::vector<uint8_t> m_owned;
        // PS2X_REMAINDER_DELTA: set when m_owned changes, consumed (cleared) when
        // a capture copies it. mutable: captureState is const and consumes the flag.
        mutable bool m_ownedDirty = false;
        // PS2X_IOP_RAM_PAGE_PROBE diagnostics (mutable: captureState is const).
        mutable std::vector<uint32_t> m_pageProbeCounts;
        mutable uint64_t m_pageProbeTotalWrites = 0;
        // PS2X_IOP_RAM_PAGE_DIFF dirty-page set (mutable: captureState is const
        // and consumes it).
        mutable std::vector<uint8_t> m_pageDirty;
        mutable uint32_t m_pageDirtyCount = 0;
        std::vector<uint8_t> m_scratch;
        std::unordered_map<uint32_t, uint32_t> m_hardware;
        std::vector<Allocation> m_allocations; // sorted by address
        uint32_t m_interruptStatus = 0;
        uint32_t m_interruptMask = 0;
        uint32_t m_interruptControl = 1;
        uint32_t m_hwWriterPc = 0;
        std::deque<DmaStart> m_dmaStarts;
        // SIO2 data reads pop its FIFO, so the controller changes even on const reads.
        mutable IopSio2 m_sio2;
        // IRQINFO and the STD data port change state on read.
        mutable IopSpu2 m_spu2;
    };
}
