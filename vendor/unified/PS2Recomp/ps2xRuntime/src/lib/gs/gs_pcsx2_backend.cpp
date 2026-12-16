#include "runtime/gs/gs_pcsx2_gs.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <limits>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#if defined(_WIN32) && !defined(PLATFORM_VITA)
#include <windows.h>
#endif

namespace pcsx2gs
{
namespace
{
#if defined(_WIN32) && !defined(PLATFORM_VITA)

constexpr uint64_t kDefaultQueueBytesLimit = 64ull * 1024ull * 1024ull;
constexpr uint32_t kGsVramSize = 4u * 1024u * 1024u;

enum class WorkType
{
    Gif,
    VSync,
    Reset,
    Snapshot,
    SaveVram,
    ReadFifo,
    ReadLocal,
};

struct Work
{
    WorkType type = WorkType::Gif;
    GifPathId path = GifPathId::Path1;
    std::vector<uint8_t> data;
    Pcsx2GsPrivRegs regs{};
};

std::wstring utf8ToWide(const std::string &value)
{
    if (value.empty())
        return std::wstring();
    const int len = MultiByteToWideChar(CP_UTF8, 0, value.c_str(), -1, nullptr, 0);
    if (len <= 0)
        return std::wstring();
    std::wstring out(static_cast<size_t>(len - 1), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, value.c_str(), -1, out.data(), len);
    return out;
}

uint64_t envU64(const char *name, uint64_t fallback)
{
    const char *value = std::getenv(name);
    return (value && value[0]) ? std::strtoull(value, nullptr, 10) : fallback;
}

uint32_t envU32(const char *name, uint32_t fallback)
{
    const char *value = std::getenv(name);
    return (value && value[0]) ? static_cast<uint32_t>(std::strtoul(value, nullptr, 10)) : fallback;
}

bool openDiagEnabled()
{
    static const bool enabled = std::getenv("PS2X_PCSX2GS_OPEN_DIAG") != nullptr ||
                                std::getenv("PS2X_GS_AUTHORITATIVE") != nullptr;
    return enabled;
}

void logOpenDiag(const char *msg, HWND child = nullptr, HWND parent = nullptr)
{
    if (!openDiagEnabled())
        return;
    std::printf("[pcsx2gs-open-diag] %s child=%p parent=%p\n", msg, static_cast<void *>(child), static_cast<void *>(parent));
    std::fflush(stdout);
}

class Adapter
{
public:
    Adapter() = default;
    ~Adapter()
    {
        shutdown();
    }

    void configure(const InitParams &params)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_config = params;
    }

    bool initializeConfigured()
    {
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            if (m_initialized.load() && m_active.load())
                return true;
            if (m_workerStarted.load())
                return m_active.load();
        }

        logOpenDiag("initialize_start", m_child, static_cast<HWND>(m_config.hwnd));
        m_queueBytesLimit = envU64("PS2X_PCSX2GS_QUEUE_BYTES", kDefaultQueueBytesLimit);
        if (m_queueBytesLimit < 4096ull)
            m_queueBytesLimit = 0ull;

        if (!prepareOnCallerThread())
        {
            logOpenDiag("initialize_prepare_failed", m_child, static_cast<HWND>(m_config.hwnd));
            closeOnCallerThread();
            return false;
        }

        {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_prepared = true;
            m_ready.store(false);
            m_stop.store(false);
        }

        m_workerStarted.store(true);
        m_worker = std::thread([this]() { run(); });
        logOpenDiag("worker_thread_start", m_child, static_cast<HWND>(m_config.hwnd));

        {
            std::unique_lock<std::mutex> lock(m_mutex);
            logOpenDiag("worker_ready_wait_start", m_child, static_cast<HWND>(m_config.hwnd));
            m_cv.wait(lock, [this]() { return m_ready.load(); });
            logOpenDiag("worker_ready_wait_done", m_child, static_cast<HWND>(m_config.hwnd));
            if (!m_active.load())
            {
                logOpenDiag("initialize_inactive", m_child, static_cast<HWND>(m_config.hwnd));
                lock.unlock();
                if (m_worker.joinable())
                    m_worker.join();
                m_workerStarted.store(false);
                closeOnCallerThread();
                return false;
            }
        }
        return true;
    }

    void shutdown()
    {
        HWND parent = static_cast<HWND>(m_config.hwnd);
        logOpenDiag("adapter_shutdown_start", m_child, parent);
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            if (!m_workerStarted.load() && !m_prepared)
            {
                logOpenDiag("adapter_shutdown_no_worker", m_child, parent);
                return;
            }
            logOpenDiag("adapter_shutdown_stop_worker", m_child, parent);
            m_stop.store(true);
            m_cv.notify_all();
        }
        logOpenDiag("adapter_shutdown_join_start", m_child, parent);
        if (m_worker.joinable())
        {
            logOpenDiag("adapter_shutdown_join_joinable", m_child, parent);
            m_worker.join();
        }
        else
        {
            logOpenDiag("adapter_shutdown_join_not_joinable", m_child, parent);
        }
        logOpenDiag("adapter_shutdown_join_done", m_child, parent);
        m_workerStarted.store(false);
        m_initialized.store(false);
        m_active.store(false);
        closeOnCallerThread();
    }

    bool active() const
    {
        return m_active.load();
    }

    bool initialized() const
    {
        return m_initialized.load();
    }

    void suppressRaw()
    {
        m_suppressCount.fetch_add(1u, std::memory_order_relaxed);
    }

    void unsuppressRaw()
    {
        m_suppressCount.fetch_sub(1u, std::memory_order_relaxed);
    }

    bool rawSuppressed() const
    {
        return m_suppressCount.load(std::memory_order_relaxed) != 0u;
    }

    bool submitGif(GifPathId pathId, const uint8_t *data, uint32_t sizeBytes)
    {
        if (!m_active.load() || !data || sizeBytes < 16u || rawSuppressed())
            return false;

        const uint32_t usableBytes = sizeBytes & ~15u;
        if (usableBytes == 0u)
            return false;

        std::unique_lock<std::mutex> lock(m_mutex);
        Work work;
        work.type = WorkType::Gif;
        work.path = pathId;
        work.data.assign(data, data + usableBytes);
        return enqueueWork(std::move(work), lock);
    }

    bool vsync(const GSRegisters &gsRegs)
    {
        if (!m_active.load())
            return false;

        std::unique_lock<std::mutex> lock(m_mutex);
        Work work;
        work.type = WorkType::VSync;
        work.regs.regset1[0] = gsRegs.pmode;
        work.regs.regset1[1] = gsRegs.smode1;
        work.regs.regset1[2] = gsRegs.smode2;
        work.regs.regset1[3] = gsRegs.srfsh;
        work.regs.regset1[4] = gsRegs.synch1;
        work.regs.regset1[5] = gsRegs.synch2;
        work.regs.regset1[6] = gsRegs.syncv;
        work.regs.regset1[7] = gsRegs.dispfb1;
        work.regs.regset1[8] = gsRegs.display1;
        work.regs.regset1[9] = gsRegs.dispfb2;
        work.regs.regset1[10] = gsRegs.display2;
        work.regs.regset1[11] = gsRegs.extbuf;
        work.regs.regset1[12] = gsRegs.extdata;
        work.regs.regset1[13] = gsRegs.extwrite;
        work.regs.regset1[14] = gsRegs.bgcolor;
        work.regs.csr = gsRegs.csr.load(std::memory_order_acquire);
        work.regs.imr = gsRegs.imr;
        work.regs.busdir = gsRegs.busdir;
        work.regs.siglblid = gsRegs.siglblid;
        return enqueueWork(std::move(work), lock);
    }

    // I.76 diagnostics (observation only): snapshot queue/worker state for the
    // wall-watchdog stall dump. try-lock: if the adapter mutex is held, report
    // queueSize=UINT64_MAX and still dump the atomics (the watchdog must never
    // block on the adapter path).
    void queueState(QueueState &out)
    {
        out.queueBytes = m_queueBytes.load(std::memory_order_relaxed);
        out.queueBytesLimit = m_queueBytesLimit;
        {
            std::unique_lock<std::mutex> lock(m_mutex, std::try_to_lock);
            out.queueSize = lock.owns_lock() ? static_cast<uint64_t>(m_queue.size()) : UINT64_MAX;
        }
        out.workerPhase = m_workerPhase.load(std::memory_order_relaxed);
        out.workType = m_workerWorkType.load(std::memory_order_relaxed);
        out.procSinceUs = m_workerProcSinceUs.load(std::memory_order_relaxed);
        out.gifCalls = m_gifCalls.load(std::memory_order_relaxed);
        out.gifBytes = m_gifBytes.load(std::memory_order_relaxed);
        out.vsyncs = m_vsyncs.load(std::memory_order_relaxed);
        out.resets = m_resets.load(std::memory_order_relaxed);
        out.dropped = m_dropped.load(std::memory_order_relaxed);
        out.active = m_active.load(std::memory_order_relaxed);
        out.ready = m_ready.load(std::memory_order_relaxed);
        out.stop = m_stop.load(std::memory_order_relaxed);
    }

    bool reset()
    {
        if (!m_active.load())
            return false;
        std::unique_lock<std::mutex> lock(m_mutex);
        Work work;
        work.type = WorkType::Reset;
        return enqueueWork(std::move(work), lock);
    }

    int snapshot(const std::string &path)
    {
        std::unique_lock<std::mutex> lock(m_mutex);
        if (!m_active || m_snapshotPending)
            return -1;

        m_snapshotPath = path;
        m_snapshotPending = true;
        m_snapshotDone = false;
        m_snapshotResult = -1;

        Work work;
        work.type = WorkType::Snapshot;
        if (!enqueueWork(std::move(work), lock))
        {
            m_snapshotPending = false;
            m_snapshotDone = false;
            return -1;
        }

        m_cv.wait(lock, [this]() { return m_snapshotDone || m_stop.load() || !m_active.load(); });

        const int result = m_snapshotDone ? m_snapshotResult : -1;
        m_snapshotPending = false;
        m_snapshotDone = false;
        return result;
    }

    bool saveVram(std::vector<uint8_t> &out)
    {
        std::unique_lock<std::mutex> lock(m_mutex);
        if (!m_active.load() || m_savePending)
            return false;

        out.assign(kGsVramSize, 0u);
        m_saveOut = &out;
        m_savePending = true;
        m_saveDone = false;
        m_saveResult = 0u;

        Work work;
        work.type = WorkType::SaveVram;
        if (!enqueueWork(std::move(work), lock))
        {
            m_saveOut = nullptr;
            m_savePending = false;
            m_saveDone = false;
            return false;
        }

        m_cv.wait(lock, [this]() { return m_saveDone || m_stop.load() || !m_active.load(); });

        const bool ok = m_saveDone && m_saveResult != 0u;
        if (ok)
            out.resize(static_cast<size_t>(m_saveResult));
        else
            out.clear();
        m_saveOut = nullptr;
        m_savePending = false;
        m_saveDone = false;
        return ok;
    }

    uint32_t readFifo(uint8_t *dst, uint32_t maxBytes)
    {
        if (!dst || maxBytes < 16u)
            return 0u;

        std::unique_lock<std::mutex> lock(m_mutex);
        if (!m_active.load() || m_readPending)
            return 0u;

        const uint32_t qwc = maxBytes / 16u;
        if (qwc == 0u)
            return 0u;

        m_readDst = dst;
        m_readQwc = qwc;
        m_readPending = true;
        m_readDone = false;
        m_readResult = 0u;

        Work work;
        work.type = WorkType::ReadFifo;
        if (!enqueueWork(std::move(work), lock))
        {
            m_readDst = nullptr;
            m_readQwc = 0u;
            m_readPending = false;
            m_readDone = false;
            return 0u;
        }

        m_cv.wait(lock, [this]() { return m_readDone || m_stop.load() || !m_active.load(); });

        const uint32_t result = m_readDone ? m_readResult : 0u;
        m_readDst = nullptr;
        m_readQwc = 0u;
        m_readPending = false;
        m_readDone = false;
        return result;
    }

    uint32_t readLocal(uint8_t *dst, uint32_t size, uint64_t bitbltbuf, uint64_t trxpos, uint64_t trxreg)
    {
        if (!dst || size == 0u)
            return 0u;

        std::unique_lock<std::mutex> lock(m_mutex);
        if (!m_active.load() || m_readLocalPending)
            return 0u;

        m_readLocalDst = dst;
        m_readLocalSize = size;
        m_readLocalBitbltbuf = bitbltbuf;
        m_readLocalTrxpos = trxpos;
        m_readLocalTrxreg = trxreg;
        m_readLocalPending = true;
        m_readLocalDone = false;
        m_readLocalResult = 0u;

        Work work;
        work.type = WorkType::ReadLocal;
        if (!enqueueWork(std::move(work), lock))
        {
            m_readLocalDst = nullptr;
            m_readLocalSize = 0u;
            m_readLocalBitbltbuf = 0u;
            m_readLocalTrxpos = 0u;
            m_readLocalTrxreg = 0u;
            m_readLocalPending = false;
            m_readLocalDone = false;
            return 0u;
        }

        m_cv.wait(lock, [this]() { return m_readLocalDone || m_stop.load() || !m_active.load(); });

        const uint32_t result = m_readLocalDone ? m_readLocalResult : 0u;
        m_readLocalDst = nullptr;
        m_readLocalSize = 0u;
        m_readLocalBitbltbuf = 0u;
        m_readLocalTrxpos = 0u;
        m_readLocalTrxreg = 0u;
        m_readLocalPending = false;
        m_readLocalDone = false;
        return result;
    }

private:
    bool enqueueWork(Work &&work, std::unique_lock<std::mutex> &lock)
    {
        if (!m_active.load() || m_stop.load())
            return false;

        const uint64_t needed = work.type == WorkType::Gif ? static_cast<uint64_t>(work.data.size()) : 0ull;
        if (m_queueBytesLimit != 0ull && m_queueBytes.load(std::memory_order_relaxed) + needed > m_queueBytesLimit)
        {
            m_cv.wait(lock, [this, needed]() {
                return m_stop.load() || !m_active.load() || m_queueBytesLimit == 0ull ||
                       m_queueBytes.load(std::memory_order_relaxed) + needed <= m_queueBytesLimit;
            });
        }

        if (m_stop.load() || !m_active.load())
            return false;

        m_queueBytes.fetch_add(needed, std::memory_order_relaxed);
        m_queue.push_back(std::move(work));
        m_cv.notify_one();
        return true;
    }

    void updateQueueBytes(const Work &work)
    {
        if (work.type == WorkType::Gif)
        {
            const uint64_t bytes = static_cast<uint64_t>(work.data.size());
            m_queueBytes.fetch_sub(bytes, std::memory_order_relaxed);
        }
    }

    void run()
    {
        logOpenDiag("worker_run_start", m_child, static_cast<HWND>(m_config.hwnd));

        if (!openApiOnWorkerThread())
        {
            logOpenDiag("worker_open_return_inactive", m_child, static_cast<HWND>(m_config.hwnd));
            std::lock_guard<std::mutex> lock(m_mutex);
            m_ready = true;
            m_cv.notify_all();
            return;
        }

        {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_initialized = true;
            m_active = true;
            m_ready = true;
            m_cv.notify_all();
        }
        logOpenDiag("worker_open_ready_active", m_child, static_cast<HWND>(m_config.hwnd));

        std::unique_lock<std::mutex> lock(m_mutex);
        while (true)
        {
            m_workerPhase.store(1u, std::memory_order_relaxed);
            m_cv.wait(lock, [this]() { return m_stop || !m_queue.empty(); });
            if (m_queue.empty())
            {
                if (m_stop)
                    break;
                continue;
            }

            Work work = std::move(m_queue.front());
            m_queue.pop_front();
            updateQueueBytes(work);
            m_cv.notify_all();
            m_workerWorkType.store(static_cast<uint32_t>(work.type), std::memory_order_relaxed);
            m_workerProcSinceUs.store(static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(
                std::chrono::steady_clock::now().time_since_epoch()).count()), std::memory_order_relaxed);
            m_workerPhase.store(2u, std::memory_order_relaxed);
            lock.unlock();
            process(work);
            lock.lock();
            m_workerProcSinceUs.store(0u, std::memory_order_relaxed);
            m_workerWorkType.store(0u, std::memory_order_relaxed);
            if (m_stop)
                break;
        }

        if (lock.owns_lock())
            lock.unlock();
        logOpenDiag("worker_loop_exit", m_child, static_cast<HWND>(m_config.hwnd));
        m_workerPhase.store(3u, std::memory_order_relaxed);
        m_active = false;
        m_initialized = false;
        {
            std::lock_guard<std::mutex> clearLock(m_mutex);
            notifyPending();
            m_cv.notify_all();
        }
        closeApiOnWorkerThread();
    }

    void notifyPending()
    {
        m_snapshotPending = false;
        m_snapshotDone = false;
        m_snapshotResult = -1;
        m_savePending = false;
        m_saveDone = false;
        m_saveResult = 0u;
        m_saveOut = nullptr;
        m_readPending = false;
        m_readDone = false;
        m_readResult = 0u;
        m_readDst = nullptr;
        m_readQwc = 0u;
        m_readLocalPending = false;
        m_readLocalDone = false;
        m_readLocalResult = 0u;
        m_readLocalDst = nullptr;
        m_readLocalSize = 0u;
        m_readLocalBitbltbuf = 0u;
        m_readLocalTrxpos = 0u;
        m_readLocalTrxreg = 0u;
    }

    bool prepareOnCallerThread()
    {
        const std::wstring dllPath = utf8ToWide(m_config.dllPath);
        const wchar_t *dllArg = dllPath.empty() ? L"pcsx2gs.dll" : dllPath.c_str();
        logOpenDiag("load_library_start");
        m_module = LoadLibraryW(dllArg);
        logOpenDiag("load_library_done");
        if (!m_module)
        {
            std::printf("[pcsx2gs-fallback] dll_load_failed path=%s err=%lu\n",
                        m_config.dllPath.c_str(), static_cast<unsigned long>(GetLastError()));
            return false;
        }

        auto getApi = reinterpret_cast<Pcsx2GsGetApiFn>(GetProcAddress(m_module, "pcsx2gs_get_api"));
        logOpenDiag("get_api_export_done");
        if (!getApi)
        {
            std::printf("[pcsx2gs-fallback] get_api_export_missing path=%s\n", m_config.dllPath.c_str());
            freeModule();
            return false;
        }

        m_api = getApi(PCSX2GS_ADAPTER_API_VERSION);
        logOpenDiag("get_api_call_done");
        if (!m_api || m_api->version < PCSX2GS_ADAPTER_API_VERSION || !m_api->open || !m_api->gif || !m_api->vsync)
        {
            std::printf("[pcsx2gs-fallback] api_unsupported path=%s\n", m_config.dllPath.c_str());
            freeModule();
            return false;
        }

        m_gifPath = reinterpret_cast<Pcsx2GsGifPathFn>(GetProcAddress(m_module, "pcsx2gs_gif_path"));
        m_usePathExport = m_gifPath != nullptr && envU32("PS2X_PCSX2GS_USE_PATH_EXPORT", 0u) != 0u;
        logOpenDiag("gif_path_export_done");

        HWND parent = static_cast<HWND>(m_config.hwnd);
        if (parent)
            SetWindowLongPtrW(parent, GWL_STYLE, GetWindowLongPtrW(parent, GWL_STYLE) | WS_CLIPCHILDREN);
        logOpenDiag("parent_style_done", nullptr, parent);

        logOpenDiag("child_window_start", nullptr, parent);
        m_child = createChildWindow(parent);
        logOpenDiag("child_window_done", m_child, parent);
        if (!m_child)
        {
            std::printf("[pcsx2gs-fallback] child_window_create_failed parent=%p\n", static_cast<void *>(parent));
            freeModule();
            return false;
        }

        m_params = {};
        m_params.hwnd = m_child;
        m_params.width = m_config.width;
        m_params.height = m_config.height;
        m_params.scale = m_config.scale;
        m_params.resources = m_config.resources.empty() ? nullptr : m_config.resources.c_str();
        m_params.cache = m_config.cache.empty() ? nullptr : m_config.cache.c_str();
        m_params.vsync = m_config.vsync;
        m_params.stretch = m_config.stretch;
        m_params.options = m_config.options.empty() ? nullptr : m_config.options.c_str();

        if (m_params.cache)
            CreateDirectoryW(utf8ToWide(m_params.cache).c_str(), nullptr);
        logOpenDiag("cache_prepare_done", m_child, parent);
        return true;
    }

    void closeApiOnWorkerThread()
    {
        HWND parent = static_cast<HWND>(m_config.hwnd);
        if (!m_apiOpen || !m_api || !m_api->close)
        {
            logOpenDiag("worker_close_api_skip", m_child, parent);
            return;
        }
        logOpenDiag("worker_close_api_start", m_child, parent);
        m_api->close();
        m_apiOpen = false;
        logOpenDiag("worker_close_api_done", m_child, parent);
    }

    bool openApiOnWorkerThread()
    {
        HWND parent = static_cast<HWND>(m_config.hwnd);
        logOpenDiag("api_open_start", m_child, parent);
        const bool apiOpen = m_api && m_api->open ? m_api->open(&m_params) : false;
        logOpenDiag(apiOpen ? "api_open_done" : "api_open_failed", m_child, parent);
        if (!apiOpen)
        {
            std::printf("[pcsx2gs-fallback] open_failed resources=%s cache=%s\n",
                        m_params.resources ? m_params.resources : "", m_params.cache ? m_params.cache : "");
            return false;
        }

        m_apiOpen = true;
        std::printf("[pcsx2gs-open] child=%p parent=%p size=%ux%u scale=%.2f vsync=%u stretch=%u resources=%s cache=%s options=%s\n",
                    static_cast<void *>(m_child), static_cast<void *>(parent), m_params.width, m_params.height, m_params.scale,
                    m_params.vsync, m_params.stretch, m_params.resources ? m_params.resources : "", m_params.cache ? m_params.cache : "",
                    m_params.options ? m_params.options : "");
        return true;
    }

    HWND createChildWindow(HWND parent)
    {
        static bool classRegistered = false;
        const wchar_t *className = L"PCSX2GSAdapterChild";
        if (!classRegistered)
        {
            WNDCLASSEXW wc{};
            wc.cbSize = sizeof(wc);
            wc.style = CS_HREDRAW | CS_VREDRAW;
            wc.lpfnWndProc = DefWindowProcW;
            wc.hInstance = GetModuleHandleW(nullptr);
            wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(IDC_ARROW));
            wc.hbrBackground = reinterpret_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
            wc.lpszClassName = className;
            if (!RegisterClassExW(&wc))
                return nullptr;
            classRegistered = true;
        }

        HWND child = CreateWindowExW(0, className, L"PCSX2 GS", WS_CHILD | WS_VISIBLE,
                                     m_config.x, m_config.y, static_cast<int>(m_config.width), static_cast<int>(m_config.height),
                                     parent, nullptr, GetModuleHandleW(nullptr), nullptr);
        if (child)
        {
            ShowWindow(child, SW_SHOW);
            return child;
        }
        // Addendum-21: window-creation failure diagnosis (i84blockdiag seat2 died
        // with child_window_create_failed; GetLastError was not recorded). The
        // interleaved retry must not overwrite the code before the fallback log.
        const unsigned long childErr = GetLastError();
        std::printf("[pcsx2gs-fallback] child_window_failed err=%lu parent=%p\n",
                    childErr, static_cast<void *>(parent));

        child = CreateWindowExW(0, className, L"PCSX2 GS", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                                100, 100, static_cast<int>(m_config.width), static_cast<int>(m_config.height),
                                nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
        if (child)
        {
            ShowWindow(child, SW_SHOW);
            return child;
        }
        std::printf("[pcsx2gs-fallback] overlapped_window_failed err=%lu\n", GetLastError());
        return child;
    }

    void process(const Work &work)
    {
        try
        {
            switch (work.type)
            {
            case WorkType::Gif:
            {
                const uint32_t qwc = static_cast<uint32_t>(work.data.size() / 16ull);
                if (qwc != 0u && work.data.data())
                {
                    if (m_usePathExport && m_gifPath)
                        m_gifPath(static_cast<int>(work.path), work.data.data(), qwc);
                    else
                        m_api->gif(work.data.data(), qwc);
                    m_gifCalls.fetch_add(1u, std::memory_order_relaxed);
                    m_gifBytes.fetch_add(static_cast<uint64_t>(qwc) * 16ull, std::memory_order_relaxed);
                }
                break;
            }
            case WorkType::VSync:
                m_api->vsync(&work.regs);
                m_vsyncs.fetch_add(1u, std::memory_order_relaxed);
                maybeLogSummary();
                break;
            case WorkType::Reset:
                if (m_api->reset)
                    m_api->reset();
                m_resets.fetch_add(1u, std::memory_order_relaxed);
                break;
            case WorkType::Snapshot:
            {
                std::string path;
                {
                    std::lock_guard<std::mutex> lock(m_mutex);
                    path = m_snapshotPath;
                }
                int result = -1;
                if (m_api->snapshot)
                    result = m_api->snapshot(path.c_str());
                std::lock_guard<std::mutex> lock(m_mutex);
                m_snapshotResult = result;
                m_snapshotDone = true;
                m_cv.notify_all();
                break;
            }
            case WorkType::SaveVram:
            {
                std::vector<uint8_t> *out = nullptr;
                {
                    std::lock_guard<std::mutex> lock(m_mutex);
                    out = m_saveOut;
                }
                uint32_t bytes = 0u;
                if (out && m_api->save_vram)
                    bytes = m_api->save_vram(out->data(), static_cast<uint32_t>(out->size()));
                std::lock_guard<std::mutex> lock(m_mutex);
                m_saveResult = bytes;
                m_saveDone = true;
                m_cv.notify_all();
                break;
            }
            case WorkType::ReadFifo:
            {
                uint8_t *dst = nullptr;
                uint32_t qwc = 0u;
                {
                    std::lock_guard<std::mutex> lock(m_mutex);
                    dst = m_readDst;
                    qwc = m_readQwc;
                }
                uint32_t bytes = 0u;
                if (dst && qwc != 0u && m_api->read_fifo)
                {
                    m_api->read_fifo(dst, qwc);
                    bytes = qwc * 16u;
                }
                std::lock_guard<std::mutex> lock(m_mutex);
                m_readResult = bytes;
                m_readDone = true;
                m_cv.notify_all();
                break;
            }
            case WorkType::ReadLocal:
            {
                uint8_t *dst = nullptr;
                uint32_t size = 0u;
                uint64_t bitbltbuf = 0u;
                uint64_t trxpos = 0u;
                uint64_t trxreg = 0u;
                {
                    std::lock_guard<std::mutex> lock(m_mutex);
                    dst = m_readLocalDst;
                    size = m_readLocalSize;
                    bitbltbuf = m_readLocalBitbltbuf;
                    trxpos = m_readLocalTrxpos;
                    trxreg = m_readLocalTrxreg;
                }
                uint32_t bytes = 0u;
                if (dst && size != 0u && m_api->read_local)
                    bytes = m_api->read_local(dst, size, bitbltbuf, trxpos, trxreg);
                std::lock_guard<std::mutex> lock(m_mutex);
                m_readLocalResult = bytes;
                m_readLocalDone = true;
                m_cv.notify_all();
                break;
            }
            }
        }
        catch (const std::exception &e)
        {
            std::printf("[pcsx2gs-error] %s\n", e.what());
            m_active = false;
            m_stop = true;
            std::lock_guard<std::mutex> lock(m_mutex);
            notifyPending();
            m_cv.notify_all();
        }
        catch (...)
        {
            std::printf("[pcsx2gs-error] unknown_exception\n");
            m_active = false;
            m_stop = true;
            std::lock_guard<std::mutex> lock(m_mutex);
            notifyPending();
            m_cv.notify_all();
        }
    }

    void maybeLogSummary()
    {
        const uint64_t vsyncs = m_vsyncs.load(std::memory_order_relaxed);
        if ((vsyncs & 0x3ffull) == 0ull)
        {
            std::printf("[pcsx2gs-summary] gif_calls=%llu gif_bytes=%llu vsyncs=%llu resets=%llu queue_bytes=%llu dropped=%llu\n",
                        static_cast<unsigned long long>(m_gifCalls.load(std::memory_order_relaxed)),
                        static_cast<unsigned long long>(m_gifBytes.load(std::memory_order_relaxed)),
                        static_cast<unsigned long long>(vsyncs),
                        static_cast<unsigned long long>(m_resets.load(std::memory_order_relaxed)),
                        static_cast<unsigned long long>(m_queueBytes.load(std::memory_order_relaxed)),
                        static_cast<unsigned long long>(m_dropped.load(std::memory_order_relaxed)));
        }
    }

    void closeOnCallerThread()
    {
        HWND parent = static_cast<HWND>(m_config.hwnd);
        logOpenDiag("close_caller_start", m_child, parent);
        destroyChildWindow();
        freeModule();
        m_prepared = false;
        m_apiOpen = false;
        logOpenDiag("close_caller_done", m_child, parent);
    }

    void destroyChildWindow()
    {
        if (m_child)
        {
            DestroyWindow(m_child);
            m_child = nullptr;
        }
    }

    void freeModule()
    {
        m_api = nullptr;
        m_gifPath = nullptr;
        m_usePathExport = false;
        if (m_module)
        {
            FreeLibrary(m_module);
            m_module = nullptr;
        }
    }

    InitParams m_config{};
    std::thread m_worker;
    std::mutex m_mutex;
    std::condition_variable m_cv;
    std::deque<Work> m_queue;
    std::atomic<uint64_t> m_queueBytes{0};
    uint64_t m_queueBytesLimit = kDefaultQueueBytesLimit;
    std::atomic<uint32_t> m_suppressCount{0};
    std::atomic<uint64_t> m_gifCalls{0};
    std::atomic<uint64_t> m_gifBytes{0};
    std::atomic<uint64_t> m_vsyncs{0};
    std::atomic<uint64_t> m_resets{0};
    std::atomic<uint64_t> m_dropped{0};
    // I.76 diagnostics (observation only): worker phase/workType/procSinceUs for
    // queueState() stall dumps. Phase: 0=none 1=cv.wait 2=inside process() 3=exited.
    std::atomic<uint32_t> m_workerPhase{0};
    std::atomic<uint32_t> m_workerWorkType{0};
    std::atomic<uint64_t> m_workerProcSinceUs{0};
    HMODULE m_module = nullptr;
    const Pcsx2GsApi *m_api = nullptr;
    Pcsx2GsGifPathFn m_gifPath = nullptr;
    HWND m_child = nullptr;
    bool m_usePathExport = false;
    bool m_prepared = false;
    bool m_apiOpen = false;
    Pcsx2GsOpenParams m_params{};
    std::atomic<bool> m_initialized{false};
    std::atomic<bool> m_active{false};
    std::atomic<bool> m_ready{false};
    std::atomic<bool> m_stop{false};
    std::atomic<bool> m_workerStarted{false};

    bool m_snapshotPending = false;
    bool m_snapshotDone = false;
    int m_snapshotResult = -1;
    std::string m_snapshotPath;

    bool m_savePending = false;
    bool m_saveDone = false;
    uint32_t m_saveResult = 0u;
    std::vector<uint8_t> *m_saveOut = nullptr;

    bool m_readPending = false;
    bool m_readDone = false;
    uint32_t m_readResult = 0u;
    uint8_t *m_readDst = nullptr;
    uint32_t m_readQwc = 0u;

    bool m_readLocalPending = false;
    bool m_readLocalDone = false;
    uint32_t m_readLocalResult = 0u;
    uint8_t *m_readLocalDst = nullptr;
    uint32_t m_readLocalSize = 0u;
    uint64_t m_readLocalBitbltbuf = 0u;
    uint64_t m_readLocalTrxpos = 0u;
    uint64_t m_readLocalTrxreg = 0u;
};

Adapter &adapter()
{
    static Adapter instance;
    return instance;
}

#endif
}

#if defined(_WIN32) && !defined(PLATFORM_VITA)
bool configure(const InitParams &params)
{
    adapter().configure(params);
    return true;
}

bool initializeConfigured()
{
    return adapter().initializeConfigured();
}

void shutdown()
{
    logOpenDiag("pcsx2gs_namespace_shutdown_start");
    adapter().shutdown();
    logOpenDiag("pcsx2gs_namespace_shutdown_done");
}

bool active()
{
    return adapter().active();
}

bool initialized()
{
    return adapter().initialized();
}

bool rawSuppressed()
{
    return adapter().rawSuppressed();
}

SuppressRawGifTap::SuppressRawGifTap()
{
    adapter().suppressRaw();
}

SuppressRawGifTap::~SuppressRawGifTap()
{
    adapter().unsuppressRaw();
}

bool submitGif(GifPathId pathId, const uint8_t *data, uint32_t sizeBytes)
{
    return adapter().submitGif(pathId, data, sizeBytes);
}

bool vsync(const GSRegisters &gsRegs)
{
    return adapter().vsync(gsRegs);
}

bool queueState(QueueState &out)
{
    adapter().queueState(out);
    return true;
}

bool reset()
{
    return adapter().reset();
}

int snapshot(const std::string &path)
{
    return adapter().snapshot(path);
}

bool saveVram(std::vector<uint8_t> &out)
{
    return adapter().saveVram(out);
}

uint32_t readFifo(uint8_t *dst, uint32_t maxBytes)
{
    return adapter().readFifo(dst, maxBytes);
}

uint32_t readLocal(uint8_t *dst, uint32_t size, uint64_t bitbltbuf, uint64_t trxpos, uint64_t trxreg)
{
    return adapter().readLocal(dst, size, bitbltbuf, trxpos, trxreg);
}

void Backend::Initialize(uint8_t *vram, uint32_t vramSize)
{
    (void)vram;
    (void)vramSize;
}

void Backend::Reset()
{
    pcsx2gs::reset();
}

void Backend::Submit(const GSPrimitiveBatch &batch)
{
    (void)batch;
}

void Backend::LoadClut(const GSTex0Reg &tex0, const GSTexClutReg &texclut)
{
    (void)tex0;
    (void)texclut;
}

void Backend::BeginTransfer(const GSTransferCommand &command)
{
    (void)command;
}

void Backend::UploadImage(const uint8_t *data, uint32_t sizeBytes)
{
    (void)data;
    (void)sizeBytes;
}

void Backend::Flush()
{
}

void Backend::TextureFlush()
{
}

void Backend::Sync(GSSyncReason reason)
{
    (void)reason;
}

PresentationFrame Backend::Present(const GSPresentationRequest &request)
{
    (void)request;
    return PresentationFrame{};
}

bool Backend::ClearFramebuffer(const GSContext &context, uint32_t rgba)
{
    (void)context;
    (void)rgba;
    return false;
}

uint32_t Backend::ConsumeLocalToHostBytes(uint8_t *dst, uint32_t maxBytes)
{
    return pcsx2gs::readFifo(dst, maxBytes);
}

uint32_t Backend::ReadVram(uint32_t psm, uint32_t base, uint32_t bw, uint32_t x, uint32_t y) const
{
    (void)psm;
    (void)base;
    (void)bw;
    (void)x;
    (void)y;
    return 0u;
}

void Backend::WriteVram(uint32_t psm, uint32_t base, uint32_t bw, uint32_t x, uint32_t y, uint32_t value)
{
    (void)psm;
    (void)base;
    (void)bw;
    (void)x;
    (void)y;
    (void)value;
}

void Backend::SnapshotVram(std::vector<uint8_t> &out) const
{
    std::vector<uint8_t> mutableOut;
    if (pcsx2gs::saveVram(mutableOut))
        out = std::move(mutableOut);
    else
        out.clear();
}

GSTransferSnapshot Backend::GetTransferSnapshot() const
{
    return GSTransferSnapshot{};
}
#else
bool configure(const InitParams &params)
{
    (void)params;
    return false;
}

bool initializeConfigured()
{
    return false;
}

void shutdown()
{
}

bool active()
{
    return false;
}

bool initialized()
{
    return false;
}

bool rawSuppressed()
{
    return false;
}

SuppressRawGifTap::SuppressRawGifTap() {}
SuppressRawGifTap::~SuppressRawGifTap() {}

bool submitGif(GifPathId pathId, const uint8_t *data, uint32_t sizeBytes)
{
    (void)pathId;
    (void)data;
    (void)sizeBytes;
    return false;
}

bool vsync(const GSRegisters &gsRegs)
{
    (void)gsRegs;
    return false;
}

bool reset()
{
    return false;
}

int snapshot(const std::string &path)
{
    (void)path;
    return -1;
}

bool saveVram(std::vector<uint8_t> &out)
{
    out.clear();
    return false;
}

uint32_t readFifo(uint8_t *dst, uint32_t maxBytes)
{
    (void)dst;
    (void)maxBytes;
    return 0u;
}

uint32_t readLocal(uint8_t *dst, uint32_t size, uint64_t bitbltbuf, uint64_t trxpos, uint64_t trxreg)
{
    (void)dst;
    (void)size;
    (void)bitbltbuf;
    (void)trxpos;
    (void)trxreg;
    return 0u;
}

void Backend::Initialize(uint8_t *vram, uint32_t vramSize)
{
    (void)vram;
    (void)vramSize;
}

void Backend::Reset()
{
}

void Backend::Submit(const GSPrimitiveBatch &batch)
{
    (void)batch;
}

void Backend::LoadClut(const GSTex0Reg &tex0, const GSTexClutReg &texclut)
{
    (void)tex0;
    (void)texclut;
}

void Backend::BeginTransfer(const GSTransferCommand &command)
{
    (void)command;
}

void Backend::UploadImage(const uint8_t *data, uint32_t sizeBytes)
{
    (void)data;
    (void)sizeBytes;
}

void Backend::Flush()
{
}

void Backend::TextureFlush()
{
}

void Backend::Sync(GSSyncReason reason)
{
    (void)reason;
}

PresentationFrame Backend::Present(const GSPresentationRequest &request)
{
    (void)request;
    return PresentationFrame{};
}

bool Backend::ClearFramebuffer(const GSContext &context, uint32_t rgba)
{
    (void)context;
    (void)rgba;
    return false;
}

uint32_t Backend::ConsumeLocalToHostBytes(uint8_t *dst, uint32_t maxBytes)
{
    (void)dst;
    (void)maxBytes;
    return 0u;
}

uint32_t Backend::ReadVram(uint32_t psm, uint32_t base, uint32_t bw, uint32_t x, uint32_t y) const
{
    (void)psm;
    (void)base;
    (void)bw;
    (void)x;
    (void)y;
    return 0u;
}

void Backend::WriteVram(uint32_t psm, uint32_t base, uint32_t bw, uint32_t x, uint32_t y, uint32_t value)
{
    (void)psm;
    (void)base;
    (void)bw;
    (void)x;
    (void)y;
    (void)value;
}

void Backend::SnapshotVram(std::vector<uint8_t> &out) const
{
    out.clear();
}

GSTransferSnapshot Backend::GetTransferSnapshot() const
{
    return GSTransferSnapshot{};
}
#endif
}
