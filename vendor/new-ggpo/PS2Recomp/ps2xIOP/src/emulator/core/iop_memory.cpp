#include "iop_memory.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace ps2x::iop::detail
{
    namespace
    {
        constexpr uint32_t kDmaSpu0Chcr = 0x1F8010C8u;
        constexpr uint32_t kDmaSpu1Chcr = 0x1F801508u;
        constexpr uint32_t kDmaStart = 1u << 24u;
        constexpr int kDmaSpu0Irq = 0x24;
        constexpr int kDmaSpu1Irq = 0x28;
        constexpr uint32_t kDmaSio2InChcr = 0x1F801548u;
        constexpr uint32_t kDmaSio2OutChcr = 0x1F801558u;
        constexpr int kDmaSio2InIrq = 0x2C;
        constexpr int kDmaSio2OutIrq = 0x2D;
        constexpr uint64_t kSio2TransferCycles = 64u;

        bool inputDiagEnabled()
        {
            static const bool enabled = std::getenv("PS2X_INPUT_DIAG") != nullptr;
            return enabled;
        }

        // PS2X_REMAINDER_F1 (f-1 owned transition flag; save-redesign-candidates §5.1;
        // default ON since user decision 2026-12-20 21:00 JST): set m_ownedDirty
        // only on an actual bitmap transition (0->1 or 1->0). The unconditional
        // flag makes repeated same-value writes suppress the remainder-delta
        // owned skip forever (measured: skip never fires while owned content
        // is static, 0/3000 changed frames). Cached static bool = resolved at
        // first use (session start); =0 => unchanged legacy behavior.
        bool f1TransitionFlagEnabled()
        {
            static const bool enabled = []()
            {
                const char *v = std::getenv("PS2X_REMAINDER_F1");
                return !(v != nullptr && v[0] == '0' && v[1] == '\0');
            }();
            return enabled;
        }

        // PS2X_IOP_RAM_PAGE_DIFF: default ON since 2026-12-20 (tentative default
        // by user authorization 2026-12-20 03:45/03:49; dev + judge A/B both
        // PASS, iopSubsystem -175/-189us/save). Rollback: PS2X_IOP_RAM_PAGE_DIFF=0.
        // PS2X_IOP_RAM_PAGE_PROBE (presence, default OFF): cached so the
        // writeRam/zeroRam hot paths pay one bool read, not a getenv.
        bool iopRamPageProbeEnabled()
        {
            static const bool enabled = std::getenv("PS2X_IOP_RAM_PAGE_PROBE") != nullptr;
            return enabled;
        }

        bool iopRamPageDiffEnabled()
        {
            static const bool enabled = []()
            {
                const char *v = std::getenv("PS2X_IOP_RAM_PAGE_DIFF");
                return !(v != nullptr && v[0] == '0' && v[1] == '\0');
            }();
            return enabled;
        }

        bool takeInputDiagSlot(int &remaining)
        {
            if (remaining <= 0)
                return false;
            --remaining;
            return true;
        }

        uint32_t alignUp(uint32_t value, uint32_t alignment)
        {
            return (value + alignment - 1u) & ~(alignment - 1u);
        }
    }

    IopMemory::IopMemory()
        : m_ram(RamSize), m_owned(RamSize), m_scratch(ScratchSize), m_spu2(m_ram)
    {
        reset();
    }

    void IopMemory::reset()
    {
        m_pageProbeCounts.assign(RamSize / 4096u, 0u);
        m_pageProbeTotalWrites = 0;
        // Page-diff: full state reinit => every page dirty (first capture full).
        m_pageDirty.assign(RamSize / 4096u, 1u);
        m_pageDirtyCount = RamSize / 4096u;
        std::fill(m_ram.begin(), m_ram.end(), uint8_t{0});
        std::fill(m_owned.begin(), m_owned.end(), uint8_t{0});
        m_ownedDirty = true;
        std::fill(m_scratch.begin(), m_scratch.end(), uint8_t{0});
        m_hardware.clear();
        m_allocations.clear();
        m_interruptStatus = 0;
        m_interruptMask = 0;
        m_interruptControl = 1;
        m_dmaStarts.clear();
        m_sio2.reset();
        m_spu2.reset();
    }

    void IopMemory::captureState(IopMemorySnapshot &out, bool skipOwned) const
    {
        // PS2X_IOP_RAM_PAGE_DIFF: copy only dirty 4 KB pages (probe showed
        // p99=46/512 pages in the battle window) and consume the dirty set.
        out.ramDirtyPages.clear();
        out.ramDeltaData.clear();
        if (iopRamPageDiffEnabled() &&
            m_pageDirty.size() == RamSize / 4096u)
        {
            out.ram.clear();
            for (uint32_t page = 0; page < m_pageDirty.size(); ++page)
            {
                if (m_pageDirty[page])
                {
                    out.ramDirtyPages.push_back(page);
                    out.ramDeltaData.insert(out.ramDeltaData.end(),
                                            m_ram.begin() + static_cast<size_t>(page) * 4096u,
                                            m_ram.begin() + (static_cast<size_t>(page) + 1u) * 4096u);
                }
            }
            std::fill(m_pageDirty.begin(), m_pageDirty.end(), 0u);
            m_pageDirtyCount = 0;
        }
        else
        {
            out.ram = m_ram;
        }
        out.ownedDirty = m_ownedDirty;
        if (skipOwned && !m_ownedDirty)
        {
            // PS2X_REMAINDER_DELTA: bitmap unchanged since the last consuming
            // capture; leave out.owned empty so the caller skips the 2MB copy
            // and the load side inherits the live bitmap.
            out.owned.clear();
        }
        else
        {
            out.owned = m_owned;
            m_ownedDirty = false;
        }
        out.scratch = m_scratch;
        out.hardware.clear();
        out.hardware.reserve(m_hardware.size());
        for (const auto &[address, value] : m_hardware)
            out.hardware.emplace_back(address, value);
        std::sort(out.hardware.begin(), out.hardware.end());
        out.allocations.clear();
        out.allocations.reserve(m_allocations.size());
        for (const Allocation &allocation : m_allocations)
            out.allocations.push_back(IopAllocationSnapshot{allocation.address, allocation.size});
        out.interruptStatus = m_interruptStatus;
        out.interruptMask = m_interruptMask;
        out.interruptControl = m_interruptControl;
        out.dmaStarts.clear();
        out.dmaStarts.reserve(m_dmaStarts.size());
        for (const DmaStart &dmaStart : m_dmaStarts)
            out.dmaStarts.push_back(IopDmaStartSnapshot{dmaStart.irq, dmaStart.delayCycles});
        m_sio2.captureState(out.sio2);
        m_spu2.captureState(out.spu2);
        if (iopRamPageProbeEnabled() &&
            m_pageProbeCounts.size() == RamSize / 4096u)
        {
            uint32_t pagesWritten = 0;
            uint32_t topPage = 0;
            uint32_t topCount = 0;
            for (uint32_t page = 0; page < m_pageProbeCounts.size(); ++page)
            {
                if (m_pageProbeCounts[page] > 0u)
                {
                    ++pagesWritten;
                    if (m_pageProbeCounts[page] > topCount)
                    {
                        topPage = page;
                        topCount = m_pageProbeCounts[page];
                    }
                }
            }
            std::fprintf(stderr,
                         "[iop-ram-page-probe] pages_written=%u/512 total_writes=%llu top_page=0x%x top_writes=%u\n",
                         pagesWritten,
                         static_cast<unsigned long long>(m_pageProbeTotalWrites),
                         static_cast<unsigned>(topPage << 12u), topCount);
            std::fill(m_pageProbeCounts.begin(), m_pageProbeCounts.end(), 0u);
            m_pageProbeTotalWrites = 0;
        }
    }

    void IopMemory::restoreState(const IopMemorySnapshot &in, bool skipOwned)
    {
        // PS2X_IOP_RAM_PAGE_DIFF delta captures: apply only the stored dirty
        // pages in place (alias stays valid); untouched pages inherit live RAM.
        // The dirty set is reset because capture consumed it (resim-safe).
        if (m_pageDirty.size() == RamSize / 4096u)
        {
            std::fill(m_pageDirty.begin(), m_pageDirty.end(), 0u);
            m_pageDirtyCount = 0;
        }
        if (!in.ramDirtyPages.empty())
        {
            if (in.ramDeltaData.size() == in.ramDirtyPages.size() * 4096u)
            {
                for (size_t i = 0; i < in.ramDirtyPages.size(); ++i)
                {
                    const uint32_t page = in.ramDirtyPages[i];
                    if (page < m_ram.size() / 4096u)
                    {
                        std::copy(in.ramDeltaData.begin() + i * 4096u,
                                  in.ramDeltaData.begin() + (i + 1u) * 4096u,
                                  m_ram.begin() + static_cast<size_t>(page) * 4096u);
                    }
                }
            }
            // Delta capture with no pages (empty list) falls through: live RAM
            // is already at the captured state (no writes since last capture).
        }
        else if (in.ram.empty())
        {
            // Page-diff capture with zero dirty pages: inherit live RAM.
        }
        else
        {
            // Fixed-size buffers are restored in place so IopSpu2::m_iopRam's alias stays valid.
            if (in.ram.size() == m_ram.size())
                std::copy(in.ram.begin(), in.ram.end(), m_ram.begin());
            else
                m_ram = in.ram;
        }
        if (!skipOwned && !in.owned.empty())
        {
            // PS2X_REMAINDER_DELTA: skipOwned inherits the live bitmap (remDeltaMask
            // bit0); the empty check also covers snapshots whose owned was skipped
            // (an empty vector must never be assigned into the fixed-size bitmap).
            if (in.owned.size() == m_owned.size())
                std::copy(in.owned.begin(), in.owned.end(), m_owned.begin());
            else
                m_owned = in.owned;
        }
        // The dirty flag is save/restore state so re-sim reproduces the same
        // skip decisions instead of using a stale post-rollback flag.
        m_ownedDirty = in.ownedDirty;
        if (in.scratch.size() == m_scratch.size())
            std::copy(in.scratch.begin(), in.scratch.end(), m_scratch.begin());
        else
            m_scratch = in.scratch;
        m_hardware.clear();
        for (const auto &[address, value] : in.hardware)
            m_hardware[address] = value;
        m_allocations.clear();
        m_allocations.reserve(in.allocations.size());
        for (const IopAllocationSnapshot &allocation : in.allocations)
            m_allocations.push_back(Allocation{allocation.address, allocation.size});
        m_interruptStatus = in.interruptStatus;
        m_interruptMask = in.interruptMask;
        m_interruptControl = in.interruptControl;
        m_dmaStarts.clear();
        for (const IopDmaStartSnapshot &dmaStart : in.dmaStarts)
            m_dmaStarts.push_back(DmaStart{dmaStart.irq, dmaStart.delayCycles});
        m_sio2.restoreState(in.sio2);
        m_spu2.restoreState(in.spu2);
        // m_hwWriterPc is diagnostic and re-stamped per instruction; left untouched.
    }

    void IopMemory::restoreRamOnly(const IopMemorySnapshot &in, bool skipOwned)
    {
        // Sequential RAM state only (same ram/owned application as restoreState);
        // absolute parts (scratch/hardware/allocations/sio2/spu2) are left for
        // the final delta's full restoreState.
        if (m_pageDirty.size() == RamSize / 4096u)
        {
            std::fill(m_pageDirty.begin(), m_pageDirty.end(), 0u);
            m_pageDirtyCount = 0;
        }
        if (!in.ramDirtyPages.empty())
        {
            if (in.ramDeltaData.size() == in.ramDirtyPages.size() * 4096u)
            {
                for (size_t i = 0; i < in.ramDirtyPages.size(); ++i)
                {
                    const uint32_t page = in.ramDirtyPages[i];
                    if (page < m_ram.size() / 4096u)
                    {
                        std::copy(in.ramDeltaData.begin() + i * 4096u,
                                  in.ramDeltaData.begin() + (i + 1u) * 4096u,
                                  m_ram.begin() + static_cast<size_t>(page) * 4096u);
                    }
                }
            }
        }
        else if (in.ram.empty())
        {
            // Page-diff capture with zero dirty pages: inherit live RAM.
        }
        else
        {
            if (in.ram.size() == m_ram.size())
                std::copy(in.ram.begin(), in.ram.end(), m_ram.begin());
            else
                m_ram = in.ram;
        }
        if (!skipOwned && !in.owned.empty())
        {
            if (in.owned.size() == m_owned.size())
                std::copy(in.owned.begin(), in.owned.end(), m_owned.begin());
            else
                m_owned = in.owned;
        }
        m_ownedDirty = in.ownedDirty;
    }

    uint32_t IopMemory::physicalAddress(uint32_t address) noexcept
    {
        return address & 0x1FFFFFFFu;
    }

    uint8_t IopMemory::read8Slow(uint32_t address) const
    {
        const uint32_t phys = physicalAddress(address);
        if (phys < RamSize)
            return m_ram[phys];
        if (phys >= ScratchBase && phys < ScratchBase + ScratchSize)
            return m_scratch[phys - ScratchBase];
        if (phys == IopSio2::kDataOut)
            return m_sio2.readData();
        if (IopSpu2::contains(phys))
            return static_cast<uint8_t>(m_spu2.read16(phys & ~1u) >> ((phys & 1u) * 8u));
        const uint32_t value = readHardware32(phys & ~3u);
        return static_cast<uint8_t>(value >> ((phys & 3u) * 8u));
    }

    uint16_t IopMemory::read16Slow(uint32_t address) const
    {
        const uint32_t phys = physicalAddress(address);
        if (phys + 1u < RamSize)
        {
            uint16_t value;
            std::memcpy(&value, m_ram.data() + phys, sizeof(value));
            return value;
        }
        if ((phys & 1u) == 0u && IopSpu2::contains(phys))
            return m_spu2.read16(phys);
        return static_cast<uint16_t>(read8(address) | (static_cast<uint16_t>(read8(address + 1u)) << 8u));
    }

    uint32_t IopMemory::read32Slow(uint32_t address) const
    {
        const uint32_t phys = physicalAddress(address);
        if ((phys & 3u) == 0u && phys + 3u < RamSize)
        {
            uint32_t value;
            std::memcpy(&value, m_ram.data() + phys, sizeof(value));
            return value;
        }
        if ((phys & 3u) == 0u && phys >= ScratchBase && phys + 3u < ScratchBase + ScratchSize)
        {
            uint32_t value;
            std::memcpy(&value, m_scratch.data() + (phys - ScratchBase), sizeof(value));
            return value;
        }
        if ((phys & 3u) == 0u && IopSpu2::contains(phys))
            return m_spu2.read16(phys) | (static_cast<uint32_t>(m_spu2.read16(phys + 2u)) << 16u);
        if ((phys & 3u) == 0u && isHardwareAddress(phys))
            return readHardware32(phys);

        return static_cast<uint32_t>(read8(address)) |
               (static_cast<uint32_t>(read8(address + 1u)) << 8u) |
               (static_cast<uint32_t>(read8(address + 2u)) << 16u) |
               (static_cast<uint32_t>(read8(address + 3u)) << 24u);
    }

    void IopMemory::write8Slow(uint32_t address, uint8_t value)
    {
        const uint32_t phys = physicalAddress(address);
        if (phys < RamSize)
        {
            m_ram[phys] = value;
            markOwned(phys, sizeof(value));
            return;
        }
        if (phys >= ScratchBase && phys < ScratchBase + ScratchSize)
        {
            m_scratch[phys - ScratchBase] = value;
            return;
        }
        if (phys == IopSio2::kDataIn)
        {
            m_sio2.setCallerPc(m_hwWriterPc);
            if (inputDiagEnabled())
            {
                // One-time dump of each unique sio2 caller module window so the poller's code can be disassembled offline.
                static std::vector<uint32_t> s_sio2CallerDumped;
                const uint32_t callerPhys = m_hwWriterPc & IopMemory::PhysicalMask;
                bool alreadyDumped = false;
                for (const uint32_t d : s_sio2CallerDumped)
                {
                    if (d == callerPhys)
                    {
                        alreadyDumped = true;
                        break;
                    }
                }
                if (!alreadyDumped && s_sio2CallerDumped.size() < 6u)
                {
                    s_sio2CallerDumped.push_back(callerPhys);
                    const uint32_t backOff = 0x400u;
                    const uint32_t winSize = 0x5000u;
                    const uint32_t winBase = (callerPhys >= backOff) ? (callerPhys - backOff) : 0u;
                    if (winBase + winSize <= RamSize)
                    {
                        for (uint32_t off = 0; off < winSize; off += 256u)
                        {
                            char codeHex[520];
                            size_t codeN = 0;
                            for (size_t i = 0; i < 256u && codeN + 3u < sizeof(codeHex); ++i)
                            {
                                const uint32_t a = winBase + off + static_cast<uint32_t>(i);
                                if (a >= RamSize)
                                    break;
                                codeN += static_cast<size_t>(std::snprintf(codeHex + codeN, 4, "%02X", m_ram[a]));
                            }
                            codeHex[codeN] = '\0';
                            std::printf("[input-diag:handler_code_win] srvFunc=0x%x winBase=0x%x off=0x%x bytes=%s\n",
                                        callerPhys, winBase, off, codeHex);
                        }
                    }
                }
            }
            m_sio2.writeData(value);
            return;
        }
        if (IopSpu2::contains(phys))
        {
            const uint32_t shift = (phys & 1u) * 8u;
            const uint16_t current = m_spu2.read16(phys & ~1u);
            m_spu2.write16(phys & ~1u, static_cast<uint16_t>((current & ~(0xFFu << shift)) | (static_cast<uint32_t>(value) << shift)));
            return;
        }
        const uint32_t aligned = phys & ~3u;
        uint32_t current = readHardware32(aligned);
        const uint32_t shift = (phys & 3u) * 8u;
        current = (current & ~(0xFFu << shift)) | (static_cast<uint32_t>(value) << shift);
        writeHardware32(aligned, current);
    }

    void IopMemory::write16Slow(uint32_t address, uint16_t value)
    {
        const uint32_t phys = physicalAddress(address);
        if (phys + 1u < RamSize)
        {
            std::memcpy(m_ram.data() + phys, &value, sizeof(value));
            markOwned(phys, sizeof(value));
            return;
        }
        if ((phys & 1u) == 0u && IopSpu2::contains(phys))
        {
            m_spu2.write16(phys, value);
            return;
        }
        write8(address, static_cast<uint8_t>(value));
        write8(address + 1u, static_cast<uint8_t>(value >> 8u));
    }

    void IopMemory::write32Slow(uint32_t address, uint32_t value)
    {
        const uint32_t phys = physicalAddress(address);
        if ((phys & 3u) == 0u && phys + 3u < RamSize)
        {
            std::memcpy(m_ram.data() + phys, &value, sizeof(value));
            markOwned(phys, sizeof(value));
            return;
        }
        if ((phys & 3u) == 0u && phys >= ScratchBase && phys + 3u < ScratchBase + ScratchSize)
        {
            std::memcpy(m_scratch.data() + (phys - ScratchBase), &value, sizeof(value));
            return;
        }
        if ((phys & 3u) == 0u && IopSpu2::contains(phys))
        {
            m_spu2.write16(phys, static_cast<uint16_t>(value));
            m_spu2.write16(phys + 2u, static_cast<uint16_t>(value >> 16u));
            return;
        }
        if ((phys & 3u) == 0u)
        {
            writeHardware32(phys, value);
            return;
        }
        write8(address, static_cast<uint8_t>(value));
        write8(address + 1u, static_cast<uint8_t>(value >> 8u));
        write8(address + 2u, static_cast<uint8_t>(value >> 16u));
        write8(address + 3u, static_cast<uint8_t>(value >> 24u));
    }

    bool IopMemory::readRam(uint32_t address, void *destination, size_t size) const
    {
        const uint32_t phys = physicalAddress(address);
        if ((!destination && size != 0u) || phys > RamSize || size > RamSize - phys)
            return false;
        if (size != 0u)
            std::memcpy(destination, m_ram.data() + phys, size);
        return true;
    }

    bool IopMemory::writeRam(uint32_t address, const void *source, size_t size)
    {
        const uint32_t phys = physicalAddress(address);
        if ((!source && size != 0u) || phys > RamSize || size > RamSize - phys)
            return false;
        if (size != 0u)
        {
            std::memcpy(m_ram.data() + phys, source, size);
            markOwned(phys, size);
            if (iopRamPageProbeEnabled() &&
                m_pageProbeCounts.size() == RamSize / 4096u)
            {
                for (uint32_t page = phys >> 12u;
                     page <= (phys + static_cast<uint32_t>(size) - 1u) >> 12u; ++page)
                {
                    ++m_pageProbeCounts[page];
                }
                m_pageProbeTotalWrites += size;
            }
            if (iopRamPageDiffEnabled() &&
                m_pageDirty.size() == RamSize / 4096u)
            {
                for (uint32_t page = phys >> 12u;
                     page <= (phys + static_cast<uint32_t>(size) - 1u) >> 12u; ++page)
                {
                    if (!m_pageDirty[page])
                    {
                        m_pageDirty[page] = 1u;
                        ++m_pageDirtyCount;
                    }
                }
            }
        }
        return true;
    }

    bool IopMemory::zeroRam(uint32_t address, size_t size)
    {
        const uint32_t phys = physicalAddress(address);
        if (phys > RamSize || size > RamSize - phys)
            return false;
        if (size != 0u)
        {
            std::memset(m_ram.data() + phys, 0, size);
            markOwned(phys, size);
            if (iopRamPageProbeEnabled() &&
                m_pageProbeCounts.size() == RamSize / 4096u)
            {
                for (uint32_t page = phys >> 12u;
                     page <= (phys + static_cast<uint32_t>(size) - 1u) >> 12u; ++page)
                {
                    ++m_pageProbeCounts[page];
                }
                m_pageProbeTotalWrites += size;
            }
            if (iopRamPageDiffEnabled() &&
                m_pageDirty.size() == RamSize / 4096u)
            {
                for (uint32_t page = phys >> 12u;
                     page <= (phys + static_cast<uint32_t>(size) - 1u) >> 12u; ++page)
                {
                    if (!m_pageDirty[page])
                    {
                        m_pageDirty[page] = 1u;
                        ++m_pageDirtyCount;
                    }
                }
            }
        }
        return true;
    }

    bool IopMemory::ownsRamRange(uint32_t address, size_t size) const
    {
        const uint32_t phys = physicalAddress(address);
        if (phys > RamSize || size > RamSize - phys)
            return false;
        return std::all_of(m_owned.begin() + phys, m_owned.begin() + phys + size,
                           [](uint8_t value)
                           { return value != 0u; });
    }

    void IopMemory::markOwned(uint32_t address, size_t size)
    {
        if (address > RamSize || size > RamSize - address)
            return;
        if (f1TransitionFlagEnabled())
        {
            uint8_t *const beg = m_owned.data() + address;
            const bool changed = std::any_of(beg, beg + size, [](uint8_t v) { return v != 1u; });
            std::fill(beg, beg + size, uint8_t{1});
            if (changed)
            {
                m_ownedDirty = true;
            }
        }
        else
        {
            std::fill(m_owned.begin() + address, m_owned.begin() + address + size, uint8_t{1});
            m_ownedDirty = true;
        }
    }

    bool IopMemory::isHardwareAddress(uint32_t address) const
    {
        const uint32_t phys = physicalAddress(address);
        return (phys >= HardwareBase && phys < HardwareEnd) ||
               (phys >= Spu2Base && phys < Spu2End) ||
               (phys >= SifBase && phys < SifEnd);
    }

    uint32_t IopMemory::readHardware32(uint32_t address) const
    {
        if (IopSio2::contains(address))
            return m_sio2.read32(address);
        const auto value = m_hardware.find(address);
        if (value != m_hardware.end())
            return value->second;
        switch (address)
        {
        case 0x1F801070u:
            return m_interruptStatus;
        case 0x1F801074u:
            return m_interruptMask;
        case 0x1F801078u:
            return m_interruptControl;
        default:
            return 0u;
        }
    }

    void IopMemory::writeHardware32(uint32_t address, uint32_t value)
    {
        switch (address)
        {
        case 0x1F801070u:
            m_interruptStatus &= value;
            return;
        case 0x1F801074u:
            m_interruptMask = value;
            return;
        case 0x1F801078u:
            m_interruptControl = value & 1u;
            return;
        default:
            break;
        }

        if (IopSio2::contains(address))
        {
            writeSio2(address, value);
            return;
        }

        m_hardware[address] = value;
        if (address == kDmaSio2InChcr || address == kDmaSio2OutChcr)
        {
            runSio2Dma(address, value);
            return;
        }
        if (address != kDmaSpu0Chcr && address != kDmaSpu1Chcr)
            return;
        if ((value & kDmaStart) == 0u)
        {
            // Clearing STR aborts the channel, which is how a driver stops a looping block transfer.
            m_spu2.stopAutoDma(address == kDmaSpu1Chcr ? 1u : 0u);
            return;
        }

        const bool secondCore = address == kDmaSpu1Chcr;
        const uint32_t core = secondCore ? 1u : 0u;
        const uint32_t blockControlAddress = address - sizeof(uint32_t);
        const uint32_t madrAddress = address - 2u * sizeof(uint32_t);
        uint32_t blockControl = 0u;
        if (const auto current = m_hardware.find(blockControlAddress); current != m_hardware.end())
            blockControl = current->second;
        uint32_t madr = 0u;
        if (const auto current = m_hardware.find(madrAddress); current != m_hardware.end())
            madr = current->second;
        const uint32_t wordsPerBlock = std::max<uint32_t>(blockControl & 0xFFFFu, 1u);
        const uint32_t blockCount = std::max<uint32_t>(blockControl >> 16u, 1u);
        const uint64_t transferWords = static_cast<uint64_t>(wordsPerBlock) * blockCount;
        const bool toSpu = (value & 1u) != 0u;
        if (!m_spu2.startDma(core, madr, static_cast<uint32_t>(transferWords * 4u), toSpu))
            return; // AutoDMA keeps CHCR busy until playback has drained it

        m_hardware[address] = value & ~kDmaStart;
        queueInterrupt(secondCore ? kDmaSpu1Irq : kDmaSpu0Irq, std::max<uint64_t>(transferWords * 2u, 64u));
    }

    void IopMemory::mixSpu2(uint32_t frames, std::vector<int16_t> &out)
    {
        m_spu2.generate(frames, out);
        for (uint32_t core = 0; core < 2u; ++core)
        {
            const uint32_t chcr = core == 0u ? kDmaSpu0Chcr : kDmaSpu1Chcr;
            const auto control = m_hardware.find(chcr);
            if (control == m_hardware.end() || (control->second & kDmaStart) == 0u)
                continue;
            // libsd reports AutoDMA progress from MADR.
            m_hardware[chcr - 2u * sizeof(uint32_t)] = m_spu2.autoDmaAddress(core);
        }
        const uint32_t events = m_spu2.takeEvents();
        if ((events & IopSpu2::EventIrq) != 0u)
            queueInterrupt(IopSpu2::kIrq, 0u);
        if ((events & IopSpu2::EventDmaDone0) != 0u)
        {
            m_hardware[kDmaSpu0Chcr] &= ~kDmaStart;
            queueInterrupt(kDmaSpu0Irq, 0u);
        }
        if ((events & IopSpu2::EventDmaDone1) != 0u)
        {
            m_hardware[kDmaSpu1Chcr] &= ~kDmaStart;
            queueInterrupt(kDmaSpu1Irq, 0u);
        }
    }

    void IopMemory::queueInterrupt(int irq, uint64_t delayCycles)
    {
        m_dmaStarts.push_back(DmaStart{irq, delayCycles});
    }

    std::optional<IopMemory::DmaStart> IopMemory::takeDmaStart() noexcept
    {
        if (m_dmaStarts.empty())
            return std::nullopt;
        const DmaStart result = m_dmaStarts.front();
        m_dmaStarts.pop_front();
        return result;
    }

    bool IopMemory::attachMemoryCard(size_t port, const std::string &path)
    {
        m_sio2.card(port).attach(path);
        return true;
    }

    void IopMemory::writeSio2(uint32_t address, uint32_t value)
    {
        m_sio2.write32(address, value);
        if (m_sio2.takeInterrupt())
        {
            if (inputDiagEnabled())
            {
                static int remaining = 32;
                if (takeInputDiagSlot(remaining))
                    std::printf("[input-diag:sio2_irq_queue] irq=17 address=0x%08x value=0x%08x delay=%llu\n",
                                address, value, static_cast<unsigned long long>(kSio2TransferCycles));
            }
            queueInterrupt(IopSio2::kIrq, kSio2TransferCycles);
        }
    }

    void IopMemory::runSio2Dma(uint32_t chcrAddress, uint32_t chcr)
    {
        if ((chcr & kDmaStart) == 0u)
            return;
        const uint32_t madrAddress = chcrAddress - 8u;
        const uint32_t bcr = readHardware32(chcrAddress - 4u);
        uint32_t madr = readHardware32(madrAddress) & 0x1FFFFFu;
        const size_t blockSize = static_cast<size_t>(bcr & 0xFFFFu) * 4u;
        const size_t size = blockSize * std::max<uint32_t>(bcr >> 16u, 1u);
        if (inputDiagEnabled())
        {
            static int remaining = 64;
            if (takeInputDiagSlot(remaining))
                std::printf("[input-diag:sio2_dma] chcr=0x%08x dir=%s madr=0x%08x bcr=0x%08x blockSize=%zu size=%zu irq=%d\n",
                            chcrAddress, chcrAddress == kDmaSio2InChcr ? "in" : "out", madr, bcr, blockSize, size,
                            chcrAddress == kDmaSio2InChcr ? kDmaSio2InIrq : kDmaSio2OutIrq);
        }
        if (madr + size <= RamSize)
        {
            if (chcrAddress == kDmaSio2InChcr)
            {
                m_sio2.setCallerPc(m_hwWriterPc);
                m_sio2.dmaIn(m_ram.data() + madr, size, blockSize);
            }
            else
            {
                m_sio2.dmaOut(m_ram.data() + madr, size);
                markOwned(madr, size);
            }
            madr += static_cast<uint32_t>(size);
        }
        m_hardware[madrAddress] = madr;
        m_hardware[chcrAddress] = chcr & ~kDmaStart;
        queueInterrupt(chcrAddress == kDmaSio2InChcr ? kDmaSio2InIrq : kDmaSio2OutIrq, std::max<uint64_t>(size / 4u, 64u));
    }

    uint32_t IopMemory::allocate(uint32_t size, uint32_t alignment, std::optional<uint32_t> fixed)
    {
        size = alignUp(std::max(size, 1u), 16u);
        alignment = std::max<uint32_t>(alignment, 4u);
        uint32_t address = 0u;
        if (fixed)
        {
            address = *fixed;
            if (address < HeapBase || address > HeapLimit || size > HeapLimit - address)
                return 0u;
            for (const auto &block : m_allocations)
                if (address < block.address + block.size && block.address < address + size)
                    return 0u;
        }
        else
        {
            // First fit over address-ordered blocks, so freed IRX staging buffers are reused like sysmem does.
            address = alignUp(HeapBase, alignment);
            for (const auto &block : m_allocations)
            {
                if (address < block.address && size <= block.address - address)
                    break;
                address = std::max(address, alignUp(block.address + block.size, alignment));
            }
            if (address > HeapLimit || size > HeapLimit - address)
                return 0u;
        }
        const auto position = std::lower_bound(m_allocations.begin(), m_allocations.end(), address,
                                               [](const Allocation &block, uint32_t value)
                                               { return block.address < value; });
        m_allocations.insert(position, {address, size});
        markOwned(address, size);
        return address;
    }

    bool IopMemory::freeAllocation(uint32_t address)
    {
        const auto block = std::find_if(m_allocations.begin(), m_allocations.end(),
                                        [&](const Allocation &candidate)
                                        { return candidate.address == address; });
        if (block == m_allocations.end())
            return false;
            if (f1TransitionFlagEnabled())
            {
                uint8_t *const beg = m_owned.data() + block->address;
                const bool changed = std::any_of(beg, beg + block->size, [](uint8_t v) { return v != 0u; });
                std::fill(beg, beg + block->size, uint8_t{0});
                if (changed)
                {
                    m_ownedDirty = true;
                }
            }
            else
            {
                std::fill(m_owned.begin() + block->address,
                          m_owned.begin() + block->address + block->size,
                          uint8_t{0});
                m_ownedDirty = true;
            }
        m_allocations.erase(block);
        return true;
    }

    uint32_t IopMemory::maxFreeMemory() const
    {
        uint32_t largest = 0u;
        uint32_t cursor = HeapBase;
        for (const auto &block : m_allocations)
        {
            if (block.address > cursor)
                largest = std::max(largest, block.address - cursor);
            cursor = std::max(cursor, block.address + block.size);
        }
        return cursor < HeapLimit ? std::max(largest, HeapLimit - cursor) : largest;
    }

    std::optional<IopMemory::Allocation> IopMemory::allocationContaining(uint32_t address) const
    {
        const auto block = std::find_if(m_allocations.begin(), m_allocations.end(),
                                        [&](const Allocation &candidate)
                                        {
                                            return address >= candidate.address &&
                                                   address < candidate.address + candidate.size;
                                        });
        if (block == m_allocations.end())
            return std::nullopt;
        return *block;
    }

    std::string IopMemory::readString(uint32_t address, size_t limit) const
    {
        std::string result;
        result.reserve(std::min<size_t>(limit, 64u));
        for (size_t i = 0; i < limit; ++i)
        {
            const char ch = static_cast<char>(read8(address + static_cast<uint32_t>(i)));
            if (ch == '\0')
                break;
            result.push_back(ch);
        }
        return result;
    }
}
