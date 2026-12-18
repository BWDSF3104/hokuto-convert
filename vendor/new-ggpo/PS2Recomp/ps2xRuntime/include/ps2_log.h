#ifndef PS2_LOG_H
#define PS2_LOG_H

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <mutex>
#include <sstream>
#include <string>
#include <vector>

#ifndef PS2_RUNTIME_LOGS
#define PS2_RUNTIME_LOGS 0
#endif

#ifndef AGRESSIVE_LOGS
#define AGRESSIVE_LOGS 0
#endif

#define RUNTIME_ERROR(x)                                                                                               \
    do                                                                                                                 \
    {                                                                                                                  \
        std::ostringstream _ps2_runtime_error_stream;                                                                  \
        _ps2_runtime_error_stream << x;                                                                                \
        const std::string _ps2_runtime_error_text =                                                                    \
            _ps2_runtime_error_stream.str();                                                                           \
                                                                                                                       \
        std::cerr << _ps2_runtime_error_text;                                                                           \
        ps2_log::append_runtime_log_text(_ps2_runtime_error_text);                                                      \
    } while (0)

namespace ps2_log
{
struct RuntimeLogEntry
{
    uint64_t seq = 0;
    std::string text;
};

inline constexpr size_t kMaxRuntimeLogEntries = 4096;

inline std::mutex &runtime_log_mutex()
{
    static std::mutex m;
    return m;
}

inline std::deque<RuntimeLogEntry> &runtime_log_entries()
{
    static std::deque<RuntimeLogEntry> entries;
    return entries;
}

inline uint64_t &runtime_log_next_seq()
{
    static uint64_t seq = 1;
    return seq;
}

inline bool &runtime_log_paused()
{
    static bool paused = false;
    return paused;
}

inline void set_runtime_log_paused(bool paused)
{
    std::lock_guard<std::mutex> lock(runtime_log_mutex());
    runtime_log_paused() = paused;
}

inline bool is_runtime_log_paused()
{
    std::lock_guard<std::mutex> lock(runtime_log_mutex());
    return runtime_log_paused();
}

inline void append_runtime_log_text(const std::string &text)
{
    if (text.empty())
    {
        return;
    }

    std::lock_guard<std::mutex> lock(runtime_log_mutex());
    if (runtime_log_paused())
    {
        return;
    }

    auto &entries = runtime_log_entries();
    RuntimeLogEntry entry{};
    entry.seq = runtime_log_next_seq()++;
    entry.text = text;
    entries.push_back(std::move(entry));

    while (entries.size() > kMaxRuntimeLogEntries)
    {
        entries.pop_front();
    }
}

inline std::vector<RuntimeLogEntry> snapshot_runtime_log_entries()
{
    std::lock_guard<std::mutex> lock(runtime_log_mutex());
    const auto &entries = runtime_log_entries();
    return std::vector<RuntimeLogEntry>(entries.begin(), entries.end());
}

inline void clear_runtime_log_entries()
{
    std::lock_guard<std::mutex> lock(runtime_log_mutex());
    runtime_log_entries().clear();
}

inline bool callback_stack_diag_enabled()
{
    static const bool enabled = []()
    {
        const char *value = std::getenv("PS2X_CALLBACK_STACK_DIAG");
        return value != nullptr && value[0] != '\0' && value[0] != '0';
    }();
    return enabled;
}

// Function-entry phase trace for the online 6504-wall scene-flow investigation
// (task 2026-12-09-ggpo-online-stage.md I.17, 2026-12-13). Opt in via
// PS2X_ENTRY_TRACE=1 (default off). Observation-only; consumed in
// PS2Runtime::dispatchGuestBranch.
inline bool entry_trace_enabled()
{
    static const bool enabled = []()
    {
        const char *value = std::getenv("PS2X_ENTRY_TRACE");
        return value != nullptr && value[0] != '\0' && value[0] != '0';
    }();
    return enabled;
}

// 2026-12-07: [gs:*] and other PS2_IF_AGRESSIVE_LOGS output is runtime-gated, default off.
// Opt in explicitly via PS2X_AGRESSIVE_LOGS during investigation. Code is kept (compiled with AGRESSIVE_LOGS=1).
inline bool aggressive_logs_enabled()
{
    static const bool enabled = []()
    {
        const char *value = std::getenv("PS2X_AGRESSIVE_LOGS");
        return value != nullptr && value[0] != '\0' && value[0] != '0';
    }();
    return enabled;
}

inline bool watch_call_diag_enabled()
{
    static const bool enabled = []()
    {
        const char *value = std::getenv("PS2X_WATCH_CALL_DIAG");
        return value != nullptr && value[0] != '\0' && value[0] != '0';
    }();
    return enabled;
}

inline bool pad_read_diag_enabled()
{
    static const bool enabled = []()
    {
        const char *value = std::getenv("PS2X_PAD_READ_DIAG");
        return value != nullptr && value[0] != '\0' && value[0] != '0';
    }();
    return enabled;
}

// 2026-12-07: sema/deadlock investigation diag (trigger capture + SignalSema ring).
// Default off; opt in via PS2X_SEMA_DEADLOCK_DIAG. Observation only, no behavior change.
inline bool sema_deadlock_diag_enabled()
{
    static const bool enabled = []()
    {
        const char *value = std::getenv("PS2X_SEMA_DEADLOCK_DIAG");
        return value != nullptr && value[0] != '\0' && value[0] != '0';
    }();
    return enabled;
}

inline bool pad_force_keyboard_enabled()
{
    static const bool enabled = []()
    {
        const char *value = std::getenv("PS2X_PAD_FORCE_KEYBOARD");
        return value != nullptr && value[0] != '\0' && value[0] != '0';
    }();
    return enabled;
}

inline bool jumpin_discover_enabled()
{
    static const bool enabled = []()
    {
        const char *value = std::getenv("PS2X_JUMPIN_DISCOVER");
        return value != nullptr && value[0] != '\0' && value[0] != '0';
    }();
    return enabled;
}

inline uint64_t jumpin_discover_max_vblank()
{
    static const uint64_t value = []()
    {
        const char *raw = std::getenv("PS2X_JUMPIN_DISCOVER_MAX_VBLANK");
        if (!raw || raw[0] == '\0')
            return 100000ull;
        return static_cast<uint64_t>(std::strtoull(raw, nullptr, 10));
    }();
    return value;
}

inline uint64_t jumpin_discover_max_skips()
{
    static const uint64_t value = []()
    {
        const char *raw = std::getenv("PS2X_JUMPIN_DISCOVER_MAX_SKIPS");
        if (!raw || raw[0] == '\0')
            return 10000ull;
        return static_cast<uint64_t>(std::strtoull(raw, nullptr, 10));
    }();
    return value;
}

inline bool hid_pad_backend_enabled()
{
    static const bool enabled = []()
    {
        const char *value = std::getenv("PS2X_PAD_HID_BACKEND");
        if (value && value[0] == '0')
        {
            return false;
        }
        return true;
    }();
    return enabled;
}
}

#if PS2_RUNTIME_LOGS || AGRESSIVE_LOGS
#define RUNTIME_LOG(x)                                                                                                  \
    do                                                                                                                  \
    {                                                                                                                   \
        std::ostringstream _ps2_runtime_log_stream;                                                                     \
        _ps2_runtime_log_stream << x;                                                                                   \
        const std::string _ps2_runtime_log_text = _ps2_runtime_log_stream.str();                                        \
        if (_ps2_runtime_log_text.empty())                                                                            \
        {                                                                                                               \
            std::cout.flush();                                                                                          \
        }                                                                                                               \
        else                                                                                                            \
        {                                                                                                               \
            std::cout << _ps2_runtime_log_text;                                                                         \
            ps2_log::append_runtime_log_text(_ps2_runtime_log_text);                                                    \
        }                                                                                                               \
    } while (0)
#else
#define RUNTIME_LOG(x) do {} while(0)
#endif

#if AGRESSIVE_LOGS

namespace ps2_log
{
inline std::string log_path()
{
    static std::string path;
    if (path.empty())
    {
        path = (std::filesystem::current_path() / "ps2_log.txt").string();
    }
    return path;
}
inline std::ostream &log_stream()
{
    static std::ofstream f(log_path(), std::ios::out);
    return f.is_open() ? f : std::cerr;
}
inline int &depth()
{
    static thread_local int d = 0;
    return d;
}
// Tracing every generated function with a flush per line took ~90% of the EE thread,
// so the trace is opt-in: set PS2X_TRACE_CALLS=1 to write ps2_log.txt.
inline bool trace_calls_enabled()
{
    static const bool enabled = []()
    {
        const char *value = std::getenv("PS2X_TRACE_CALLS");
        return value != nullptr && value[0] != '\0' && value[0] != '0';
    }();
    return enabled;
}
inline void log_entry(const char *name)
{
    if (!trace_calls_enabled())
        return;
    for (int i = 0; i < depth(); ++i)
        log_stream() << '\t';
    log_stream() << ">> " << name << " enter\n";
    log_stream().flush();
    depth()++;
}
inline void log_exit(const char *name)
{
    if (!trace_calls_enabled())
        return;
    depth()--;
    for (int i = 0; i < depth(); ++i)
        log_stream() << '\t';
    log_stream() << "<< " << name << " exit\n";
    log_stream().flush();
}
inline void print_saved_location()
{
    if (trace_calls_enabled())
        std::cout << "[PS2 LOG] Logs saved at " << log_path() << std::endl;
}
}

#define PS_LOG_ENTRY(name) \
    ps2_log::log_entry(name); \
    struct _ps2_log_guard_ { const char *_n; _ps2_log_guard_(const char *n) : _n(n) {} \
        ~_ps2_log_guard_() { ps2_log::log_exit(_n); } } _ps2_log_guard_(name)
#define PS2_IF_AGRESSIVE_LOGS(code) \
    do                              \
    {                               \
        if (ps2_log::aggressive_logs_enabled()) { code; }                       \
    } while (0)

#else

namespace ps2_log
{
inline std::string log_path()
{
    return (std::filesystem::current_path() / "ps2_log.txt").string();
}
inline void print_saved_location() {}
}
#define PS_LOG_ENTRY(name) ((void)0)
#define PS2_IF_AGRESSIVE_LOGS(code) ((void)0)

#endif

#endif
