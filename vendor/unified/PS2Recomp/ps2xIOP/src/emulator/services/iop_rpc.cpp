#include "iop_rpc.h"

#include "../core/iop_cpu.h"
#include "../core/iop_kernel.h"
#include "../core/iop_memory.h"
#include "ps2x/iop/iop_host.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <vector>

namespace ps2x::iop::detail
{
    namespace
    {
        bool iopRpcDiag()
        {
            static const bool on = std::getenv("PS2X_INPUT_DIAG") != nullptr;
            return on;
        }
    }

    IopRpcBridge::IopRpcBridge(IopHost &host, IopMemory &memory, IopKernel &kernel) noexcept
        : m_host(host), m_memory(memory), m_kernel(kernel)
    {
    }

    void IopRpcBridge::captureState(IopRpcSnapshot &out) const
    {
        out.servers.clear();
        out.servers.reserve(m_servers.size());
        for (const auto &[sid, server] : m_servers)
            out.servers.push_back(IopRpcServerSnapshot{sid, server.serverData, server.function, server.gp,
                                                       server.buffer, server.callback, server.callbackBuffer,
                                                       server.queue, server.priority});
        // m_servers is an unordered_map; sort by sid for deterministic ordering.
        std::sort(out.servers.begin(), out.servers.end(),
                  [](const IopRpcServerSnapshot &a, const IopRpcServerSnapshot &b) { return a.sid < b.sid; });
        out.nextDmaId = m_nextDmaId;
        out.sifInitialized = m_sifInitialized;
    }

    void IopRpcBridge::restoreState(const IopRpcSnapshot &in)
    {
        m_servers.clear();
        for (const IopRpcServerSnapshot &server : in.servers)
            m_servers.emplace(server.sid,
                              RpcServer{server.sid, server.serverData, server.function, server.gp, server.buffer,
                                        server.callback, server.callbackBuffer, server.queue, server.priority});
        m_nextDmaId = in.nextDmaId;
        m_sifInitialized = in.sifInitialized;
    }

    void IopRpcBridge::reset()
    {
        m_servers.clear();
        m_nextDmaId = 1u;
        m_sifInitialized = false;
    }

    bool IopRpcBridge::dispatchSifManImport(uint16_t ordinal, IopCpuState &cpu)
    {
        const auto setV0 = [&](uint32_t value)
        {
            cpu.gpr[2] = value;
        };
        switch (ordinal)
        {
        case 4: // sceSifDma2Init
        case 5: // sceSifInit
            m_sifInitialized = true;
            setV0(0u);
            return true;
        case 7: // sceSifSetDma
        {
            constexpr uint32_t kDescriptorSize = 16u;
            constexpr uint32_t kMaxDescriptors = 32u;
            const uint32_t descriptorAddress = cpu.gpr[4];
            const uint32_t descriptorCount = cpu.gpr[5];
            const bool sifDiag = iopRpcDiag();
            static long sifSetDmaCalls = 0;
            static long sifSetDmaOk = 0;
            static long sifSetDmaReject = 0;
            ++sifSetDmaCalls;
            const bool sifDump = sifDiag && sifSetDmaCalls <= 200;
            if (sifDump)
                std::printf("[input-diag:sif_set_dma] pc=0x%x desc=0x%x count=%u\n", cpu.pc, descriptorAddress, descriptorCount);
            else if (sifDiag && sifSetDmaCalls % 1000 == 0)
                std::printf("[input-diag:sif_set_dma_summary] calls=%ld ok=%ld reject=%ld\n", sifSetDmaCalls, sifSetDmaOk, sifSetDmaReject);
            if (descriptorAddress == 0u || descriptorCount == 0u || descriptorCount > kMaxDescriptors)
            {
                if (sifDiag)
                {
                    ++sifSetDmaReject;
                    if (sifDump)
                        std::printf("[input-diag:sif_set_dma_reject] reason=invalid_desc\n");
                }
                setV0(0u);
                return true;
            }

            struct PendingTransfer
            {
                uint32_t source = 0u;
                uint32_t destination = 0u;
                uint32_t size = 0u;
            };

            std::array<uint32_t, kMaxDescriptors * 4u> descriptorWords{};
            const size_t descriptorBytes = static_cast<size_t>(descriptorCount) * kDescriptorSize;
            if (!m_memory.readRam(descriptorAddress, descriptorWords.data(), descriptorBytes))
            {
                if (sifDiag)
                {
                    ++sifSetDmaReject;
                    if (sifDump)
                        std::printf("[input-diag:sif_set_dma_reject] reason=read_desc desc=0x%x bytes=%u\n", descriptorAddress, static_cast<unsigned>(descriptorBytes));
                }
                setV0(0u);
                return true;
            }

            std::array<PendingTransfer, kMaxDescriptors> pending{};
            uint32_t pendingCount = 0u;
            uint32_t largestTransfer = 0u;
            for (uint32_t i = 0u; i < descriptorCount; ++i)
            {
                const uint32_t source = descriptorWords[i * 4u + 0u];
                const uint32_t destination = descriptorWords[i * 4u + 1u];
                const int32_t signedSize = static_cast<int32_t>(descriptorWords[i * 4u + 2u]);
                if (signedSize <= 0)
                    continue;

                const uint32_t size = static_cast<uint32_t>(signedSize);
                if (!m_memory.ownsRamRange(source, size))
                {
                    if (sifDiag)
                    {
                        ++sifSetDmaReject;
                        if (sifDump)
                            std::printf("[input-diag:sif_set_dma_reject] reason=src_not_ram src=0x%x size=%u\n", source, size);
                    }
                    setV0(0u);
                    return true;
                }
                pending[pendingCount++] = {source, destination, size};
                largestTransfer = std::max(largestTransfer, size);
            }
            if (sifDump)
            {
                for (uint32_t i = 0u; i < pendingCount; ++i)
                    std::printf("[input-diag:sif_set_dma_desc] i=%u src=0x%x dst=0x%x size=%u\n",
                                i, pending[i].source, pending[i].destination, pending[i].size);
            }

            // IOP-side sceSifSetDma sends IOP RAM to the EE. Validate all EE
            // destinations before committing any write so a bad chain cannot
            // partially update guest memory, but maybe we could skip this check if we trust the EE-side SIF driver to validate the chain ?!
            // TODO check later
            std::vector<uint8_t> scratch(largestTransfer);
            for (uint32_t i = 0u; i < pendingCount; ++i)
            {
                const PendingTransfer &transfer = pending[i];
                if (!m_host.readGuest(transfer.destination, scratch.data(), transfer.size))
                {
                    if (sifDiag)
                    {
                        ++sifSetDmaReject;
                        if (sifDump)
                            std::printf("[input-diag:sif_set_dma_reject] reason=dst_not_guest dst=0x%x size=%u\n", transfer.destination, transfer.size);
                    }
                    setV0(0u);
                    return true;
                }
            }

            for (uint32_t i = 0u; i < pendingCount; ++i)
            {
                const PendingTransfer &transfer = pending[i];
                if (!m_memory.readRam(transfer.source, scratch.data(), transfer.size) || !m_host.writeGuest(transfer.destination, scratch.data(), transfer.size))
                {
                    if (sifDiag)
                    {
                        ++sifSetDmaReject;
                        if (sifDump)
                            std::printf("[input-diag:sif_set_dma_reject] reason=copy_fail src=0x%x dst=0x%x size=%u\n", transfer.source, transfer.destination, transfer.size);
                    }
                    setV0(0u);
                    return true;
                }
            }

            const uint32_t dmaId = m_nextDmaId++;
            if (m_nextDmaId == 0u || m_nextDmaId > static_cast<uint32_t>(std::numeric_limits<int32_t>::max()))
            {
                m_nextDmaId = 1u;
            }
            if (sifDiag)
            {
                ++sifSetDmaOk;
                if (sifDump)
                    std::printf("[input-diag:sif_set_dma_ok] dmaId=%u transfers=%u largest=%u\n", dmaId, pendingCount, largestTransfer);
            }
            setV0(dmaId);
            return true;
        }
        case 8: // sceSifDmaStat
            if (iopRpcDiag())
            {
                static long sifDmaStatCalls = 0;
                ++sifDmaStatCalls;
                if (sifDmaStatCalls <= 20)
                    std::printf("[input-diag:sif_dma_stat] pc=0x%x id=%u\n", cpu.pc, cpu.gpr[4]);
                else if (sifDmaStatCalls % 1000 == 0)
                    std::printf("[input-diag:sif_dma_stat_summary] calls=%ld\n", sifDmaStatCalls);
            }
            setV0(0xFFFFFFFFu);
            return true;
        case 29: // sceSifCheckInit
            setV0(m_sifInitialized ? 1u : 0u);
            return true;
        default:
            setV0(0u);
            return true;
        }
    }

    bool IopRpcBridge::dispatchSifCmdImport(uint16_t ordinal, IopCpuState &cpu)
    {
        const auto setV0 = [&](uint32_t value)
        {
            cpu.gpr[2] = value;
        };
        switch (ordinal)
        {
        case 4: // InitCmd
        case 5:
        case 6:
        case 7:
        case 8:
        case 9:
        case 10:
        case 11:
        case 14: // InitRpc
        case 15:
        case 16:
            setV0(0);
            return true;
        case 12: // sceSifSendCmd
        case 13: // isceSifSendCmd
        {
            constexpr uint32_t kHeaderSize = 16u;
            constexpr uint32_t kMaxPacketSize = 112u;
            const uint32_t commandId = cpu.gpr[4];
            const uint32_t packetAddress = cpu.gpr[5];
            const uint32_t packetSize = cpu.gpr[6];
            const uint32_t extraSource = cpu.gpr[7];
            const uint32_t stackPointer = cpu.gpr[29];
            const uint32_t extraDestination = m_memory.read32(stackPointer + 16u);
            const int32_t signedExtraSize = static_cast<int32_t>(m_memory.read32(stackPointer + 20u));

            const bool sifDiag = iopRpcDiag();
            static long sifSendCmdCalls = 0;
            static long sifSendCmdOk = 0;
            static long sifSendCmdReject = 0;
            ++sifSendCmdCalls;
            const bool sifDump = sifDiag && sifSendCmdCalls <= 200;
            if (sifDump)
                std::printf("[input-diag:sif_send_cmd] pc=0x%x cmdId=0x%x pktAddr=0x%x pktSize=%u extraSrc=0x%x extraDst=0x%x extraSize=%d\n",
                            cpu.pc, commandId, packetAddress, packetSize, extraSource, extraDestination, signedExtraSize);
            else if (sifDiag && sifSendCmdCalls % 1000 == 0)
                std::printf("[input-diag:sif_send_cmd_summary] calls=%ld ok=%ld reject=%ld\n", sifSendCmdCalls, sifSendCmdOk, sifSendCmdReject);

            if (packetAddress == 0u || packetSize < kHeaderSize || packetSize > kMaxPacketSize ||
                !m_memory.ownsRamRange(packetAddress, packetSize))
            {
                if (sifDiag)
                {
                    ++sifSendCmdReject;
                    if (sifDump)
                        std::printf("[input-diag:sif_send_cmd_reject] reason=invalid_packet cmdId=0x%x pktAddr=0x%x pktSize=%u\n", commandId, packetAddress, packetSize);
                }
                setV0(0u);
                return true;
            }

            std::array<uint8_t, kMaxPacketSize> packet{};
            if (!m_memory.readRam(packetAddress, packet.data(), packetSize))
            {
                if (sifDiag)
                {
                    ++sifSendCmdReject;
                    if (sifDump)
                        std::printf("[input-diag:sif_send_cmd_reject] reason=read_packet cmdId=0x%x\n", commandId);
                }
                setV0(0u);
                return true;
            }

            uint32_t extraSize = 0u;
            if (signedExtraSize > 0)
            {
                extraSize = static_cast<uint32_t>(signedExtraSize);
                if (extraSource == 0u || extraDestination == 0u ||
                    !m_memory.ownsRamRange(extraSource, extraSize) ||
                    !m_host.writeGuest(extraDestination, m_memory.ram().data() + IopMemory::physicalAddress(extraSource), extraSize))
                {
                    setV0(0u);
                    return true;
                }
            }

            const uint32_t sizeWord = packetSize | (extraSize << 8u);
            std::memcpy(packet.data() + 0u, &sizeWord, sizeof(sizeWord));
            std::memcpy(packet.data() + 4u, &extraDestination, sizeof(extraDestination));
            std::memcpy(packet.data() + 8u, &commandId, sizeof(commandId));

            const bool hostSent = m_host.sendSifCommand(commandId, packet.data(), packetSize);
            // A command without an EE handler is still a completed DMA on real hardware. Only malformed packets fail above.
            if (sifDiag)
            {
                ++sifSendCmdOk;
                if (sifDump)
                {
                    char hex[96];
                    size_t n = 0;
                    const size_t show = packetSize < 32u ? packetSize : 32u;
                    for (size_t i = 0; i < show && n + 3u < sizeof(hex); ++i)
                        n += static_cast<size_t>(std::snprintf(hex + n, 4, "%02X", packet[i]));
                    hex[n] = '\0';
                    std::printf("[input-diag:sif_send_cmd_ok] cmdId=0x%x size=%u hostSent=%d bytes=%s\n",
                                commandId, packetSize, hostSent ? 1 : 0, hex);
                }
            }

            const uint32_t dmaId = m_nextDmaId++;
            if (m_nextDmaId == 0u || m_nextDmaId > static_cast<uint32_t>(std::numeric_limits<int32_t>::max()))
                m_nextDmaId = 1u;
            setV0(dmaId);
            return true;
        }
        case 17: // sceSifRegisterRpc
        {
            RpcServer server;
            server.serverData = cpu.gpr[4];
            server.sid = cpu.gpr[5];
            server.function = cpu.gpr[6];
            server.gp = cpu.gpr[28];
            server.buffer = cpu.gpr[7];
            const uint32_t stackPointer = cpu.gpr[29];
            server.callback = m_memory.read32(stackPointer + 16u);
            server.callbackBuffer = m_memory.read32(stackPointer + 20u);
            server.queue = m_memory.read32(stackPointer + 24u);
            server.priority = m_kernel.currentPriority();
            m_servers[server.sid] = server;
            if (iopRpcDiag())
            {
                static int regLog = 0;
                if (regLog < 200)
                {
                    ++regLog;
                    std::printf("[input-diag:iop_rpc_reg] sid=0x%x func=0x%x buf=0x%x serverData=0x%x gp=0x%x\n",
                                server.sid, server.function, server.buffer, server.serverData, server.gp);
                }
            }
            if (server.serverData != 0u)
            {
                m_memory.write32(server.serverData + 0x20u, server.sid);
                m_memory.write32(server.serverData + 0x28u, server.function);
                m_memory.write32(server.serverData + 0x2Cu, server.buffer);
            }
            setV0(server.serverData);
            return true;
        }
        case 18:
            setV0(0);
            return true;
        case 19: // SetRpcQueue
            setV0(cpu.gpr[4]);
            return true;
        case 20:
        case 21:
            setV0(0);
            return true;
        case 22: // RpcLoop
            m_kernel.sleepCurrent(cpu);
            setV0(0);
            return true;
        case 23: // sceSifGetOtherData(receiveData, eeSource, iopDestination, size, mode)
        {
            // Servers pull large payloads (e.g. memory card writes) straight from EE memory.
            const uint32_t source = cpu.gpr[5];
            const uint32_t destination = cpu.gpr[6];
            const int32_t size = static_cast<int32_t>(cpu.gpr[7]);
            if (iopRpcDiag())
            {
                static long sifGetOtherCalls = 0;
                ++sifGetOtherCalls;
                if (sifGetOtherCalls <= 200)
                    std::printf("[input-diag:sif_get_other] pc=0x%x src=0x%x dst=0x%x size=%d\n", cpu.pc, source, destination, size);
            }
            if (size > 0)
            {
                std::vector<uint8_t> payload(static_cast<size_t>(size));
                if (!m_host.readGuest(source, payload.data(), payload.size()) ||
                    !m_memory.writeRam(destination, payload.data(), payload.size()))
                {
                    if (iopRpcDiag())
                    {
                        static int sifGetOtherFailLog = 0;
                        if (sifGetOtherFailLog < 50)
                        {
                            ++sifGetOtherFailLog;
                            std::printf("[input-diag:sif_get_other_fail] pc=0x%x src=0x%x dst=0x%x size=%d\n", cpu.pc, source, destination, size);
                        }
                    }
                    setV0(static_cast<uint32_t>(-1));
                    return true;
                }
            }
            setV0(0);
            return true;
        }
        case 24: // RemoveRpc
        {
            const uint32_t serverData = cpu.gpr[4];
            for (auto server = m_servers.begin(); server != m_servers.end(); ++server)
            {
                if (server->second.serverData == serverData)
                {
                    m_servers.erase(server);
                    break;
                }
            }
            setV0(0);
            return true;
        }
        case 25:
        case 26:
        case 27:
        case 28:
        case 29:
            setV0(0);
            return true;
        default:
            return false;
        }
    }

    RpcResult IopRpcBridge::handleRpc(const RpcRequest &request, IopGuestExecutor &executor)
    {
        RpcResult result{};
        const auto serverIt = m_servers.find(request.sid);
        const bool hit = (serverIt != m_servers.end() && serverIt->second.function != 0u);
        if (iopRpcDiag())
        {
            static int callLog = 0;
            if (callLog < 2000)
            {
                ++callLog;
                std::printf("[input-diag:iop_rpc_call] sid=0x%x func=0x%x sendSize=%u recvSize=%u hit=%d srvFunc=0x%x srvBuf=0x%x\n",
                            request.sid, request.function, request.send.size, request.receive.size, hit ? 1 : 0,
                            hit ? serverIt->second.function : 0u, hit ? serverIt->second.buffer : 0u);
            }
        }
        if (serverIt == m_servers.end() || serverIt->second.function == 0u)
            return result;

        RpcServer &server = serverIt->second;
        if (request.send.size != 0u && server.buffer != 0u)
        {
            const uint32_t copySize = std::min<uint32_t>(request.send.size, IopMemory::RamSize - std::min(server.buffer, IopMemory::RamSize));
            if (copySize != 0u)
            {
                std::vector<uint8_t> payload(copySize);
                if (m_host.readGuest(request.send.address, payload.data(), payload.size()))
                    (void)m_memory.writeRam(server.buffer, payload.data(), payload.size());
            }
        }
        if (iopRpcDiag() && request.send.size != 0u && server.buffer != 0u)
        {
            static int sendLog = 0;
            if (sendLog < 2000)
            {
                ++sendLog;
                char hex[96];
                size_t n = 0;
                const size_t show = request.send.size < 32u ? request.send.size : 32u;
                const uint32_t phys = IopMemory::physicalAddress(server.buffer);
                if (phys + show <= IopMemory::RamSize)
                {
                    for (size_t i = 0; i < show && n + 3u < sizeof(hex); ++i)
                        n += static_cast<size_t>(std::snprintf(hex + n, 4, "%02X", m_memory.ram().data()[phys + i]));
                }
                hex[n] = '\0';
                std::printf("[input-diag:iop_rpc_send] sid=0x%x func=0x%x sendSize=%u bytes=%s\n",
                            request.sid, request.function, request.send.size, hex);
            }
        }

        if (iopRpcDiag())
        {
            static std::vector<uint32_t> dumpedHandlerCodes;
            const uint32_t funcPhys = IopMemory::physicalAddress(server.function);
            bool alreadyDumped = false;
            for (const uint32_t dumped : dumpedHandlerCodes)
            {
                if (dumped == server.function)
                {
                    alreadyDumped = true;
                    break;
                }
            }
            if (!alreadyDumped)
            {
                dumpedHandlerCodes.push_back(server.function);
                const uint32_t backOff = 0x4200u;
                const uint32_t winSize = 0x5000u;
                const uint32_t winBase = (funcPhys >= backOff) ? (funcPhys - backOff) : 0u;
                if (winBase + winSize <= IopMemory::RamSize)
                {
                    for (uint32_t off = 0; off < winSize; off += 256u)
                    {
                        char codeHex[520];
                        size_t codeN = 0;
                        for (size_t i = 0; i < 256u && codeN + 3u < sizeof(codeHex); ++i)
                        {
                            const uint32_t a = winBase + off + static_cast<uint32_t>(i);
                            if (a >= IopMemory::RamSize)
                                break;
                            codeN += static_cast<size_t>(std::snprintf(codeHex + codeN, 4, "%02X",
                                                                      m_memory.ram().data()[a]));
                        }
                        codeHex[codeN] = '\0';
                        std::printf("[input-diag:handler_code_win] srvFunc=0x%x winBase=0x%x off=0x%x bytes=%s\n",
                                    server.function, winBase, off, codeHex);
                    }
                }
            }
        }

        uint32_t returnPointer = executor.executeGuestFunction(server.function,
                                                               request.function,
                                                               server.buffer,
                                                               request.send.size,
                                                               0u,
                                                               server.gp);
        if (returnPointer == 0u)
            returnPointer = server.buffer;
        if (iopRpcDiag() && request.receive.address != 0u && request.receive.size != 0u)
        {
            static int respLog = 0;
            if (respLog < 2000)
            {
                ++respLog;
                char hex[64];
                size_t n = 0;
                const size_t show = request.receive.size < 16u ? request.receive.size : 16u;
                const uint32_t phys = IopMemory::physicalAddress(returnPointer);
                if (phys + show <= IopMemory::RamSize)
                {
                    for (size_t i = 0; i < show && n + 3u < sizeof(hex); ++i)
                        n += static_cast<size_t>(std::snprintf(hex + n, 4, "%02X", m_memory.ram().data()[phys + i]));
                }
                hex[n] = '\0';
                std::printf("[input-diag:iop_rpc_resp] sid=0x%x func=0x%x retPtr=0x%x recvSize=%u bytes=%s\n",
                            request.sid, request.function, returnPointer, request.receive.size, hex);
            }
        }
        if (request.receive.address != 0u && request.receive.size != 0u && returnPointer != 0u)
        {
            const uint32_t physical = IopMemory::physicalAddress(returnPointer);
            if (physical < IopMemory::RamSize)
            {
                const uint32_t copySize = std::min<uint32_t>(request.receive.size, IopMemory::RamSize - physical);
                (void)m_host.writeGuest(request.receive.address, m_memory.ram().data() + physical, copySize);
                if (copySize < request.receive.size)
                    (void)m_host.zeroGuest(request.receive.address + copySize, request.receive.size - copySize);
            }
        }

        result.handled = true;
        result.resultAddress = request.receive.address;
        result.serverDispatchPolicy = ServerDispatchPolicy::Suppress;
        result.signalNowaitCompletion = true;
        result.signalCompletion = true;
        return result;
    }

    void IopRpcBridge::onSifTransfer(const SifTransfer &transfer)
    {
        // The EE SIF transport owns the actual directional memory movement.
        // Services still receive both phases through IopSubsystem, but mirroring
        // IOP bytes through an equal-numbered EE address would alias two distinct
        // PS2 address spaces and can overwrite live game data.
        (void)transfer;
    }

    void IopRpcBridge::removeServersInRange(uint32_t base, uint32_t size)
    {
        for (auto server = m_servers.begin(); server != m_servers.end();)
        {
            const uint32_t function = IopMemory::physicalAddress(server->second.function);
            if (function >= base && function < base + size)
                server = m_servers.erase(server);
            else
                ++server;
        }
    }

    int IopRpcBridge::serverPriority(uint32_t sid) const noexcept
    {
        const auto server = m_servers.find(sid);
        return server != m_servers.end() ? server->second.priority : -1;
    }

    bool IopRpcBridge::hasServer(uint32_t sid) const noexcept
    {
        const auto server = m_servers.find(sid);
        return server != m_servers.end() && server->second.function != 0u;
    }
}
