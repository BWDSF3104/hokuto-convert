#pragma once

// Stall-diagnosis support (2026-12-08, stall_par3 investigation):
//  - first-chance vectored-exception-handler records the native stack of the
//    most recent C++ throw (code 0xe06d7363) per thread, so catch sites can
//    log the throw location without a debugger (EDEADLK system_error hunting);
//  - suspended-thread stack capture (StackWalk64) for every process thread,
//    written into the r013 stall dump directory;
//  - per-thread cumulative CPU-time sampling (blocked vs spinning discriminator).
// Implementations live in src/lib/Kernel/ps2_stall_diag.cpp (Windows-only;
// no-op stubs elsewhere). Thread handles are passed as void* to keep this
// header free of platform types.

namespace ps2StallDiag
{
    // Installs the first-chance vectored exception handler (idempotent).
    void installThrowSiteVech();

    // Logs the calling thread's most recent C++ throw stack to std::cerr as
    // "[throw-site] where=<where> hits=<n> recAddr=0x.. frame[i]=0x..".
    void logLastThrowSite(const char *where);

    // Cumulative kernel+user CPU time of the thread behind `threadHandle`
    // (Win32 thread handle as void*), in milliseconds. Returns 0 on failure.
    unsigned long long threadCpuMs(void *threadHandle);

    // Captures registers + StackWalk64 frames for every thread of the current
    // process into <dumpDir>\all_thread_stacks.txt (best effort; each thread is
    // suspended only briefly). `dumpDir` is an ANSI/UTF-8 path string.
    void captureAllThreadStacks(const char *dumpDir);
}