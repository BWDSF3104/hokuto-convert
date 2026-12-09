// Winsock bootstrap TU (online stage 3.1.3, 2026-12-09). See ggpo_wsa.h.
//
// Kept in its own unity-excluded TU: winsock2.h pulls in windows.h, whose
// min/max macros and ShowCursor/CloseWindow/DrawTextA/Rectangle/PlaySound
// declarations conflict with raylib.h and std::min in the main unity TU
// (build failure ggpo_wsa_fix_build, 2026-12-09). This TU contains only
// winsock2.h + the bootstrap function, so the conflict stays isolated.
#include <winsock2.h>

#include <iostream>

#include "ggpo_wsa.h"

bool ggpoWsaEnsure()
{
    static bool ready = false;
    if (ready)
    {
        return true;
    }
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0)
    {
        std::cerr << "[ggpo] WSAStartup failed rc=" << WSAGetLastError()
                  << " - GGPO network unavailable" << std::endl;
        return false;
    }
    ready = true;
    return true;
}