// Stall-diagnosis helpers (2026-12-08, stall_par3 investigation).
// Compiled as part of the ps2_runtime static library (picked up by the
// src/lib/Kernel glob). Kept in its own translation unit so the Win32 headers
// never meet ThreadNaming.h (whose hand-rolled HMODULE/GetProcAddress
// declarations conflict with windows.h).
#include "runtime/ps2_stall_diag.h"

#include <cstdio>
#include <fstream>
#include <iostream>
#include <string>

#if defined(_WIN32) && !defined(PLATFORM_VITA)

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <tlhelp32.h>

namespace ps2StallDiag
{
    namespace
    {
        struct ThrowSiteRecord
        {
            void *frames[16];
            unsigned long frameCount;
            unsigned long long recAddr;
            unsigned long hits;
        };

        // POD thread_local: no TLS dynamics/destructor callbacks. Holds the most
        // recent C++ throw stack of the calling thread (VECH, first chance, so
        // the throw site is still on the stack when the frames are captured).
        thread_local ThrowSiteRecord tlsLastThrow{};

        LONG CALLBACK throwSiteVech(PEXCEPTION_POINTERS info)
        {
            if (info != nullptr && info->ExceptionRecord != nullptr &&
                info->ExceptionRecord->ExceptionCode == static_cast<DWORD>(0xe06d7363))
            {
                tlsLastThrow.frameCount =
                    CaptureStackBackTrace(0, static_cast<ULONG>(16), tlsLastThrow.frames, nullptr);
                tlsLastThrow.recAddr = static_cast<unsigned long long>(
                    reinterpret_cast<uintptr_t>(info->ExceptionRecord->ExceptionAddress));
                ++tlsLastThrow.hits;
            }
            return EXCEPTION_CONTINUE_SEARCH;
        }
    }

    void installThrowSiteVech()
    {
        static bool installed = false;
        if (!installed)
        {
            installed = AddVectoredExceptionHandler(1, throwSiteVech) != nullptr;
        }
    }

    void logLastThrowSite(const char *where)
    {
        const ThrowSiteRecord &r = tlsLastThrow;
        std::cerr << "[throw-site] where=" << where << " hits=" << r.hits
                  << " recAddr=0x" << std::hex << r.recAddr;
        for (unsigned long i = 0; i < r.frameCount && i < 16; ++i)
        {
            const auto addr = static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(r.frames[i]));
            std::cerr << " frame[" << i << "]=0x" << std::hex << addr;
        }
        std::cerr << std::dec << std::endl;
    }

    unsigned long long threadCpuMs(void *threadHandle)
    {
        if (threadHandle == nullptr)
        {
            return 0ull;
        }
        FILETIME creation{}, exitTime{}, kernel{}, user{};
        if (!GetThreadTimes(static_cast<HANDLE>(threadHandle), &creation, &exitTime, &kernel, &user))
        {
            return 0ull;
        }
        const auto toU64 = [](const FILETIME &ft) -> unsigned long long
        {
            return static_cast<unsigned long long>(ft.dwLowDateTime) |
                   (static_cast<unsigned long long>(ft.dwHighDateTime) << 32);
        };
        return (toU64(kernel) + toU64(user)) / 10000ull;
    }

    void captureAllThreadStacks(const char *dumpDir)
    {
        if (dumpDir == nullptr || dumpDir[0] == '\0')
        {
            return;
        }

        const std::string outPath = std::string(dumpDir) + "\\all_thread_stacks.txt";
        std::ofstream out(outPath);
        if (!out)
        {
            std::cerr << "[stall-diag] all_thread_stacks open failed path=" << outPath << std::endl;
            return;
        }

        const unsigned long long exeBase = static_cast<unsigned long long>(
            reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr)));
        out << "exe_base=0x" << std::hex << exeBase << std::dec << "\n";

        // Context-only capture (2026-12-08 hang fix): the previous StackWalk64/dbghelp
        // version hung the stall dump (observe_baseline_1: all_thread_stacks.txt stayed
        // at 0 bytes and the watchdog hard-exited 93). GetThreadContext is a plain kernel
        // call and cannot hang, so each thread is recorded as TID + RIP/RSP/RBP only.
        // The current (dumping) thread is skipped - its stack is the dump code itself.
        // RIP is resolved offline against ps2EntryRunner.map: a RIP inside the exe load
        // range is guest/runtime code (spin candidate, R2); a RIP outside it is a
        // system/DLL wait (block candidate, R1). Together with gameCpuMs this
        // discriminates blocked vs spinning and locates the point.
        const DWORD curThread = GetCurrentThreadId();
        const DWORD pid = GetCurrentProcessId();
        HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
        if (snap == INVALID_HANDLE_VALUE)
        {
            out << "snapshot-failed err=" << GetLastError() << "\n";
            out.close();
            return;
        }

        THREADENTRY32 te{};
        te.dwSize = sizeof(te);
        int threadCount = 0;
        if (Thread32First(snap, &te))
        {
            do
            {
                if (te.th32OwnerProcessID != pid || te.th32ThreadID == curThread)
                {
                    continue;
                }
                HANDLE th = OpenThread(THREAD_GET_CONTEXT | THREAD_SUSPEND_RESUME | THREAD_QUERY_INFORMATION,
                                       FALSE, te.th32ThreadID);
                if (th == nullptr)
                {
                    continue;
                }
                ++threadCount;
                SuspendThread(th);
                CONTEXT ctx{};
                ctx.ContextFlags = CONTEXT_FULL;
                const BOOL ctxOk = GetThreadContext(th, &ctx);
                out << "thread id=" << te.th32ThreadID
                    << " ctxOk=" << (ctxOk ? 1 : 0)
                    << " rip=0x" << std::hex << ctx.Rip
                    << " rsp=0x" << ctx.Rsp
                    << " rbp=0x" << ctx.Rbp << std::dec << "\n";
                ResumeThread(th);
                CloseHandle(th);
            } while (Thread32Next(snap, &te));
        }
        CloseHandle(snap);
        out << "threads=" << threadCount << "\n";
        out.flush();
        out.close();
        std::cerr << "[stall-diag] captured all-thread contexts threads=" << threadCount << std::endl;
    }
}

#else

namespace ps2StallDiag
{
    void installThrowSiteVech()
    {
    }
    void logLastThrowSite(const char *)
    {
    }
    unsigned long long threadCpuMs(void *)
    {
        return 0ull;
    }
    void captureAllThreadStacks(const char *)
    {
    }
}

#endif