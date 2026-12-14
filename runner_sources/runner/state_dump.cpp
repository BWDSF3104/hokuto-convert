// GameState binary dump/load codec (charselect snapshot transfer, addendum 55/57).
// See state_dump.h for format rationale. Observation tooling only; env-gated
// hooks in main.cpp drive it. Fixed-size sub-structs are raw blobs (zero-init
// POD mirrors by design); heap-owning members are length-prefixed; unordered_map
// contents are key-sorted on write. write/read for each type are kept adjacent
// and field order mirrors the struct definitions exactly.

#include "state_dump.h"

#include "ps2_runtime.h" // GameState + Ee*/R5900Context/GS registers/VU/IOP/subsystem types

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace state_dump
{
    namespace
    {
        constexpr char kMagic[8] = {'P', 'S', '2', 'X', 'G', 'S', 'D', '1'};
        constexpr uint32_t kVersion = 1;

        // ---- write primitives --------------------------------------------------------
        void wU8(std::ostream &o, uint8_t v) { o.write(reinterpret_cast<const char *>(&v), 1); }
        void wU16(std::ostream &o, uint16_t v) { o.write(reinterpret_cast<const char *>(&v), 2); }
        void wU32(std::ostream &o, uint32_t v) { o.write(reinterpret_cast<const char *>(&v), 4); }
        void wU64(std::ostream &o, uint64_t v) { o.write(reinterpret_cast<const char *>(&v), 8); }
        void wI32(std::ostream &o, int32_t v) { o.write(reinterpret_cast<const char *>(&v), 4); }
        void wSz(std::ostream &o, size_t v) { o.write(reinterpret_cast<const char *>(&v), sizeof(size_t)); }
        void wBool(std::ostream &o, bool v) { uint8_t b = v ? 1u : 0u; o.write(reinterpret_cast<const char *>(&b), 1); }
        template <typename T> void wBlob(std::ostream &o, const T &v)
        {
            o.write(reinterpret_cast<const char *>(&v), static_cast<std::streamsize>(sizeof(T)));
        }
        void wBytes(std::ostream &o, const std::vector<uint8_t> &v)
        {
            wU64(o, v.size());
            if (!v.empty()) o.write(reinterpret_cast<const char *>(v.data()), static_cast<std::streamsize>(v.size()));
        }
        void wStr(std::ostream &o, const std::string &s)
        {
            wU32(o, static_cast<uint32_t>(s.size()));
            if (!s.empty()) o.write(s.data(), static_cast<std::streamsize>(s.size()));
        }
        template <typename T> void wVecBlob(std::ostream &o, const std::vector<T> &v)
        {
            wU64(o, v.size());
            if (!v.empty()) o.write(reinterpret_cast<const char *>(v.data()), static_cast<std::streamsize>(v.size() * sizeof(T)));
        }
        void wVecU32(std::ostream &o, const std::vector<uint32_t> &v) { wVecBlob(o, v); }
        void wVecI32(std::ostream &o, const std::vector<int> &v) { wVecBlob(o, v); }
        void wVecSz(std::ostream &o, const std::vector<size_t> &v)
        {
            wU64(o, v.size());
            for (size_t s : v) wSz(o, s);
        }
        void wVecBool(std::ostream &o, const std::vector<bool> &v)
        {
            wU64(o, v.size());
            for (bool b : v) wBool(o, b);
        }
        void wVecVecI32(std::ostream &o, const std::vector<std::vector<int>> &v)
        {
            wU64(o, v.size());
            for (const auto &q : v) wVecI32(o, q);
        }
        void wVecVecU8(std::ostream &o, const std::vector<std::vector<uint8_t>> &v)
        {
            wU64(o, v.size());
            for (const auto &q : v) wBytes(o, q);
        }
        template <typename V> void wMapU32(std::ostream &o, const std::unordered_map<uint32_t, V> &m)
        {
            std::vector<std::pair<uint32_t, V>> sorted(m.begin(), m.end());
            // Sort by KEY only: map values (RpcServerSnapshot etc.) have no
            // operator<, and keys are unique within a map, so key order is a
            // deterministic serialization order.
            std::sort(sorted.begin(), sorted.end(),
                      [](const std::pair<uint32_t, V> &a, const std::pair<uint32_t, V> &b)
                      { return a.first < b.first; });
            wU64(o, sorted.size());
            for (const auto &kv : sorted)
            {
                wU32(o, kv.first);
                wBlob(o, kv.second);
            }
        }

        // ---- read primitives ---------------------------------------------------------
        uint8_t rU8(std::istream &i) { uint8_t v = 0; i.read(reinterpret_cast<char *>(&v), 1); return v; }
        uint16_t rU16(std::istream &i) { uint16_t v = 0; i.read(reinterpret_cast<char *>(&v), 2); return v; }
        uint32_t rU32(std::istream &i) { uint32_t v = 0; i.read(reinterpret_cast<char *>(&v), 4); return v; }
        uint64_t rU64(std::istream &i) { uint64_t v = 0; i.read(reinterpret_cast<char *>(&v), 8); return v; }
        int32_t rI32(std::istream &i) { int32_t v = 0; i.read(reinterpret_cast<char *>(&v), 4); return v; }
        size_t rSz(std::istream &i) { size_t v = 0; i.read(reinterpret_cast<char *>(&v), sizeof(size_t)); return v; }
        bool rBool(std::istream &i) { return rU8(i) != 0u; }
        template <typename T> T rBlob(std::istream &i)
        {
            T v{};
            i.read(reinterpret_cast<char *>(&v), static_cast<std::streamsize>(sizeof(T)));
            return v;
        }
        std::vector<uint8_t> rBytes(std::istream &i)
        {
            uint64_t n = rU64(i);
            std::vector<uint8_t> v(static_cast<size_t>(n));
            if (n) i.read(reinterpret_cast<char *>(v.data()), static_cast<std::streamsize>(n));
            return v;
        }
        std::string rStr(std::istream &i)
        {
            uint32_t n = rU32(i);
            std::string s(static_cast<size_t>(n), '\0');
            if (n) i.read(s.data(), static_cast<std::streamsize>(n));
            return s;
        }
        template <typename T> std::vector<T> rVecBlob(std::istream &i)
        {
            uint64_t n = rU64(i);
            std::vector<T> v(static_cast<size_t>(n));
            if (n) i.read(reinterpret_cast<char *>(v.data()), static_cast<std::streamsize>(n * sizeof(T)));
            return v;
        }
        std::vector<uint32_t> rVecU32(std::istream &i) { return rVecBlob<uint32_t>(i); }
        std::vector<int> rVecI32(std::istream &i) { return rVecBlob<int>(i); }
        std::vector<size_t> rVecSz(std::istream &i)
        {
            uint64_t n = rU64(i);
            std::vector<size_t> v;
            v.reserve(static_cast<size_t>(n));
            for (uint64_t k = 0; k < n; ++k) v.push_back(rSz(i));
            return v;
        }
        std::vector<bool> rVecBool(std::istream &i)
        {
            uint64_t n = rU64(i);
            std::vector<bool> v;
            v.reserve(static_cast<size_t>(n));
            for (uint64_t k = 0; k < n; ++k) v.push_back(rBool(i));
            return v;
        }
        std::vector<std::vector<int>> rVecVecI32(std::istream &i)
        {
            uint64_t n = rU64(i);
            std::vector<std::vector<int>> v;
            v.reserve(static_cast<size_t>(n));
            for (uint64_t k = 0; k < n; ++k) v.push_back(rVecI32(i));
            return v;
        }
        std::vector<std::vector<uint8_t>> rVecVecU8(std::istream &i)
        {
            uint64_t n = rU64(i);
            std::vector<std::vector<uint8_t>> v;
            v.reserve(static_cast<size_t>(n));
            for (uint64_t k = 0; k < n; ++k) v.push_back(rBytes(i));
            return v;
        }
        template <typename V> std::unordered_map<uint32_t, V> rMapU32(std::istream &i)
        {
            uint64_t n = rU64(i);
            std::unordered_map<uint32_t, V> m;
            for (uint64_t k = 0; k < n; ++k)
            {
                uint32_t key = rU32(i);
                m.emplace(key, rBlob<V>(i));
            }
            return m;
        }

        // ---- IOP snapshot codecs -----------------------------------------------------
        // Leaf types below are fixed-size (scalar/array only) -> raw blob. Types with
        // vector/string/map members are written field-wise.

        void wIopModuleManagerRecord(std::ostream &o, const ps2x::iop::IopModuleManagerRecordSnapshot &r)
        {
            wStr(o, r.key);
            wU32(o, r.references);
            wBool(o, r.physical);
        }
        void rIopModuleManagerRecord(std::istream &i, ps2x::iop::IopModuleManagerRecordSnapshot &r)
        {
            r.key = rStr(i);
            r.references = rU32(i);
            r.physical = rBool(i);
        }

        void wIopModuleManager(std::ostream &o, const ps2x::iop::IopModuleManagerSnapshot &m)
        {
            wU64(o, m.records.size());
            for (const auto &p : m.records)
            {
                wI32(o, p.first);
                wIopModuleManagerRecord(o, p.second);
            }
            wU64(o, m.hleIdsByKey.size());
            for (const auto &p : m.hleIdsByKey)
            {
                wStr(o, p.first);
                wI32(o, p.second);
            }
            wU64(o, m.loadedKeyReferences.size());
            for (const auto &p : m.loadedKeyReferences)
            {
                wStr(o, p.first);
                wU32(o, p.second);
            }
            wI32(o, m.nextHleId);
        }
        void rIopModuleManager(std::istream &i, ps2x::iop::IopModuleManagerSnapshot &m)
        {
            uint64_t n = rU64(i);
            m.records.resize(static_cast<size_t>(n));
            for (auto &p : m.records)
            {
                p.first = rI32(i);
                rIopModuleManagerRecord(i, p.second);
            }
            n = rU64(i);
            m.hleIdsByKey.resize(static_cast<size_t>(n));
            for (auto &p : m.hleIdsByKey)
            {
                p.first = rStr(i);
                p.second = rI32(i);
            }
            n = rU64(i);
            m.loadedKeyReferences.resize(static_cast<size_t>(n));
            for (auto &p : m.loadedKeyReferences)
            {
                p.first = rStr(i);
                p.second = rU32(i);
            }
            m.nextHleId = rI32(i);
        }

        void wIopMemoryCard(std::ostream &o, const ps2x::iop::IopMemoryCardSnapshot &c)
        {
            wStr(o, c.path);
            wStr(o, c.attachedPath);
            wBool(o, c.openFailed);
            wBytes(o, c.image);
            wSz(o, c.transferAddress);
            wU8(o, c.terminator);
        }
        void rIopMemoryCard(std::istream &i, ps2x::iop::IopMemoryCardSnapshot &c)
        {
            c.path = rStr(i);
            c.attachedPath = rStr(i);
            c.openFailed = rBool(i);
            c.image = rBytes(i);
            c.transferAddress = rSz(i);
            c.terminator = rU8(i);
        }

        void wIopSio2(std::ostream &o, const ps2x::iop::IopSio2Snapshot &s)
        {
            wBlob(o, s.send3);
            wBlob(o, s.send1);
            wBlob(o, s.send2);
            wU32(o, s.ctrl);
            wU32(o, s.recv1);
            wU32(o, s.recv2);
            wU32(o, s.recv3);
            wU32(o, s.unknown278);
            wU32(o, s.unknown27c);
            wU32(o, s.istat);
            wBool(o, s.interruptPending);
            wBytes(o, s.fifoIn);
            wBytes(o, s.fifoOut);
            wSz(o, s.queuePosition);
            wSz(o, s.commandLength);
            wSz(o, s.dmaBlockSize);
            wU32(o, s.port);
            wBool(o, s.queueRead);
            wBool(o, s.queueComplete);
            wIopMemoryCard(o, s.cards[0]);
            wIopMemoryCard(o, s.cards[1]);
            wBlob(o, s.pad);
        }
        void rIopSio2(std::istream &i, ps2x::iop::IopSio2Snapshot &s)
        {
            s.send3 = rBlob<std::array<uint32_t, 16>>(i);
            s.send1 = rBlob<std::array<uint32_t, 4>>(i);
            s.send2 = rBlob<std::array<uint32_t, 4>>(i);
            s.ctrl = rU32(i);
            s.recv1 = rU32(i);
            s.recv2 = rU32(i);
            s.recv3 = rU32(i);
            s.unknown278 = rU32(i);
            s.unknown27c = rU32(i);
            s.istat = rU32(i);
            s.interruptPending = rBool(i);
            s.fifoIn = rBytes(i);
            s.fifoOut = rBytes(i);
            s.queuePosition = rSz(i);
            s.commandLength = rSz(i);
            s.dmaBlockSize = rSz(i);
            s.port = rU32(i);
            s.queueRead = rBool(i);
            s.queueComplete = rBool(i);
            rIopMemoryCard(i, s.cards[0]);
            rIopMemoryCard(i, s.cards[1]);
            s.pad = rBlob<ps2x::iop::IopDualShock2Snapshot>(i);
        }

        void wIopSpu2(std::ostream &o, const ps2x::iop::IopSpu2Snapshot &s)
        {
            wBlob(o, s.cores);
            wBlob(o, s.globals);
            wU16(o, s.irqInfo);
            wU32(o, s.admaFrame);
            wU32(o, s.events);
            wVecBlob(o, s.ram);
        }
        void rIopSpu2(std::istream &i, ps2x::iop::IopSpu2Snapshot &s)
        {
            s.cores = rBlob<std::array<ps2x::iop::IopSpu2CoreSnapshot, 2>>(i);
            s.globals = rBlob<std::array<uint16_t, 0x50>>(i);
            s.irqInfo = rU16(i);
            s.admaFrame = rU32(i);
            s.events = rU32(i);
            s.ram = rVecBlob<uint16_t>(i);
        }

        void wIopMemory(std::ostream &o, const ps2x::iop::IopMemorySnapshot &m)
        {
            wBytes(o, m.ram);
            wBytes(o, m.owned);
            wBytes(o, m.scratch);
            wU64(o, m.hardware.size());
            for (const auto &p : m.hardware)
            {
                wU32(o, p.first);
                wU32(o, p.second);
            }
            wVecBlob(o, m.allocations);
            wU32(o, m.interruptStatus);
            wU32(o, m.interruptMask);
            wU32(o, m.interruptControl);
            wVecBlob(o, m.dmaStarts);
            wIopSio2(o, m.sio2);
            wIopSpu2(o, m.spu2);
        }
        void rIopMemory(std::istream &i, ps2x::iop::IopMemorySnapshot &m)
        {
            m.ram = rBytes(i);
            m.owned = rBytes(i);
            m.scratch = rBytes(i);
            uint64_t n = rU64(i);
            m.hardware.resize(static_cast<size_t>(n));
            for (auto &p : m.hardware)
            {
                p.first = rU32(i);
                p.second = rU32(i);
            }
            m.allocations = rVecBlob<ps2x::iop::IopAllocationSnapshot>(i);
            m.interruptStatus = rU32(i);
            m.interruptMask = rU32(i);
            m.interruptControl = rU32(i);
            m.dmaStarts = rVecBlob<ps2x::iop::IopDmaStartSnapshot>(i);
            rIopSio2(i, m.sio2);
            rIopSpu2(i, m.spu2);
        }

        void wIopKernel(std::ostream &o, const ps2x::iop::IopKernelSnapshot &k)
        {
            wVecBlob(o, k.threads);
            wBool(o, k.maybeDeadThreads);
            wVecBlob(o, k.semaphores);
            wVecBlob(o, k.eventFlags);
            wU32(o, k.nextThreadId);
            wU32(o, k.nextSemaphoreId);
            wU32(o, k.nextEventFlagId);
        }
        void rIopKernel(std::istream &i, ps2x::iop::IopKernelSnapshot &k)
        {
            k.threads = rVecBlob<ps2x::iop::IopThreadSnapshot>(i);
            k.maybeDeadThreads = rBool(i);
            k.semaphores = rVecBlob<ps2x::iop::IopSemaphoreSnapshot>(i);
            k.eventFlags = rVecBlob<ps2x::iop::IopEventFlagSnapshot>(i);
            k.nextThreadId = rU32(i);
            k.nextSemaphoreId = rU32(i);
            k.nextEventFlagId = rU32(i);
        }

        void wIopRpc(std::ostream &o, const ps2x::iop::IopRpcSnapshot &r)
        {
            wVecBlob(o, r.servers);
            wU32(o, r.nextDmaId);
            wBool(o, r.sifInitialized);
        }
        void rIopRpc(std::istream &i, ps2x::iop::IopRpcSnapshot &r)
        {
            r.servers = rVecBlob<ps2x::iop::IopRpcServerSnapshot>(i);
            r.nextDmaId = rU32(i);
            r.sifInitialized = rBool(i);
        }

        void wIopIntrman(std::ostream &o, const ps2x::iop::IopIntrmanSnapshot &m)
        {
            wU64(o, m.handlers.size());
            for (const auto &p : m.handlers)
            {
                wI32(o, p.first);
                wBlob(o, p.second);
            }
            wU64(o, m.enabled.size());
            for (const auto &p : m.enabled)
            {
                wI32(o, p.first);
                wBool(o, p.second);
            }
        }
        void rIopIntrman(std::istream &i, ps2x::iop::IopIntrmanSnapshot &m)
        {
            uint64_t n = rU64(i);
            m.handlers.resize(static_cast<size_t>(n));
            for (auto &p : m.handlers)
            {
                p.first = rI32(i);
                p.second = rBlob<ps2x::iop::IopIntrHandlerSnapshot>(i);
            }
            n = rU64(i);
            m.enabled.resize(static_cast<size_t>(n));
            for (auto &p : m.enabled)
            {
                p.first = rI32(i);
                p.second = rBool(i);
            }
        }

        void wIopDevice(std::ostream &o, const ps2x::iop::IopDeviceSnapshot &d)
        {
            wU32(o, d.address);
            wU32(o, d.gp);
            wStr(o, d.name);
        }
        void rIopDevice(std::istream &i, ps2x::iop::IopDeviceSnapshot &d)
        {
            d.address = rU32(i);
            d.gp = rU32(i);
            d.name = rStr(i);
        }

        void wIopIoman(std::ostream &o, const ps2x::iop::IopIomanSnapshot &m)
        {
            wU64(o, m.devices.size());
            for (const auto &d : m.devices) wIopDevice(o, d);
        }
        void rIopIoman(std::istream &i, ps2x::iop::IopIomanSnapshot &m)
        {
            uint64_t n = rU64(i);
            m.devices.resize(static_cast<size_t>(n));
            for (auto &d : m.devices) rIopDevice(i, d);
        }

        void wIopExportLibrary(std::ostream &o, const ps2x::iop::IopExportLibrarySnapshot &e)
        {
            wU32(o, e.tableAddress);
            wU16(o, e.version);
            wStr(o, e.name);
            wVecU32(o, e.functions);
        }
        void rIopExportLibrary(std::istream &i, ps2x::iop::IopExportLibrarySnapshot &e)
        {
            e.tableAddress = rU32(i);
            e.version = rU16(i);
            e.name = rStr(i);
            e.functions = rVecU32(i);
        }

        void wIopImports(std::ostream &o, const ps2x::iop::IopImportsSnapshot &m)
        {
            wU64(o, m.libraries.size());
            for (const auto &p : m.libraries)
            {
                wU32(o, p.first);
                wIopExportLibrary(o, p.second);
            }
        }
        void rIopImports(std::istream &i, ps2x::iop::IopImportsSnapshot &m)
        {
            uint64_t n = rU64(i);
            m.libraries.resize(static_cast<size_t>(n));
            for (auto &p : m.libraries)
            {
                p.first = rU32(i);
                rIopExportLibrary(i, p.second);
            }
        }

        void wIopModule(std::ostream &o, const ps2x::iop::IopModuleSnapshot &m)
        {
            wI32(o, m.id);
            wStr(o, m.path);
            wStr(o, m.name);
            wU32(o, m.base);
            wU32(o, m.size);
            wU32(o, m.entry);
            wU32(o, m.gp);
            wBool(o, m.resident);
            wBool(o, m.reserved);
        }
        void rIopModule(std::istream &i, ps2x::iop::IopModuleSnapshot &m)
        {
            m.id = rI32(i);
            m.path = rStr(i);
            m.name = rStr(i);
            m.base = rU32(i);
            m.size = rU32(i);
            m.entry = rU32(i);
            m.gp = rU32(i);
            m.resident = rBool(i);
            m.reserved = rBool(i);
        }

        void wIopIsoNode(std::ostream &o, const ps2x::iop::IopIsoNodeSnapshot &n)
        {
            wStr(o, n.hostPath);
            wStr(o, n.identifier);
            wSz(o, n.parent);
            wBool(o, n.directory);
            wU32(o, n.lsn);
            wU32(o, n.size);
            wU32(o, n.sectors);
            wU64(o, n.handle);
            wVecSz(o, n.children);
        }
        void rIopIsoNode(std::istream &i, ps2x::iop::IopIsoNodeSnapshot &n)
        {
            n.hostPath = rStr(i);
            n.identifier = rStr(i);
            n.parent = rSz(i);
            n.directory = rBool(i);
            n.lsn = rU32(i);
            n.size = rU32(i);
            n.sectors = rU32(i);
            n.handle = rU64(i);
            n.children = rVecSz(i);
        }

        void wIopCdvd(std::ostream &o, const ps2x::iop::IopCdvdSnapshot &c)
        {
            wBlob(o, c.callback);
            wBool(o, c.hasCompletion);
            wBlob(o, c.completion);
            wBool(o, c.initialized);
            wU32(o, c.mediaMode);
            wU32(o, c.currentLsn);
            wU32(o, c.lastError);
            wU32(o, c.streamFlag);
            wU32(o, c.lastReadTimeout);
            wI32(o, c.interruptEventFlagId);
            wU64(o, c.imageHandle);
            wBool(o, c.virtualIsoBuilt);
            wBool(o, c.virtualIsoValid);
            wU32(o, c.volumeSectors);
            wU64(o, c.nodes.size());
            for (const auto &n : c.nodes) wIopIsoNode(o, n);
            wU64(o, c.metadataSectors.size());
            for (const auto &p : c.metadataSectors)
            {
                wU32(o, p.first);
                wBlob(o, p.second);
            }
        }
        void rIopCdvd(std::istream &i, ps2x::iop::IopCdvdSnapshot &c)
        {
            c.callback = rBlob<ps2x::iop::IopCdvdCallbackSnapshot>(i);
            c.hasCompletion = rBool(i);
            c.completion = rBlob<ps2x::iop::IopCdvdCompletionSnapshot>(i);
            c.initialized = rBool(i);
            c.mediaMode = rU32(i);
            c.currentLsn = rU32(i);
            c.lastError = rU32(i);
            c.streamFlag = rU32(i);
            c.lastReadTimeout = rU32(i);
            c.interruptEventFlagId = rI32(i);
            c.imageHandle = rU64(i);
            c.virtualIsoBuilt = rBool(i);
            c.virtualIsoValid = rBool(i);
            c.volumeSectors = rU32(i);
            uint64_t n = rU64(i);
            c.nodes.resize(static_cast<size_t>(n));
            for (auto &nd : c.nodes) rIopIsoNode(i, nd);
            n = rU64(i);
            c.metadataSectors.resize(static_cast<size_t>(n));
            for (auto &p : c.metadataSectors)
            {
                p.first = rU32(i);
                p.second = rBlob<std::array<uint8_t, 2048>>(i);
            }
        }

        void wIopEmulator(std::ostream &o, const ps2x::iop::IopEmulatorSnapshot &e)
        {
            wIopMemory(o, e.memory);
            wIopKernel(o, e.kernel);
            wIopCdvd(o, e.cdvd);
            wIopRpc(o, e.rpc);
            wIopIntrman(o, e.intrman);
            wBlob(o, e.timrman);
            wIopIoman(o, e.ioman);
            wIopImports(o, e.imports);
            wU64(o, e.modules.size());
            for (const auto &p : e.modules)
            {
                wI32(o, p.first);
                wIopModule(o, p.second);
            }
            wU64(o, e.pendingDmaInterrupts.size());
            for (const auto &p : e.pendingDmaInterrupts)
            {
                wI32(o, p.first);
                wU64(o, p.second);
            }
            wU64(o, e.earliestDmaInterrupt);
            wU64(o, e.pendingGuestCallbacks.size());
            for (const auto &p : e.pendingGuestCallbacks)
            {
                wU64(o, p.first);
                wBlob(o, p.second);
            }
            wU32(o, e.nextModuleId);
            wU64(o, e.totalCycles);
            wU64(o, e.spu2Cycle);
            wU64(o, e.totalInstructions);
            wU64(o, e.eeCycleCarry);
            wBool(o, e.servicingDmaInterrupts);
            wBool(o, e.servicingGuestCallbacks);
            wU32(o, e.callDepth);
            wBlob(o, e.secrMcCommandHandler);
            wBlob(o, e.secrMcDevIdHandler);
            wBlob(o, e.checkKelfPathCallback);
        }
        void rIopEmulator(std::istream &i, ps2x::iop::IopEmulatorSnapshot &e)
        {
            rIopMemory(i, e.memory);
            rIopKernel(i, e.kernel);
            rIopCdvd(i, e.cdvd);
            rIopRpc(i, e.rpc);
            rIopIntrman(i, e.intrman);
            e.timrman = rBlob<ps2x::iop::IopTimrmanSnapshot>(i);
            rIopIoman(i, e.ioman);
            rIopImports(i, e.imports);
            uint64_t n = rU64(i);
            e.modules.resize(static_cast<size_t>(n));
            for (auto &p : e.modules)
            {
                p.first = rI32(i);
                rIopModule(i, p.second);
            }
            n = rU64(i);
            e.pendingDmaInterrupts.resize(static_cast<size_t>(n));
            for (auto &p : e.pendingDmaInterrupts)
            {
                p.first = rI32(i);
                p.second = rU64(i);
            }
            e.earliestDmaInterrupt = rU64(i);
            n = rU64(i);
            e.pendingGuestCallbacks.resize(static_cast<size_t>(n));
            for (auto &p : e.pendingGuestCallbacks)
            {
                p.first = rU64(i);
                p.second = rBlob<ps2x::iop::IopGuestCallbackSnapshot>(i);
            }
            e.nextModuleId = rU32(i);
            e.totalCycles = rU64(i);
            e.spu2Cycle = rU64(i);
            e.totalInstructions = rU64(i);
            e.eeCycleCarry = rU64(i);
            e.servicingDmaInterrupts = rBool(i);
            e.servicingGuestCallbacks = rBool(i);
            e.callDepth = rU32(i);
            e.secrMcCommandHandler = rBlob<ps2x::iop::IopGuestCallbackSnapshot>(i);
            e.secrMcDevIdHandler = rBlob<ps2x::iop::IopGuestCallbackSnapshot>(i);
            e.checkKelfPathCallback = rBlob<ps2x::iop::IopGuestCallbackSnapshot>(i);
        }

        void wIopState(std::ostream &o, const ps2x::iop::IopStateSnapshot &s)
        {
            wIopEmulator(o, s.emulator);
            wIopModuleManager(o, s.moduleManager);
        }
        void rIopState(std::istream &i, ps2x::iop::IopStateSnapshot &s)
        {
            rIopEmulator(i, s.emulator);
            rIopModuleManager(i, s.moduleManager);
        }

        // ---- EE scheduler codecs -----------------------------------------------------

        void wEeThread(std::ostream &o, const EeThreadStateSnapshot &t)
        {
            wI32(o, t.id);
            wBlob(o, t.context);
            wU32(o, t.entry);
            wU32(o, t.stack);
            wU32(o, t.stackSize);
            wU32(o, t.gp);
            wU32(o, t.attr);
            wU32(o, t.option);
            wU32(o, t.arg);
            wI32(o, t.initialPriority);
            wI32(o, t.currentPriority);
            wU8(o, t.status);
            wI32(o, t.suspendCount);
            wU32(o, t.wakeupCount);
            wU64(o, t.lastReadyCycle);
            wU64(o, t.waitEnterCycle);
            wU64(o, t.waitEnterVblank);
            wU32(o, t.waitCount);
            wBool(o, t.ownsStack);
            wU32(o, t.tlsBase);
            wU8(o, t.waitReason);
            wI32(o, t.waitSemaId);
            wU32(o, t.waitEvflagId);
            wU32(o, t.waitEvflagBits);
            wU32(o, t.waitEvflagMode);
            wU32(o, t.waitEvflagResultAddress);
            wU64(o, t.waitVsyncAfterTick);
            wI32(o, t.waitVsyncFixedResult);
            wU32(o, t.waitExternalType);
            wU64(o, t.waitExternalToken);
            wVecBlob(o, t.invocations);
        }
        void rEeThread(std::istream &i, EeThreadStateSnapshot &t)
        {
            t.id = rI32(i);
            t.context = rBlob<R5900Context>(i);
            t.entry = rU32(i);
            t.stack = rU32(i);
            t.stackSize = rU32(i);
            t.gp = rU32(i);
            t.attr = rU32(i);
            t.option = rU32(i);
            t.arg = rU32(i);
            t.initialPriority = rI32(i);
            t.currentPriority = rI32(i);
            t.status = rU8(i);
            t.suspendCount = rI32(i);
            t.wakeupCount = rU32(i);
            t.lastReadyCycle = rU64(i);
            t.waitEnterCycle = rU64(i);
            t.waitEnterVblank = rU64(i);
            t.waitCount = rU32(i);
            t.ownsStack = rBool(i);
            t.tlsBase = rU32(i);
            t.waitReason = rU8(i);
            t.waitSemaId = rI32(i);
            t.waitEvflagId = rU32(i);
            t.waitEvflagBits = rU32(i);
            t.waitEvflagMode = rU32(i);
            t.waitEvflagResultAddress = rU32(i);
            t.waitVsyncAfterTick = rU64(i);
            t.waitVsyncFixedResult = rI32(i);
            t.waitExternalType = rU32(i);
            t.waitExternalToken = rU64(i);
            t.invocations = rVecBlob<EeInvocationStateSnapshot>(i);
        }

        void wEeSema(std::ostream &o, const EeSemaStateSnapshot &s)
        {
            wI32(o, s.id);
            wI32(o, s.count);
            wI32(o, s.maxCount);
            wI32(o, s.initCount);
            wU32(o, s.attr);
            wU32(o, s.option);
            wVecI32(o, s.waiters);
            wU64(o, s.lastSignalCycle);
            wU64(o, s.lastSignalVblank);
            wI32(o, s.lastSignalerThreadId);
            wU32(o, s.signalCount);
        }
        void rEeSema(std::istream &i, EeSemaStateSnapshot &s)
        {
            s.id = rI32(i);
            s.count = rI32(i);
            s.maxCount = rI32(i);
            s.initCount = rI32(i);
            s.attr = rU32(i);
            s.option = rU32(i);
            s.waiters = rVecI32(i);
            s.lastSignalCycle = rU64(i);
            s.lastSignalVblank = rU64(i);
            s.lastSignalerThreadId = rI32(i);
            s.signalCount = rU32(i);
        }

        void wEeEvflag(std::ostream &o, const EeEvflagStateSnapshot &s)
        {
            wI32(o, s.id);
            wU32(o, s.attr);
            wU32(o, s.option);
            wU32(o, s.initBits);
            wU32(o, s.bits);
            wVecI32(o, s.waiters);
        }
        void rEeEvflag(std::istream &i, EeEvflagStateSnapshot &s)
        {
            s.id = rI32(i);
            s.attr = rU32(i);
            s.option = rU32(i);
            s.initBits = rU32(i);
            s.bits = rU32(i);
            s.waiters = rVecI32(i);
        }

        void wEeScheduler(std::ostream &o, const EeSchedulerStateSnapshot &s)
        {
            wU64(o, s.eeCycle);
            wU64(o, s.sliceEndCycle);
            wU64(o, s.nextEventCycle);
            wI32(o, s.currentThreadId);
            wU64(o, s.vsyncTick);
            wI32(o, s.nextThreadId);
            wI32(o, s.nextInvocationThreadId);
            wI32(o, s.nextSemaphoreId);
            wI32(o, s.nextEventFlagId);
            wI32(o, s.nextAlarmId);
            wI32(o, s.nextIntcHandlerId);
            wI32(o, s.nextDmacHandlerId);
            wI32(o, s.intcHeadOrder);
            wI32(o, s.intcTailOrder);
            wI32(o, s.dmacHeadOrder);
            wI32(o, s.dmacTailOrder);
            wU32(o, s.enabledIntcMask);
            wU32(o, s.enabledDmacMask);
            wU64(o, s.eventSequence);
            wU64(o, s.invocationSequence);
            wU32(o, s.vsyncFlagAddress);
            wU32(o, s.vsyncTickAddress);
            wU32(o, s.gsVSyncCallback);
            wU32(o, s.gsVSyncCallbackGp);
            wU32(o, s.gsVSyncCallbackSp);
            wU64(o, s.threads.size());
            for (const auto &t : s.threads) wEeThread(o, t);
            wU64(o, s.semaphores.size());
            for (const auto &x : s.semaphores) wEeSema(o, x);
            wU64(o, s.eventFlags.size());
            for (const auto &x : s.eventFlags) wEeEvflag(o, x);
            wVecBlob(o, s.alarms);
            wVecBlob(o, s.intcHandlers);
            wVecBlob(o, s.dmacHandlers);
            wVecVecI32(o, s.readyQueues);
            wVecBlob(o, s.deadlines);
            wVecBlob(o, s.pendingInvocations);
            wU64(o, s.invocationStackTops.size());
            for (const auto &p : s.invocationStackTops)
            {
                wU64(o, p.first);
                wU32(o, p.second);
            }
        }
        void rEeScheduler(std::istream &i, EeSchedulerStateSnapshot &s)
        {
            s.eeCycle = rU64(i);
            s.sliceEndCycle = rU64(i);
            s.nextEventCycle = rU64(i);
            s.currentThreadId = rI32(i);
            s.vsyncTick = rU64(i);
            s.nextThreadId = rI32(i);
            s.nextInvocationThreadId = rI32(i);
            s.nextSemaphoreId = rI32(i);
            s.nextEventFlagId = rI32(i);
            s.nextAlarmId = rI32(i);
            s.nextIntcHandlerId = rI32(i);
            s.nextDmacHandlerId = rI32(i);
            s.intcHeadOrder = rI32(i);
            s.intcTailOrder = rI32(i);
            s.dmacHeadOrder = rI32(i);
            s.dmacTailOrder = rI32(i);
            s.enabledIntcMask = rU32(i);
            s.enabledDmacMask = rU32(i);
            s.eventSequence = rU64(i);
            s.invocationSequence = rU64(i);
            s.vsyncFlagAddress = rU32(i);
            s.vsyncTickAddress = rU32(i);
            s.gsVSyncCallback = rU32(i);
            s.gsVSyncCallbackGp = rU32(i);
            s.gsVSyncCallbackSp = rU32(i);
            uint64_t n = rU64(i);
            s.threads.resize(static_cast<size_t>(n));
            for (auto &t : s.threads) rEeThread(i, t);
            n = rU64(i);
            s.semaphores.resize(static_cast<size_t>(n));
            for (auto &x : s.semaphores) rEeSema(i, x);
            n = rU64(i);
            s.eventFlags.resize(static_cast<size_t>(n));
            for (auto &x : s.eventFlags) rEeEvflag(i, x);
            s.alarms = rVecBlob<EeAlarmStateSnapshot>(i);
            s.intcHandlers = rVecBlob<EeIrqStateSnapshot>(i);
            s.dmacHandlers = rVecBlob<EeIrqStateSnapshot>(i);
            s.readyQueues = rVecVecI32(i);
            s.deadlines = rVecBlob<EeDeadlineStateSnapshot>(i);
            s.pendingInvocations = rVecBlob<EeInvocationStateSnapshot>(i);
            n = rU64(i);
            s.invocationStackTops.resize(static_cast<size_t>(n));
            for (auto &p : s.invocationStackTops)
            {
                p.first = rU64(i);
                p.second = rU32(i);
            }
        }

        // ---- subsystem codecs --------------------------------------------------------

        void wRpcHost(std::ostream &o, const ps2_subsystem_state::RpcHostSnapshot &r)
        {
            wMapU32(o, r.servers);
            wMapU32(o, r.clients);
            wU32(o, r.nextId);
            wU32(o, r.packetIndex);
            wU32(o, r.serverIndex);
            wU32(o, r.activeQueue);
            wBool(o, r.initialized);
        }
        void rRpcHost(std::istream &i, ps2_subsystem_state::RpcHostSnapshot &r)
        {
            r.servers = rMapU32<ps2_subsystem_state::RpcServerSnapshot>(i);
            r.clients = rMapU32<ps2_subsystem_state::RpcClientSnapshot>(i);
            r.nextId = rU32(i);
            r.packetIndex = rU32(i);
            r.serverIndex = rU32(i);
            r.activeQueue = rU32(i);
            r.initialized = rBool(i);
        }

        void wSifHost(std::ostream &o, const ps2_subsystem_state::SifHostSnapshot &s)
        {
            wMapU32(o, s.regs);
            wMapU32(o, s.sregs);
            wMapU32(o, s.cmdHandlers);
            wU32(o, s.cmdBuffer);
            wU32(o, s.sysCmdBuffer);
            wBool(o, s.cmdInitialized);
            wU32(o, s.nextDmaTransferId);
        }
        void rSifHost(std::istream &i, ps2_subsystem_state::SifHostSnapshot &s)
        {
            s.regs = rMapU32<uint32_t>(i);
            s.sregs = rMapU32<uint32_t>(i);
            s.cmdHandlers = rMapU32<ps2_subsystem_state::SifCmdHandlerSnapshot>(i);
            s.cmdBuffer = rU32(i);
            s.sysCmdBuffer = rU32(i);
            s.cmdInitialized = rBool(i);
            s.nextDmaTransferId = rU32(i);
        }

        // ---- transient codecs --------------------------------------------------------

        void wCodeRegion(std::ostream &o, const GameState::CodeRegionSnapshot &r)
        {
            wU32(o, r.start);
            wU32(o, r.end);
            wVecBool(o, r.modified);
        }
        void rCodeRegion(std::istream &i, GameState::CodeRegionSnapshot &r)
        {
            r.start = rU32(i);
            r.end = rU32(i);
            r.modified = rVecBool(i);
        }

        void wPendingTransfer(std::ostream &o, const PendingTransferSnapshot &t)
        {
            wBool(o, t.fromScratchpad);
            wU32(o, t.srcAddr);
            wU32(o, t.qwc);
            wBytes(o, t.chainData);
        }
        void rPendingTransfer(std::istream &i, PendingTransferSnapshot &t)
        {
            t.fromScratchpad = rBool(i);
            t.srcAddr = rU32(i);
            t.qwc = rU32(i);
            t.chainData = rBytes(i);
        }

        void wGifArbiterPacket(std::ostream &o, const GifArbiterPacketSnapshot &p)
        {
            wU8(o, p.pathId);
            wBool(o, p.path2DirectHl);
            wBool(o, p.path3Image);
            wBytes(o, p.data);
        }
        void rGifArbiterPacket(std::istream &i, GifArbiterPacketSnapshot &p)
        {
            p.pathId = rU8(i);
            p.path2DirectHl = rBool(i);
            p.path3Image = rBool(i);
            p.data = rBytes(i);
        }

        // ---- top-level GameState -----------------------------------------------------

        void writeGameState(std::ostream &o, const GameState &s)
        {
            wBytes(o, s.rdram);
            wBytes(o, s.scratchpad);
            wBytes(o, s.iopRam);
            wIopState(o, s.iopState);
            wBytes(o, s.gsVram);
            wBlob(o, s.gs);
            wBlob(o, s.vif0);
            wBlob(o, s.vif1);
            wBlob(o, s.dma);
            wBlob(o, s.eeTimers);
            wVecBlob(o, s.tlb);
            wMapU32(o, s.ioRegisters);
            wBytes(o, s.vu0Code);
            wBytes(o, s.vu0Data);
            wBytes(o, s.vu1Code);
            wBytes(o, s.vu1Data);
            wU64(o, s.codeRegions.size());
            for (const auto &r : s.codeRegions) wCodeRegion(o, r);
            wU64(o, s.rng);
            wBlob(o, s.cpu);
            wU32(o, s.guestHeapBase);
            wU32(o, s.guestHeapEnd);
            wU32(o, s.guestHeapLimit);
            wU32(o, s.guestHeapSuggestedBase);
            wBool(o, s.guestHeapConfigured);
            wU32(o, s.asyncCallbackStackFloor);
            wU32(o, s.asyncCallbackStackTop);
            wVecBlob(o, s.guestHeapBlocks);
            wEeScheduler(o, s.scheduler);
            wRpcHost(o, s.rpc);
            wSifHost(o, s.sif);
            wBlob(o, s.audio);
            wBlob(o, s.vu0Interpreter);
            wBlob(o, s.vu1Interpreter);
            wBool(o, s.rdramDeltaEncoded);
            wVecU32(o, s.rdramDirtyPages);
            wBytes(o, s.rdramDirtyData);
            wU64(o, s.pendingGifTransfers.size());
            for (const auto &t : s.pendingGifTransfers) wPendingTransfer(o, t);
            wU64(o, s.pendingVif0Transfers.size());
            for (const auto &t : s.pendingVif0Transfers) wPendingTransfer(o, t);
            wU64(o, s.pendingVif1Transfers.size());
            for (const auto &t : s.pendingVif1Transfers) wPendingTransfer(o, t);
            wVecU32(o, s.completedDmacCauses);
            wBool(o, s.path3Masked);
            wVecVecU8(o, s.path3MaskedFifo);
            wU32(o, s.vif1PendingPath2ImageQwc);
            wBool(o, s.vif1PendingPath2DirectHl);
            wU32(o, s.stalledDrainChannel);
            wU64(o, s.gifArbiterQueue.size());
            for (const auto &p : s.gifArbiterQueue) wGifArbiterPacket(o, p);
        }

        void readGameState(std::istream &i, GameState &s)
        {
            s.rdram = rBytes(i);
            s.scratchpad = rBytes(i);
            s.iopRam = rBytes(i);
            rIopState(i, s.iopState);
            s.gsVram = rBytes(i);
            // GSRegisters has std::atomic members (non-copyable) and dma is a C
            // array member: read raw bytes into the members (no copy/move/assign).
            i.read(reinterpret_cast<char *>(&s.gs), static_cast<std::streamsize>(sizeof(s.gs)));
            s.vif0 = rBlob<VIFRegisters>(i);
            s.vif1 = rBlob<VIFRegisters>(i);
            i.read(reinterpret_cast<char *>(s.dma), static_cast<std::streamsize>(sizeof(s.dma)));
            s.eeTimers = rBlob<std::array<EeTimerStateSnapshot, 4>>(i);
            s.tlb = rVecBlob<TlbEntryStateSnapshot>(i);
            s.ioRegisters = rMapU32<uint32_t>(i);
            s.vu0Code = rBytes(i);
            s.vu0Data = rBytes(i);
            s.vu1Code = rBytes(i);
            s.vu1Data = rBytes(i);
            uint64_t n = rU64(i);
            s.codeRegions.resize(static_cast<size_t>(n));
            for (auto &r : s.codeRegions) rCodeRegion(i, r);
            s.rng = rU64(i);
            s.cpu = rBlob<R5900Context>(i);
            s.guestHeapBase = rU32(i);
            s.guestHeapEnd = rU32(i);
            s.guestHeapLimit = rU32(i);
            s.guestHeapSuggestedBase = rU32(i);
            s.guestHeapConfigured = rBool(i);
            s.asyncCallbackStackFloor = rU32(i);
            s.asyncCallbackStackTop = rU32(i);
            s.guestHeapBlocks = rVecBlob<GuestHeapBlockStateSnapshot>(i);
            rEeScheduler(i, s.scheduler);
            rRpcHost(i, s.rpc);
            rSifHost(i, s.sif);
            s.audio = rBlob<ps2_subsystem_state::AudioStubSnapshot>(i);
            s.vu0Interpreter = rBlob<VU1Interpreter::StateSnapshot>(i);
            s.vu1Interpreter = rBlob<VU1Interpreter::StateSnapshot>(i);
            s.rdramDeltaEncoded = rBool(i);
            s.rdramDirtyPages = rVecU32(i);
            s.rdramDirtyData = rBytes(i);
            n = rU64(i);
            s.pendingGifTransfers.resize(static_cast<size_t>(n));
            for (auto &t : s.pendingGifTransfers) rPendingTransfer(i, t);
            n = rU64(i);
            s.pendingVif0Transfers.resize(static_cast<size_t>(n));
            for (auto &t : s.pendingVif0Transfers) rPendingTransfer(i, t);
            n = rU64(i);
            s.pendingVif1Transfers.resize(static_cast<size_t>(n));
            for (auto &t : s.pendingVif1Transfers) rPendingTransfer(i, t);
            s.completedDmacCauses = rVecU32(i);
            s.path3Masked = rBool(i);
            s.path3MaskedFifo = rVecVecU8(i);
            s.vif1PendingPath2ImageQwc = rU32(i);
            s.vif1PendingPath2DirectHl = rBool(i);
            s.stalledDrainChannel = rU32(i);
            n = rU64(i);
            s.gifArbiterQueue.resize(static_cast<size_t>(n));
            for (auto &p : s.gifArbiterQueue) rGifArbiterPacket(i, p);
        }
    } // namespace

    bool writeToFile(const GameState &state, const std::string &path)
    {
        std::ofstream o(path, std::ios::binary | std::ios::trunc);
        if (!o) return false;
        o.write(kMagic, sizeof(kMagic));
        wU32(o, kVersion);
        writeGameState(o, state);
        o.flush();
        return static_cast<bool>(o);
    }

    bool readFromFile(GameState &state, const std::string &path)
    {
        std::ifstream i(path, std::ios::binary);
        if (!i) return false;
        char magic[8] = {};
        i.read(magic, sizeof(magic));
        if (std::memcmp(magic, kMagic, sizeof(kMagic)) != 0) return false;
        const uint32_t version = rU32(i);
        if (version != kVersion) return false;
        readGameState(i, state);
        return static_cast<bool>(i) || i.eof();
    }
} // namespace state_dump