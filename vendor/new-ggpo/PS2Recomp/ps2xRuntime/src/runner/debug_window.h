// debug_window.h - Win32 debug info window: shared state + control API.
// No windows.h in this header (unity-build safety: main.cpp is in the unity TU).
// Implementation (debug_window.cpp) includes windows.h and is excluded from
// unity build via SKIP_UNITY_BUILD_INCLUSION in CMakeLists.txt.
// Env-gated: PS2X_DEBUG_WINDOW=1 (default OFF = zero overhead, no thread).
#pragma once

#include <atomic>
#include <cstdint>

// Status colors (window thread computes from state fields):
//   NORMAL  = green  (running, frame advancing)
//   WAITING = yellow (peer sync wait, auto input off, input idle)
//   ALERT   = red    (peer sync failed, frame stall without wait reason)
enum DebugWindowStatus : int
{
    DBG_NORMAL = 0,
    DBG_WAITING = 1,
    DBG_ALERT = 2
};

// Shared state: written by runner thread (relaxed), read by window thread
// (relaxed). Observation-only diagnostic; no ordering guarantees needed.
// All "not obtained" values use sentinel -1 (displayed as "-" in window).
struct DebugWindowState
{
    std::atomic<int> mode{0};           // 0=unset 1=online 2=local 3=synctest -1=unknown
    std::atomic<int> seat{0};           // 1 or 2; 0=unset
    std::atomic<long long> frame{-1};   // current frame; -1=not obtained
    std::atomic<int> autoInput{0};      // 0=off 1=on; -1=unknown
    std::atomic<int> trace{0};          // 0=off 1=detail 2=aggregate; -1=unknown
    std::atomic<int> peerState{0};      // 0=none(local) 1=waiting 2=synced 3=failed; -1=unknown
    std::atomic<long long> rollback{-1}; // rollback re-sim count; -1=not obtained
    std::atomic<int> ping{-1};          // peer ping ms; -1=not obtained
    std::atomic<long long> elapsedMs{0}; // wall ms since window start (window thread updates)
    std::atomic<int> status{DBG_NORMAL}; // computed by window thread
    std::atomic<bool> active{false};    // window thread running flag
};

// Start the debug window on a dedicated thread. state must outlive the window.
// Returns true on success, false on failure (non-fatal: run continues without
// window). Does NOT steal focus (WS_EX_NOACTIVATE). Does NOT overlap game
// screen or capture output (separate top-level window, positioned bottom-right).
bool debugWindowStart(DebugWindowState *state);

// Stop the window thread, close the window, join the thread.
// Safe to call even if debugWindowStart was never called or returned false.
// Idempotent.
void debugWindowStop();