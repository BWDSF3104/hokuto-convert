#include "iop_sio2.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <vector>

namespace ps2x::iop::detail
{
    namespace
    {
        constexpr uint8_t kModePad = 0x01;
        constexpr uint8_t kModeMemoryCard = 0x81;

        constexpr uint32_t kRecvConnected = 0x1100u;
        constexpr uint32_t kRecvDisconnected = 0x1D100u;
        constexpr uint32_t kRecvNoDevicesMissing = 0x1000u;
        constexpr uint32_t kRecvPort2Missing = 0x2D000u;
        constexpr uint32_t kRecvOnePortOpen = 0x100u;
        constexpr uint32_t kRecvTwoPortsOpen = 0x200u;
        constexpr uint32_t kCtrlStart = 0x1u;
        constexpr uint32_t kCtrlResetFifos = 0xCu;

        bool inputDiagEnabled()
        {
            static const bool enabled = std::getenv("PS2X_INPUT_DIAG") != nullptr;
            return enabled;
        }

        bool takeInputDiagSlot(int &remaining)
        {
            if (remaining <= 0)
                return false;
            --remaining;
            return true;
        }
    }

    void IopMemoryCard::attach(const std::string &path)
    {
        if (path == m_attachedPath)
            return;
        close();
        m_attachedPath = path;
        m_openFailed = false;
    }

    bool IopMemoryCard::ensureOpen()
    {
        if (present())
            return true;
        if (m_attachedPath.empty() || m_openFailed)
            return false;
        m_openFailed = !open(m_attachedPath);
        if (m_openFailed)
            std::cerr << "[IOP] could not open or create memory card image " << m_attachedPath
                      << "; check the folder exists and is writable. Slot 1 reads as empty." << std::endl;
        return !m_openFailed;
    }

    bool IopMemoryCard::open(const std::string &path)
    {
        close();
        std::error_code ec;
        const size_t expected = static_cast<size_t>(kRawPageSize) * kPageCount;
        if (!std::filesystem::exists(path, ec))
        {
            // A new card is blank flash; the game formats it like a fresh retail card.
            std::ofstream create(path, std::ios::binary);
            if (!create)
                return false;
            const std::vector<uint8_t> blank(expected, 0xFFu);
            create.write(reinterpret_cast<const char *>(blank.data()), static_cast<std::streamsize>(blank.size()));
            if (!create)
                return false;
        }

        m_file.open(path, std::ios::binary | std::ios::in | std::ios::out);
        if (!m_file)
            return false;
        m_image.assign(expected, 0xFFu);
        m_file.read(reinterpret_cast<char *>(m_image.data()), static_cast<std::streamsize>(m_image.size()));
        m_file.clear();
        m_path = path;
        terminator = 0x55;
        m_transferAddress = 0;
        return true;
    }

    void IopMemoryCard::close()
    {
        if (m_file.is_open())
            m_file.close();
        m_image.clear();
        m_path.clear();
    }

    void IopMemoryCard::setSector(uint32_t page) noexcept
    {
        m_transferAddress = static_cast<size_t>(page) * kRawPageSize;
    }

    void IopMemoryCard::read(uint8_t *destination, size_t size)
    {
        for (size_t i = 0; i < size; ++i)
        {
            const size_t offset = m_transferAddress + i;
            destination[i] = offset < m_image.size() ? m_image[offset] : 0xFFu;
        }
        m_transferAddress += size;
    }

    void IopMemoryCard::write(const uint8_t *source, size_t size)
    {
        const size_t start = std::min(m_transferAddress, m_image.size());
        const size_t count = std::min(size, m_image.size() - start);
        for (size_t i = 0; i < count; ++i)
            m_image[start + i] &= source[i];
        flush(start, count);
        m_transferAddress += size;
    }

    void IopMemoryCard::eraseBlock()
    {
        const size_t blockBytes = static_cast<size_t>(kRawPageSize) * kPagesPerBlock;
        const size_t start = std::min(m_transferAddress, m_image.size());
        const size_t count = std::min(blockBytes, m_image.size() - start);
        std::fill_n(m_image.begin() + static_cast<std::ptrdiff_t>(start), count, uint8_t{0xFFu});
        flush(start, count);
    }

    void IopMemoryCard::flush(size_t offset, size_t size)
    {
        if (!m_file.is_open() || size == 0u)
            return;
        m_file.seekp(static_cast<std::streamoff>(offset));
        m_file.write(reinterpret_cast<const char *>(m_image.data() + offset), static_cast<std::streamsize>(size));
        m_file.flush();
    }

    void IopMemoryCard::captureState(IopMemoryCardSnapshot &out) const
    {
        out.path = m_path;
        out.attachedPath = m_attachedPath;
        out.openFailed = m_openFailed;
        out.image = m_image;
        out.transferAddress = m_transferAddress;
        out.terminator = terminator;
    }

    void IopMemoryCard::restoreState(const IopMemoryCardSnapshot &in)
    {
        close();
        m_attachedPath = in.attachedPath;
        m_openFailed = in.openFailed;
        m_path = in.path;
        m_image = in.image;
        m_transferAddress = in.transferAddress;
        terminator = in.terminator;
        // m_file is a host resource and is not snapshotted. Reopen the backing file for later
        // flush() writes without re-reading the image (the snapshot is authoritative). If the file
        // cannot be reopened, flush() stays a no-op and the restored RAM image remains correct.
        if (!m_image.empty() && !m_path.empty())
            m_file.open(m_path, std::ios::binary | std::ios::in | std::ios::out);
    }

    void IopSio2::reset()
    {
        m_send3.fill(0u);
        m_send1.fill(0u);
        m_send2.fill(0u);
        m_ctrl = 0x3BCu;
        m_recv1 = kRecvDisconnected;
        m_recv2 = 0xFu;
        m_recv3 = 0u;
        m_unknown278 = 0u;
        m_unknown27c = 0u;
        m_istat = 0u;
        m_interruptPending = false;
        m_fifoOut.clear();
        m_port = 0;
        m_pad.reset();
        softReset();
    }

    void IopSio2::captureState(IopSio2Snapshot &out) const
    {
        out.send3 = m_send3;
        out.send1 = m_send1;
        out.send2 = m_send2;
        out.ctrl = m_ctrl;
        out.recv1 = m_recv1;
        out.recv2 = m_recv2;
        out.recv3 = m_recv3;
        out.unknown278 = m_unknown278;
        out.unknown27c = m_unknown27c;
        out.istat = m_istat;
        out.interruptPending = m_interruptPending;
        out.fifoIn.assign(m_fifoIn.begin(), m_fifoIn.end());
        out.fifoOut.assign(m_fifoOut.begin(), m_fifoOut.end());
        out.queuePosition = m_queuePosition;
        out.commandLength = m_commandLength;
        out.dmaBlockSize = m_dmaBlockSize;
        out.port = m_port;
        out.queueRead = m_queueRead;
        out.queueComplete = m_queueComplete;
        for (size_t i = 0; i < m_cards.size(); ++i)
            m_cards[i].captureState(out.cards[i]);
        m_pad.captureState(out.pad);
    }

    void IopSio2::restoreState(const IopSio2Snapshot &in)
    {
        m_send3 = in.send3;
        m_send1 = in.send1;
        m_send2 = in.send2;
        m_ctrl = in.ctrl;
        m_recv1 = in.recv1;
        m_recv2 = in.recv2;
        m_recv3 = in.recv3;
        m_unknown278 = in.unknown278;
        m_unknown27c = in.unknown27c;
        m_istat = in.istat;
        m_interruptPending = in.interruptPending;
        m_fifoIn.assign(in.fifoIn.begin(), in.fifoIn.end());
        m_fifoOut.assign(in.fifoOut.begin(), in.fifoOut.end());
        m_queuePosition = in.queuePosition;
        m_commandLength = in.commandLength;
        m_dmaBlockSize = in.dmaBlockSize;
        m_port = in.port;
        m_queueRead = in.queueRead;
        m_queueComplete = in.queueComplete;
        for (size_t i = 0; i < m_cards.size(); ++i)
            m_cards[i].restoreState(in.cards[i]);
        m_pad.restoreState(in.pad);
        // m_callerPc is diagnostic and re-stamped per command; left untouched.
    }

    void IopSio2::softReset()
    {
        m_queueRead = false;
        m_queuePosition = 0;
        m_commandLength = 0;
        m_dmaBlockSize = 0;
        m_queueComplete = false;
        m_fifoIn.clear();
        m_recv1 = 0u;
    }

    uint32_t IopSio2::read32(uint32_t address)
    {
        const uint32_t offset = address - kBase;
        if (offset < 0x40u)
            return m_send3[offset / 4u];
        if (offset < 0x60u)
            return (offset & 4u) != 0u ? m_send2[(offset - 0x40u) / 8u] : m_send1[(offset - 0x40u) / 8u];
        switch (address)
        {
        case kDataOut:
        {
            const uint32_t v = readData();
            if (inputDiagEnabled())
            {
                static int remaining = 200;
                if (takeInputDiagSlot(remaining))
                    std::printf("[input-diag:sio2_read] address=0x%08x value=0x%08x\n", address, v);
            }
            return v;
        }
        case 0x1F808268u:
            return m_ctrl;
        case 0x1F80826Cu:
            if (inputDiagEnabled())
            {
                static int remaining = 200;
                if (takeInputDiagSlot(remaining))
                    std::printf("[input-diag:sio2_read] address=0x%08x value=0x%08x\n", address, m_recv1);
            }
            return m_recv1;
        case 0x1F808270u:
            return m_recv2;
        case 0x1F808274u:
            return m_recv3;
        case 0x1F808278u:
            return m_unknown278;
        case 0x1F80827Cu:
            return m_unknown27c;
        case 0x1F808280u:
            if (inputDiagEnabled())
            {
                static int remaining = 200;
                if (takeInputDiagSlot(remaining))
                    std::printf("[input-diag:sio2_read] address=0x%08x value=0x%08x\n", address, m_istat);
            }
            return m_istat;
        default:
            return 0u;
        }
    }

    void IopSio2::write32(uint32_t address, uint32_t value)
    {
        const uint32_t offset = address - kBase;
        if (offset < 0x40u)
        {
            m_send3[offset / 4u] = value;
            if (inputDiagEnabled())
            {
                static int remaining = 32;
                if (takeInputDiagSlot(remaining))
                    std::printf("[input-diag:sio2_cmd_write] address=0x%08x value=0x%08x ctrl=0x%08x recv1=0x%08x istat=0x%08x\n",
                                address, value, m_ctrl, m_recv1, m_istat);
            }
            if (offset == 0u)
                softReset();
            return;
        }
        if (offset < 0x60u)
        {
            ((offset & 4u) != 0u ? m_send2 : m_send1)[(offset - 0x40u) / 8u] = value;
            return;
        }
        switch (address)
        {
        case kDataIn:
            writeData(static_cast<uint8_t>(value));
            break;
        case 0x1F808268u:
            if ((value & kCtrlResetFifos) != 0u)
            {
                m_fifoIn.clear();
                // A CTRL write that also sets the start bit begins the transfer whose reply is
                // already queued; clearing fifoOut there would destroy the fresh reply (guest then
                // reads 0xFF). Reset-fifos only flushes fifoOut on a non-start (pure reset) write.
                if ((value & kCtrlStart) == 0u)
                    m_fifoOut.clear();
            }
            if ((value & kCtrlStart) != 0u)
            {
                // GOW-Port reuse: arm the transfer IRQ17 unconditionally at start (the patch's
                // transferStarted), and set the busy bit. The start bit self-clears below.
                m_istat |= 1u;
                m_interruptPending = true;
                if (inputDiagEnabled())
                {
                    static int remaining = 32;
                    if (takeInputDiagSlot(remaining))
                        std::printf("[input-diag:sio2_ctrl_start] irq=17 ctrl=0x%08x recv1=0x%08x istat=0x%08x fifoOut=%zu\n",
                                    value, m_recv1, m_istat, m_fifoOut.size());
                }
            }
            m_ctrl = value & ~kCtrlStart;
            break;
        case 0x1F80826Cu:
            m_recv1 = value;
            break;
        case 0x1F808270u:
            m_recv2 = value;
            break;
        case 0x1F808274u:
            m_recv3 = value;
            break;
        case 0x1F808278u:
            m_unknown278 = value;
            break;
        case 0x1F80827Cu:
            m_unknown27c = value;
            break;
        case 0x1F808280u:
            m_istat &= ~value;
            break;
        default:
            break;
        }
    }

    bool IopSio2::takeInterrupt() noexcept
    {
        const bool pending = m_interruptPending;
        m_interruptPending = false;
        return pending;
    }

    uint8_t IopSio2::readData()
    {
        if (m_fifoOut.empty())
            return 0xFFu;
        const uint8_t value = m_fifoOut.front();
        m_fifoOut.pop_front();
        return value;
    }

    void IopSio2::writeData(uint8_t value)
    {
        if (!m_queueRead)
        {
            if (m_queuePosition >= m_send3.size())
                return;
            const uint32_t command = m_send3[m_queuePosition];
            m_port = command & 1u;
            m_commandLength = (command >> 8u) & 0x3FFu;
            m_queueRead = true;
            if (m_commandLength == 0u)
                m_queueComplete = true;
            m_fifoIn.clear();
            if (inputDiagEnabled())
            {
                static int remaining = 100000;
                if (takeInputDiagSlot(remaining))
                    std::printf("[input-diag:sio2_command_start] queue=%zu port=%u length=%zu descriptor=0x%08x ctrl=0x%08x recv1=0x%08x istat=0x%08x dmaBlockSize=%zu caller=0x%08x\n",
                                m_queuePosition, m_port, m_commandLength, command, m_ctrl, m_recv1, m_istat, m_dmaBlockSize, m_callerPc);
            }
        }
        if (m_queueComplete)
            return;

        m_fifoIn.push_back(value);
        const bool fromDma = m_dmaBlockSize != 0u;
        if ((!fromDma && m_fifoIn.size() == m_commandLength) || (fromDma && m_fifoIn.size() == m_dmaBlockSize))
        {
            m_queueRead = false;
            ++m_queuePosition;
            process();
            if (fromDma)
            {
                while (m_fifoOut.size() % m_dmaBlockSize != 0u)
                    m_fifoOut.push_back(0x00u);
            }
        }
    }

    void IopSio2::dmaIn(const uint8_t *data, size_t size, size_t blockSize)
    {
        m_dmaBlockSize = blockSize;
        for (size_t i = 0; i < size; ++i)
            writeData(data[i]);
    }

    void IopSio2::dmaOut(uint8_t *data, size_t size)
    {
        for (size_t i = 0; i < size; ++i)
            data[i] = readData();
    }

    void IopSio2::process()
    {
        const uint8_t mode = m_fifoIn.front();
        m_fifoIn.pop_front();
        const uint8_t command = m_fifoIn.empty() ? 0u : m_fifoIn.front();
        if (inputDiagEnabled())
        {
            static int remaining = 100000;
            if (takeInputDiagSlot(remaining))
                std::printf("[input-diag:sio2_process] mode=0x%02x command=0x%02x port=%u fifoIn=%zu fifoOut=%zu recv1=0x%08x ctrl=0x%08x istat=0x%08x\n",
                            mode, command, m_port, m_fifoIn.size(), m_fifoOut.size(), m_recv1, m_ctrl, m_istat);
        }
        if (mode == kModeMemoryCard)
        {
            memoryCard();
            return;
        }

        if (mode == kModePad)
        {
            pad();
            return;
        }

        // Multitaps and infrared have nothing attached.
        m_recv1 = kRecvDisconnected;
        m_fifoOut.push_back(0xFFu);
        while (!m_fifoIn.empty())
        {
            m_fifoIn.pop_front();
            m_fifoOut.push_back(0xFFu);
        }
    }

    void IopSio2::pad()
    {
        // RECV1 is rebuilt per packet: bits 8-9 count the pad ports addressed, 0x1000 is always set,
        // and a missing controller adds 0x1D000 (port 0) or 0x2D000 (port 1).
        if ((m_recv1 & kRecvOnePortOpen) != 0u)
            m_recv1 = (m_recv1 & ~kRecvOnePortOpen) | kRecvTwoPortsOpen;
        else
            m_recv1 |= kRecvOnePortOpen;
        m_recv1 |= kRecvNoDevicesMissing;
        // First reply byte matches PCSX2 PadDualshock2::SendCommandByte case 0 (0x00), not 0xFF.
        m_fifoOut.push_back(0x00u);
        // Port mapping (consumption-side branch A): port 1 pad-mode transfers also answer with the
        // same DS2 response generation as port 0. Response format / wait / scheduler / dispatch unchanged.
        m_pad.transfer(m_fifoIn, m_fifoOut, m_callerPc, m_port);
        if (inputDiagEnabled())
        {
            static int remaining = 100000;
            if (takeInputDiagSlot(remaining))
            {
                char hex[512];
                size_t n = 0;
                for (const uint8_t b : m_fifoOut)
                {
                    if (n + 3 > sizeof(hex) - 1)
                    {
                        break;
                    }
                    n += static_cast<size_t>(std::snprintf(hex + n, 4, "%02X", b));
                }
                hex[n] = '\0';
                std::printf("[input-diag:sio2_reply] port=%u len=%zu recv1=0x%08x istat=0x%08x bytes=%s\n",
                            m_port, m_fifoOut.size(), m_recv1, m_istat, hex);
            }
        }
        m_fifoIn.clear();
        // Transfer complete: hardware drops the busy/interrupt ISTAT bit when the transfer ends.
        // Provide that completion transition so a guest polling ISTAT for completion sees it.
        m_istat &= ~1u;
        // GOW-Port reuse: transfer-complete signaling follows the patch's faithful hardware model.
        // IRQ17 is armed at CTRL start (above) and the guest clears ISTAT via write-1-to-clear, so
        // the reply is consumed on the guest's own schedule. The previous padfix band-aids (busy-bit
        // clear + IRQ arm here) were speculative against the latch-based model and are removed.
    }

    void IopDualShock2::reset() noexcept
    {
        // Reset pad state but keep the host wiring (set once at emulator init).
        m_analog = false;
        m_config = false;
        m_pressure = false;
        m_vibrationMap = {0x00, 0x01, 0xFF, 0xFF, 0xFF, 0xFF};
    }

    void IopDualShock2::captureState(IopDualShock2Snapshot &out) const
    {
        out.analog = m_analog;
        out.config = m_config;
        out.pressure = m_pressure;
        out.vibrationMap = m_vibrationMap;
    }

    void IopDualShock2::restoreState(const IopDualShock2Snapshot &in)
    {
        m_analog = in.analog;
        m_config = in.config;
        m_pressure = in.pressure;
        m_vibrationMap = in.vibrationMap;
        // m_host wiring is preserved (set once at init, not part of the snapshot).
    }

    uint8_t IopDualShock2::modeId() const noexcept
    {
        if (m_config)
            return 0xF3u;
        if (!m_analog)
            return 0x41u;
        return m_pressure ? 0x79u : 0x73u;
    }

    void IopDualShock2::transfer(const std::deque<uint8_t> &command, std::deque<uint8_t> &reply, uint32_t callerPc, uint32_t port)
    {
        // Replies follow the DualShock 2 protocol: mode id, 0x5A, then command data. Buttons are active low.
        const auto arg = [&command](size_t index) -> uint8_t
        { return index < command.size() ? command[index] : 0u; };
        const uint8_t cmd = arg(0);
        const uint8_t id = modeId();
        std::vector<uint8_t> data;
        const auto pollData = [this, port]()
        {
            uint16_t buttons = 0xFFFFu;
            uint8_t analog[4] = {0x7Fu, 0x7Fu, 0x7Fu, 0x7Fu};
            if (m_host)
            {
                uint8_t analogOut[4] = {0x7Fu, 0x7Fu, 0x7Fu, 0x7Fu};
                // Route the polled port through to the host. This was hardcoded 0u, so a port-1 pad
                // poll answered with the port-0 controller and P2 mirrored P1 input (the enemy in
                // arcade moved with the player's pad). With one attached controller the backend now
                // reports no device for port 1, so P2 answers idle instead of mirroring.
                if (m_host->readPadState(port, buttons, analogOut))
                {
                    analog[0] = analogOut[0];
                    analog[1] = analogOut[1];
                    analog[2] = analogOut[2];
                    analog[3] = analogOut[3];
                }
                else
                {
                    buttons = 0xFFFFu;
                }
            }
            std::vector<uint8_t> state = {static_cast<uint8_t>(buttons & 0xFFu),
                                          static_cast<uint8_t>(buttons >> 8)};
            if (m_analog || m_config)
                state.insert(state.end(), {analog[0], analog[1], analog[2], analog[3]});
            if (m_pressure && !m_config)
                state.insert(state.end(), 12u, 0x00u);
            return state;
        };

        switch (cmd)
        {
        case 0x42: // poll
            data = pollData();
            if (inputDiagEnabled())
            {
                static int remaining = 100000;
                if (takeInputDiagSlot(remaining))
                    std::printf("[input-diag:ds2_poll] cmd=0x42 mode=0x%02x analog=%d config=%d pressure=%d buttons=0x%02x%02x host=%d caller=0x%08x\n",
                                modeId(), m_analog ? 1 : 0, m_config ? 1 : 0, m_pressure ? 1 : 0,
                                data.size() >= 2 ? data[0] : 0xFFu, data.size() >= 3 ? data[1] : 0xFFu,
                                m_host ? 1 : 0, callerPc);
            }
            break;
        case 0x43: // enter or leave config mode
            data = m_config ? std::vector<uint8_t>(6u, 0x00u) : pollData();
            m_config = arg(2) == 1u;
            break;
        default:
            if (!m_config)
            {
                // Outside config mode only polling is answered; the rest reads like a poll.
                data = pollData();
                break;
            }
            switch (cmd)
            {
            case 0x40:
                data = {0x00, 0x00, 0x02, 0x00, 0x00, 0x5A};
                break;
            case 0x41: // which buttons report pressure
                data = m_analog ? std::vector<uint8_t>{0xFF, 0xFF, 0x03, 0x00, 0x00, 0x5A} : std::vector<uint8_t>(6u, 0x00u);
                break;
            case 0x44: // set analog mode
                m_analog = arg(2) == 1u;
                if (!m_analog)
                    m_pressure = false;
                data = std::vector<uint8_t>(6u, 0x00u);
                break;
            case 0x45: // model and current mode
                data = {0x03, 0x02, static_cast<uint8_t>(m_analog ? 0x01 : 0x00), 0x02, 0x01, 0x00};
                break;
            case 0x46:
                data = arg(2) == 0u ? std::vector<uint8_t>{0x00, 0x00, 0x01, 0x02, 0x00, 0x0A}
                                    : std::vector<uint8_t>{0x00, 0x00, 0x01, 0x01, 0x01, 0x14};
                break;
            case 0x47:
                data = {0x00, 0x00, 0x02, 0x00, 0x01, 0x00};
                break;
            case 0x4C:
                data = arg(2) == 0u ? std::vector<uint8_t>{0x00, 0x00, 0x00, 0x04, 0x00, 0x00}
                                    : std::vector<uint8_t>{0x00, 0x00, 0x00, 0x07, 0x00, 0x00};
                break;
            case 0x4D: // vibration motor map: answer with the previous one
                data.assign(m_vibrationMap.begin(), m_vibrationMap.end());
                for (size_t i = 0; i < m_vibrationMap.size(); ++i)
                    m_vibrationMap[i] = arg(2u + i);
                break;
            case 0x4F: // enable pressure reporting
                m_pressure = m_analog;
                data = {0x00, 0x00, 0x00, 0x00, 0x00, 0x5A};
                break;
            default:
                data = std::vector<uint8_t>(6u, 0x00u);
                break;
            }
            break;
        }

        // The address byte was answered by the caller; the rest of the reply mirrors the request length.
        std::vector<uint8_t> bytes = {id, 0x5Au};
        bytes.insert(bytes.end(), data.begin(), data.end());
        for (size_t i = 0; i < command.size(); ++i)
            reply.push_back(i < bytes.size() ? bytes[i] : 0x00u);
    }

    void IopSio2::memoryCard()
    {
        IopMemoryCard &mc = m_cards[m_port];
        (void)mc.ensureOpen();
        m_recv1 = mc.present() ? kRecvConnected : kRecvDisconnected;
        const uint8_t command = m_fifoIn.front();
        m_fifoIn.pop_front();
        const uint8_t echo = mc.present() ? 0x00u : 0xFFu;
        // Reply lengths count from this command's first byte; earlier packets may still be queued.
        const size_t base = m_fifoOut.size();
        m_fifoOut.push_back(echo);
        m_fifoOut.push_back(echo);

        const auto pop = [this]() -> uint8_t
        {
            if (m_fifoIn.empty())
                return 0u;
            const uint8_t value = m_fifoIn.front();
            m_fifoIn.pop_front();
            return value;
        };
        // Most replies are zero padding ending in 0x2B and the terminator byte.
        const auto finish = [this, &mc, base](size_t length)
        {
            while (m_fifoOut.size() - base + 2u < length)
                m_fifoOut.push_back(0x00u);
            m_fifoOut.push_back(0x2Bu);
            m_fifoOut.push_back(mc.terminator);
        };

        if (!mc.present())
        {
            while (!m_fifoIn.empty())
            {
                m_fifoIn.pop_front();
                m_fifoOut.push_back(0xFFu);
            }
            return;
        }

        switch (command)
        {
        case 0x11: // probe
        case 0x12:
        case 0x81: // read/write end
            finish(4);
            break;
        case 0x21: // set erase sector
        case 0x22: // set write sector
        case 0x23: // set read sector
        {
            uint32_t page = 0;
            for (int i = 0; i < 4; ++i)
                page |= static_cast<uint32_t>(pop()) << (8 * i);
            (void)pop(); // XOR checksum of the address bytes
            mc.setSector(page);
            finish(9);
            break;
        }
        case 0x26: // get specs: page size, erase block size, page count, XOR
        {
            const uint8_t specs[8] = {
                static_cast<uint8_t>(IopMemoryCard::kPageSize), static_cast<uint8_t>(IopMemoryCard::kPageSize >> 8),
                static_cast<uint8_t>(IopMemoryCard::kPagesPerBlock), static_cast<uint8_t>(IopMemoryCard::kPagesPerBlock >> 8),
                static_cast<uint8_t>(IopMemoryCard::kPageCount), static_cast<uint8_t>(IopMemoryCard::kPageCount >> 8),
                static_cast<uint8_t>(IopMemoryCard::kPageCount >> 16), static_cast<uint8_t>(IopMemoryCard::kPageCount >> 24)};
            uint8_t checksum = 0;
            m_fifoOut.push_back(0x2Bu);
            for (const uint8_t value : specs)
            {
                checksum ^= value;
                m_fifoOut.push_back(value);
            }
            m_fifoOut.push_back(checksum);
            m_fifoOut.push_back(mc.terminator);
            break;
        }
        case 0x27: // set terminator
            mc.terminator = pop();
            m_fifoOut.push_back(0x00u);
            m_fifoOut.push_back(0x2Bu);
            m_fifoOut.push_back(mc.terminator);
            break;
        case 0x28: // get terminator
            m_fifoOut.push_back(0x2Bu);
            m_fifoOut.push_back(mc.terminator);
            m_fifoOut.push_back(mc.terminator);
            break;
        case 0x42: // write data
        {
            m_fifoOut.push_back(0x00u);
            m_fifoOut.push_back(0x2Bu);
            const uint8_t length = pop();
            std::vector<uint8_t> data(length);
            uint8_t checksum = 0;
            for (uint8_t &value : data)
            {
                value = pop();
                checksum ^= value;
                m_fifoOut.push_back(0x00u);
            }
            mc.write(data.data(), data.size());
            m_fifoOut.push_back(checksum);
            m_fifoOut.push_back(mc.terminator);
            break;
        }
        case 0x43: // read data
        {
            const uint8_t length = pop();
            m_fifoOut.push_back(0x00u);
            m_fifoOut.push_back(0x2Bu);
            std::vector<uint8_t> data(length);
            mc.read(data.data(), data.size());
            uint8_t checksum = 0;
            for (const uint8_t value : data)
            {
                checksum ^= value;
                m_fifoOut.push_back(value);
            }
            m_fifoOut.push_back(checksum);
            m_fifoOut.push_back(mc.terminator);
            break;
        }
        case 0x82: // erase block
            mc.eraseBlock();
            finish(4);
            break;
        case 0xBF:
            finish(5);
            break;
        case 0xF0: // MagicGate authentication; the card side only echoes or XORs
        {
            const uint8_t step = pop();
            switch (step)
            {
            case 0x01: case 0x02: case 0x04: case 0x0F: case 0x11: case 0x13:
            {
                m_fifoOut.push_back(0x00u);
                m_fifoOut.push_back(0x2Bu);
                uint8_t checksum = 0;
                for (int i = 0; i < 8; ++i)
                {
                    checksum ^= pop();
                    m_fifoOut.push_back(0x00u);
                }
                m_fifoOut.push_back(checksum);
                m_fifoOut.push_back(mc.terminator);
                break;
            }
            case 0x06: case 0x07: case 0x0B:
                finish(14);
                break;
            default:
                finish(5);
                break;
            }
            break;
        }
        case 0xF3: // reset authentication
            mc.terminator = 0x55;
            finish(5);
            break;
        case 0xF7:
            finish(5);
            break;
        default:
            break;
        }
    }
}
