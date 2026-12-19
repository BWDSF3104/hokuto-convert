#include "iop_emulator.h"
#include "imports/iop_cdvd.h"
#include "imports/iop_dmacman.h"
#include "core/iop_cpu.h"
#include "imports/iop_heaplib.h"
#include "imports/iop_imports.h"
#include "imports/iop_intrman.h"
#include "imports/iop_ioman.h"
#include "core/iop_kernel.h"
#include "imports/iop_loadcore.h"
#include "core/iop_memory.h"
#include "services/iop_module_loader.h"
#include "services/iop_rpc.h"
#include "imports/iop_stdio.h"
#include "imports/iop_sysclib.h"
#include "imports/iop_sysmem.h"
#include "imports/iop_timrman.h"
#include "imports/iop_vblank.h"
#include "iop_emulator_const.h"

#include <algorithm>
#include <functional>
#include <cctype>
#include <map>
#include <optional>
#include <span>
#include <sstream>
#include <utility>
#include <cstdio>
#include <cstdlib>
#include <string>

namespace ps2x::iop::detail
{
    namespace
    {
        constexpr uint32_t kRamSize = IopMemory::RamSize;
        constexpr uint32_t kKernelHeapBase = IopMemory::HeapBase;
        constexpr uint32_t kKernelHeapLimit = IopMemory::HeapLimit;
        constexpr uint32_t kCallStackBase = kKernelHeapLimit;
        constexpr uint32_t kCallStackLimit = 0x001FFF00u;
        constexpr uint32_t kCallStackSize = 0x2000u;
        constexpr uint32_t kCallStackCapacity = (kCallStackLimit - kCallStackBase) / kCallStackSize;
        constexpr uint64_t kCdvdCompletionCycles = 128u;
        constexpr uint64_t kSifDmaCompletionCycles = 128u;

        // PS2X_SPU2_AUDIO_PROBE=1 (presence; default OFF): windowed SPU2 output
        // energy evidence so "audio present and sustained" is verifiable from
        // logs (a single first-window burst must not count as audio present).
        bool spu2AudioProbeEnabled()
        {
            static const bool enabled = std::getenv("PS2X_SPU2_AUDIO_PROBE") != nullptr;
            return enabled;
        }

        bool spu2RollbackFadeEnabled()
        {
            static const bool enabled = std::getenv("PS2X_SPU2_ROLLBACK_FADE") != nullptr;
            return enabled;
        }

        uint32_t physicalAddress(uint32_t address)
        {
            return IopMemory::physicalAddress(address);
        }

        int32_t sign16(uint32_t value)
        {
            return static_cast<int16_t>(value & 0xFFFFu);
        }

        bool iequals(std::string_view lhs, std::string_view rhs)
        {
            if (lhs.size() != rhs.size())
                return false;
            for (size_t i = 0; i < lhs.size(); ++i)
            {
                if (std::tolower(static_cast<unsigned char>(lhs[i])) !=
                    std::tolower(static_cast<unsigned char>(rhs[i])))
                    return false;
            }
            return true;
        }

    }

    class IopEmulator::Impl final : public IopGuestExecutor
    {
    public:
        using CpuState = IopCpuState;

        struct Module
        {
            int id = 0;
            std::string path;
            std::string name;
            uint32_t base = 0;
            uint32_t size = 0;
            uint32_t entry = 0;
            uint32_t gp = 0;
            bool resident = false;
            bool reserved = false;
        };

        struct GuestCallback
        {
            uint32_t function = 0;
            uint32_t gp = 0;
        };

        struct ScheduledGuestCallback
        {
            uint32_t function = 0u;
            uint32_t gp = 0u;
            uint32_t argument = 0u;
        };

        explicit Impl(IopHost &hostRef)
            : host(hostRef),
              sysmem(host, memory),
              kernel(memory),
              cdvd(host, memory, kernel),
              vblank(kernel),
              rpc(host, memory, kernel),
              sysclib(memory),
              stdio(host, memory),
              heaplib(memory),
              intrman(memory),
              dmacman(memory),
              timrman(),
              ioman(memory),
              cpuCore(memory),
              imports(memory),
              loadcore(memory, imports)
        {
            memory.setHost(&host);
            reset();
        }

        void reset()
        {
            memory.reset();
            attachMemoryCard();
            kernel.reset();
            modules.clear();
            imports.reset();
            rpc.reset();
            cdvd.reset();
            intrman.reset();
            timrman.reset();
            ioman.reset();
            pendingDmaInterrupts.clear();
            earliestDmaInterrupt = UINT64_MAX;
            pendingGuestCallbacks.clear();
            nextModuleId = 1;
            totalCycles = 0;
            spu2Cycle = 0;
            spu2Output.clear();
            totalInstructions = 0;
            eeCycleCarry = 0;
            activeCpu = nullptr;
            lastError.clear();
            servicingDmaInterrupts = false;
            servicingGuestCallbacks = false;
            callDepth = 0u;
            secrMcCommandHandler = {};
            secrMcDevIdHandler = {};
            checkKelfPathCallback = {};
        }

        uint8_t read8(uint32_t address) const
        {
            return memory.read8(address);
        }

        uint16_t read16(uint32_t address) const
        {
            return memory.read16(address);
        }

        uint32_t read32(uint32_t address) const
        {
            return memory.read32(address);
        }

        void write8(uint32_t address, uint8_t value)
        {
            memory.write8(address, value);
            schedulePendingDma();
        }

        void write16(uint32_t address, uint16_t value)
        {
            memory.write16(address, value);
            schedulePendingDma();
        }

        void write32(uint32_t address, uint32_t value)
        {
            memory.write32(address, value);
            schedulePendingDma();
        }

        void attachMemoryCard()
        {
            // Slot 1 is a raw card image next to the folder the HLE memory card services use.
            const std::string root = host.hostPath(HostPathKind::MemoryCardRoot);
            if (root.empty())
                return;
            (void)memory.attachMemoryCard(0, root + ".ps2");
        }

        void schedulePendingDma()
        {
            if (!memory.hasDmaStart())
                return;
            while (const auto dma = memory.takeDmaStart())
            {
                pendingDmaInterrupts[dma->irq] = totalCycles + dma->delayCycles;
                earliestDmaInterrupt = std::min(earliestDmaInterrupt, totalCycles + dma->delayCycles);
            }
        }

        bool readRam(uint32_t address, void *destination, size_t size) const
        {
            return memory.readRam(address, destination, size);
        }

        bool writeRam(uint32_t address, const void *source, size_t size)
        {
            return memory.writeRam(address, source, size);
        }

        bool zeroRam(uint32_t address, size_t size)
        {
            return memory.zeroRam(address, size);
        }

        bool isHardwareAddress(uint32_t phys) const
        {
            return memory.isHardwareAddress(phys);
        }

        uint32_t allocate(uint32_t size, uint32_t alignment = 16u, std::optional<uint32_t> fixed = std::nullopt)
        {
            return memory.allocate(size, alignment, fixed);
        }

        bool freeAllocation(uint32_t address)
        {
            return memory.freeAllocation(address);
        }

        void log(LogLevel level, std::string_view text)
        {
            host.log(level, text);
        }

        bool checkInterrupt(CpuState &cpu)
        {
            const uint32_t status = cpu.cop0[12];
            if ((status & 1u) == 0u)
                return false;
            if ((status & 0x2u) != 0u)
                return false;
            const bool pending = memory.interruptControl() != 0u && (memory.interruptStatus() & memory.interruptMask()) != 0u;
            if (!pending)
                return false;
            cpu.cop0[13] |= 0x400u;
            cpuCore.raiseException(cpu, 0u, cpu.pc, false);
            return true;
        }

        enum class ImportDisposition
        {
            Handled,
            JumpToGuest,
            Missing,
        };

        ImportDisposition dispatchImport(const IopImportCall &call, CpuState &cpu)
        {
            const uint32_t a0 = cpu.gpr[4];
            auto setV0 = [&](uint32_t value)
            {
                cpu.gpr[2] = value;
            };

            if (iequals(call.library, "sysmem") && sysmem.dispatchImport(call.ordinal, cpu))
                return ImportDisposition::Handled;

            if (iequals(call.library, "cdvdman") && cdvd.dispatchImport(call.ordinal, cpu))
            {
                if (const auto callback = cdvd.takeCompletionCallback())
                {
                    pendingGuestCallbacks.emplace(
                        totalCycles + kCdvdCompletionCycles,
                        ScheduledGuestCallback{
                            callback->address,
                            callback->gp,
                            callback->reason,
                        });
                }
                return ImportDisposition::Handled;
            }

            if (iequals(call.library, "loadcore") && loadcore.dispatchImport(call.ordinal, cpu))
                return ImportDisposition::Handled;

            if (!kernel.inThread() && callDepth > 0u)
                waitOutsideThread(call.library, call.ordinal, cpu);

            if (iequals(call.library, "thbase") || iequals(call.library, "threadman"))
            {
                return kernel.dispatchThreadImport(call.ordinal, cpu, totalCycles)
                           ? ImportDisposition::Handled
                           : ImportDisposition::Missing;
            }
            if (iequals(call.library, "thsemap"))
            {
                return kernel.dispatchSemaphoreImport(call.ordinal, cpu)
                           ? ImportDisposition::Handled
                           : ImportDisposition::Missing;
            }
            if (iequals(call.library, "thevent"))
            {
                return kernel.dispatchEventImport(call.ordinal, cpu)
                           ? ImportDisposition::Handled
                           : ImportDisposition::Missing;
            }
            if (iequals(call.library, "sifcmd"))
            {
                return rpc.dispatchSifCmdImport(call.ordinal, cpu)
                           ? ImportDisposition::Handled
                           : ImportDisposition::Missing;
            }
            if (iequals(call.library, "intrman") && intrman.dispatchImport(call.ordinal, cpu, *this))
                return ImportDisposition::Handled;
            if (iequals(call.library, "secrman"))
            {
                switch (call.ordinal)
                {
                case 4: // SecrSetMcCommandHandler
                    secrMcCommandHandler = {a0, cpu.gpr[28]};
                    setV0(0);
                    return ImportDisposition::Handled;
                case 5: // SecrSetMcDevIDHandler
                    secrMcDevIdHandler = {a0, cpu.gpr[28]};
                    setV0(0);
                    return ImportDisposition::Handled;
                case 6: // SecrAuthCard(port, slot, cnum)
                    // Without the ROM's MagicGate keys the handshake cannot be replayed; the emulated
                    // card is genuine by construction, so report it authenticated as the BIOS would.
                    setV0(1);
                    return ImportDisposition::Handled;
                case 7: // SecrResetAuthCard
                    setV0(0);
                    return ImportDisposition::Handled;
                default:
                    break;
                }
            }
            if (iequals(call.library, "modload") && call.ordinal == 13u)
            {
                checkKelfPathCallback = {a0, cpu.gpr[28]};
                setV0(0);
                return ImportDisposition::Handled;
            }
            if (iequals(call.library, "ioman") && ioman.dispatchImport(call.ordinal, cpu, *this))
                return ImportDisposition::Handled;
            if (iequals(call.library, "sifman") && call.ordinal == 32u)
            {
                // sceSifSetDmaIntr(transfers, count, callback, argument): the copy is sceSifSetDma's,
                // and completion runs the callback as the SIF0 DMA interrupt would.
                const uint32_t callback = cpu.gpr[6];
                const uint32_t argument = cpu.gpr[7];
                (void)rpc.dispatchSifManImport(7u, cpu);
                if (cpu.gpr[2] != 0u && callback != 0u)
                {
                    pendingGuestCallbacks.emplace(totalCycles + kSifDmaCompletionCycles,
                                                  ScheduledGuestCallback{callback, cpu.gpr[28], argument});
                }
                return ImportDisposition::Handled;
            }
            if (iequals(call.library, "sifman"))
            {
                return rpc.dispatchSifManImport(call.ordinal, cpu)
                           ? ImportDisposition::Handled
                           : ImportDisposition::Missing;
            }
            if (iequals(call.library, "vblank") && vblank.dispatchImport(call.ordinal, cpu, totalCycles))
                return ImportDisposition::Handled;
            if (iequals(call.library, "timrman") && timrman.dispatchImport(call.ordinal, cpu, totalCycles))
                return ImportDisposition::Handled;
            if (iequals(call.library, "dmacman") && dmacman.dispatchImport(call.ordinal, cpu))
            {
                // A started channel (SIO2, SPU) queues its completion here, before the caller resumes.
                schedulePendingDma();
                return ImportDisposition::Handled;
            }
            if (iequals(call.library, "stdio") && stdio.dispatchImport(call.ordinal, cpu))
                return ImportDisposition::Handled;
            if (iequals(call.library, "sysclib"))
            {
                return sysclib.dispatchImport(call.ordinal, cpu)
                           ? ImportDisposition::Handled
                           : ImportDisposition::Missing;
            }
            if (iequals(call.library, "heaplib") && heaplib.dispatchImport(call.ordinal, cpu))
                return ImportDisposition::Handled;

            const uint32_t target = imports.resolve(call.library, call.ordinal, call.version);
            if (target != 0u)
            {
                // [input-line instrumentation] log guest-import resolution (delivery attribution).
                // Successes were previously silent; failures already log "[IOP] unhandled import".
                static const bool resolveDiag = std::getenv("PS2X_INPUT_DIAG") != nullptr;
                if (resolveDiag)
                {
                    static std::map<std::pair<std::string, unsigned>, std::pair<long, unsigned long long>> resolveStats;
                    auto &rst = resolveStats[std::make_pair(std::string(call.library), static_cast<unsigned>(call.ordinal))];
                    ++rst.first;
                    rst.second = static_cast<unsigned long long>(totalCycles);
                    if (rst.first <= 3 || rst.first % 1000 == 0)
                    {
                        const std::string libStr(call.library);
                        // [pad-flow attribution] caller = $ra (guest return address) at the import stub,
                        // so a guest->guest import (sio2man/sio2d/dbcman) shows which module/PC initiated it.
                        std::printf("[input-diag:iop_resolve] lib=%s ord=%u ver=0x%x target=0x%08x caller=0x%08x cycles=%llu count=%ld\n",
                                    libStr.c_str(), static_cast<unsigned>(call.ordinal),
                                    static_cast<unsigned>(call.version), static_cast<unsigned>(target),
                                    cpu.gpr[31], rst.second, rst.first);
                    }
                }
                cpu.pc = target;
                cpu.branchPending = false;
                return ImportDisposition::JumpToGuest;
            }

            std::ostringstream out;
            out << "[IOP] unhandled import " << call.library << ':' << call.ordinal
                << " version=0x" << std::hex << call.version << " pc=0x" << cpu.pc;
            log(LogLevel::Warning, out.str());
            setV0(0);
            return ImportDisposition::Missing;
        }

        bool step(CpuState &cpu)
        {
            if (cpu.stopped)
                return false;
            if (cpu.pc == kThreadReturnSentinel || cpu.pc == kCallReturnSentinel)
            {
                cpu.stopped = true;
                return false;
            }
            if (physicalAddress(cpu.pc) >= kRamSize)
            {
                std::ostringstream out;
                out << "[IOP] execution outside RAM pc=0x" << std::hex << cpu.pc;
                log(LogLevel::Error, out.str());
                cpu.stopped = true;
                return false;
            }
            if (checkInterrupt(cpu))
                return true;

            // Import stubs are 'jr ra' followed by the ordinal; skip the registry for every other instruction.
            constexpr uint32_t kJrRa = 0x03E00008u;
            if (memory.read32(cpu.pc) == kJrRa)
            {
                if (const auto import = imports.decode(cpu.pc))
                {
                    const ImportDisposition disposition = dispatchImport(*import, cpu);
                    ++totalInstructions;
                    ++totalCycles;
                    if (disposition == ImportDisposition::JumpToGuest)
                        return true;
                    cpu.pc = cpu.gpr[31];
                    cpu.branchPending = false;
                    return !cpu.stopped;
                }
            }

            const bool running = cpuCore.executeInstruction(cpu);
            schedulePendingDma();
            ++totalInstructions;
            ++totalCycles;
            return running;
        }

        uint32_t runCpu(CpuState &cpu, uint32_t instructionBudget)
        {
            CpuState *previous = activeCpu;
            activeCpu = &cpu;
            const uint64_t start = totalInstructions;
            while (!cpu.stopped && !cpu.yielded && totalInstructions - start < instructionBudget)
            {
                if (!step(cpu))
                    break;
                if (!servicingDmaInterrupts && totalCycles >= earliestDmaInterrupt)
                    servicePendingDmaInterrupts();
                if (!servicingGuestCallbacks && !pendingGuestCallbacks.empty())
                    servicePendingGuestCallbacks();
            }
            activeCpu = previous;
            return static_cast<uint32_t>(totalInstructions - start);
        }

        uint32_t callFunction(uint32_t address,
                              uint32_t a0,
                              uint32_t a1,
                              uint32_t a2,
                              uint32_t a3,
                              uint32_t gp,
                              uint32_t budget = kMaxCallInstructions)
        {
            struct CallDepthGuard
            {
                uint32_t &depth;
                ~CallDepthGuard() { --depth; }
            };

            const uint32_t depth = callDepth++;
            const CallDepthGuard depthGuard{callDepth};
            CpuState cpu{};
            cpu.pc = address;
            cpu.gpr[4] = a0;
            cpu.gpr[5] = a1;
            cpu.gpr[6] = a2;
            cpu.gpr[7] = a3;
            cpu.gpr[28] = gp;
            if (depth < kCallStackCapacity)
            {
                const uint32_t stackTop = kCallStackLimit - depth * kCallStackSize;
                cpu.gpr[29] = stackTop - 32u;
            }
            else if (activeCpu && activeCpu->gpr[29] > kCallStackBase + kStackGuardBytes)
            {
                // Extremely deep re-entrancy borrows unused space below the
                // suspended caller's live frame. Stack growth remains away
                // from the caller, so its saved registers stay intact.
                cpu.gpr[29] = (activeCpu->gpr[29] - kStackGuardBytes) & ~15u;
            }
            else
            {
                cpu.gpr[29] = kCallStackBase - 32u;
            }
            cpu.gpr[31] = kCallReturnSentinel;
            runCpu(cpu, budget);
            return cpu.gpr[2];
        }

        uint32_t executeGuestFunction(uint32_t address,
                                      uint32_t a0,
                                      uint32_t a1,
                                      uint32_t a2,
                                      uint32_t a3,
                                      uint32_t gp) override
        {
            return callFunction(address, a0, a1, a2, a3, gp);
        }

        uint32_t executeGuestFunctionWithBudget(uint32_t address,
                                                uint32_t a0,
                                                uint32_t a1,
                                                uint32_t a2,
                                                uint32_t a3,
                                                uint32_t gp,
                                                uint32_t instructionBudget) override
        {
            return callFunction(address, a0, a1, a2, a3, gp, instructionBudget);
        }

        // Not that good to use exception handling for control flow but will do for now
        void servicePendingDmaInterrupts()
        {
            if (servicingDmaInterrupts || pendingDmaInterrupts.empty())
                return;

            servicingDmaInterrupts = true;

            std::vector<int> completed;
            earliestDmaInterrupt = UINT64_MAX;
            for (auto it = pendingDmaInterrupts.begin(); it != pendingDmaInterrupts.end();)
            {
                if (it->second > totalCycles)
                {
                    earliestDmaInterrupt = std::min(earliestDmaInterrupt, it->second);
                    ++it;
                    continue;
                }
                completed.push_back(it->first);
                it = pendingDmaInterrupts.erase(it);
            }
            try
            {
                for (const int irq : completed)
                    (void)intrman.dispatchInterrupt(irq, *this);
            }
            catch (...)
            {
                servicingDmaInterrupts = false;
                throw;
            }
            servicingDmaInterrupts = false;
        }

        void servicePendingGuestCallbacks()
        {
            if (servicingGuestCallbacks || pendingGuestCallbacks.empty())
                return;

            std::vector<ScheduledGuestCallback> callbacks;
            for (auto it = pendingGuestCallbacks.begin(); it != pendingGuestCallbacks.end();)
            {
                if (it->first > totalCycles)
                    break;
                callbacks.push_back(it->second);
                it = pendingGuestCallbacks.erase(it);
            }
            if (callbacks.empty())
                return;

            servicingGuestCallbacks = true;
            try
            {
                for (const ScheduledGuestCallback &callback : callbacks)
                {
                    if (callback.function != 0u)
                    {
                        (void)callFunction(callback.function,
                                           callback.argument,
                                           0u,
                                           0u,
                                           0u,
                                           callback.gp,
                                           100000u);
                    }
                }
            }
            catch (...)
            {
                servicingGuestCallbacks = false;
                throw;
            }
            servicingGuestCallbacks = false;
        }

        void runCycles(uint64_t cycles) noexcept
        {
            try
            {
                const uint64_t target = totalCycles + cycles;
                while (totalCycles < target)
                {
                    advanceSpu2();
                    servicePendingDmaInterrupts();
                    servicePendingGuestCallbacks();
                    timrman.serviceDue(totalCycles, *this);
                    IopThread *next = kernel.beginNextReady(totalCycles);
                    if (!next)
                    {
                        uint64_t nextWake = kernel.nextWakeCycle(target);
                        for (const auto &[irq, completionCycle] : pendingDmaInterrupts)
                            nextWake = std::min(nextWake, completionCycle);
                        if (!pendingGuestCallbacks.empty())
                            nextWake = std::min(nextWake, pendingGuestCallbacks.begin()->first);
                        nextWake = timrman.nextEventCycle(nextWake);
                        // AutoDMA completions fall on SPU2 block boundaries; sleeping past them starves streams.
                        nextWake = std::min(nextWake, spu2Cycle + static_cast<uint64_t>(memory.spu2FramesUntilBlock()) * IopSpu2::kCyclesPerSample);
                        totalCycles = std::max(totalCycles + 1u, std::min(target, nextWake));
                        continue;
                    }
                    const uint64_t before = totalCycles;
                    runCpu(next->cpu, static_cast<uint32_t>(std::min<uint64_t>(kDefaultSlice, target - totalCycles)));
                    kernel.endTimeslice(*next, kThreadReturnSentinel);
                    if (totalCycles == before)
                        ++totalCycles;
                }
            }
            catch (...)
            {
                // Runtime scheduling must never throw through EeScheduler::accountCycles().
            }
        }

        // RPC handlers run synchronously, outside any IOP thread, so a blocking wait cannot park them. The
        // real server thread would sleep while the rest of the IOP keeps running, so do exactly that here:
        // run other threads, timers and interrupts until the wait can be satisfied.
        void waitOutsideThread(std::string_view library, uint16_t ordinal, const CpuState &cpu)
        {
            constexpr uint64_t kSliceCycles = 2048u;
            constexpr uint64_t kGiveUpCycles = kIopClockHz; // a second of IOP time; then fall back to not blocking
            std::function<bool()> ready;
            uint64_t wakeCycle = 0u;
            if (iequals(library, "thevent") && ordinal == 10u) // WaitEventFlag
                ready = [&, id = static_cast<int>(cpu.gpr[4]), bits = cpu.gpr[5], mode = cpu.gpr[6]]()
                { return kernel.eventFlagReady(id, bits, mode); };
            else if (iequals(library, "thsemap") && ordinal == 8u) // WaitSema
                ready = [&, id = static_cast<int>(cpu.gpr[4])]()
                { return kernel.semaphoreReady(id); };
            else if ((iequals(library, "thbase") || iequals(library, "threadman")) && ordinal == 33u) // DelayThread
            {
                wakeCycle = totalCycles + (static_cast<uint64_t>(cpu.gpr[4]) * kIopClockHz + 999'999ull) / 1'000'000ull;
                ready = [&]()
                { return totalCycles >= wakeCycle; };
            }
            else
                return;

            // The waiting handler's instruction budget must not be spent by the code that runs meanwhile.
            const uint64_t instructionsBefore = totalInstructions;
            const uint64_t giveUp = totalCycles + kGiveUpCycles;
            while (!ready() && totalCycles < giveUp)
                runCycles(wakeCycle != 0u ? std::min(kSliceCycles, std::max<uint64_t>(wakeCycle - totalCycles, 1u)) : kSliceCycles);
            totalInstructions = instructionsBefore;
        }

        // The handler stands in for the server's own thread, which only gets the CPU once every ready
        // thread that outranks it has blocked. Running it at once lets a stop request tear down objects
        // a more urgent thread is still iterating (CRI's PSM thread then calls through a freed vtable).
        RpcResult handleRpc(const RpcRequest &request)
        {
            const int priority = rpc.serverPriority(request.sid);
            // The request arrives as a SIF interrupt, so a thread stopped inside CpuSuspendIntr also keeps the
            // server out until it re-enables interrupts, whatever its priority.
            const auto mustWait = [&]()
            { return kernel.hasCriticalSectionInProgress() || (priority >= 0 && kernel.hasReadyAtOrAbove(priority)); };
            constexpr uint64_t kSliceCycles = 2048u;
            const uint64_t giveUp = totalCycles + kIopClockHz; // a busy-looping thread must not hang the EE
            while (mustWait() && totalCycles < giveUp)
                runCycles(kSliceCycles);
            return rpc.handleRpc(request, *this);
        }

        void advanceSpu2()
        {
            constexpr size_t kFlushFrames = 512u;
            while (totalCycles - spu2Cycle >= IopSpu2::kCyclesPerSample)
            {
                const uint64_t due = (totalCycles - spu2Cycle) / IopSpu2::kCyclesPerSample;
                // Stop at each AutoDMA block so a completion IRQ can restart the stream before the next pull.
                const uint32_t frames = static_cast<uint32_t>(std::min<uint64_t>(due, memory.spu2FramesUntilBlock()));
                memory.mixSpu2(frames, spu2Output);
                spu2Cycle += static_cast<uint64_t>(frames) * IopSpu2::kCyclesPerSample;
                schedulePendingDma();
                servicePendingDmaInterrupts();
                if (spu2Output.size() >= kFlushFrames * 2u)
                {
                    if (audioFadePhase != 0)
                    {
                        // Scale this flush toward the phase target, then advance.
                        const float from = audioFadePhase == 1
                                               ? static_cast<float>(audioFadeFlushesLeft)
                                                     / static_cast<float>(kFadeFlushes)
                                               : 1.0f - static_cast<float>(audioFadeFlushesLeft)
                                                     / static_cast<float>(kFadeFlushes);
                        const float to = audioFadePhase == 1
                                             ? static_cast<float>(audioFadeFlushesLeft - 1u)
                                                   / static_cast<float>(kFadeFlushes)
                                             : 1.0f - static_cast<float>(audioFadeFlushesLeft - 1u)
                                                   / static_cast<float>(kFadeFlushes);
                        const float gain = (from + to) * 0.5f;
                        for (int16_t &sample : spu2Output)
                        {
                            sample = static_cast<int16_t>(sample * gain);
                        }
                        if (--audioFadeFlushesLeft == 0u)
                        {
                            audioFadePhase = audioFadePhase == 1 ? 2 : 0;
                            if (audioFadePhase == 2)
                            {
                                audioFadeFlushesLeft = kFadeFlushes;
                            }
                        }
                    }
                    if (spu2AudioProbeEnabled())
                    {
                        int32_t flushMax = 0;
                        for (const int16_t sample : spu2Output)
                        {
                            const int32_t absSample = sample < 0 ? -static_cast<int32_t>(sample)
                                                                 : static_cast<int32_t>(sample);
                            if (absSample > flushMax) flushMax = absSample;
                        }
                        if (flushMax > audioProbeWindowMax) audioProbeWindowMax = flushMax;
                        if (flushMax > 64) ++audioProbeWindowLoudFlushes;
                        if (++audioProbeWindowFlushes >= 16u)
                        {
                            std::fprintf(stderr,
                                         "[spu2-audio] window=%llu flushes=16 max_abs=%d loud_flushes=%u\n",
                                         static_cast<unsigned long long>(audioProbeWindowIndex),
                                         audioProbeWindowMax, audioProbeWindowLoudFlushes);
                            ++audioProbeWindowIndex;
                            audioProbeWindowFlushes = 0;
                            audioProbeWindowMax = 0;
                            audioProbeWindowLoudFlushes = 0;
                        }
                    }
                    host.audioOutput(spu2Output.data(), spu2Output.size() / 2u);
                    spu2Output.clear();
                }
            }
        }

        // Disc modules are loaded from anonymous buffers; their export table names what they are.
        std::string exportedLibraryName(const Module &module) const
        {
            constexpr uint32_t kExportMagic = 0x41C00000u;
            for (uint32_t address = module.base; address + 20u <= module.base + module.size; address += 4u)
            {
                if (memory.read32(address) != kExportMagic)
                    continue;
                std::string name;
                for (uint32_t i = 0; i < 8u; ++i)
                {
                    const char c = static_cast<char>(memory.read8(address + 12u + i));
                    if (c == '\0')
                        break;
                    name.push_back(c);
                }
                return name;
            }
            return {};
        }

        ModuleLoadResult loadImage(std::string path, std::span<const uint8_t> image, const void *arguments, uint32_t argumentSize)
        {
            ModuleLoadResult result{true, -1, -1};
            const IopImageLoadResult loaded = IopModuleLoader::load(image, memory);
            if (!loaded)
            {
                if (loaded.error == IopImageLoadError::InvalidElf)
                    log(LogLevel::Error, "[IOP] rejected invalid/non-MIPS IRX ELF");
                else if (loaded.error == IopImageLoadError::ArenaExhausted)
                    log(LogLevel::Error, "[IOP] module arena exhausted");
                return result;
            }
            if (!loaded.relocationsComplete)
                log(LogLevel::Warning, "[IOP] one or more IRX relocations were unsupported");
            imports.forgetDecodedStubs();

            Module module;
            module.id = nextModuleId++;
            module.path = std::move(path);
            const size_t slash = module.path.find_last_of("/\\:");
            module.name = slash == std::string::npos ? module.path : module.path.substr(slash + 1u);
            module.base = loaded.base;
            module.size = loaded.size;
            module.entry = loaded.entry;
            module.gp = loaded.gp;
            module.reserved = loaded.reserved;

            // Module entries take (argc, argv); drivers such as CRI ADX read their configuration
            // ("spucore=1", thread priorities) from argv and silently fall back to defaults otherwise.
            const std::span<const uint8_t> rawArguments(static_cast<const uint8_t *>(arguments),
                                                        arguments ? argumentSize : 0u);
            uint32_t argc = 0u;
            const size_t argvBytes = IopModuleLoader::buildStartArguments(module.name, rawArguments, 0u, argc).size();
            uint32_t args = allocate(static_cast<uint32_t>(argvBytes), 16u);
            if (args)
            {
                const std::vector<uint8_t> argv = IopModuleLoader::buildStartArguments(module.name, rawArguments, args, argc);
                writeRam(args, argv.data(), argv.size());
            }
            else
            {
                argc = 0u;
            }
            const uint32_t startResult = callFunction(module.entry, argc, args, 0u, 0u, module.gp);
            if (args)
                freeAllocation(args);
            module.resident = startResult == 0u || startResult == 2u;
            result.moduleId = module.id;
            result.startResult = static_cast<int32_t>(startResult);
            modules[module.id] = std::move(module);

            std::ostringstream out;
            out << "[IOP] loaded IRX id=" << result.moduleId
                << " entry=0x" << std::hex << modules[result.moduleId].entry
                << " base=0x" << modules[result.moduleId].base
                << " start=" << std::dec << result.startResult;
            if (const std::string library = exportedLibraryName(modules[result.moduleId]); !library.empty())
                out << " exports=" << library;
            if (argc > 1u)
            {
                out << " args=\"";
                for (const uint8_t c : rawArguments)
                    out << (c == 0u ? ' ' : static_cast<char>(c));
                out << '"';
            }
            log(LogLevel::Info, out.str());
            return result;
        }

        ModuleLoadResult loadModule(std::string_view path, const void *arguments, uint32_t argumentSize)
        {
            std::vector<uint8_t> image;
            if (!IopModuleLoader::readWholeHostFile(host, path, image))
            {
                log(LogLevel::Warning, std::string("[IOP] failed to open IRX '") + std::string(path) + "'");
                return {true, -1, -1};
            }
            return loadImage(std::string(path), image, arguments, argumentSize);
        }

        ModuleLoadResult loadModuleBuffer(uint32_t guestAddress, const void *arguments, uint32_t argumentSize)
        {
            std::vector<uint8_t> image;
            // sceSifLoadModuleBuffer takes an IOP address the EE filled with sceSifSetDma;
            // EE memory remains a fallback for hosts that stage the image there.
            if (!IopModuleLoader::readElfFromIopRam(memory, guestAddress, image) &&
                !IopModuleLoader::readElfFromGuest(host, guestAddress, image))
            {
                std::ostringstream out;
                out << "[IOP] no ELF image at buffer 0x" << std::hex << guestAddress << " in IOP or EE memory";
                log(LogLevel::Warning, out.str());
                return {true, -1, -1};
            }
            std::ostringstream tag;
            tag << "buffer@0x" << std::hex << guestAddress;
            return loadImage(tag.str(), image, arguments, argumentSize);
        }

        bool stopModule(int32_t moduleId, int32_t *result)
        {
            auto it = modules.find(moduleId);
            if (it == modules.end())
                return false;
            // A removable IRX normally exposes a stop entry through module metadata. We do not guess it; terminate owned execution and release the image cleanly.
            kernel.terminateThreadsInRange(it->second.base, it->second.size);
            rpc.removeServersInRange(it->second.base, it->second.size);
            imports.eraseRange(it->second.base, it->second.size);
            if (it->second.reserved)
                (void)memory.freeAllocation(it->second.base);
            modules.erase(it);
            kernel.cleanupDeadThreads();
            if (result)
                *result = 0;
            return true;
        }

        IopHost &host;
        IopMemory memory;
        IopSysmem sysmem;
        IopKernel kernel;
        IopCdvd cdvd;
        IopVblank vblank;
        IopRpcBridge rpc;
        IopSysclib sysclib;
        IopStdio stdio;
        IopHeaplib heaplib;
        IopIntrman intrman;
        IopDmacman dmacman;
        IopTimrman timrman;
        IopIoman ioman;
        IopCpuCore cpuCore;
        IopImportRegistry imports;
        IopLoadcore loadcore;
        std::map<int, Module> modules;
        std::map<int, uint64_t> pendingDmaInterrupts;
        // Never later than the earliest entry above, so the per-instruction check can skip the map walk.
        uint64_t earliestDmaInterrupt = UINT64_MAX;
        std::multimap<uint64_t, ScheduledGuestCallback> pendingGuestCallbacks;
        uint32_t nextModuleId = 1;
        uint64_t totalCycles = 0;
        uint64_t spu2Cycle = 0;
        std::vector<int16_t> spu2Output;
        // PS2X_SPU2_ROLLBACK_FADE=1 (presence; default OFF): after a restore,
        // fade the host audio stream out then back in over kFadeFlushes flushes
        // each, masking the stale-sample discontinuity from spu2.ram skip.
        // Host-side only: no state fields, no determinism impact.
        static constexpr uint32_t kFadeFlushes = 8u;
        int32_t audioFadePhase = 0; // 0 = idle, 1 = fading out, 2 = fading in
        uint32_t audioFadeFlushesLeft = 0;
        // PS2X_SPU2_AUDIO_PROBE: windowed output-energy evidence (observation
        // only; default OFF = no accumulation, no logging).
        uint32_t audioProbeWindowFlushes = 0;
        int32_t audioProbeWindowMax = 0;
        uint32_t audioProbeWindowLoudFlushes = 0;
        uint64_t audioProbeWindowIndex = 0;
        uint64_t totalInstructions = 0;
        uint64_t eeCycleCarry = 0;
        CpuState *activeCpu = nullptr;
        std::string lastError;
        bool servicingDmaInterrupts = false;
        bool servicingGuestCallbacks = false;
        uint32_t callDepth = 0u;
        GuestCallback secrMcCommandHandler;
        GuestCallback secrMcDevIdHandler;
        GuestCallback checkKelfPathCallback;
    };

    IopEmulator::IopEmulator(IopHost &host)
        : m_impl(std::make_unique<Impl>(host))
    {
    }

    IopEmulator::~IopEmulator() = default;

    void IopEmulator::reset()
    {
        m_impl->reset();
    }

    void IopEmulator::captureState(IopEmulatorSnapshot &out, bool skipOwned) const
    {
        const Impl &impl = *m_impl;
        impl.memory.captureState(out.memory, skipOwned);
        impl.kernel.captureState(out.kernel);
        impl.cdvd.captureState(out.cdvd);
        impl.rpc.captureState(out.rpc);
        impl.intrman.captureState(out.intrman);
        impl.timrman.captureState(out.timrman);
        impl.ioman.captureState(out.ioman);
        impl.imports.captureState(out.imports);
        out.modules.clear();
        out.modules.reserve(impl.modules.size());
        for (const auto &[id, module] : impl.modules)
        {
            IopModuleSnapshot ms;
            ms.id = module.id;
            ms.path = module.path;
            ms.name = module.name;
            ms.base = module.base;
            ms.size = module.size;
            ms.entry = module.entry;
            ms.gp = module.gp;
            ms.resident = module.resident;
            ms.reserved = module.reserved;
            out.modules.emplace_back(id, std::move(ms));
        }
        out.pendingDmaInterrupts.clear();
        out.pendingDmaInterrupts.reserve(impl.pendingDmaInterrupts.size());
        for (const auto &[irq, cycle] : impl.pendingDmaInterrupts)
            out.pendingDmaInterrupts.emplace_back(irq, cycle);
        out.earliestDmaInterrupt = impl.earliestDmaInterrupt;
        // multimap iteration order is preserved; equal-cycle entries keep their relative order.
        out.pendingGuestCallbacks.clear();
        out.pendingGuestCallbacks.reserve(impl.pendingGuestCallbacks.size());
        for (const auto &[cycle, callback] : impl.pendingGuestCallbacks)
            out.pendingGuestCallbacks.emplace_back(cycle,
                                                   IopGuestCallbackSnapshot{callback.function, callback.gp,
                                                                            callback.argument});
        out.nextModuleId = impl.nextModuleId;
        out.totalCycles = impl.totalCycles;
        out.spu2Cycle = impl.spu2Cycle;
        out.totalInstructions = impl.totalInstructions;
        out.eeCycleCarry = impl.eeCycleCarry;
        out.servicingDmaInterrupts = impl.servicingDmaInterrupts;
        out.servicingGuestCallbacks = impl.servicingGuestCallbacks;
        out.callDepth = impl.callDepth;
        out.secrMcCommandHandler = IopGuestCallbackSnapshot{impl.secrMcCommandHandler.function,
                                                            impl.secrMcCommandHandler.gp};
        out.secrMcDevIdHandler = IopGuestCallbackSnapshot{impl.secrMcDevIdHandler.function, impl.secrMcDevIdHandler.gp};
        out.checkKelfPathCallback = IopGuestCallbackSnapshot{impl.checkKelfPathCallback.function,
                                                             impl.checkKelfPathCallback.gp};
    }

    void IopEmulator::restoreIopRamOnly(const IopEmulatorSnapshot &in, bool skipOwned)
    {
        // PS2X_LOAD_CHAIN_IOP_FINAL: sequential memory RAM only; all other
        // emulator state is absolute and left to the final delta's restoreState.
        (*m_impl).memory.restoreRamOnly(in.memory, skipOwned);
    }

    void IopEmulator::restoreState(const IopEmulatorSnapshot &in, bool skipOwned)
    {
        Impl &impl = *m_impl;
        impl.memory.restoreState(in.memory, skipOwned);
        impl.kernel.restoreState(in.kernel);
        impl.cdvd.restoreState(in.cdvd);
        impl.rpc.restoreState(in.rpc);
        impl.intrman.restoreState(in.intrman);
        impl.timrman.restoreState(in.timrman);
        impl.ioman.restoreState(in.ioman);
        impl.imports.restoreState(in.imports);
        impl.modules.clear();
        for (const auto &[id, ms] : in.modules)
        {
            Impl::Module module;
            module.id = ms.id;
            module.path = ms.path;
            module.name = ms.name;
            module.base = ms.base;
            module.size = ms.size;
            module.entry = ms.entry;
            module.gp = ms.gp;
            module.resident = ms.resident;
            module.reserved = ms.reserved;
            impl.modules.emplace(id, std::move(module));
        }
        impl.pendingDmaInterrupts.clear();
        for (const auto &[irq, cycle] : in.pendingDmaInterrupts)
            impl.pendingDmaInterrupts.emplace(irq, cycle);
        impl.earliestDmaInterrupt = in.earliestDmaInterrupt;
        impl.pendingGuestCallbacks.clear();
        for (const auto &[cycle, callback] : in.pendingGuestCallbacks)
            impl.pendingGuestCallbacks.emplace(cycle,
                                               Impl::ScheduledGuestCallback{callback.function, callback.gp,
                                                                             callback.argument});
        impl.nextModuleId = in.nextModuleId;
        impl.totalCycles = in.totalCycles;
        impl.spu2Cycle = in.spu2Cycle;
        impl.totalInstructions = in.totalInstructions;
        impl.eeCycleCarry = in.eeCycleCarry;
        impl.servicingDmaInterrupts = in.servicingDmaInterrupts;
        impl.servicingGuestCallbacks = in.servicingGuestCallbacks;
        impl.callDepth = in.callDepth;
        impl.secrMcCommandHandler = Impl::GuestCallback{in.secrMcCommandHandler.function, in.secrMcCommandHandler.gp};
        impl.secrMcDevIdHandler = Impl::GuestCallback{in.secrMcDevIdHandler.function, in.secrMcDevIdHandler.gp};
        impl.checkKelfPathCallback = Impl::GuestCallback{in.checkKelfPathCallback.function,
                                                         in.checkKelfPathCallback.gp};
        // activeCpu is a derived working pointer (re-set by the next runCpu); spu2Output and
        // lastError are output/diagnostic and intentionally left untouched.
        impl.activeCpu = nullptr;
        if (spu2RollbackFadeEnabled())
        {
            // Host-side only: mask the stale-sample discontinuity after a
            // rollback restore (spu2.ram skip). No state fields involved.
            impl.audioFadePhase = 1;
            impl.audioFadeFlushesLeft = Impl::kFadeFlushes;
        }
    }

    ModuleLoadResult IopEmulator::loadModule(std::string_view path, const void *arguments, uint32_t argumentSize)
    {
        return m_impl->loadModule(path, arguments, argumentSize);
    }

    ModuleLoadResult IopEmulator::loadModuleBuffer(uint32_t guestAddress, const void *arguments, uint32_t argumentSize)
    {
        return m_impl->loadModuleBuffer(guestAddress, arguments, argumentSize);
    }

    bool IopEmulator::stopModule(int32_t moduleId, int32_t *result)
    {
        return m_impl->stopModule(moduleId, result);
    }

    int32_t IopEmulator::findModuleByAddress(uint32_t address) const noexcept
    {
        const uint32_t phys = address & 0x1FFFFFFFu;
        for (const auto &[id, module] : m_impl->modules)
        {
            if (phys >= module.base && phys - module.base < module.size)
                return id;
        }
        return -1;
    }

    void IopEmulator::runEeCycles(uint64_t eeCycles) noexcept
    {
        const uint64_t total = m_impl->eeCycleCarry + eeCycles;
        const uint64_t iopCycles = total / 8u;
        m_impl->eeCycleCarry = total % 8u;
        if (iopCycles)
            m_impl->runCycles(iopCycles);
    }

    RpcResult IopEmulator::handleRpc(const RpcRequest &request)
    {
        return m_impl->handleRpc(request);
    }

    bool IopEmulator::hasRpcServer(uint32_t sid) const noexcept
    {
        return m_impl->rpc.hasServer(sid);
    }

    void IopEmulator::onSifTransfer(const SifTransfer &transfer)
    {
        m_impl->rpc.onSifTransfer(transfer);
    }

    uint32_t IopEmulator::allocateMemory(uint32_t size, uint32_t alignment)
    {
        return m_impl->memory.allocate(size, alignment);
    }

    bool IopEmulator::freeMemory(uint32_t address)
    {
        return m_impl->memory.freeAllocation(address);
    }

    bool IopEmulator::readMemory(uint32_t address, void *destination, size_t size) const
    {
        return isMemoryRange(address, size) &&
               m_impl->memory.readRam(address, destination, size);
    }

    bool IopEmulator::writeMemory(uint32_t address, const void *source, size_t size)
    {
        return isMemoryRange(address, size) &&
               m_impl->memory.writeRam(address, source, size);
    }

    bool IopEmulator::zeroMemory(uint32_t address, size_t size)
    {
        return isMemoryRange(address, size) &&
               m_impl->memory.zeroRam(address, size);
    }

    bool IopEmulator::isMemoryRange(uint32_t address, size_t size) const
    {
        const bool physicalSegment = address < IopMemory::RamSize;
        const bool cachedSegment = address >= 0x80000000u && address < 0x80200000u;
        const bool uncachedSegment = address >= 0xA0000000u && address < 0xA0200000u;
        if (!physicalSegment && !cachedSegment && !uncachedSegment)
            return false;
        const uint32_t physical = IopMemory::physicalAddress(address);
        return physical <= IopMemory::RamSize && size <= IopMemory::RamSize - physical;
    }

    uint64_t IopEmulator::cycles() const noexcept
    {
        return m_impl->totalCycles;
    }

    uint64_t IopEmulator::instructions() const noexcept
    {
        return m_impl->totalInstructions;
    }

    uint32_t IopEmulator::loadedModuleCount() const noexcept
    {
        return static_cast<uint32_t>(m_impl->modules.size());
    }

    uint32_t IopEmulator::threadCount() const noexcept
    {
        return static_cast<uint32_t>(m_impl->kernel.threadCount());
    }

    uint32_t IopEmulator::rpcServerCount() const noexcept
    {
        return static_cast<uint32_t>(m_impl->rpc.serverCount());
    }

}
