// Connection-mode badge implementation (see net_conn_badge.h).
// Small corner chip over the host window showing the connection mode.
// Primary path: layered child window (semi-transparent chip via
// UpdateLayeredWindow). Fallback: opaque non-layered child window drawn in
// WM_PAINT - layered child creation can fail on a not-yet-DWM-realised parent
// (undocumented Win32 behaviour; established fallback pattern). Click-through
// (WS_EX_TRANSPARENT) on both paths: no input interception, no modals.
// Own unity-excluded TU: windows.h min/max/ShowCursor conflicts with raylib.h
// in the main unity TU (same reason as ggpo_wsa.cpp).
#include "net_conn_badge.h"

#ifndef NOMINMAX
#define NOMINMAX // keep std::min/max usable despite windows.h macros
#endif
#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace netConnBadge
{
    namespace
    {
        HWND g_hwnd = nullptr;
        HDC g_memDc = nullptr;
        HBITMAP g_dib = nullptr;
        void *g_dibBits = nullptr;
        std::string g_currentText;
        bool g_classRegistered = false;
        bool g_layered = true;   // false after fallback to opaque child
        bool g_disabled = false; // creation failed; stop retrying

        constexpr int kMargin = 8;      // corner offset inside the parent
        constexpr int kPadX = 12;
        constexpr int kPadY = 8;
        constexpr int kFontSize = 18;  // px, bold
        constexpr BYTE kBgAlpha = 160; // layered background alpha

        void paintChip(HDC dc, int w, int h); // defined after createBadgeFont

        LRESULT CALLBACK BadgeProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
        {
            if (msg == WM_PAINT && !g_layered)
            {
                // Opaque fallback chip: dark background + white text.
                PAINTSTRUCT ps;
                HDC dc = BeginPaint(hwnd, &ps);
                RECT rc;
                GetClientRect(hwnd, &rc);
                paintChip(dc, rc.right, rc.bottom);
                EndPaint(hwnd, &ps);
                return 0;
            }
            return DefWindowProcW(hwnd, msg, wParam, lParam);
        }

        bool ensureClass()
        {
            if (g_classRegistered)
            {
                return true;
            }
            WNDCLASSEXW wc{};
            wc.cbSize = sizeof(wc);
            wc.lpfnWndProc = BadgeProc;
            wc.hInstance = GetModuleHandleW(nullptr);
            wc.lpszClassName = L"PS2XConnBadge";
            g_classRegistered = RegisterClassExW(&wc) != 0;
            return g_classRegistered;
        }

        std::wstring toWide(const std::string &s)
        {
            if (s.empty())
            {
                return std::wstring();
            }
            std::vector<wchar_t> buf(s.size() + 1);
            MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), buf.data(), (int)buf.size());
            return std::wstring(buf.data());
        }

        HFONT createBadgeFont(HDC dc)
        {
            return CreateFontW(-kFontSize, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                               DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                               CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
        }

        // Shared chip paint: dark background + white mode text. Used by WM_PAINT
        // and by the offscreen diagnostic dump (must not depend on the window
        // being visible on screen; a minimized parent leaves the child unpainted).
        void paintChip(HDC dc, int w, int h)
        {
            RECT rc{0, 0, w, h};
            HBRUSH bg = CreateSolidBrush(RGB(20, 20, 20));
            FillRect(dc, &rc, bg);
            DeleteObject(bg);
            HFONT font = createBadgeFont(dc);
            HGDIOBJ oldFont = SelectObject(dc, font);
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, RGB(255, 255, 255));
            const std::wstring wide = toWide(g_currentText);
            RECT tr{kPadX, 0, w - kPadX, h};
            DrawTextW(dc, wide.c_str(), (int)wide.size(), &tr,
                      DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
            SelectObject(dc, oldFont);
            DeleteObject(font);
        }

        // USER object count of this process (window-manager handle allowance).
        // Resolved via GetProcAddress: the export lives in user32.dll here.
        unsigned currentUserObjects()
        {
            typedef unsigned(WINAPI *GetGuiResourcesFn)(HANDLE, DWORD);
            static GetGuiResourcesFn fn = nullptr;
            static bool resolved = false;
            if (!resolved)
            {
                HMODULE u32 = GetModuleHandleW(L"user32.dll");
                fn = u32 ? reinterpret_cast<GetGuiResourcesFn>(
                              reinterpret_cast<void *>(GetProcAddress(u32, "GetGuiResources")))
                         : nullptr;
                resolved = true;
            }
            return fn ? fn(GetCurrentProcess(), 1) : 0;
        }

        // Layered path: repaint the surface via UpdateLayeredWindow.
        void repaintLayered(int w, int h)
        {
            if (!g_memDc)
            {
                g_memDc = CreateCompatibleDC(nullptr);
            }
            if (!g_memDc || w <= 0 || h <= 0)
            {
                return;
            }
            if (g_dib)
            {
                DeleteObject(g_dib);
                g_dib = nullptr;
                g_dibBits = nullptr;
            }
            BITMAPINFO bi{};
            bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
            bi.bmiHeader.biWidth = w;
            bi.bmiHeader.biHeight = -h; // top-down
            bi.bmiHeader.biPlanes = 1;
            bi.bmiHeader.biBitCount = 32;
            bi.bmiHeader.biCompression = BI_RGB;
            g_dib = CreateDIBSection(g_memDc, &bi, DIB_RGB_COLORS, &g_dibBits, nullptr, 0);
            if (!g_dib || !g_dibBits)
            {
                return;
            }
            HGDIOBJ oldBmp = SelectObject(g_memDc, g_dib);

            BYTE *px = static_cast<BYTE *>(g_dibBits);
            for (int i = 0; i < w * h; ++i)
            {
                px[0] = 0;  // B
                px[1] = 0;  // G
                px[2] = 0;  // R
                px[3] = kBgAlpha;
                px += 4;
            }

            HFONT font = createBadgeFont(g_memDc);
            HGDIOBJ oldFont = SelectObject(g_memDc, font);
            SetBkMode(g_memDc, TRANSPARENT);
            SetTextColor(g_memDc, RGB(255, 255, 255));
            const std::wstring wide = toWide(g_currentText);
            RECT tr{kPadX, 0, w - kPadX, h};
            DrawTextW(g_memDc, wide.c_str(), (int)wide.size(), &tr,
                      DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
            SelectObject(g_memDc, oldFont);
            DeleteObject(font);
            SelectObject(g_memDc, oldBmp);

            POINT ptSrc{0, 0};
            SIZE size{w, h};
            BLENDFUNCTION bf{};
            bf.BlendOp = AC_SRC_OVER;
            bf.SourceConstantAlpha = 255; // per-pixel alpha from the DIB
            bf.AlphaFormat = AC_SRC_ALPHA;
            UpdateLayeredWindow(g_hwnd, nullptr, nullptr, &size, g_memDc, &ptSrc, 0, &bf, ULW_ALPHA);
        }

        // Diagnostic dump: when PS2X_CONN_BADGE_DUMP names an existing directory,
        // save the chip's painted pixels as a 32-bit top-down BMP
        // (<dir>/badge_seat<seat>.bmp). Screen capture cannot see the chip on a
        // minimized/occluded desktop; this proves the painted pixels directly.
        void dumpChipBmp(int w, int h)
        {
            const char *dir = std::getenv("PS2X_CONN_BADGE_DUMP");
            if (!dir || !*dir || w <= 0 || h <= 0)
            {
                std::printf("[conn-badge] dump skip: dir=%s w=%d h=%d\n", dir ? dir : "(null)", w, h);
                std::fflush(stdout);
                return;
            }
            // Offscreen: paint the chip into a DIB section directly (the window
            // may be invisible on screen; a window-DC BitBlt would capture black.
            // CreateCompatibleBitmap(nullptr, ...) returns NULL in this context
            // (err=0), so use CreateDIBSection like the layered path does).
            BITMAPINFO bi{};
            bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
            bi.bmiHeader.biWidth = w;
            bi.bmiHeader.biHeight = -h; // top-down
            bi.bmiHeader.biPlanes = 1;
            bi.bmiHeader.biBitCount = 32;
            bi.bmiHeader.biCompression = BI_RGB;
            HDC mem = CreateCompatibleDC(nullptr);
            void *bits = nullptr;
            HBITMAP dib = mem ? CreateDIBSection(mem, &bi, DIB_RGB_COLORS, &bits, nullptr, 0) : nullptr;
            if (!mem || !dib || !bits)
            {
                std::printf("[conn-badge] dump skip: mem=%p dib=%p bits=%p err=%lu\n",
                            static_cast<void *>(mem), static_cast<void *>(dib),
                            static_cast<void *>(bits), GetLastError());
                std::fflush(stdout);
                if (dib)
                {
                    DeleteObject(dib);
                }
                if (mem)
                {
                    DeleteDC(mem);
                }
                return;
            }
            HGDIOBJ oldBmp = SelectObject(mem, dib);
            paintChip(mem, w, h);
            SelectObject(mem, oldBmp);
            BYTE *px = static_cast<BYTE *>(bits);
            const DWORD rowBytes = static_cast<DWORD>(w) * 4;
            const DWORD imgSize = rowBytes * static_cast<DWORD>(h);
            const DWORD dataOff = 14 + 40;
            BITMAPFILEHEADER fh{};
            fh.bfType = 0x4D42; // 'BM'
            fh.bfSize = dataOff + imgSize;
            fh.bfOffBits = dataOff;
            BITMAPINFOHEADER ih{};
            ih.biSize = 40;
            ih.biWidth = w;
            ih.biHeight = -h;
            ih.biPlanes = 1;
            ih.biBitCount = 32;
            ih.biCompression = BI_RGB;
            ih.biSizeImage = imgSize;
            std::string path = std::string(dir) + "/badge_seat";
            const char *seat = std::getenv("PS2X_GGPO_SEAT");
            path += (seat && *seat) ? seat : "0";
            path += ".bmp";
            FILE *f = std::fopen(path.c_str(), "wb");
            if (!f)
            {
                std::printf("[conn-badge] dump open failed: %s\n", path.c_str());
                return;
            }
            std::fwrite(&fh, 1, 14, f);
            std::fwrite(&ih, 1, 40, f);
            std::fwrite(px, 1, imgSize, f);
            std::fclose(f);
            DeleteObject(dib);
            DeleteDC(mem);
            std::printf("[conn-badge] dump %s %dx%d\n", path.c_str(), w, h);
            std::fflush(stdout);
        }
    } // namespace

    void show(void *parentHwnd, const char *text)
    {
        if (!parentHwnd || !text || !*text)
        {
            hide();
            return;
        }
        if (g_disabled)
        {
            return;
        }
        const std::string t(text);
        g_currentText = t;
        if (!ensureClass())
        {
            std::printf("[conn-badge] show failed: class register error=%lu\n", GetLastError());
            g_disabled = true;
            return;
        }
        // Measure the text with the badge font to size the chip.
        int textW = 60;
        int textH = kFontSize + 4;
        if (!g_memDc)
        {
            g_memDc = CreateCompatibleDC(nullptr);
        }
        if (g_memDc)
        {
            HFONT font = createBadgeFont(g_memDc);
            HGDIOBJ oldFont = SelectObject(g_memDc, font);
            const std::wstring wide = toWide(t);
            SIZE sz{};
            if (GetTextExtentPoint32W(g_memDc, wide.c_str(), (int)wide.size(), &sz))
            {
                textW = sz.cx;
                textH = std::max(textH, static_cast<int>(sz.cy));
            }
            SelectObject(g_memDc, oldFont);
            DeleteObject(font);
        }
        const int winW = textW + 2 * kPadX;
        const int winH = textH + 2 * kPadY;

        // Offscreen paint dump first: proves the chip pixels even when window
        // creation later fails (window-manager object pressure, error 1158).
        dumpChipBmp(winW, winH);

        HWND parent = static_cast<HWND>(parentHwnd);
        if (!g_hwnd)
        {
            // Bounded retry: window-manager object pressure (error 1158: the
            // process used its allowance of WM object handles) can be transient
            // under load; a single-shot failure must not disable the badge for
            // the whole session.
            for (int attempt = 0; attempt < 5 && !g_hwnd; ++attempt)
            {
                if (attempt > 0)
                {
                    Sleep(400);
                }
                g_hwnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW,
                                         L"PS2XConnBadge", L"", WS_CHILD,
                                         0, 0, 200, 40, parent, nullptr,
                                         GetModuleHandleW(nullptr), nullptr);
            }
            if (!g_hwnd)
            {
                const DWORD err = GetLastError();
                // Fallback: opaque non-layered child (layered child creation can
                // fail on a not-yet-DWM-realised parent).
                g_layered = false;
                for (int fb = 0; fb < 5 && !g_hwnd; ++fb)
                {
                    if (fb > 0)
                    {
                        Sleep(400);
                    }
                    g_hwnd = CreateWindowExW(WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW,
                                             L"PS2XConnBadge", L"", WS_CHILD,
                                             0, 0, 200, 40, parent, nullptr,
                                             GetModuleHandleW(nullptr), nullptr);
                }
                if (!g_hwnd)
                {
                    std::printf("[conn-badge] show failed: create error=%lu then fallback=%lu; disabled userobjects=%u\n",
                                err, GetLastError(), currentUserObjects());
                    g_disabled = true;
                    return;
                }
                std::printf("[conn-badge] layered create failed (%lu); using opaque fallback\n", err);
            }
        }

        // Corner position inside the parent's client area.
        SetWindowPos(g_hwnd, HWND_TOP, kMargin, kMargin, winW, winH,
                     SWP_NOACTIVATE | SWP_SHOWWINDOW);
        if (g_layered)
        {
            repaintLayered(winW, winH);
        }
        else
        {
            InvalidateRect(g_hwnd, nullptr, TRUE);
        }
        // Stay above sibling child windows (e.g. the pcsx2gs game window).
        SetWindowPos(g_hwnd, HWND_TOP, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        std::printf("[conn-badge] show text=%s layered=%d parent=%p userobjects=%u\n",
                    t.c_str(), g_layered ? 1 : 0, static_cast<void *>(parent), currentUserObjects());
        std::fflush(stdout);
    }

    void hide()
    {
        if (g_hwnd)
        {
            ShowWindow(g_hwnd, SW_HIDE);
            std::printf("[conn-badge] hide\n");
            std::fflush(stdout);
        }
    }
} // namespace netConnBadge