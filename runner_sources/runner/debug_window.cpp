// debug_window.cpp - Win32 debug info window implementation.
// Includes windows.h: excluded from unity build (SKIP_UNITY_BUILD_INCLUSION).
// Dedicated thread with its own message loop. Updates independently of the
// runner thread (elapsed advances even when the runner is blocked/frozen).
// WS_EX_NOACTIVATE: never steals focus. Separate top-level window positioned
// bottom-right: does NOT overlap game screen or capture output.
//
// Env-gated from caller (PS2X_DEBUG_WINDOW=1). Default OFF = no thread, no cost.
// Diagnostic: observation-only. No guest-step/render sync. No I/O in hot path.
// Rollback: debugWindowStop() or process exit (thread is joinable).

#ifdef _WIN32

#include "debug_window.h"

#define NOMINMAX
#include <windows.h>

#include <cstdio>
#include <cstring>
#include <thread>
#include <chrono>
#include <mutex>

namespace
{

constexpr const char *kWindowClass = "PS2XDebugInfoWindow";
constexpr const char *kWindowTitle = "PS2X Debug Info";
constexpr int kWindowWidth = 980;
constexpr int kWindowHeight = 38;
constexpr UINT kTimerId = 1;
constexpr UINT kTimerIntervalMs = 250;
constexpr long long kStallThresholdMs = 3000;

// Global state for clean shutdown (set by thread, used by stop API).
static std::atomic<HWND> g_hwnd{nullptr};
static std::atomic<bool> g_threadDone{false};
static std::thread g_thread;
static std::mutex g_threadMutex;

const char *modeName(int m)
{
    switch (m)
    {
    case 1: return "online";
    case 2: return "local";
    case 3: return "synctest";
    case 0: return "-";
    default: return "?";
    }
}

const char *peerStateName(int p)
{
    switch (p)
    {
    case 0: return "NONE";
    case 1: return "WAIT";
    case 2: return "SYNC";
    case 3: return "FAIL";
    case -1: return "-";
    default: return "?";
    }
}

const char *traceName(int t)
{
    switch (t)
    {
    case 0: return "OFF";
    case 1: return "DETAIL";
    case 2: return "AGG";
    case -1: return "-";
    default: return "?";
    }
}

const char *onOffName(int v)
{
    switch (v)
    {
    case 0: return "OFF";
    case 1: return "ON";
    case -1: return "-";
    default: return "?";
    }
}

DebugWindowStatus computeStatus(const DebugWindowState &s, long long frameStallMs)
{
    const int peer = s.peerState.load(std::memory_order_relaxed);
    const int autoIn = s.autoInput.load(std::memory_order_relaxed);

    if (peer == 3) return DBG_ALERT;
    if (frameStallMs >= kStallThresholdMs)
    {
        if (peer == 1) return DBG_WAITING;
        return DBG_ALERT;
    }
    if (peer == 1) return DBG_WAITING;
    if (autoIn == 0) return DBG_WAITING;
    return DBG_NORMAL;
}

COLORREF statusColor(DebugWindowStatus st)
{
    switch (st)
    {
    case DBG_NORMAL: return RGB(0, 230, 0);
    case DBG_WAITING: return RGB(255, 220, 0);
    case DBG_ALERT: return RGB(255, 50, 50);
    default: return RGB(200, 200, 200);
    }
}

LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg)
    {
    case WM_CREATE:
        SetTimer(hwnd, kTimerId, kTimerIntervalMs, nullptr);
        return 0;

    case WM_TIMER:
        if (wParam == kTimerId)
            InvalidateRect(hwnd, nullptr, FALSE);
        return 0;

    case WM_PAINT:
    {
        // Retrieve state from the global set at start time.
        auto *data = reinterpret_cast<DebugWindowState *>(GetWindowLongPtr(hwnd, GWLP_USERDATA));
        if (!data)
            return DefWindowProc(hwnd, msg, wParam, lParam);

        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc;
        GetClientRect(hwnd, &rc);
        HBRUSH bg = CreateSolidBrush(RGB(12, 12, 12));
        FillRect(hdc, &rc, bg);
        DeleteObject(bg);

        // --- Gather state ---
        const long long elapsedMs = data->elapsedMs.load(std::memory_order_relaxed);
        const long long frame = data->frame.load(std::memory_order_relaxed);
        const int modeV = data->mode.load(std::memory_order_relaxed);
        const int seatV = data->seat.load(std::memory_order_relaxed);
        const int autoIn = data->autoInput.load(std::memory_order_relaxed);
        const int traceV = data->trace.load(std::memory_order_relaxed);
        const int peer = data->peerState.load(std::memory_order_relaxed);
        const long long rb = data->rollback.load(std::memory_order_relaxed);
        const int pingV = data->ping.load(std::memory_order_relaxed);

        // --- Stall detection (window-thread-local, via GWLP_USERDATA+8) ---
        // We store {lastFrame, lastChangeMs} in a side allocation pointed to by
        // a second window long. Simpler: use static (single window instance).
        static long long s_lastFrame = -1;
        static long long s_lastChangeMs = 0;
        static bool s_init = false;
        if (!s_init)
        {
            s_lastFrame = frame;
            s_lastChangeMs = elapsedMs;
            s_init = true;
        }
        if (frame != s_lastFrame)
        {
            s_lastFrame = frame;
            s_lastChangeMs = elapsedMs;
        }
        const long long stallMs = elapsedMs - s_lastChangeMs;

        DebugWindowStatus st = computeStatus(*data, stallMs);
        data->status.store(static_cast<int>(st), std::memory_order_relaxed);

        // --- Format line ---
        char buf[600];
        if (pingV >= 0)
        {
            _snprintf_s(buf, sizeof(buf), _TRUNCATE,
                        "mode=%s seat=%d frame=%lld input=%s trace=%s peer=%s rb=%lld ping=%dms elapsed=%.1fs%s",
                        modeName(modeV), seatV, frame, onOffName(autoIn), traceName(traceV),
                        peerStateName(peer), rb, pingV,
                        elapsedMs / 1000.0,
                        stallMs >= kStallThresholdMs ? " STALL?" : "");
        }
        else
        {
            _snprintf_s(buf, sizeof(buf), _TRUNCATE,
                        "mode=%s seat=%d frame=%lld input=%s trace=%s peer=%s rb=%lld ping=- elapsed=%.1fs%s",
                        modeName(modeV), seatV, frame, onOffName(autoIn), traceName(traceV),
                        peerStateName(peer), rb,
                        elapsedMs / 1000.0,
                        stallMs >= kStallThresholdMs ? " STALL?" : "");
        }

        SetTextColor(hdc, statusColor(st));
        SetBkMode(hdc, TRANSPARENT);
        HFONT font = CreateFontA(15, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                 ANSI_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                 DEFAULT_QUALITY, FIXED_PITCH | FF_MODERN, "Consolas");
        HFONT old = static_cast<HFONT>(SelectObject(hdc, font));
        TextOutA(hdc, 8, 9, buf, static_cast<int>(strlen(buf)));
        SelectObject(hdc, old);
        DeleteObject(font);
        EndPaint(hwnd, &ps);
        return 0;
    }

    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;

    case WM_DESTROY:
        KillTimer(hwnd, kTimerId);
        g_hwnd.store(nullptr, std::memory_order_relaxed);
        PostQuitMessage(0);
        return 0;

    default:
        return DefWindowProc(hwnd, msg, wParam, lParam);
    }
}

void runWindowThread(DebugWindowState *state)
{
    WNDCLASSEX wc = {};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = GetModuleHandle(nullptr);
    wc.lpszClassName = kWindowClass;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    wc.hIcon = nullptr;
    wc.hIconSm = nullptr;

    if (!RegisterClassEx(&wc))
    {
        g_threadDone.store(true, std::memory_order_release);
        return;
    }

    RECT wa;
    SystemParametersInfo(SPI_GETWORKAREA, 0, &wa, 0);
    int x = wa.right - kWindowWidth - 16;
    int y = wa.bottom - kWindowHeight - 56;
    if (x < 0) x = 0;
    if (y < 0) y = 0;

    HWND hwnd = CreateWindowExA(
        WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW,
        kWindowClass, kWindowTitle,
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        x, y, kWindowWidth, kWindowHeight,
        nullptr, nullptr, GetModuleHandle(nullptr), nullptr);

    if (!hwnd)
    {
        UnregisterClass(kWindowClass, GetModuleHandle(nullptr));
        g_threadDone.store(true, std::memory_order_release);
        return;
    }

    SetWindowLongPtr(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(state));
    g_hwnd.store(hwnd, std::memory_order_release);
    state->active.store(true, std::memory_order_release);

    const auto t0 = std::chrono::steady_clock::now();

    // Message loop: process messages, update elapsed on each iteration.
    MSG msg;
    while (GetMessage(&msg, nullptr, 0, 0) > 0)
    {
        TranslateMessage(&msg);
        DispatchMessage(&msg);

        // Update elapsed from this thread's clock (independent of runner).
        const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                            std::chrono::steady_clock::now() - t0).count();
        state->elapsedMs.store(static_cast<long long>(ms), std::memory_order_relaxed);
    }

    state->active.store(false, std::memory_order_release);
    g_hwnd.store(nullptr, std::memory_order_release);
    UnregisterClass(kWindowClass, GetModuleHandle(nullptr));
    g_threadDone.store(true, std::memory_order_release);
}

} // namespace

bool debugWindowStart(DebugWindowState *state)
{
    if (!state) return false;

    {
        std::lock_guard<std::mutex> lk(g_threadMutex);
        if (g_thread.joinable()) return false; // already running
        g_threadDone.store(false, std::memory_order_release);
        g_thread = std::thread(runWindowThread, state);
    }

    // Wait up to 300ms for window creation.
    for (int i = 0; i < 30; ++i)
    {
        if (state->active.load(std::memory_order_acquire)) return true;
        if (g_threadDone.load(std::memory_order_acquire)) return false;
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    return false;
}

void debugWindowStop()
{
    std::lock_guard<std::mutex> lk(g_threadMutex);
    if (!g_thread.joinable()) return;

    HWND h = g_hwnd.load(std::memory_order_acquire);
    if (h)
    {
        PostMessage(h, WM_CLOSE, 0, 0);
    }

    if (g_thread.get_id() == std::this_thread::get_id())
    {
        g_thread.detach();
        return;
    }
    g_thread.join();
}

#endif // _WIN32