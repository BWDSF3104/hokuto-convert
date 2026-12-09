// Winsock bootstrap for the GGPO bridge (online stage 3.1.3, 2026-12-09).
//
// GGPO.dll uses Winsock (socket/bind/sendto/recvfrom in udp.cpp) but never
// calls WSAStartup itself (its DllMain only seeds srand). Without an explicit
// WSAStartup, socket() fails (WSANOTINITIALISED) -> CreateSocket returns
// INVALID_SOCKET -> the first peer sendto (SyncRequest from AddRemotePlayer)
// hits ASSERT(FALSE) in Udp::SendTo -> Platform::AssertFailed -> MessageBoxA
// modal dialog blocks the main thread forever in headless runs. Solo sessions
// never send (add_local_input returns rc=6 before any send -
// KI-20261209-41) and masked this.
//
// Implementation lives in ggpo_wsa.cpp, which is EXCLUDED from the unity build:
// winsock2.h pulls in windows.h, whose min/max macros and ShowCursor/CloseWindow
// declarations conflict with raylib.h and std::min in the main unity TU
// (ggpo_session.cpp + main.cpp share unity_0_cxx.cxx). Keeping Winsock in its
// own TU isolates the conflict.
#pragma once

// Ensures Winsock is initialized process-wide (WSAStartup 2.2, reference-counted,
// idempotent). No WSACleanup: GGPO modes exit via _Exit and the OS reclaims the
// socket state. Returns false when WSAStartup fails.
bool ggpoWsaEnsure();