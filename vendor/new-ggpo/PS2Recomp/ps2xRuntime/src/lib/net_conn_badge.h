// Small non-interactive connection-mode badge for online matches.
// User requirement 2026-12-11: never fall back to relay silently; show the
// connection mode at battle start and keep a subtle corner mark during the
// match. No modals, no popups, no input interception (click-through layered
// child window of the host window).
// The header stays win32-free; the implementation lives in net_conn_badge.cpp
// (own unity-excluded TU, like ggpo_wsa.cpp).
#pragma once

namespace netConnBadge
{
    // Show the badge with the given text in the host window's top-left corner.
    // Empty/null text hides it. No-op (logged) when parentHwnd is null or the
    // window cannot be created. Safe to call repeatedly (repositions/repaints).
    void show(void *parentHwnd, const char *text);

    // Hide the badge (window kept for reuse; OS reclaims at process exit).
    void hide();
} // namespace netConnBadge