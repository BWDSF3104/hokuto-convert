#include "iop_module_manager.h"

#include "ps2x/iop/ps2_path.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>

namespace ps2x::iop::detail
{
    namespace
    {
        bool inputDiagEnabled()
        {
            static const bool enabled = std::getenv("PS2X_INPUT_DIAG") != nullptr;
            return enabled;
        }

        bool isInputModuleKey(std::string_view key)
        {
            return key == "padman" || key == "xpadman";
        }

        void logInputModule(std::string_view kind, std::string_view key, int32_t moduleId, bool physical, int references)
        {
            if (!inputDiagEnabled() || !isInputModuleKey(key))
                return;
            static int remaining = 16;
            if (remaining <= 0)
                return;
            --remaining;
            std::printf("[input-diag:module] kind=%s key=%s id=%d physical=%d references=%d\n",
                        std::string(kind).c_str(), std::string(key).c_str(), moduleId, physical ? 1 : 0, references);
        }
    }

    IopModuleManager::IopModuleManager()
    {
        // ROM modules that the no-BIOS HLE environment can legitimately provide. 
        // Entries with RPC services become routable only after load.
        constexpr std::string_view modules[] = {
            "sysmem",
            "loadcore",
            "intrman",
            "sifman",
            "sifcmd",
            "sifinit",
            "ioman",
            "iomanx",
            "modload",
            "stdio",
            "sysclib",
            "thbase",
            "thevent",
            "thsemap",
            "thmsgbx",
            "timrman",
            "vblank",
            "secrman",
            "sio2man",
            "xsio2man",
            "sio2d",
            "padman",
            "xpadman",
            "mcman",
            "xmcman",
            "mcserv",
            "libsd",
            "cdvdman",
            "cdvdfsv",
            "dev9",
            "usbd",
            "usbhdfsd",
            "udnl",
            "fileio",
            "poweroff",
            "netman",
            "ps2ip",
            "dbcman",
            "dbcm",
        };
        for (const std::string_view module : modules)
            m_builtinKeys.emplace(module);
    }

    void IopModuleManager::captureState(IopModuleManagerSnapshot &out) const
    {
        out.records.clear();
        out.records.reserve(m_records.size());
        for (const auto &[id, record] : m_records)
            out.records.emplace_back(id, IopModuleManagerRecordSnapshot{record.key, record.references, record.physical});
        std::sort(out.records.begin(), out.records.end(),
                  [](const auto &a, const auto &b) { return a.first < b.first; });
        out.hleIdsByKey.clear();
        out.hleIdsByKey.reserve(m_hleIdsByKey.size());
        for (const auto &[key, id] : m_hleIdsByKey)
            out.hleIdsByKey.emplace_back(key, id);
        std::sort(out.hleIdsByKey.begin(), out.hleIdsByKey.end(),
                  [](const auto &a, const auto &b) { return a.first < b.first; });
        out.loadedKeyReferences.clear();
        out.loadedKeyReferences.reserve(m_loadedKeyReferences.size());
        for (const auto &[key, count] : m_loadedKeyReferences)
            out.loadedKeyReferences.emplace_back(key, count);
        std::sort(out.loadedKeyReferences.begin(), out.loadedKeyReferences.end(),
                  [](const auto &a, const auto &b) { return a.first < b.first; });
        out.nextHleId = m_nextHleId;
    }

    void IopModuleManager::restoreState(const IopModuleManagerSnapshot &in)
    {
        m_records.clear();
        for (const auto &[id, record] : in.records)
            m_records.emplace(id, Record{record.key, record.references, record.physical});
        m_hleIdsByKey.clear();
        for (const auto &[key, id] : in.hleIdsByKey)
            m_hleIdsByKey.emplace(key, id);
        m_loadedKeyReferences.clear();
        for (const auto &[key, count] : in.loadedKeyReferences)
            m_loadedKeyReferences.emplace(key, count);
        m_nextHleId = in.nextHleId;
        // m_builtinKeys / m_serviceKeys are set at construction (invariant) and not snapshotted.
    }

    void IopModuleManager::reset()
    {
        m_records.clear();
        m_hleIdsByKey.clear();
        m_loadedKeyReferences.clear();
        m_nextHleId = 0x40000000;
    }

    void IopModuleManager::setServiceModuleKeys(std::vector<std::string> keys)
    {
        m_serviceKeys.clear();
        for (std::string &key : keys)
        {
            const std::string normalized = ps2PathLeafKey(key);
            if (!normalized.empty())
                m_serviceKeys.emplace(normalized);
        }
    }

    ModuleLoadResult IopModuleManager::loadHle(std::string_view path)
    {
        ModuleLoadResult result{true, -1, -1};
        const std::string key = ps2PathLeafKey(path);
        if (key.empty() || (!m_builtinKeys.contains(key) && !m_serviceKeys.contains(key)))
            return result;

        const auto existing = m_hleIdsByKey.find(key);
        if (existing != m_hleIdsByKey.end())
        {
            Record &record = m_records[existing->second];
            ++record.references;
            addLoadedKey(key);
            logInputModule("hle_existing", key, existing->second, false, record.references);
            result.moduleId = existing->second;
            result.startResult = 0;
            return result;
        }

        if (m_nextHleId <= 0)
            return result;
        const int32_t id = m_nextHleId++;
        m_records.emplace(id, Record{key, 1u, false});
        m_hleIdsByKey.emplace(key, id);
        addLoadedKey(key);
        logInputModule("hle_new", key, id, false, 1);
        result.moduleId = id;
        result.startResult = 0;
        return result;
    }

    void IopModuleManager::observePhysicalLoad(int32_t moduleId, std::string_view path)
    {
        if (moduleId <= 0)
            return;
        const std::string key = ps2PathLeafKey(path);
        if (key.empty())
            return;
        m_records[moduleId] = Record{key, 1u, true};
        addLoadedKey(key);
        logInputModule("physical_load", key, moduleId, true, 1);
    }

    bool IopModuleManager::stopHle(int32_t moduleId, int32_t *result)
    {
        const auto found = m_records.find(moduleId);
        if (found == m_records.end() || found->second.physical)
            return false;

        Record &record = found->second;
        removeLoadedKey(record.key);
        if (record.references > 1u)
        {
            --record.references;
        }
        else
        {
            m_hleIdsByKey.erase(record.key);
            m_records.erase(found);
        }
        if (result)
            *result = 0;
        return true;
    }

    void IopModuleManager::observePhysicalStop(int32_t moduleId)
    {
        const auto found = m_records.find(moduleId);
        if (found == m_records.end() || !found->second.physical)
            return;
        removeLoadedKey(found->second.key);
        m_records.erase(found);
    }

    bool IopModuleManager::isLoaded(std::span<const std::string_view> aliases) const
    {
        if (aliases.empty())
            return true;
        return std::any_of(aliases.begin(), aliases.end(), [&](std::string_view alias)
                           {
                               const std::string key = ps2PathLeafKey(alias);
                               const auto found = m_loadedKeyReferences.find(key);
                               return found != m_loadedKeyReferences.end() && found->second != 0u; });
    }

    bool IopModuleManager::recognizes(std::string_view path) const
    {
        const std::string key = ps2PathLeafKey(path);
        return m_builtinKeys.contains(key) || m_serviceKeys.contains(key);
    }

    void IopModuleManager::addLoadedKey(std::string_view key)
    {
        ++m_loadedKeyReferences[std::string(key)];
    }

    void IopModuleManager::removeLoadedKey(std::string_view key)
    {
        const auto found = m_loadedKeyReferences.find(std::string(key));
        if (found == m_loadedKeyReferences.end())
            return;
        if (found->second > 1u)
            --found->second;
        else
            m_loadedKeyReferences.erase(found);
    }
}
