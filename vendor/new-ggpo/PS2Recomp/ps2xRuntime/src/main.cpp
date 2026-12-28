#include "ps2_runtime.h"
#include "games_database.h"
#include "runtime/ps2_rdram_write_trace.h"
#if defined(PS2X_ENABLE_DEBUG_UI) && !defined(PLATFORM_VITA)
#include "ps2_debug_panel.h"
#endif

#ifdef _DEBUG
#include "ps2_log.h"
#endif

#include <iostream>
#include <string>
#include <sstream>
#include <fstream>
#include <filesystem>
#include <exception>
#include <algorithm>
#include <cstdlib>
#include <cstring>

#ifdef _WIN32
#include "runner/debug_window.h"
#endif

#ifdef PS2X_GGPO_AVAILABLE
// Phase 09 GGPO rollback bridge (src/runner/ggpo_session.h). Relative include so
// the runner entry needs no extra target_include_directories (avoids a full-TU
// recompile); MSVC resolves quoted includes from this file's dir (src/) even under
// the runner unity build. <chrono>/<vector>: per-frame timing aggregates for the
// GGPO driver loop (perf verification, 2026-12-09).
#include "runner/ggpo_session.h"
#include "runner/ggpo_nat.h"
#include "runner/charselect_sync.h"
#include "runner/state_dump.h"
#include "runner/semantic_state.h"
// Complete EeScheduler type for the online frame-timing observer (ps2_runtime.h
// only forward-declares it). Safe include order: ee_scheduler.h includes
// ps2_runtime.h (include-guarded).
#include "runtime/block_diag.h"
#include "runtime/ee_scheduler.h"
#include "runtime/gs/gs_pcsx2_gs.h"
#include "runtime/ps2_settings.h"
#include "lib/ps2_frame_prof.h"
#include "lib/Kernel/Stubs/Helpers/Support.h"
#include "lib/Kernel/Stubs/MemoryCard.h"
#include <atomic>
#include <chrono>
#include <map>
#include <thread>
#include <vector>
#endif

#if defined(__ANDROID__)
#include <android/log.h>
#include <unistd.h>
#include <thread>
#include <cstdio>
#include <cstring>
#endif

namespace
{
#if defined(__ANDROID__)
    int g_logcatPipeFds[2]{-1, -1};
    std::thread g_logcatThread;

    void stopLogcatRedirect()
    {
        std::fflush(stdout);
        std::fflush(stderr);
        close(STDOUT_FILENO);
        close(STDERR_FILENO);
        if (g_logcatPipeFds[1] >= 0)
        {
            close(g_logcatPipeFds[1]);
            g_logcatPipeFds[1] = -1;
        }
        if (g_logcatThread.joinable())
        {
            g_logcatThread.join();
        }
    }

    void redirectStdioToLogcat()
    {
        if (pipe(g_logcatPipeFds) != 0)
        {
            return;
        }

        setvbuf(stdout, nullptr, _IOLBF, 0);
        setvbuf(stderr, nullptr, _IONBF, 0);
        dup2(g_logcatPipeFds[1], STDOUT_FILENO);
        dup2(g_logcatPipeFds[1], STDERR_FILENO);

        g_logcatThread = std::thread([]()
                                     {
                                         FILE *reader = fdopen(g_logcatPipeFds[0], "r");
                                         if (!reader)
                                         {
                                             return;
                                         }
                                         char line[1024];
                                         while (fgets(line, sizeof(line), reader))
                                         {
                                             size_t len = std::strlen(line);
                                             if (len > 0 && line[len - 1] == '\n')
                                             {
                                                 line[len - 1] = '\0';
                                             }
                                             __android_log_write(ANDROID_LOG_INFO, "ps2x", line);
                                         }
                                         fclose(reader);
                                         g_logcatPipeFds[0] = -1;
                                     });
        if (std::atexit(stopLogcatRedirect) != 0)
        {
            close(STDOUT_FILENO);
            close(STDERR_FILENO);
            close(g_logcatPipeFds[1]);
            g_logcatPipeFds[1] = -1;
            if (g_logcatThread.joinable())
            {
                g_logcatThread.join();
            }
        }
    }
#endif

    void setupTerminateLogger() // to help on release build crashs
    {
        std::set_terminate([]()
                           {
                               std::cerr << "[terminate] unhandled exception" << std::endl;
                               const std::exception_ptr ep = std::current_exception();
                               if (ep)
                               {
                                   try
                                   {
                                       std::rethrow_exception(ep);
                                   }
                                   catch (const std::system_error &e)
                                   {
                                       std::cerr << "[terminate] std::system_error code=" << e.code().value()
                                                 << " category=" << e.code().category().name()
                                                 << " message=" << e.what() << std::endl;
                                   }
                                   catch (const std::exception &e)
                                   {
                                       std::cerr << "[terminate] std::exception: " << e.what() << std::endl;
                                   }
                                   catch (...)
                                   {
                                       std::cerr << "[terminate] non-std exception" << std::endl;
                                   }
                               }
                               std::abort(); });
    }

    std::string normalizeGameId(const std::string &folderName)
    {
        std::string result = folderName;

        size_t underscore = result.find('_');
        if (underscore != std::string::npos)
            result[underscore] = '-';

        size_t dot = result.find('.');
        if (dot != std::string::npos)
            result.erase(dot, 1);

        std::ranges::transform(result, result.begin(), [](unsigned char character)
                               { return static_cast<char>(std::toupper(character)); });

        return result;
    }

    std::filesystem::path getExecutablePath(int argc, char *argv[])
    {
        if (argc >= 2 && argv[1] && argv[1][0] != '\0')
        {
            std::cout << "Using argv boot path" << std::endl;
            return std::filesystem::path(argv[1]);
        }
#if defined(PS2X_DEFAULT_BOOT_ELF)
        std::cout << "Using default boot file" << std::endl;
        const std::filesystem::path configuredPath = std::filesystem::path(PS2X_DEFAULT_BOOT_ELF);
#if defined(PLATFORM_VITA)
        return configuredPath;
#endif
        if (configuredPath.is_absolute())
        {
            return configuredPath;
        }
        return (std::filesystem::current_path() / configuredPath).lexically_normal();
#else
        throw std::runtime_error("Unable to determine executable path. Pass the guest ELF as argv[1] or define PS2X_DEFAULT_BOOT_ELF.");
#endif
    }
}

namespace {
    const char *r012BootProbe()
    {
        const char *probe = std::getenv("PS2X_BOOT_PROBE");
        if (probe == nullptr || probe[0] == '\0')
        {
            return nullptr;
        }
        return probe;
    }

    bool r012BootProbeShouldStop(const char *phase)
    {
        const char *probe = r012BootProbe();
        if (probe == nullptr)
        {
            return false;
        }

        std::cerr << "[r012:probe] phase=" << phase << std::endl;
        if (std::strcmp(probe, phase) == 0)
        {
            std::cerr << "[r012:probe] stop-at=" << phase << std::endl;
            return true;
        }
        return false;
    }
}

#ifdef PS2X_GGPO_AVAILABLE
// Pre-register the dump-time CD registry sidecar (<asset>.cdreg) so charselect
// asset reads resolve even at early load frames (registry is guest-driven, not
// part of GameState). Shared by the pre-loop early load (loadAt==0) and the
// in-loop load hook. Returns true when the sidecar parsed and registered.
bool restoreCdRegistrySidecar(const std::string &loadPath, uint64_t frameNo)
{
    std::vector<ps2_stubs::CdRegistryEntry> reg;
    uint32_t nextLbn = 0;
    bool sidecarOk = false;
    {
        std::ifstream regIn(loadPath + ".cdreg");
        if (regIn)
        {
            sidecarOk = true;
            std::string lineStr;
            while (std::getline(regIn, lineStr))
            {
                if (lineStr.empty())
                {
                    continue;
                }
                if (lineStr.rfind("#nextPseudoLbn=", 0) == 0)
                {
                    nextLbn = static_cast<uint32_t>(
                        std::strtoul(lineStr.c_str() + 15, nullptr, 10));
                    continue;
                }
                std::size_t p0 = lineStr.find('|');
                std::size_t p1 = lineStr.find('|', p0 + 1);
                std::size_t p2 = lineStr.find('|', p1 + 1);
                std::size_t p3 = lineStr.find('|', p2 + 1);
                if (p0 == std::string::npos || p1 == std::string::npos ||
                    p2 == std::string::npos || p3 == std::string::npos)
                {
                    sidecarOk = false;
                    break;
                }
                ps2_stubs::CdRegistryEntry row{};
                row.key = lineStr.substr(0, p0);
                row.hostPath = lineStr.substr(p0 + 1, p1 - p0 - 1);
                row.sizeBytes = static_cast<uint32_t>(
                    std::strtoul(lineStr.substr(p1 + 1, p2 - p1 - 1).c_str(), nullptr, 10));
                row.baseLbn = std::strtoul(lineStr.substr(p2 + 1, p3 - p2 - 1).c_str(), nullptr, 10);
                row.sectors = std::strtoul(lineStr.substr(p3 + 1).c_str(), nullptr, 10);
                reg.push_back(std::move(row));
            }
        }
    }
    if (sidecarOk)
    {
        ps2_stubs::preRegisterCdFiles(reg, nextLbn);
        std::cerr << "[cd-reg] sidecar restored entries=" << reg.size()
                  << " frame=" << frameNo << std::endl;
        return true;
    }
    std::cerr << "[cd-reg] sidecar missing/parse failed frame=" << frameNo
              << " (early load may freeze: sceCdRead unresolved)" << std::endl;
    return false;
}
#endif

int main(int argc, char *argv[])
{
#ifdef PS2X_GGPO_AVAILABLE
    // Launch origin for [state-load] elapsed_ms (process start -> load done).
    const auto processStartT0 = std::chrono::steady_clock::now();
#endif
#if defined(__ANDROID__)
    redirectStdioToLogcat();
#endif
    setupTerminateLogger();

    // Apply runner_config/settings.ini to unset environment variables
    // (env > file > runner default). Must run before runtime.initialize(),
    // which reads the display / graphics environment variables.
    hokuto_config::LoadSettings();

    try
    {
        std::filesystem::path pathObj = getExecutablePath(argc, argv);

        std::string filePathStr = pathObj.string();
        std::string elfName = pathObj.filename().string();
        std::string normalizedId = normalizeGameId(elfName);

        std::string windowTitle = "PS2-Recomp | ";
        const char *gameName = getGameName(normalizedId);

#if !defined(PLATFORM_VITA)
        if (gameName)
        {
            windowTitle += std::string(gameName) + " | " + elfName;
        }
        else
#endif
        {
            windowTitle += elfName;
        }

        PS2Runtime runtime;
#if defined(PS2X_ENABLE_DEBUG_UI) && !defined(PLATFORM_VITA)
        // This hook is to prevent leak rlimgui deps to recompiler etc
        PS2DebugPanel debugPanel;
        runtime.setDebugUiCallbacks(
            [](PS2Runtime &rt, void *userData)
            {
                (void)rt;
                static_cast<PS2DebugPanel *>(userData)->initialize();
            },
            [](PS2Runtime &rt, void *userData)
            {
                static_cast<PS2DebugPanel *>(userData)->draw(rt);
            },
            [](PS2Runtime &rt, void *userData)
            {
                (void)rt;
                static_cast<PS2DebugPanel *>(userData)->shutdown();
            },
            &debugPanel);
#endif
        if (r012BootProbe() != nullptr)
        {
            std::cerr << "[r012:probe] elf=" << filePathStr << " title=" << windowTitle << std::endl;
        }

        if (r012BootProbeShouldStop("before-initialize"))
        {
            std::cerr.flush();
            std::_Exit(0);
        }

        if (!runtime.initialize(windowTitle.c_str()))
        {
            std::cerr << "Failed to initialize PS2 runtime" << std::endl;
            return 1;
        }

        if (r012BootProbeShouldStop("after-initialize"))
        {
            std::cerr.flush();
            std::_Exit(0);
        }

        if (!runtime.loadELF(filePathStr))
        {
            std::cerr << "Failed to load ELF file: " << filePathStr << std::endl;
            return 1;
        }

        if (r012BootProbeShouldStop("after-loadelf"))
        {
            std::cerr.flush();
            std::_Exit(0);
        }

        // R004 diagnostic mode: PS2X_R004_DIAG_STOP=<count> collects up to <count> distinct
        // missing-target reports in a single run, then auto-stops the runtime cleanly.
        // Absent or 0 leaves normal execution behavior unchanged.
        if (const char *diagStop = std::getenv("PS2X_R004_DIAG_STOP"))
        {
            const uint32_t diagCount = static_cast<uint32_t>(std::strtoul(diagStop, nullptr, 10));
            if (diagCount > 0u)
            {
                runtime.setDiagnosticMissingStopLimit(diagCount);
                std::cerr << "[r004:diag] missing-stop-limit=" << diagCount << std::endl;
            }
        }

        if (r012BootProbeShouldStop("before-run"))
        {
            std::cerr.flush();
            std::_Exit(0);
        }

        // P2-a determinism test mode (D1 / D4). Gated; absent => normal single run().
        // D1: 3 in-process runs from the same initial state (reset between), compare
        //     final state-hash fingerprints. D4: 100 reset+re-run cycles vs reference.
        if (const char *determinismTest = std::getenv("PS2X_DETERMINISM_TEST"))
        {
            const std::string kind = determinismTest;
            // D4: 100 short cycles. D3/STEP/DELTA: gap-verification driver
            // (ggpo-rollback-design §14) — DELTA wants several rhythm frames
            // for steady-state speed statistics. Env vars override below.
            uint32_t iterations = 3u;
            uint64_t targetVblank = 600u;
            if (kind == "D4")
            {
                iterations = 100u;
                targetVblank = 100u;
            }
            else if (kind == "DELTA")
            {
                iterations = 10u;
            }
            if (const char *iterEnv = std::getenv("PS2X_DETERMINISM_ITERATIONS"))
            {
                iterations = static_cast<uint32_t>(std::strtoul(iterEnv, nullptr, 10));
            }
            if (const char *targetEnv = std::getenv("PS2X_DETERMINISM_TARGET_VBLANK"))
            {
                targetVblank = std::strtoull(targetEnv, nullptr, 10);
            }
            runtime.runDeterminismTest(kind, iterations, targetVblank);
            ps2RdramWriteTraceDump(); // KI-42 diagnostic: flush the capture table before _Exit
            std::cout.flush();
            std::cerr.flush();
            std::_Exit(0);
        }

        // === Local play mode (PS2X_LOCAL_PLAY=1) ===
        // Single-process 2-player local battle: formal route without GGPO session,
        // peer sync, or rollback. Battle phase progresses via LOCAL step (runtime.step).
        // Verification tools (input script, rdram dump, capture, state load, debug
        // window) share the same env interface as online mode (PS2X_ONLINE_* names
        // are historical; they work in both modes). Online path is UNCHANGED.
        // Requires: PS2X_SCHED_DETERMINISTIC=1 (step() gate, same as online).
        // Mode priority: PS2X_LOCAL_PLAY > PS2X_GGPO_MODE > default run().
        // Input: P1 = script (PS2X_ONLINE_INPUT_FILE/PS2X_ONLINE_INPUT) > nav >
        //        HID (PS2X_ONLINE_LOCAL_INPUT=hid, port 0) > released.
        //        P2 = script (PS2X_ONLINE_INPUT_P2) > HID (PS2X_LOCAL_HID_P2=1, port 1).
        // Exit: _Exit(0) after cleanup. No session shutdown needed.
        // Design: user instruction 2026-12-18. Determinism impact: none (step path
        // identical to online LOCAL phase; no rollback re-execution). Rollback: unset
        // PS2X_LOCAL_PLAY or revert this block.
        if (const char *lpEnv = std::getenv("PS2X_LOCAL_PLAY"))
        {
            if (lpEnv[0] != '\0' && lpEnv[0] != '0')
            {
                runtime.initializeRasterBackend();
                runtime.prepareSimulationBoot();
                const uint8_t *lpRdram = runtime.memory().getRDRAM();
                if (lpRdram == nullptr)
                {
                    std::cerr << "[local] FATAL rdram null after prepareSimulationBoot" << std::endl;
                    std::_Exit(1);
                }

                uint64_t lpTarget = 20000;
                if (const char *v = std::getenv("PS2X_LOCAL_TARGET_FRAMES"))
                    lpTarget = std::strtoull(v, nullptr, 10);

                // --- Debug window (diagnostic, env-gated, default OFF) ---
                DebugWindowState *lpDbg = nullptr;
#ifdef _WIN32
                if (const char *v = std::getenv("PS2X_DEBUG_WINDOW"))
                {
                    if (v[0] != '\0' && v[0] != '0')
                    {
                        static DebugWindowState s_lpDbgState;
                        lpDbg = &s_lpDbgState;
                        lpDbg->mode.store(2); // local
                        lpDbg->seat.store(1);
                        lpDbg->peerState.store(0); // NONE: local has no peer
                        lpDbg->frame.store(-1);
                        lpDbg->autoInput.store(0);
                        lpDbg->trace.store(0);
                        lpDbg->rollback.store(-1);
                        lpDbg->ping.store(-1);
                        debugWindowStart(lpDbg);
                        std::cerr << "[local] debug window started" << std::endl;
                    }
                }
#endif

                // Trace mode for debug display
                const int lpTraceMode = []() -> int {
                    const char *agg = std::getenv("PS2X_TRACE_GPR_AGG");
                    if (agg != nullptr && agg[0] != '\0' && agg[0] != '0') return 2;
                    const char *det = std::getenv("PS2X_TRACE_GPR");
                    if (det != nullptr && det[0] != '\0' && det[0] != '0') return 1;
                    return 0;
                }();

                // --- Scene monitoring (same addr/stride as online) ---
                const uint64_t lpSceneAddr = 0x30bfc1ull;
                auto lpReadScene = [&](uint8_t &outEnum) -> bool {
                    const uint8_t e0 = lpRdram[lpSceneAddr];
                    const uint8_t e1 = lpRdram[lpSceneAddr + 0x10];
                    const uint8_t e2 = lpRdram[lpSceneAddr + 0x20];
                    const uint8_t e3 = lpRdram[lpSceneAddr + 0x30];
                    if (!(e0 == e1 && e1 == e2 && e2 == e3)) return false;
                    outEnum = e0;
                    return true;
                };

                // --- Scene trace (optional, same env as online) ---
                const bool lpSceneTrace = []() {
                    const char *v = std::getenv("PS2X_ONLINE_SCENE_TRACE");
                    return v != nullptr && v[0] != '\0' && v[0] != '0';
                }();
                uint64_t lpSceneLastKey = 0xFFFFFFFFFFFFFFFFull;
                int lpSceneCount = 0;

                // --- Input script parsing (same format/env as online) ---
                struct LpEvent { uint64_t start, end; uint16_t mask; std::string names; };
                auto lpMask = [](const std::string &n) -> uint16_t {
                    if (n == "UP") return 0x0010u;
                    if (n == "RIGHT") return 0x0020u;
                    if (n == "DOWN") return 0x0040u;
                    if (n == "LEFT") return 0x0080u;
                    if (n == "START") return 0x0008u;
                    if (n == "SELECT") return 0x0001u;
                    if (n == "L3") return 0x0002u;
                    if (n == "R3") return 0x0004u;
                    if (n == "SQUARE") return 0x8000u;
                    if (n == "CROSS") return 0x4000u;
                    if (n == "CIRCLE") return 0x2000u;
                    if (n == "TRIANGLE") return 0x1000u;
                    if (n == "R1") return 0x0800u;
                    if (n == "L1") return 0x0400u;
                    if (n == "R2") return 0x0200u;
                    if (n == "L2") return 0x0100u;
                    return 0u;
                };
                auto lpParse = [&lpMask](const std::string &raw)
                    -> std::pair<std::vector<LpEvent>, int> {
                    std::vector<LpEvent> out;
                    int invalid = 0;
                    std::string text = raw;
                    for (char &ch : text) if (ch == '\n' || ch == '\r') ch = '|';
                    size_t pos = 0;
                    while (pos < text.size())
                    {
                        size_t bar = text.find('|', pos);
                        if (bar == std::string::npos) bar = text.size();
                        std::string item = text.substr(pos, bar - pos);
                        pos = bar + 1;
                        size_t b0 = item.find_first_not_of(" \t");
                        if (b0 == std::string::npos) continue;
                        size_t b1 = item.find_last_not_of(" \t");
                        item = item.substr(b0, b1 - b0 + 1);
                        size_t colon = item.find(':');
                        size_t at = item.find('@');
                        if (colon == std::string::npos || at == std::string::npos || at < colon)
                        { ++invalid; continue; }
                        uint64_t st = std::strtoull(item.substr(0, colon).c_str(), nullptr, 10);
                        uint64_t en = std::strtoull(item.substr(colon + 1, at - colon - 1).c_str(), nullptr, 10);
                        if (en <= st) { ++invalid; continue; }
                        LpEvent ev; ev.start = st; ev.end = en;
                        ev.mask = 0xFFFFu; // released base; pressed names clear their bit below
                        bool ok = true;
                        std::string namesRaw = item.substr(at + 1);
                        size_t np = 0;
                        while (np < namesRaw.size())
                        {
                            size_t plus = namesRaw.find('+', np);
                            if (plus == std::string::npos) plus = namesRaw.size();
                            std::string nm = namesRaw.substr(np, plus - np);
                            uint16_t bm = lpMask(nm);
                            if (bm == 0u) { ok = false; break; }
                            ev.mask = static_cast<uint16_t>(ev.mask & ~static_cast<uint32_t>(bm));
                            if (!ev.names.empty()) ev.names += "+";
                            ev.names += nm;
                            np = plus + 1;
                        }
                        if (!ok || ev.mask == 0xFFFFu) { ++invalid; continue; }
                        out.push_back(ev);
                    }
                    std::sort(out.begin(), out.end(),
                              [](const LpEvent &a, const LpEvent &b) { return a.start < b.start; });
                    return {out, invalid};
                };

                std::vector<LpEvent> lpP1, lpP2;
                {
                    std::string text;
                    const char *f = std::getenv("PS2X_ONLINE_INPUT_FILE");
                    const char *i = std::getenv("PS2X_ONLINE_INPUT");
                    if (f != nullptr && f[0] != '\0')
                    {
                        std::ifstream in(f);
                        if (!in) { std::cerr << "[local] FATAL input file missing: " << f << std::endl; std::_Exit(1); }
                        std::ostringstream ss; ss << in.rdbuf(); text = ss.str();
                    }
                    else if (i != nullptr && i[0] != '\0') { text = i; }
                    if (!text.empty())
                    {
                        auto pr = lpParse(text);
                        lpP1 = std::move(pr.first);
                        std::cerr << "[local] input P1 source=" << (f ? "file" : "env")
                                  << " entries=" << lpP1.size() << " invalid=" << pr.second << std::endl;
                    }
                }
                {
                    const char *p2 = std::getenv("PS2X_ONLINE_INPUT_P2");
                    if (p2 != nullptr && p2[0] != '\0')
                    {
                        auto pr = lpParse(p2);
                        lpP2 = std::move(pr.first);
                        std::cerr << "[local] input P2 source=env entries="
                                  << lpP2.size() << " invalid=" << pr.second << std::endl;
                    }
                }

                // Nav (menu START presses, same env as online)
                const uint16_t lpStartPressed = 0xFFF7u;
                std::vector<std::pair<uint64_t, uint64_t>> lpNav;
                if (const char *v = std::getenv("PS2X_ONLINE_NAV"))
                {
                    std::string s(v);
                    size_t pos = 0;
                    while (pos < s.size())
                    {
                        size_t bar = s.find('|', pos);
                        if (bar == std::string::npos) bar = s.size();
                        std::string item = s.substr(pos, bar - pos);
                        pos = bar + 1;
                        size_t colon = item.find(':');
                        if (colon != std::string::npos)
                            lpNav.emplace_back(std::strtoull(item.substr(0, colon).c_str(), nullptr, 10),
                                               std::strtoull(item.substr(colon + 1).c_str(), nullptr, 10));
                    }
                }

                // HID (real controller): P1 port 0, P2 port 1
                const bool lpHidP1 = []() {
                    const char *v = std::getenv("PS2X_ONLINE_LOCAL_INPUT");
                    return v != nullptr && std::strcmp(v, "hid") == 0;
                }();
                const bool lpHidP2 = []() {
                    const char *v = std::getenv("PS2X_LOCAL_HID_P2");
                    return v != nullptr && v[0] != '\0' && v[0] != '0';
                }();

                // Input log
                const bool lpInputLog = []() {
                    const char *v = std::getenv("PS2X_ONLINE_INPUT_LOG");
                    return v != nullptr && std::strcmp(v, "1") == 0;
                }();
                uint64_t lpLogEdgeP1 = UINT64_MAX, lpLogEdgeP2 = UINT64_MAX;

                auto lpP1Buttons = [&](uint64_t frame) -> uint16_t {
                    for (const auto &ev : lpP1)
                        if (frame >= ev.start && frame < ev.end)
                        {
                            if (lpInputLog && frame == ev.start && frame != lpLogEdgeP1)
                            { lpLogEdgeP1 = frame; std::cerr << "[input:script] P1 frame=" << frame
                              << " press " << ev.names << std::endl; }
                            return ev.mask;
                        }
                    for (const auto &nv : lpNav)
                        if (frame >= nv.first && frame < nv.first + nv.second)
                            return lpStartPressed;
                    if (lpHidP1)
                    {
                        uint16_t hid = 0xFFFFu;
                        if (runtime.padBackend().readHidDirect(0, hid)) return hid;
                    }
                    return 0xFFFFu;
                };
                auto lpP2Buttons = [&](uint64_t frame) -> uint16_t {
                    for (const auto &ev : lpP2)
                        if (frame >= ev.start && frame < ev.end)
                        {
                            if (lpInputLog && frame == ev.start && frame != lpLogEdgeP2)
                            { lpLogEdgeP2 = frame; std::cerr << "[input:script] P2 frame=" << frame
                              << " press " << ev.names << std::endl; }
                            return ev.mask;
                        }
                    if (lpHidP2)
                    {
                        uint16_t hid = 0xFFFFu;
                        if (runtime.padBackend().readHidDirect(1, hid)) return hid;
                    }
                    return 0xFFFFu;
                };

                // Pacing (same env as online)
                const uint64_t lpTickUs = []() -> uint64_t {
                    const char *v = std::getenv("PS2X_ONLINE_TICK_US");
                    return v ? std::strtoull(v, nullptr, 10) : 0ull;
                }();
                const bool lpPacing = lpTickUs > 0;
                const std::chrono::microseconds lpTickPeriod{static_cast<int64_t>(lpTickUs)};
                auto lpTickNext = std::chrono::steady_clock::now();
                auto lpPace = [&]() {
                    if (!lpPacing) return;
                    auto now = std::chrono::steady_clock::now();
                    if (now < lpTickNext) std::this_thread::sleep_until(lpTickNext);
                    auto after = std::chrono::steady_clock::now();
                    lpTickNext = (after - lpTickNext > lpTickPeriod) ? after : lpTickNext;
                    lpTickNext += lpTickPeriod;
                };

                // rdram dump (same env as online)
                std::vector<uint64_t> lpDumpFrames;
                std::string lpDumpDir;
                {
                    const char *f = std::getenv("PS2X_ONLINE_RDRAM_DUMP_FRAMES");
                    const char *d = std::getenv("PS2X_ONLINE_RDRAM_DUMP_DIR");
                    if (f != nullptr && d != nullptr)
                    {
                        lpDumpDir = d;
                        std::string s(f);
                        size_t pos = 0;
                        while (pos < s.size())
                        {
                            size_t comma = s.find(',', pos);
                            if (comma == std::string::npos) comma = s.size();
                            std::string tok = s.substr(pos, comma - pos);
                            if (!tok.empty()) lpDumpFrames.push_back(std::strtoull(tok.c_str(), nullptr, 10));
                            pos = comma + 1;
                        }
                        std::cerr << "[local] rdram-dump enabled frames=" << lpDumpFrames.size()
                                  << " dir=" << lpDumpDir << std::endl;
                    }
                }

                // State load (same env as online)
                uint64_t lpStateLoadAt = 0;
                std::string lpStateLoadPath;
                bool lpStateLoaded = false;
                {
                    const char *a = std::getenv("PS2X_STATE_LOAD_AT");
                    const char *p = std::getenv("PS2X_STATE_LOAD_PATH");
                    if (a != nullptr && p != nullptr)
                    { lpStateLoadAt = std::strtoull(a, nullptr, 10); lpStateLoadPath = p; }
                }

                // === Semantic rollback test harness (design §8, PS2X_SEMANTIC_ROLLBACK_TEST) ===
                // localplay self-contained (no GGPO): capture@T -> continue to T+k ->
                // reference dump (bone page + full crc + semantic hash) -> restore full@T +
                // semantic writeback (dependency order) -> re-run T..T+k with identical
                // inputs -> compare re-sim vs reference. Judgment (fifth-batch pre-fixed):
                // bone page byte-identical + full crc match + semantic hash match +
                // leak-conjunction fire rate <=1%. Env-gated (default OFF = inert: one
                // cached bool, no per-frame getenv, no guest read). Assumes SCRIPT-driven
                // deterministic inputs (lpP1Buttons/lpP2Buttons frame-pure; HID off).
                const bool rbTest = semantic_state::envRollbackTestEnabled();
                uint64_t rbT = 7100; // capture frame (default: SQUARE attack window)
                uint64_t rbK = 16;   // re-sim length (design ">=16 frames", k=1+transition)
                if (rbTest)
                {
                    const char *t = std::getenv("PS2X_SEMANTIC_RB_T");
                    const char *k = std::getenv("PS2X_SEMANTIC_RB_K");
                    if (t != nullptr) { rbT = std::strtoull(t, nullptr, 10); }
                    if (k != nullptr) { rbK = std::strtoull(k, nullptr, 10); }
                    if (rbK == 0) { rbK = 16; }
                    std::cerr << "[semantic:rollback] harness enabled T=" << rbT
                              << " K=" << rbK << std::endl;
                }
                bool rbCaptured = false;
                bool rbDone = false;
                semantic_state::Capture rbCapture;
                GameState rbState{};

                // === Main loop ===
                bool lpInBattle = false;
                uint64_t lpFrame = 0;
                // E1-E4 evidence-line batch (see ev block below). Buffering the
                // per-frame [evN] lines into one ostringstream and flushing every
                // 60 frames removes the ON-run bottleneck: unbuffered std::cerr
                // wrote each line immediately (~14 WriteFile/frame under the
                // AV/disk path = 0.5s/frame), while the OFF baseline (no ev
                // lines) ran 8700 frames in 61s. Read-only probe; guest state is
                // untouched, so the determinism gate (state hash ON==OFF) holds.
                std::ostringstream evBatch;
                std::cerr << "[local] start target=" << lpTarget
                          << " pacing=" << (lpPacing ? "on" : "off")
                          << " hid_p1=" << lpHidP1 << " hid_p2=" << lpHidP2
                          << " trace=" << lpTraceMode << std::endl;

                while (lpFrame < lpTarget)
                {
                    lpPace();

                    // Scene + battle detection (no session - just continue)
                    uint8_t scene = 0;
                    const bool trusted = lpReadScene(scene);
                    if (lpSceneTrace && trusted && lpSceneCount < 512)
                    {
                        const uint8_t e0 = lpRdram[lpSceneAddr];
                        const uint64_t key = (1ull << 8) | e0;
                        if (key != lpSceneLastKey)
                        {
                            lpSceneLastKey = key;
                            ++lpSceneCount;
                            std::cerr << "[scene-trace] frame=" << lpFrame << " enum=" << (int)e0
                                      << " inBattle=" << lpInBattle << std::endl;
                        }
                    }
                    if (trusted && scene == 2 && !lpInBattle)
                    {
                        lpInBattle = true;
                        std::cerr << "[local] battle entry frame=" << lpFrame
                                  << " (no session - local step continues)" << std::endl;
                    }

                    // rdram dump
                    for (uint64_t df : lpDumpFrames)
                    {
                        if (lpFrame == df)
                        {
                            const std::string dpath = lpDumpDir + "/rdram_" + std::to_string(df) + ".bin";
                            std::ofstream dout(dpath, std::ios::binary);
                            if (dout) dout.write(reinterpret_cast<const char *>(lpRdram), PS2_RAM_SIZE);
                            std::cerr << "[rdram-dump] frame=" << lpFrame << " wrote " << dpath << std::endl;
                        }
                    }

                    // State load
                    if (lpStateLoadAt != 0 && !lpStateLoaded && lpFrame == lpStateLoadAt)
                    {
                        lpStateLoaded = true;
                        GameState loadState{};
                        const bool ok = state_dump::readFromFile(loadState, lpStateLoadPath);
                        if (ok)
                        {
                            runtime.loadState(loadState);
                            // loadState may swap the rdram buffer; refresh the cached
                            // pointer so scene-trace/dump read live memory post-restore.
                            lpRdram = runtime.memory().getRDRAM();
                            std::cerr << "[state-load] frame=" << lpFrame << " ok=1 path=" << lpStateLoadPath << std::endl;
                        }
                        else
                        {
                            std::cerr << "[state-load] frame=" << lpFrame << " ok=0 path=" << lpStateLoadPath << std::endl;
                        }
                    }

                    // === Semantic rollback harness: capture at T (before step T) ===
                    // Full-slot semantic capture (11 seg / 16,947 B) + full GameState
                    // snapshot (the rollback target). One-shot at frame T; env-gated.
                    if (rbTest && !rbCaptured && lpFrame == rbT)
                    {
                        rbCapture = semantic_state::captureFullSlot(lpRdram, static_cast<uint32_t>(lpFrame));
                        if (rbCapture.valid)
                        {
                            runtime.saveState(rbState); // full GameState for the rollback
                            rbCaptured = true;
                            std::cerr << "[semantic:rollback] capture frame=" << lpFrame
                                      << " valid=1 bytes=" << rbCapture.bytes.size()
                                      << " semHash=0x" << std::hex << rbCapture.semHash
                                      << " fullCrc=0x" << rbCapture.fullCrc << std::dec << std::endl;
                        }
                        else
                        {
                            std::cerr << "[semantic:rollback] capture frame=" << lpFrame
                                      << " valid=0 (slotptr/p64 invalid - pre-spawn?)" << std::endl;
                        }
                    }

                    // === Semantic rollback harness: reference + rollback + re-sim at T+k ===
                    // (state at the start of frame T+k, after k steps from T). Restore
                    // full@T + semantic writeback, re-run T..T+k-1 with identical inputs,
                    // compare re-sim vs reference (bone page byte-identical + full crc +
                    // semantic hash + leak-conjunction fire rate). Fifth-batch pre-fixed.
                    if (rbTest && rbCaptured && !rbDone && lpFrame == rbT + rbK)
                    {
                        // (1) reference dump at T+k
                        const uint64_t refSem = semantic_state::semanticHash(lpRdram);
                        const uint64_t refCrc = semantic_state::fullRdramHash(lpRdram);
                        const uint8_t *const refBone = semantic_state::bonePage(lpRdram);
                        std::vector<uint8_t> refBoneBytes(refBone, refBone + semantic_state::kBonePageLen);

                        // (2) rollback: restore full GameState at T, refresh rdram pointer
                        runtime.loadState(rbState);
                        lpRdram = runtime.memory().getRDRAM();

                        // (3) semantic writeback (dependency order) + restore-fidelity check
                        //     (restoreFullSlot writes rdram -> needs the non-const pointer;
                        //      lpRdram is the read-only const alias used elsewhere in the loop)
                        const bool rbRestoreOk = semantic_state::restoreFullSlot(runtime.memory().getRDRAM(), rbCapture);
                        const uint64_t rbSemAfter = semantic_state::semanticHash(lpRdram);
                        const bool fidelityOk = (rbSemAfter == rbCapture.semHash);

                        // (4) re-run T..T+k-1 with identical inputs; track the leak
                        //     conjunction per re-sim frame (semantic hash unchanged while
                        //     the bone page changed = uncaptured bone driver).
                        const bool useP2r = !lpP2.empty() || lpHidP2;
                        uint64_t prevSem = rbSemAfter;
                        uint64_t prevBone = semantic_state::bonePageHash(lpRdram);
                        uint64_t conjFires = 0;
                        bool rbResimOk = true;
                        for (uint64_t rf = rbT; rf < rbT + rbK; ++rf)
                        {
                            const uint16_t p1m = lpP1Buttons(rf);
                            const uint16_t p2m = useP2r ? lpP2Buttons(rf) : 0xFFFFu;
                            if (!runtime.step(PS2Runtime::FrameInput{rf, p1m, p2m, useP2r}))
                            {
                                rbResimOk = false;
                                break;
                            }
                            const uint64_t curSem = semantic_state::semanticHash(lpRdram);
                            const uint64_t curBone = semantic_state::bonePageHash(lpRdram);
                            if (curSem == prevSem && curBone != prevBone) { ++conjFires; }
                            prevSem = curSem;
                            prevBone = curBone;
                        }
                        lpRdram = runtime.memory().getRDRAM(); // refresh post-re-sim

                        // (5) re-sim dump at T+k + verdict (fifth-batch pre-fixed criteria)
                        const uint64_t resimSem = semantic_state::semanticHash(lpRdram);
                        const uint64_t resimCrc = semantic_state::fullRdramHash(lpRdram);
                        const uint8_t *const resimBone = semantic_state::bonePage(lpRdram);
                        const bool boneMatch =
                            std::memcmp(refBoneBytes.data(), resimBone, semantic_state::kBonePageLen) == 0;
                        const bool crcMatch = (refCrc == resimCrc);
                        const bool semMatch = (refSem == resimSem);
                        const double conjRate = rbK > 0
                            ? (100.0 * static_cast<double>(conjFires) / static_cast<double>(rbK))
                            : 0.0;
                        const bool conjOk = (conjRate <= 1.0);
                        const bool verdict =
                            rbRestoreOk && fidelityOk && rbResimOk && boneMatch && crcMatch && semMatch && conjOk;
                        std::cerr << "[semantic:rollback] T=" << rbT << " K=" << rbK
                                  << " restoreOk=" << (rbRestoreOk ? 1 : 0)
                                  << " fidelityOk=" << (fidelityOk ? 1 : 0)
                                  << " resimOk=" << (rbResimOk ? 1 : 0)
                                  << " boneMatch=" << (boneMatch ? 1 : 0)
                                  << " crcMatch=" << (crcMatch ? 1 : 0)
                                  << " semMatch=" << (semMatch ? 1 : 0)
                                  << " conjFires=" << conjFires
                                  << " conjRate=" << conjRate
                                  << " verdict=" << (verdict ? "PASS" : "FAIL")
                                  << " refSem=0x" << std::hex << refSem << " resimSem=0x" << resimSem
                                  << " refCrc=0x" << refCrc << " resimCrc=0x" << resimCrc
                                  << std::dec << std::endl;
                        rbDone = true;
                    }

                    // Input injection (both ports)
                    const uint16_t p1Mask = lpP1Buttons(lpFrame);
                    const bool useP2 = !lpP2.empty() || lpHidP2;
                    const uint16_t p2Mask = useP2 ? lpP2Buttons(lpFrame) : 0xFFFFu;

                    // Guest step (shared - identical to online LOCAL phase)
                    if (!runtime.step(PS2Runtime::FrameInput{lpFrame, p1Mask, p2Mask, useP2}))
                    {
                        std::cerr << "[local] step failed frame=" << lpFrame << std::endl;
                        break;
                    }

                    // === E1-E4 semantic-evidence sampling (runbook
                    // docs/ai/reference/semantic-evidence-probe-runbook.md §1.3/§1.4) ===
                    // Probe-only; env-gated PS2X_SEMANTIC_EVIDENCE (default OFF, inert
                    // when unset/0 -- one cached bool, no guest reads/logs). Read-only
                    // observation of guest rdram via lpRdram (no state writes), so the
                    // determinism gate (state hash ON==OFF, runbook §1.5) holds. Remove
                    // before any judgment (Release LTCG) build, same policy as the
                    // SAVE_PROFILE / STEP_DEEP probes. Log line formats are the exact
                    // contract for tools/analysis/e1_e4_log_analyze.py (§1.4).
                    {
                        static const bool evOn = []()
                        {
                            const char *e = std::getenv("PS2X_SEMANTIC_EVIDENCE");
                            return e != nullptr && e[0] != '\0' && e[0] != '0';
                        }();
                        if (evOn)
                        {
                            auto evU32 = [&](uint32_t addr) -> uint32_t
                            {
                                if ((uint64_t)addr + 4u > PS2_RAM_SIZE) return 0u;
                                uint32_t v = 0;
                                std::memcpy(&v, lpRdram + addr, 4);
                                return v;
                            };
                            auto evU16 = [&](uint32_t addr) -> uint32_t
                            {
                                if ((uint64_t)addr + 2u > PS2_RAM_SIZE) return 0u;
                                uint16_t v = 0;
                                std::memcpy(&v, lpRdram + addr, 2);
                                return v;
                            };
                            auto evHashU32 = [](uint32_t h, uint32_t v) -> uint32_t
                            {
                                const uint8_t *b = reinterpret_cast<const uint8_t *>(&v);
                                for (int j = 0; j < 4; ++j) { h ^= b[j]; h *= 16777619u; }
                                return h;
                            };
                            auto evHashBytes = [&](uint32_t addr, uint32_t n) -> uint32_t
                            {
                                if ((uint64_t)addr + n > PS2_RAM_SIZE) return 0u;
                                uint32_t h = 2166136261u;
                                for (uint32_t i = 0; i < n; ++i) { h ^= lpRdram[addr + i]; h *= 16777619u; }
                                return h;
                            };

                            // Entity records (verified addresses; mapping §14y identical
                            // across same-config runs): P1 0x01E51440 / P2 0x01E5152C.
                            const uint32_t recP1 = 0x01E51440u;
                            const uint32_t recP2 = 0x01E5152Cu;
                            // Type table base pointer (BSS var -> heap table; E2 samples).
                            const uint32_t tb = evU32(0x30BA48u);
                            // type_entry(idx) = tb + idx*0x40 (mapping §14y 14w-correction).
                            const uint32_t teP1 = tb;         // idx 0 (P1)
                            const uint32_t teP2 = tb + 0x40u; // idx 1 (P2)

                            // E1: rec+0x64 (p64) vs *(type_entry+0x10) (t10), per-frame.
                            // Analyzer live-filter (p64!=0 && t10!=0) skips pre-spawn.
                            const uint32_t p64P1 = evU32(recP1 + 0x64u);
                            const uint32_t p64P2 = evU32(recP2 + 0x64u);
                            const uint32_t t10P1 = evU32(teP1 + 0x10u);
                            const uint32_t t10P2 = evU32(teP2 + 0x10u);
                            evBatch << "[ev1] f=" << lpFrame
                                      << " p64_P1=0x" << std::hex << p64P1
                                      << " p64_P2=0x" << p64P2
                                      << " t10_P1=0x" << t10P1
                                      << " t10_P2=0x" << t10P2
                                      << std::dec << std::endl;

                            // E2: type table base [0x30BA48], per-frame (change detect +
                            // [state-load] correlation; writer "who" = KI-42 follow-up).
                            evBatch << "[ev2] f=" << lpFrame
                                      << " tb=0x" << std::hex << tb
                                      << std::dec << std::endl;

                            // E3: slot timer A/B + rec act/tick, per-frame, battle-only
                            // (battle gate avoids pre-spawn tick==0 false stalls; §1.5 E3).
                            // slot table [0x2FC508]/[0x2FC50C] (P1=slot0 / P2=slot1,
                            // mapping:785); timer A=+0xF2 / B=+0x10C (clamp 0, non-neg).
                            if (lpInBattle)
                            {
                                const uint32_t slotP1 = evU32(0x2FC508u);
                                const uint32_t slotP2 = evU32(0x2FC50Cu);
                                const uint32_t s0A = evU16(slotP1 + 0xF2u);
                                const uint32_t s0B = evU16(slotP1 + 0x10Cu);
                                const uint32_t s1A = evU16(slotP2 + 0xF2u);
                                const uint32_t s1B = evU16(slotP2 + 0x10Cu);
                                const uint32_t p1act = evU16(recP1 + 0x12u);
                                const uint32_t p1tick = evU32(recP1 + 0x5Cu);
                                const uint32_t p2act = evU16(recP2 + 0x12u);
                                const uint32_t p2tick = evU32(recP2 + 0x5Cu);
                                evBatch << "[ev3] f=" << lpFrame
                                          << " s0A=" << s0A << " s0B=" << s0B
                                          << " s1A=" << s1A << " s1B=" << s1B
                                          << " p1act=" << p1act << " p1tick=" << p1tick
                                          << " p2act=" << p2act << " p2tick=" << p2tick
                                          << std::endl;
                            }

                            // E4: template signatures, per-frame, battle-only. tsig =
                            // type_entry[0/1] head(+0x00..0x0C) + sub ptr(+0x34) +
                            // type_sub action-table head(+0x40..0x48); EXCLUDES +0x10
                            // (t10 = E1's domain) per §1.4 "key/sub/sub_act head".
                            // ssig = 64B at rec+0x68 target head (state table head;
                            // action-derived mapping:827 -> analyzer groups (player,act)).
                            // Gate: lpInBattle + tb/p68 valid (skip pre-spawn act=0 /
                            // invalid-p68 contamination).
                            const uint32_t p68P1 = evU32(recP1 + 0x68u);
                            const uint32_t p68P2 = evU32(recP2 + 0x68u);
                            const bool p68ok = (p68P1 != 0u && (uint64_t)p68P1 + 64u <= PS2_RAM_SIZE)
                                            && (p68P2 != 0u && (uint64_t)p68P2 + 64u <= PS2_RAM_SIZE);
                            if (lpInBattle && tb != 0u && p68ok)
                            {
                                const uint32_t subP1 = evU32(teP1 + 0x34u);
                                const uint32_t subP2 = evU32(teP2 + 0x34u);
                                uint32_t tsig = 2166136261u;
                                for (uint32_t k = 0; k < 4u; ++k)
                                {
                                    tsig = evHashU32(tsig, evU32(teP1 + k * 4u));
                                    tsig = evHashU32(tsig, evU32(teP2 + k * 4u));
                                }
                                tsig = evHashU32(tsig, subP1);
                                tsig = evHashU32(tsig, subP2);
                                if (subP1 != 0u && (uint64_t)subP1 + 0x4Cu <= PS2_RAM_SIZE)
                                {
                                    for (uint32_t k = 0; k < 3u; ++k)
                                        tsig = evHashU32(tsig, evU32(subP1 + 0x40u + k * 4u));
                                }
                                if (subP2 != 0u && (uint64_t)subP2 + 0x4Cu <= PS2_RAM_SIZE)
                                {
                                    for (uint32_t k = 0; k < 3u; ++k)
                                        tsig = evHashU32(tsig, evU32(subP2 + 0x40u + k * 4u));
                                }
                                const uint32_t p1act = evU16(recP1 + 0x12u);
                                const uint32_t p2act = evU16(recP2 + 0x12u);
                                const uint32_t ssigP1 = evHashBytes(p68P1, 64u);
                                const uint32_t ssigP2 = evHashBytes(p68P2, 64u);
                                evBatch << "[ev4] f=" << lpFrame
                                          << " p1act=" << p1act << " p2act=" << p2act
                                          << " tsig=0x" << std::hex << tsig
                                          << " ssig_P1=0x" << ssigP1
                                          << " ssig_P2=0x" << ssigP2
                                          << std::dec << std::endl;

                                // PS2X_SEMANTIC_ACT_PROBE=1 (presence; default OFF):
                                // dump the action-table function pointer for the
                                // current p1act/p2act (type_sub+0x40+act*4) so
                                // unknown action ids (149/150/76/77) can be
                                // identified via register_functions.cpp symbols.
                                // Read-only; guest state untouched.
                                static const bool actProbeEnabled =
                                    std::getenv("PS2X_SEMANTIC_ACT_PROBE") != nullptr;
                                if (actProbeEnabled)
                                {
                                    auto dumpAct = [&](const char *tag, uint32_t sub,
                                                       uint32_t act) {
                                        if (sub != 0u &&
                                            (uint64_t)sub + 0x40u +
                                                    static_cast<uint64_t>(act) * 4u +
                                                    4u <=
                                                PS2_RAM_SIZE)
                                        {
                                            evBatch << "[ev-act] f=" << lpFrame << " " << tag
                                                    << " act=" << act
                                                    << " sub=0x" << std::hex
                                                    << sub << " fn=0x"
                                                    << evU32(sub + 0x40u +
                                                             act * 4u)
                                                    << std::dec << std::endl;
                                        }
                                    };
                                    dumpAct("P1", subP1, p1act);
                                    dumpAct("P2", subP2, p2act);
                                }
                            }

                            // Periodic batch flush: one stderr write per 60
                            // frames instead of per-line (ON-run bottleneck:
                            // ~14 WriteFile/frame). Read-only; gate holds.
                            if ((lpFrame % 60) == 0)
                            {
                                std::cerr << evBatch.str();
                                evBatch.str(std::string());
                            }
                        }
                    }

                    // Debug window state update (lightweight atomic, no I/O)
                    if (lpDbg)
                    {
                        lpDbg->frame.store((long long)lpFrame, std::memory_order_relaxed);
                        lpDbg->autoInput.store((!lpP1.empty() || lpHidP1) ? 1 : 0, std::memory_order_relaxed);
                        lpDbg->trace.store(lpTraceMode, std::memory_order_relaxed);
                    }

                    ++lpFrame;
                }

                // Flush any remaining batched evidence before the loop-end
                // marker (the _Exit path skips destructors; an empty batch is
                // a no-op write, so this is safe when evidence is OFF).
                std::cerr << evBatch.str();
                evBatch.str(std::string());

                // === Cleanup ===
                std::cerr << "[local] loop end frames=" << lpFrame << " inBattle=" << lpInBattle << std::endl;
#ifdef _WIN32
                debugWindowStop();
#endif
                // Aggregate y-watch output: every runner exit path uses std::_Exit,
                // which skips static destructors, so ~TraceGprAgg never runs there.
                // Emit explicitly (env-gated; absent = no extra output line).
                if (std::getenv("PS2X_TRACE_GPR_AGG") != nullptr)
                {
                    g_ps2TraceGprAgg.print();
                    std::cerr.flush();
                }
                std::cout.flush();
                std::cerr.flush();
                std::_Exit(0);
            }
        }

        // GGPO rollback mode (Phase 09, design §4.2/§7.2/§12.7/§13.1). Env-gated;
        // absent => normal realtime run(). PS2X_GGPO_MODE=synctest|session drives a
        // headless fixed-step loop via Ps2GgpoSession: each frame pumpNetwork
        // (ggpo_idle - packet transfer + rollback, §12.7) then advanceOneFrame
        // (add_local_input -> synchronize_input -> step -> ggpo_advance_frame, §4.2).
        // Simulation is headless (step-driven, no wall-clock/presentation, §13.1);
        // GS/audio presentation is a separate layer (later stage). Requires
        // PS2X_SCHED_DETERMINISTIC=1 (step precondition, §14.2). Local input is a
        // deterministic test value for verification here; pad/ControllerMap (§12.6)
        // input is wired in with the online stage. Frame delay defaults to 2 (§12.4,
        // launcher variable §13.6 via PS2X_GGPO_FRAME_DELAY).
#ifdef PS2X_GGPO_AVAILABLE
        if (const char *ggpoModeEnv = std::getenv("PS2X_GGPO_MODE"))
        {
            const std::string ggpoMode = ggpoModeEnv;
            if (!ggpoMode.empty())
            {
                // GGPO modes drive step()/advanceOneFrame() directly and never
                // enter PS2Runtime::run(), so the raster backend (GPU pcsx2gs by
                // default, CPU only explicit, fatal on GPU init failure) must be
                // initialized here too; otherwise GGPO runs silently used the CPU
                // backend (2026-12-11 online verification gap: seat logs had no
                // [pcsx2-gs]/[gs-backend] lines and CPU-class step times).
                runtime.initializeRasterBackend();
                int frameDelay = 2; // §12.4 default (initial = 2, fracture-priority)
                if (const char *fdEnv = std::getenv("PS2X_GGPO_FRAME_DELAY"))
                {
                    frameDelay = std::atoi(fdEnv);
                }
                // §5.2 peer-wait retry sleep: default 45ms (legacy). Env override for A/B stall mitigation.
                int peerWaitSleepMs = 45;
                if (const char *pwsEnv = std::getenv("PS2X_PEER_WAIT_SLEEP_MS"))
                {
                    int v = std::atoi(pwsEnv);
                    if (v >= 0) peerWaitSleepMs = v;
                }
                uint64_t targetFrames = 300u;
                if (const char *tfEnv = std::getenv("PS2X_GGPO_TARGET_FRAMES"))
                {
                    targetFrames = std::strtoull(tfEnv, nullptr, 10);
                }
                // Online stage 3.1.3 step 1 (task 2026-12-09-ggpo-online-stage):
                // manual peer exchange via PS2X_GGPO_PEER=IP:Port + PS2X_GGPO_SEAT=1|2.
                // MQTT auto-exchange deferred (same-LAN external-IP collision blocks
                // PingTester-style self-filtering; C++ MQTT dependency heavy) and STUN
                // deferred (the GGPO UDP socket is library-internal: shared-socket STUN
                // as in PingTester is impossible, a separate socket mismatches the NAT
                // mapping). LAN / loopback verification needs neither.
                std::string peerIp;
                unsigned short peerPort = 0;
                if (const char *peerEnv = std::getenv("PS2X_GGPO_PEER"))
                {
                    const std::string peerSpec(peerEnv);
                    const size_t colon = peerSpec.rfind(':');
                    if (colon != std::string::npos)
                    {
                        peerIp = peerSpec.substr(0, colon);
                        peerPort = static_cast<unsigned short>(std::atoi(peerSpec.c_str() + colon + 1));
                    }
                    else if (!peerSpec.empty())
                    {
                        peerIp = peerSpec;
                        peerPort = 25500;
                    }
                }
                int localSeat = 1;
                if (const char *seatEnv = std::getenv("PS2X_GGPO_SEAT"))
                {
                    localSeat = std::atoi(seatEnv);
                }
                // Battle integration (§3.1, ggpo-battle-integration-design): single
                // step-driven online loop. LOCAL phase (boot/attract/charselect/
                // result) = plain step, no rollback; BATTLE phase (scene enum=2
                // trusted) = GGPO session (shutdown at exit). Session start point
                // is env-selectable (user design 2026-12-13): default = battle
                // entry (current behavior); PS2X_ONLINE_SESSION_AT=ready defers
                // session start to the blackout-release point (battle loading
                // machine done state 0x13/0xd @0x39249C), so the loading window
                // runs unsynced (each seat loads independently) and GGPO starts
                // when the fight becomes visible. Scene read each frame via an
                // independent hook (§4.1). Env-gated: only PS2X_GGPO_MODE=online;
                // default path (run()) untouched (§8).
                if (ggpoMode == "online")
                {
                    unsigned short port = 25500;
                    if (const char *pe = std::getenv("PS2X_GGPO_PORT"))
                    {
                        port = static_cast<unsigned short>(std::atoi(pe));
                    }
                    unsigned short peerPort = 25501;
                    std::string peerIpOnline;
                    if (const char *pee = std::getenv("PS2X_GGPO_PEER"))
                    {
                        const std::string s(pee);
                        const size_t c = s.rfind(':');
                        if (c != std::string::npos)
                        {
                            peerIpOnline = s.substr(0, c);
                            peerPort = static_cast<unsigned short>(std::atoi(s.c_str() + c + 1));
                        }
                        else
                        {
                            peerIpOnline = s;
                        }
                    }
                    int connectTimeoutMs = 30000;
                    if (const char *ct = std::getenv("PS2X_GGPO_CONNECT_TIMEOUT_MS"))
                    {
                        connectTimeoutMs = std::atoi(ct);
                    }
                    uint64_t onlineFrames = 20000;
                    if (const char *tf = std::getenv("PS2X_GGPO_ONLINE_TARGET_FRAMES"))
                    {
                        onlineFrames = std::strtoull(tf, nullptr, 10);
                    }
                    // LOCAL menu-nav START presses (both sides identical, §4.3(a));
                    // PS2X_ONLINE_NAV="startFrames:durationFrames|...". Real HID input
                    // wiring is a later stage (presentation / §5.1).
                    std::vector<std::pair<uint64_t, uint64_t>> nav;
                    if (const char *ne = std::getenv("PS2X_ONLINE_NAV"))
                    {
                        std::string s(ne);
                        size_t pos = 0;
                        while (pos < s.size())
                        {
                            size_t bar = s.find('|', pos);
                            if (bar == std::string::npos) bar = s.size();
                            std::string item = s.substr(pos, bar - pos);
                            const size_t colon = item.find(':');
                            if (colon != std::string::npos)
                            {
                                nav.emplace_back(std::strtoull(item.substr(0, colon).c_str(), nullptr, 10),
                                                 std::strtoull(item.substr(colon + 1).c_str(), nullptr, 10));
                            }
                            pos = bar + 1;
                        }
                    }
                    const uint16_t kStartPressed = 0xFFF7u; // PAD_START (0x0008) cleared
                    // Item 1 scripted input (2026-12-14): per-seat frame-locked
                    // button script for input-reflection verification. Source:
                    // PS2X_ONLINE_INPUT (inline) or PS2X_ONLINE_INPUT_FILE (path;
                    // takes precedence; missing file = hard exit). Entry format:
                    //   start:end@NAME[+NAME]|...
                    // (end exclusive; frame = online-loop frameNo; a simultaneous
                    // press is ONE entry sharing the start frame). Names = the
                    // scenarioButtonMask set (UP/DOWN/LEFT/RIGHT/START/SELECT/
                    // L1/R1/L2/R2/SQUARE/CROSS/CIRCLE/TRIANGLE/L3/R3). Confirmed
                    // game-side mapping (user instruction 2026-12-14): SQUARE=
                    // weak punch A, CROSS=weak kick B, TRIANGLE=strong punch C,
                    // CIRCLE=strong kick D, R1=boost E, d-pad=move/crouch/jump/
                    // guard direction, START=charselect confirm/advance.
                    struct ScriptEvent
                    {
                        uint64_t start = 0;
                        uint64_t end = 0;
                        uint16_t mask = 0xFFFFu; // active-low: pressed bits cleared
                        std::string names;
                    };
                    auto scriptButtonMask = [](const std::string &name) -> uint16_t
                    {
                        if (name == "UP") return 0x0010u;
                        if (name == "RIGHT") return 0x0020u;
                        if (name == "DOWN") return 0x0040u;
                        if (name == "LEFT") return 0x0080u;
                        if (name == "START") return 0x0008u;
                        if (name == "SELECT") return 0x0001u;
                        if (name == "L3") return 0x0002u;
                        if (name == "R3") return 0x0004u;
                        if (name == "SQUARE") return 0x8000u;
                        if (name == "CROSS") return 0x4000u;
                        if (name == "CIRCLE") return 0x2000u;
                        if (name == "TRIANGLE") return 0x1000u;
                        if (name == "R1") return 0x0800u;
                        if (name == "L1") return 0x0400u;
                        if (name == "R2") return 0x0200u;
                        if (name == "L2") return 0x0100u;
                        return 0u;
                    };
                    // Shared entry parser (item 2 P2 script, 2026-12-14): newline
                    // normalization + `start:end@NAMES` entries, sorted by start.
                    auto parseScriptEntries = [&scriptButtonMask](const std::string &rawText)
                        -> std::pair<std::vector<ScriptEvent>, int>
                    {
                        std::vector<ScriptEvent> out;
                        int invalid = 0;
                        std::string scriptText = rawText;
                        for (char &ch : scriptText)
                        {
                            if (ch == '\n' || ch == '\r')
                            {
                                ch = '|'; // one entry per line in files
                            }
                        }
                        size_t pos = 0;
                        while (pos < scriptText.size())
                        {
                            size_t bar = scriptText.find('|', pos);
                            if (bar == std::string::npos) bar = scriptText.size();
                            std::string item = scriptText.substr(pos, bar - pos);
                            pos = bar + 1;
                            const size_t b0 = item.find_first_not_of(" \t");
                            if (b0 == std::string::npos) continue; // empty entry
                            const size_t b1 = item.find_last_not_of(" \t");
                            item = item.substr(b0, b1 - b0 + 1);
                            const size_t colon = item.find(':');
                            const size_t at = item.find('@');
                            if (colon == std::string::npos || at == std::string::npos || at < colon)
                            {
                                ++invalid;
                                continue;
                            }
                            const uint64_t st = std::strtoull(item.substr(0, colon).c_str(), nullptr, 10);
                            const uint64_t en = std::strtoull(item.substr(colon + 1, at - colon - 1).c_str(), nullptr, 10);
                            if (en <= st)
                            {
                                ++invalid;
                                continue;
                            }
                            ScriptEvent ev;
                            ev.start = st;
                            ev.end = en;
                            bool ok = true;
                            const std::string namesRaw = item.substr(at + 1);
                            size_t npos = 0;
                            while (npos < namesRaw.size())
                            {
                                size_t plus = namesRaw.find('+', npos);
                                if (plus == std::string::npos) plus = namesRaw.size();
                                const std::string nm = namesRaw.substr(npos, plus - npos);
                                const uint16_t bm = scriptButtonMask(nm);
                                if (bm == 0u)
                                {
                                    ok = false;
                                    break;
                                }
                                ev.mask = static_cast<uint16_t>(ev.mask & ~static_cast<uint32_t>(bm));
                                if (!ev.names.empty()) ev.names += "+";
                                ev.names += nm;
                                npos = plus + 1;
                            }
                            if (!ok || ev.mask == 0xFFFFu)
                            {
                                ++invalid;
                                continue;
                            }
                            out.push_back(ev);
                        }
                        std::sort(out.begin(), out.end(),
                                  [](const ScriptEvent &a, const ScriptEvent &b) { return a.start < b.start; });
                        return {out, invalid};
                    };
                    std::vector<ScriptEvent> scriptEvents;
                    int scriptInvalid = 0;
                    std::string scriptSource = "none";
                    {
                        std::string scriptText;
                        const char *scriptFile = std::getenv("PS2X_ONLINE_INPUT_FILE");
                        const char *scriptInline = std::getenv("PS2X_ONLINE_INPUT");
                        if (scriptFile != nullptr && scriptFile[0] != '\0')
                        {
                            std::ifstream in(scriptFile);
                            if (!in)
                            {
                                std::cerr << "[input:script] status=file-missing path=" << scriptFile << std::endl;
                                std::_Exit(1);
                            }
                            std::ostringstream ss;
                            ss << in.rdbuf();
                            scriptText = ss.str();
                            scriptSource = "file";
                        }
                        else if (scriptInline != nullptr && scriptInline[0] != '\0')
                        {
                            scriptText = scriptInline;
                            scriptSource = "env";
                        }
                        {
                            auto pr = parseScriptEntries(scriptText);
                            scriptEvents = std::move(pr.first);
                            scriptInvalid = pr.second;
                        }
                        // PS2X_ONLINE_INPUT_DELAY_FRAMES (default 0/unset):
                        // shift every local script entry by N frames so the
                        // local input arrives N frames late; the peer seat
                        // predicts the previous input and rolls back by up
                        // to N frames, giving deterministic depth-N-class
                        // rollbacks for bracket evidence. Nav (menu
                        // progression) is not delayed.
                        {
                            const char *delayEnv = std::getenv("PS2X_ONLINE_INPUT_DELAY_FRAMES");
                            const uint64_t delay = delayEnv ? static_cast<uint64_t>(std::strtoull(delayEnv, nullptr, 10)) : 0u;
                            if (delay > 0u && !scriptEvents.empty())
                            {
                                for (auto &ev : scriptEvents)
                                {
                                    ev.start += delay;
                                    ev.end += delay;
                                }
                                std::cerr << "[input:script] status=delay seat=" << localSeat
                                          << " frames=" << delay << " entries=" << scriptEvents.size() << std::endl;
                            }
                        }
                        if (scriptSource != "none")
                        {
                            std::cerr << "[input:script] status=parse seat=" << localSeat
                                      << " source=" << scriptSource << " entries=" << scriptEvents.size()
                                      << " invalid=" << scriptInvalid << std::endl;
                        }
                    }
                    // P2 (pad port 1) pre-session script (item 2 feasibility test,
                    // 2026-12-14): inline-only env, same entry format as
                    // PS2X_ONLINE_INPUT. Applied on the LOCAL (pre-session) step so
                    // charselect-phase dual-port input is observable without a
                    // GGPO session (session-phase P2 stays peer-driven via GGPO).
                    std::vector<ScriptEvent> scriptEventsP2;
                    {
                        const char *p2Inline = std::getenv("PS2X_ONLINE_INPUT_P2");
                        if (p2Inline != nullptr && p2Inline[0] != '\0')
                        {
                            auto pr = parseScriptEntries(p2Inline);
                            scriptEventsP2 = std::move(pr.first);
                            std::cerr << "[input:script] status=parse seat=P2 source=env entries="
                                      << scriptEventsP2.size() << " invalid=" << pr.second << std::endl;
                        }
                    }
                    const bool inputLogEnabled = []() -> bool
                    {
                        const char *v = std::getenv("PS2X_ONLINE_INPUT_LOG");
                        return v != nullptr && std::strcmp(v, "1") == 0;
                    }();
                    // Real-controller local input (2026-12-14, user instruction):
                    // PS2X_ONLINE_LOCAL_INPUT=hid enables the live HID branch inside
                    // onlineLocalButtons; any other value (or unset) keeps the
                    // synthetic side (script > nav > released), so a seat that must
                    // not open a pad (seat2 in a single-controller run) stays
                    // explicit. Seat-based port mapping: seat1 -> port 0 (P1),
                    // seat2 -> port 1 (P2), matching the session queue s-1 model.
                    const bool localHidEnabled = []() -> bool
                    {
                        const char *v = std::getenv("PS2X_ONLINE_LOCAL_INPUT");
                        return v != nullptr && std::strcmp(v, "hid") == 0;
                    }();
                    const int localHidPort = (localSeat >= 2) ? 1 : 0;
                    std::cerr << "[online] local-input=" << (localHidEnabled ? "hid" : "script")
                              << " seat=" << localSeat << " port=" << localHidPort << std::endl;
                    uint64_t scriptEdgeLogFrame = UINT64_MAX; // dedup guard (barrier retries reuse frameNo)
                    uint64_t scriptEdgeLogFrameP2 = UINT64_MAX;
                    auto onlineP2Buttons = [&](uint64_t frame) -> uint16_t
                    {
                        for (const auto &ev : scriptEventsP2)
                        {
                            if (frame >= ev.start && frame < ev.end)
                            {
                                if (inputLogEnabled && frame == ev.start && frame != scriptEdgeLogFrameP2)
                                {
                                    scriptEdgeLogFrameP2 = frame;
                                    std::cerr << "[input:script] seat=P2 frame=" << frame
                                              << " press names=" << ev.names << " mask=0x" << std::hex
                                              << ev.mask << std::dec << " start=" << ev.start
                                              << " end=" << ev.end << std::endl;
                                }
                                return ev.mask;
                            }
                        }
                        return 0xFFFFu;
                    };
                    auto onlineLocalButtons = [&](uint64_t frame) -> uint16_t
                    {
                        for (const auto &ev : scriptEvents)
                        {
                            if (frame >= ev.start && frame < ev.end)
                            {
                                // Press edge: log once at the window's first frame
                                // (frame == ev.start), not every frame inside it.
                                if (inputLogEnabled && frame == ev.start && frame != scriptEdgeLogFrame)
                                {
                                    scriptEdgeLogFrame = frame;
                                    std::cerr << "[input:script] seat=" << localSeat
                                              << " frame=" << frame << " press names=" << ev.names
                                              << " mask=0x" << std::hex << ev.mask << std::dec
                                              << " start=" << ev.start << " end=" << ev.end
                                              << std::endl;
                                }
                                return ev.mask;
                            }
                        }
                        if (inputLogEnabled && frame != scriptEdgeLogFrame)
                        {
                            for (const auto &ev : scriptEvents)
                            {
                                if (frame == ev.end)
                                {
                                    scriptEdgeLogFrame = frame;
                                    std::cerr << "[input:script] seat=" << localSeat
                                              << " frame=" << frame << " release names=" << ev.names
                                              << " mask=0x" << std::hex << 0xFFFFu << std::dec << std::endl;
                                    break;
                                }
                            }
                        }
                        for (const auto &nv : nav)
                        {
                            if (frame >= nv.first && frame < nv.first + nv.second)
                            {
                                return kStartPressed;
                            }
                        }
                        // Real-controller branch (2026-12-14, user instruction):
                        // PS2X_ONLINE_LOCAL_INPUT=hid reads the live HID pad mask
                        // for this seat's port (seat1 -> port 0/P1, seat2 ->
                        // port 1/P2; seat-based mapping matches the session queue
                        // s-1 model). Priority: script > nav > HID > released.
                        // script/nav keep driving the LOCAL phase to battle entry
                        // on both seats (minimal-config run: the human operates
                        // only after session start); once the nav windows have
                        // passed, the HID branch takes over for the human player.
                        // A read failure (device absent/disconnected) returns
                        // released - fail-safe, and synthetic input never shadows
                        // a live HID read. This function feeds both the LOCAL
                        // step and the session advanceOneFrame local input; the
                        // gate is per-seat env, so the synthetic seat never reads
                        // (and never opens) a pad device.
                        if (localHidEnabled)
                        {
                            uint16_t hidBtns = 0xFFFFu;
                            if (runtime.padBackend().readHidDirect(localHidPort, hidBtns))
                            {
                                return hidBtns;
                            }
                            return 0xFFFFu;
                        }
                        return 0xFFFFu;
                    };
                    runtime.prepareSimulationBoot(); // full boot init (IOP + EE kernel + scheduler reset)
                    // Pre-loop early state load (env-gated, default OFF): PS2X_STATE_LOAD_AT
                    // explicitly set to 0 + PS2X_STATE_LOAD_PATH set => load before the
                    // first step, before csSync/barrier/loop (task 2026-12-19 §6.4).
                    // loadAt != 0 keeps the existing in-loop hook unchanged; unset or
                    // loadAt != 0 behavior is bit-identical. loadedFromFile is hoisted
                    // here so a pre-loop attempt suppresses the in-loop hook.
                    bool loadedFromFile = false;
                    {
                        const char *earlyAt = std::getenv("PS2X_STATE_LOAD_AT");
                        const char *earlyPathC = std::getenv("PS2X_STATE_LOAD_PATH");
                        if (earlyAt != nullptr && earlyPathC != nullptr && earlyAt[0] == '0' &&
                            std::strtoull(earlyAt, nullptr, 10) == 0ull)
                        {
                            const std::string earlyPath(earlyPathC);
                            const bool earlyCdRestore = []() -> bool
                            {
                                const char *v = std::getenv("PS2X_CD_REGISTRY_RESTORE");
                                return v != nullptr && v[0] == '1';
                            }();
                            GameState earlyState{};
                            const auto earlyT0 = std::chrono::steady_clock::now();
                            const bool earlyReadOk = state_dump::readFromFile(earlyState, earlyPath);
                            const auto earlyT1 = std::chrono::steady_clock::now();
                            const long long earlyReadMs =
                                std::chrono::duration_cast<std::chrono::milliseconds>(earlyT1 - earlyT0).count();
                            if (earlyReadOk)
                            {
                                if (earlyCdRestore)
                                {
                                    restoreCdRegistrySidecar(earlyPath, 0);
                                }
                                runtime.loadState(earlyState);
                                const auto earlyT2 = std::chrono::steady_clock::now();
                                const long long earlyLoadMs =
                                    std::chrono::duration_cast<std::chrono::milliseconds>(earlyT2 - earlyT1).count();
                                const long long earlyElapsedMs =
                                    std::chrono::duration_cast<std::chrono::milliseconds>(earlyT2 - processStartT0).count();
                                loadedFromFile = true;
                                const uint64_t earlyRdramHash = [](
                                    const uint8_t *d, size_t n) -> uint64_t
                                {
                                    uint64_t h = 1469598103934665603ull;
                                    for (size_t i = 0; i < n; ++i)
                                    {
                                        h ^= d[i];
                                        h *= 1099511628211ull;
                                    }
                                    return h;
                                }(runtime.memory().getRDRAM(), PS2_RAM_SIZE);
                                std::cerr << "[state-load] pre-loop frame=0 ok=1"
                                          << " read_ms=" << earlyReadMs
                                          << " load_ms=" << earlyLoadMs
                                          << " elapsed_ms=" << earlyElapsedMs
                                          << " rdram=0x" << std::hex << earlyRdramHash << std::dec
                                          << " vblank=" << runtime.eeScheduler().currentVSyncTick()
                                          << " path=" << earlyPath << std::endl;
                            }
                            else
                            {
                                std::cerr << "[state-load] pre-loop frame=0 ok=0 (read/parse failed)"
                                          << " read_ms=" << earlyReadMs
                                          << " path=" << earlyPath << std::endl;
                            }
                        }
                    }
                    Ps2GgpoSession ggpo(runtime);
                    const uint8_t *rdram = runtime.memory().getRDRAM();
                    const uint64_t kSceneAddr = 0x30bfc1ull;
                    auto readScene = [&](uint8_t &outEnum) -> bool
                    {
                        if (rdram == nullptr)
                        {
                            return false;
                        }
                        const uint8_t e0 = rdram[kSceneAddr];
                        const uint8_t e1 = rdram[kSceneAddr + 0x10];
                        const uint8_t e2 = rdram[kSceneAddr + 0x20];
                        const uint8_t e3 = rdram[kSceneAddr + 0x30];
                        if (!(e0 == e1 && e1 == e2 && e2 == e3))
                        {
                            return false; // untrusted (scene-transition point)
                        }
                        outEnum = e0;
                        return true;
                    };
                    bool inBattle = false;
                    bool sessionStarted = false;
                    uint64_t frameNo = 0;
                    // Session-at-ready policy (user design 2026-12-13): ready =
                    // battle loading machine done state (0x13/0xd @0x39249C;
                    // I.13: FUN_002a2c80(0x13) call site 0x29F1C4 confirmed,
                    // 0xd = f280-variant done value, uncertain). Edge-triggered
                    // on done so a persistent done state re-fires per battle
                    // episode. Trace is change-based and capped at 128 lines
                    // (aggregate-only diagnostic, user directive 2026-12-13);
                    // active only in ready mode.
                    const bool sessionAtReady = []() -> bool
                    {
                        const char *v = std::getenv("PS2X_ONLINE_SESSION_AT");
                        return v != nullptr && std::strcmp(v, "ready") == 0;
                    }();
                    uint32_t readyLastState = 0xFFFFFFFFu;
                    bool readyWasDone = false;
                    int readyTraceCount = 0;
                    auto readState32 = [&](uint32_t addr) -> uint32_t
                    {
                        uint32_t val = 0;
                        if (rdram != nullptr && static_cast<size_t>(addr) + 4u <= 0x2000000u)
                        {
                            std::memcpy(&val, rdram + addr, sizeof(val));
                        }
                        return val;
                    };
                    if (sessionAtReady)
                    {
                        std::cerr << "[online] session-at=ready (loading window unsynced; "
                                  << "GGPO starts at blackout release)" << std::endl;
                    }
                    // Item 2 charselect event-order sync (design:
                    // docs/ai/reference/charselect-event-order-design.md):
                    // ordered TCP channel, separate from the GGPO UDP ports.
                    // seat 1 = server, seat 2 = client. Local (pre-session)
                    // input masks are sent on change edges; received masks are
                    // applied to port 1 (P2) in arrival order. Battle-entry
                    // session stays the GGPO path (channel is charselect-only).
                    charselect_sync::Channel csSync;
                    bool csSyncActive = false;
                    {
                        const char *csEnv = std::getenv("PS2X_ONLINE_CHARSELECT_SYNC");
                        if (csEnv != nullptr && std::strcmp(csEnv, "1") == 0)
                        {
                            uint16_t csPort = 25502;
                            if (const char *cpe = std::getenv("PS2X_ONLINE_CHARSELECT_PORT"))
                            {
                                csPort = static_cast<uint16_t>(std::atoi(cpe));
                            }
                            std::string csPeer = "127.0.0.1";
                            if (const char *ppe = std::getenv("PS2X_ONLINE_CHARSELECT_PEER"))
                            {
                                csPeer = ppe;
                            }
                            if (!csSync.start(localSeat, csPort, csPeer))
                            {
                                std::cerr << "[charselect-sync] setup failed seat=" << localSeat
                                          << " (stopping)" << std::endl;
                                std::_Exit(1);
                            }
                            csSyncActive = true;
                        }
                    }
                    // Start barrier (LAN addendum 73, 2026-12-15): hold until the
                    // peer channel is connected so no tagged input is sent
                    // pre-connect. Pre-connect tags are dropped (sendRaw no-op when
                    // m_conn == 0); a seat that loops while the peer is still
                    // connecting loses that window's tags, and the peer then waits
                    // csWaitTimeoutMs (5s) per lost-tag frame -- skew x 5s = hours
                    // (attempt 3: seat2 raced ~2000 frames ahead pre-connect, its
                    // tags never reached seat1, both seats crawled at 5s/frame and
                    // the run exceeded the 40min timeout). Both seats wait here for
                    // the connection, then boot and enter the frame loop together;
                    // the recvLoop buffers the peer's early tags during boot, so the
                    // lagging seat drains them and races back without a lost-tag
                    // crawl. Bounded; on timeout or channel death, proceed
                    // unconnected (fail-open, prior behavior) so a missing peer
                    // never hangs the run.
                    if (csSyncActive)
                    {
                        const auto csBarrierT0 = std::chrono::steady_clock::now();
                        const long long kCsBarrierTimeoutMs = 120000;
                        while (!csSync.connected() && !csSync.dead())
                        {
                            const long long csBarrierWaited =
                                std::chrono::duration_cast<std::chrono::milliseconds>(
                                    std::chrono::steady_clock::now() - csBarrierT0).count();
                            if (csBarrierWaited >= kCsBarrierTimeoutMs) break;
                            std::this_thread::sleep_for(std::chrono::milliseconds(10));
                        }
                        const long long csBarrierMs =
                            std::chrono::duration_cast<std::chrono::milliseconds>(
                                std::chrono::steady_clock::now() - csBarrierT0).count();
                        if (csSync.connected())
                        {
                            std::cerr << "[charselect-sync] start barrier: peer connected after "
                                      << csBarrierMs << "ms" << std::endl;
                        }
                        else if (csSync.dead())
                        {
                            std::cerr << "[charselect-sync] start barrier: channel dead after "
                                      << csBarrierMs << "ms (proceeding unconnected)" << std::endl;
                        }
                        else
                        {
                            std::cerr << "[charselect-sync] start barrier: timeout after "
                                      << csBarrierMs << "ms (proceeding unconnected)" << std::endl;
                        }
                    }
                    // Frame-tagged charselect input buffers (2026-12-15 redesign,
                    // design point 2): own+peer inputs are stored by applyFrame
                    // (= sampleFrame + csDelay) and applied at that guest frame on
                    // BOTH seats, replacing the arrival-order path (own immediate /
                    // peer on-arrival) that caused the charselect entry drift.
                    // P1 buffer = seat1 input, P2 buffer = seat2 input (seat-fixed
                    // mapping is inherent: each seat stores own into its own buffer).
                    // csDelay gives the peer's tagged event arrival slack; the
                    // bounded wait below covers a briefly-behind peer, and the
                    // common-snapshot LOAD at charselect start resets pre-connect skew.
                    std::map<uint64_t, uint16_t> csBufP1, csBufP2;
                    const uint64_t csDelay = []() -> uint64_t
                    {
                        const char *v = std::getenv("PS2X_ONLINE_CHARSELECT_DELAY");
                        return v != nullptr ? std::strtoull(v, nullptr, 10) : 4ull;
                    }();
                    const int csWaitTimeoutMs = 5000;
                    uint64_t csMissingLogged = 0; // cap missing-input warnings
                    // State round-trip restore-fidelity probe (addendum 55, 2026-12-14):
                    // PS2X_STATE_REWIND_AT=R saves the GameState at frame R;
                    // PS2X_STATE_REWIND_TO=W loadState()s it at frame W (the guest
                    // vsync tick rewinds to R); PS2X_STATE_REWIND_PROBE_K=K compares
                    // the rdram hash at game-time R+K (first pass) against the
                    // post-rewind R+K. Observation-only; unset = no behavior change.
                    auto fnv1a64 = [](const uint8_t *d, size_t n) -> uint64_t
                    {
                        uint64_t h = 1469598103934665603ull;
                        for (size_t i = 0; i < n; ++i)
                        {
                            h ^= d[i];
                            h *= 1099511628211ull;
                        }
                        return h;
                    };
                    const uint64_t rtAt = []() -> uint64_t
                    {
                        const char *v = std::getenv("PS2X_STATE_REWIND_AT");
                        return v != nullptr ? std::strtoull(v, nullptr, 10) : 0ull;
                    }();
                    const uint64_t rtTo = []() -> uint64_t
                    {
                        const char *v = std::getenv("PS2X_STATE_REWIND_TO");
                        return v != nullptr ? std::strtoull(v, nullptr, 10) : 0ull;
                    }();
                    const uint64_t rtK = []() -> uint64_t
                    {
                        const char *v = std::getenv("PS2X_STATE_REWIND_PROBE_K");
                        return v != nullptr ? std::strtoull(v, nullptr, 10) : 0ull;
                    }();
                    bool rtSaved = false;
                    bool rtLoaded = false;
                    GameState rtSavedState;
                    uint64_t rtHashFirst = 0;
                    uint64_t rtHashAfter = 0;
                    // Charselect snapshot transfer (addendum 55/57, user step 2):
                    // PS2X_STATE_DUMP_AT=R + PS2X_STATE_DUMP_PATH=P save the full
                    // GameState to P at frame R (seat1); PS2X_STATE_LOAD_AT=W +
                    // PS2X_STATE_LOAD_PATH=P read P and loadState() at frame W (seat2)
                    // so both seats continue from identical state/frame. Observation
                    // tooling; unset = no behavior change.
                    const uint64_t dumpAt = []() -> uint64_t
                    {
                        const char *v = std::getenv("PS2X_STATE_DUMP_AT");
                        return v != nullptr ? std::strtoull(v, nullptr, 10) : 0ull;
                    }();
                    const uint64_t loadAt = []() -> uint64_t
                    {
                        const char *v = std::getenv("PS2X_STATE_LOAD_AT");
                        return v != nullptr ? std::strtoull(v, nullptr, 10) : 0ull;
                    }();
                    // PS2X_STATE_LOAD_AT=mc: load in-loop at the first frame
                    // after the boot memory-card read completes (earliest
                    // post-MC-read point; mcFirstReadComplete flag).
                    const bool loadAtMc = []() -> bool
                    {
                        const char *v = std::getenv("PS2X_STATE_LOAD_AT");
                        return v != nullptr && std::strcmp(v, "mc") == 0;
                    }();
                    // CD registry sidecar gates (2026-12-19, default OFF = legacy path):
                    // DUMP writes <asset>.cdreg next to the state dump; RESTORE
                    // pre-registers it before loadState so early charselect loads resolve
                    // CD reads (registry is guest-driven, not part of GameState).
                    const bool cdRegDump = []()
                    {
                        const char *v = std::getenv("PS2X_CD_REGISTRY_DUMP");
                        return v != nullptr && v[0] == '1';
                    }();
                    const bool cdRegRestore = []()
                    {
                        const char *v = std::getenv("PS2X_CD_REGISTRY_RESTORE");
                        return v != nullptr && v[0] == '1';
                    }();
                    const char *const dumpPathC = std::getenv("PS2X_STATE_DUMP_PATH");
                    const char *const loadPathC = std::getenv("PS2X_STATE_LOAD_PATH");
                    const std::string dumpPath = dumpPathC != nullptr ? dumpPathC : std::string();
                    const std::string loadPath = loadPathC != nullptr ? loadPathC : std::string();
                    bool dumped = false;
                    // loadedFromFile is hoisted to the pre-loop early-load block above
                    // (set when PS2X_STATE_LOAD_AT=0 loads before the first step).
                    std::cerr << "[online] loop start target_frames=" << onlineFrames
                              << " frame_delay=" << frameDelay << " seat=" << localSeat << std::endl;
                    // Online frame-timing observer (PS2X_FRAME_TIMING=1): same
                    // [frame-timing] vblank=/elapsed_s= format and granularity as the
                    // single-mode observer in PS2Runtime::run() (20ms poll, log on
                    // vblank change). Env-gated: unset = no thread, default behavior
                    // unchanged. Read-only poll of the scheduler tick; never touches
                    // game state. The online step() driver path had no frame timing,
                    // so online-side inter-vblank pauses were unmeasurable (Step 2
                    // boot-stuck isolation, 2026-12-12).
                    std::atomic<bool> frameTimingStop{false};
                    std::thread frameTimingThread;
                    const bool frameTimingEnabled = []() -> bool
                    {
                        const char *v = std::getenv("PS2X_FRAME_TIMING");
                        return v != nullptr && v[0] != '\0' && v[0] != '0';
                    }();
                    if (frameTimingEnabled)
                    {
                        frameTimingThread = std::thread([&]()
                        {
                            const auto ftStart = std::chrono::steady_clock::now();
                            // Aggregated window writes (PS2X_FRAME_TIMING_THROTTLE_MS>0; user directive
                            // 2026-12-13): buffer window stats and write one enriched [frame-timing]
                            // line per throttle interval instead of per-vblank-change cerr writes
                            // (~5ms flush on S: each; per-vblank writes cost ~0.3s/s at 60fps).
                            // Legacy (unset/0) keeps per-change writes unchanged.
                            const uint64_t ftThrottleMs = []() -> uint64_t
                            {
                                const char *v = std::getenv("PS2X_FRAME_TIMING_THROTTLE_MS");
                                if (v == nullptr || *v == '\0') { return 0ull; }
                                const unsigned long parsed = std::strtoul(v, nullptr, 10);
                                return parsed > 0ul ? static_cast<uint64_t>(parsed) : 0ull;
                            }();
                            uint64_t ftLastVblank = 0;
                            bool ftFirst = true;
                            uint64_t ftWinFrames = 0;
                            auto ftLastWrite = ftStart;
                            // Wall watchdog (PS2X_WALL_WATCHDOG_MS>0; default OFF = unchanged
                            // behavior): when vblank stops advancing for the threshold, dump the
                            // guest loading-machine slots (I.13 range) so the battle-entry wall
                            // case/flag state is readable. Read-only, outside step(), one
                            // aggregated line per dump, capped at 8 per stall episode.
                            const uint64_t wdWatchdogMs = []() -> uint64_t
                            {
                                const char *v = std::getenv("PS2X_WALL_WATCHDOG_MS");
                                if (v == nullptr || *v == '\0') { return 0ull; }
                                const unsigned long parsed = std::strtoul(v, nullptr, 10);
                                return parsed > 0ul ? static_cast<uint64_t>(parsed) : 0ull;
                            }();
                            auto wdStallStart = ftStart;
                            auto wdLastDump = ftStart;
                            int wdDumpCount = 0;
                            uint64_t wdLastVblank = 0;
                            // Slot-change trace (PS2X_SLOT_TRACE=1; default OFF = unchanged):
                            // logs every change of the pump-gate slot 0x2FC7E4 (gp-0x788C,
                            // "req_8774") with a timestamped snapshot of the loading-machine
                            // slots, so the wall's pump-off transition and its context are
                            // observable. Read-only, observer thread (outside step), one
                            // aggregated line per change, capped at 20.
                            const bool s_slotTrace = []() -> bool
                            {
                                const char *v = std::getenv("PS2X_SLOT_TRACE");
                                return v != nullptr && v[0] == '1';
                            }();
                            uint32_t stLast8774 = 0xFFFFFFFFu;
                            bool stFirst = true;
                            int stTraceCount = 0;
                            auto stRead32 = [&](uint32_t addr) -> uint32_t
                            {
                                uint32_t val = 0;
                                const uint8_t *rd = runtime.memory().getRDRAM();
                                if (rd != nullptr && static_cast<size_t>(addr) + 4u <= 0x2000000u)
                                {
                                    std::memcpy(&val, rd + addr, sizeof(val));
                                }
                                return val;
                            };
                            if (s_slotTrace)
                            {
                                std::cerr << "[slot-trace] enabled" << std::endl;
                            }
                            while (!frameTimingStop.load(std::memory_order_acquire))
                            {
                                const uint64_t vb = runtime.eeScheduler().currentVSyncTick();
                                const auto ftNow = std::chrono::steady_clock::now();
                                if (ftFirst)
                                {
                                    ftLastVblank = vb;
                                    ftFirst = false;
                                }
                                else if (vb != ftLastVblank)
                                {
                                    if (ftThrottleMs == 0ull)
                                    {
                                        const double el = std::chrono::duration<double>(ftNow - ftStart).count();
                                        std::cerr << "[frame-timing] vblank=" << vb << " elapsed_s=" << el << std::endl;
                                    }
                                    ftWinFrames += vb - ftLastVblank;
                                    ftLastVblank = vb;
                                }
                                if (ftThrottleMs > 0ull)
                                {
                                    const double sinceWrite = std::chrono::duration<double>(ftNow - ftLastWrite).count();
                                    if (sinceWrite * 1000.0 >= static_cast<double>(ftThrottleMs))
                                    {
                                        const double el = std::chrono::duration<double>(ftNow - ftStart).count();
                                        const double rate = sinceWrite > 0.0
                                                                ? static_cast<double>(ftWinFrames) / sinceWrite : 0.0;
                                        std::cerr << "[frame-timing] vblank=" << ftLastVblank << " elapsed_s=" << el
                                                  << " win_s=" << sinceWrite << " win_frames=" << ftWinFrames
                                                  << " win_rate_r=" << rate << std::endl;
                                        ftWinFrames = 0;
                                        ftLastWrite = ftNow;
                                    }
                                }
                                if (wdWatchdogMs > 0ull)
                                {
                                    if (vb != wdLastVblank)
                                    {
                                        wdLastVblank = vb;
                                        wdStallStart = ftNow;
                                        wdDumpCount = 0;
                                    }
                                    else if (wdDumpCount < 8)
                                    {
                                        const double wdIdleMs = std::chrono::duration<double, std::milli>(ftNow - wdStallStart).count();
                                        const double wdSinceDump = std::chrono::duration<double, std::milli>(ftNow - wdLastDump).count();
                                        if (wdIdleMs >= static_cast<double>(wdWatchdogMs) &&
                                            (wdDumpCount == 0 || wdSinceDump >= 2.0 * static_cast<double>(wdWatchdogMs)))
                                        {
                                            ++wdDumpCount;
                                            wdLastDump = ftNow;
                                            const uint8_t *wdRdram = runtime.memory().getRDRAM();
                                            auto wdRead32 = [&](uint32_t addr) -> uint32_t
                                            {
                                                uint32_t val = 0;
                                                if (wdRdram != nullptr && static_cast<size_t>(addr) + 4u <= 0x2000000u)
                                                {
                                                    std::memcpy(&val, wdRdram + addr, sizeof(val));
                                                }
                                                return val;
                                            };
                                            std::cerr << "[wall-watchdog] vblank=" << vb
                                                      << " idle_ms=" << static_cast<long long>(wdIdleMs)
                                                      << " dump=" << wdDumpCount
                                                      << " state9c=" << wdRead32(0x39249Cu)
                                                      << " stage_a0=" << wdRead32(0x3924A0u)
                                                      << " retry_a4=" << wdRead32(0x3924A4u)
                                                      << " retry_a8=" << wdRead32(0x3924A8u)
                                                      << " inflight_b4=" << wdRead32(0x3924B4u)
                                                      << " req_8774=" << wdRead32(0x2FC7E4u)
                                                      << " gate_874c=" << wdRead32(0x2FC7BCu)
                                                      << " gate_8744=" << wdRead32(0x2FC7B4u)
                                                      << " handle_e70=" << wdRead32(0x398E70u)
                                                      << " handle_e74=" << wdRead32(0x398E74u)
                                                      << " handle_e78=" << wdRead32(0x398E78u)
                                                      << std::endl;
                                            // I.50/I.52 one-shot stall snapshot (first TWO dumps per episode):
                                            // read the published EE kernel snapshot from this observer
                                            // thread (outside step(), mutex-protected) so "what waits
                                            // for what" (or a spin) is identifiable at the stall.
                                            // I.52: dump 1 AND 2 give a seq/eeCycle two-point comparison --
                                            // frozen => scheduler blocked at the stall; advancing => scheduler
                                            // iterating (queue/selectReady inconsistency). Decides the I.52
                                            // paradox (thread1 Ready+inQueue+running=0 not reconcilable with a
                                            // looping run(), since selectReady() would pop a queued ready thread).
                                            // status/waitReason printed as enum int -- EeThreadStatus:
                                            // 0 Running 1 Ready 2 Waiting 3 WaitingSuspended 4 Suspended
                                            // 5 Dormant; EeWaitReason: 0 None 1 Sleep 2 Semaphore
                                            // 3 EventFlag 4 VSync 5 External 6 Mpeg. ir=inReadyQueue
                                            // (st=1 + ir=0 => ready-orphan).
                                            if (wdDumpCount <= 2)
                                            {
                                                const EeKernelSnapshot ss = runtime.eeScheduler().snapshot();
                                                std::ostringstream ssSnap;
                                                ssSnap << "[stall-snapshot] vblank=" << vb
                                                       << " idle_ms=" << static_cast<long long>(wdIdleMs)
                                                       << " dump=" << wdDumpCount
                                                       << " seq=" << ss.sequence
                                                       << " eeCycle=" << ss.eeCycle
                                                       << " running=" << ss.runningThreadId
                                                       << " nthreads=" << ss.threads.size();
                                                for (const auto &t : ss.threads)
                                                {
                                                    ssSnap << " th(id=" << t.id
                                                           << " st=" << static_cast<int>(t.status)
                                                           << " wr=" << static_cast<int>(t.waitReason)
                                                           << " wid=" << t.waitId
                                                           << " pc=0x" << std::hex << t.pc << std::dec
                                                           << " wv=" << t.waitEnterVblank
                                                           << " wc=" << t.waitCount
                                                           << " ir=" << (t.inReadyQueue ? 1 : 0)
                                                           << " pr=" << t.readyQueuePriority << ")";
                                                }
                                                for (const auto &s : ss.semaphores)
                                                {
                                                    ssSnap << " sm(id=" << s.id
                                                           << " c=" << s.count
                                                           << " w=" << s.waiters << ")";
                                                }
                                                for (const auto &f : ss.eventFlags)
                                                {
                                                    ssSnap << " fl(id=" << f.id
                                                           << " b=0x" << std::hex << f.bits << std::dec
                                                           << " w=" << f.waiters << ")";
                                                }
                                                std::cerr << ssSnap.str() << std::endl;
                                                // I.73 discrimination slot dump (gated by
                                                // PS2X_MAIN_SEMA_DIAG, observation only): scene
                                                // flags + worker/pump sema slots + pump stop flag
                                                // + worker block, to map the C4/C8 slots to sema
                                                // ids at the stall and read the frozen scene state.
                                                if (std::getenv("PS2X_MAIN_SEMA_DIAG") != nullptr)
                                                {
                                                    std::ostringstream slotSnap;
                                                    slotSnap << "[stall-snapshot:slots] vblank=" << vb
                                                             << " scene_842c=" << wdRead32(0x2fc29cu)
                                                             << " scene_8430=" << wdRead32(0x2fc2a0u)
                                                             << " scene_8434=" << wdRead32(0x2fc2a4u)
                                                             << " semaSlot_c0=" << wdRead32(0x2fc2c0u)
                                                             << " semaSlot_c4=" << wdRead32(0x2fc2c4u)
                                                             << " semaSlot_c8=" << wdRead32(0x2fc2c8u)
                                                             << " th3_tid_cc=" << wdRead32(0x2fc2ccu)
                                                             << " signal_sema_d0=" << wdRead32(0x2fc2d0u)
                                                             << " semaSlot_d4=" << wdRead32(0x2fc2d4u)
                                                             << " pump_thread_d8=" << wdRead32(0x2fc2d8u)
                                                             << " pump_sema_dc=" << wdRead32(0x2fc2dcu)
                                                             << " semaSlot_e0=" << wdRead32(0x2fc2e0u)
                                                             << " semaSlot_e4=" << wdRead32(0x2fc2e4u)
                                                             << " semaSlot_e8=" << wdRead32(0x2fc2e8u)
                                                             << " semaSlot_ec=" << wdRead32(0x2fc2ecu)
                                                             << " semaSlot_f0=" << wdRead32(0x2fc2f0u)
                                                             << " semaSlot_f4=" << wdRead32(0x2fc2f4u)
                                                             << " semaSlot_f8=" << wdRead32(0x2fc2f8u)
                                                             << " pump_stop_5c8=" << wdRead32(0x2fc5c8u)
                                                             << " worker_tid_35d700=" << wdRead32(0x35d700u)
                                                             << " worker_sema_35d704=" << wdRead32(0x35d704u);
                                                    std::cerr << slotSnap.str() << std::endl;
                                                }
                                                // I.76 diagnostics (observation only): executor phase
                                                // marker + GS queue/worker state at the stall. Frozen
                                                // seq/eeCycle/vblank => executor not cycling run(); the
                                                // phase shows the last block point (1=loop top,
                                                // 2=processEvent, 3=pcsx2gs::vsync enqueue, 4=dispatchIrq,
                                                // 5=waitForEvent, 6=accountCycles/IOP flush). GS worker
                                                // phase=2 + large procAgeUs + queueBytes>=limit =>
                                                // adapter stall with queue backpressure.
                                                if (std::getenv("PS2X_MAIN_SEMA_DIAG") != nullptr)
                                                {
                                                    std::ostringstream exSnap;
                                                    exSnap << "[stall-snapshot:executor] vblank=" << vb
                                                           << " phase=" << runtime.eeScheduler().executorPhase()
                                                           << " hb=" << runtime.eeScheduler().executorHeartbeat()
                                                           << " running=" << (runtime.eeScheduler().executorRunning() ? 1 : 0)
                                                           << " execTid=" << runtime.eeScheduler().executorTidHash()
                                                           << " mainTid=" << runtime.eeScheduler().mainTidHash()
                                                           << " ownerTid=" << runtime.eeScheduler().eventMutexOwnerHash();
                                                    EeEventQueueInfo eqi{};
                                                    runtime.eeScheduler().inspectEventQueue(eqi);
                                                    exSnap << " eqHeld=" << (eqi.held ? 1 : 0)
                                                           << " eqEvents=" << eqi.eventsSize
                                                           << " eqDeadlines=" << eqi.deadlinesSize
                                                           << " eqCycleDue=" << eqi.cycleDueCount
                                                           << " eqMinHostAgeUs=" << eqi.minCycleDueHostAgeUs
                                                           << " eqNextDeadline=" << eqi.nextDeadlineCycle
                                                           << " eqEeCycle=" << eqi.eeCycle
                                                           << " eqCkpt=" << (eqi.checkpointPending ? 1 : 0)
                                                           << " eqInvocations=" << eqi.pendingInvocationsSize
                                                           << " eqStop=" << (eqi.stopRequested ? 1 : 0)
                                                           << " eqDeterministic=" << (eqi.deterministic ? 1 : 0);
                                                    EeLiveGuestInfo lgi{};
                                                    runtime.eeScheduler().liveGuestInfo(lgi);
                                                    const uint64_t guestNowUs = static_cast<uint64_t>(
                                                        std::chrono::duration_cast<std::chrono::microseconds>(
                                                            std::chrono::steady_clock::now().time_since_epoch())
                                                            .count());
                                                    exSnap << " liveTid=" << lgi.threadId
                                                           << " guestExec=" << (lgi.executing ? 1 : 0)
                                                           << " guestAgeUs=" << (lgi.dispatchSinceUs != 0u ? guestNowUs - lgi.dispatchSinceUs : 0u);
                                                    if (lgi.hasContext)
                                                    {
                                                        exSnap << " livePc=0x" << std::hex << lgi.pc
                                                               << " liveRa=0x" << lgi.ra
                                                               << " liveSp=0x" << lgi.sp
                                                               << std::dec;
                                                    }
                                                    pcsx2gs::QueueState qs{};
                                                    if (pcsx2gs::queueState(qs))
                                                    {
                                                        const uint64_t nowUs = static_cast<uint64_t>(
                                                            std::chrono::duration_cast<std::chrono::microseconds>(
                                                                std::chrono::steady_clock::now().time_since_epoch())
                                                                .count());
                                                        exSnap << " gsQueueBytes=" << qs.queueBytes
                                                               << "/" << qs.queueBytesLimit
                                                               << " gsQueueSize=" << qs.queueSize
                                                               << " gsWorkerPhase=" << qs.workerPhase
                                                               << " gsWorkType=" << qs.workType
                                                               << " gsProcAgeUs=" << (qs.procSinceUs != 0u ? nowUs - qs.procSinceUs : 0u)
                                                               << " gsGifCalls=" << qs.gifCalls
                                                               << " gsGifBytes=" << qs.gifBytes
                                                               << " gsVsyncs=" << qs.vsyncs
                                                               << " gsResets=" << qs.resets
                                                               << " gsDropped=" << qs.dropped
                                                               << " gsActive=" << (qs.active ? 1 : 0)
                                                               << " gsReady=" << (qs.ready ? 1 : 0)
                                                               << " gsStop=" << (qs.stop ? 1 : 0);
                                                    }
                                                     std::cerr << exSnap.str() << std::endl;
                                                 }
                                                 // Addendum-21 block-diag (observation only): native
                                                 // block-point marker + aggregated counters at the
                                                 // stall. op/opAgeUs identifies the native op the
                                                 // executor is inside (kOpSceCdRead=1, kOpReadHostRange=2,
                                                 // kOpSyscall=3, kOpGuestBranch=4); topDispatchPc
                                                 // identifies the top-level dispatch driver. All
                                                 // counters aggregated - no per-frame writes.
                                                 if (ps2BlockDiag::enabled())
                                                 {
                                                     auto &bdMarker = ps2BlockDiag::marker();
                                                     const uint8_t bdOp = bdMarker.op.load(std::memory_order_relaxed);
                                                     const uint64_t bdEntryUs = bdMarker.entryUs.load(std::memory_order_relaxed);
                                                     const uint64_t bdNowUs = static_cast<uint64_t>(
                                                         std::chrono::duration_cast<std::chrono::microseconds>(
                                                             std::chrono::steady_clock::now().time_since_epoch())
                                                             .count());
                                                     std::ostringstream bd;
                                                     bd << "[block-diag] vblank=" << vb
                                                        << " idle_ms=" << static_cast<long long>(wdIdleMs)
                                                        << " dump=" << wdDumpCount
                                                        << " topDispatchPc=0x" << std::hex
                                                        << runtime.eeScheduler().topDispatchPc()
                                                        << std::dec
                                                        << " op=" << static_cast<int>(bdOp);
                                                     if (bdOp != ps2BlockDiag::kOpNone && bdEntryUs != 0u)
                                                     {
                                                         bd << " opAgeUs=" << (bdNowUs - bdEntryUs)
                                                            << " aux0=0x" << std::hex
                                                            << bdMarker.aux0.load(std::memory_order_relaxed)
                                                            << " aux1=0x" << std::hex
                                                            << bdMarker.aux1.load(std::memory_order_relaxed)
                                                            << " aux2=0x" << std::hex
                                                            << bdMarker.aux2.load(std::memory_order_relaxed)
                                                            << " markerPc=0x" << std::hex
                                                            << bdMarker.pc.load(std::memory_order_relaxed)
                                                            << std::dec;
                                                     }
                                                     static constexpr const char *kSysNames[12] = {
                                                         "0x40", "0x41", "0x42", "0x43", "0x44", "0x45",
                                                         "0x46", "0x47", "iRefer", "iPoll", "iSignal", "other"};
                                                     const auto &bdSys = ps2BlockDiag::syscallAgg();
                                                     for (int i = 0; i < 12; ++i)
                                                     {
                                                         const uint64_t c = bdSys[i].count.load(std::memory_order_relaxed);
                                                         if (c != 0u)
                                                         {
                                                             bd << " sys[" << kSysNames[i] << "]=" << c
                                                                << "/maxUs=" << bdSys[i].maxUs.load(std::memory_order_relaxed);
                                                         }
                                                     }
                                                     const auto &bdCd = ps2BlockDiag::cdReadAgg();
                                                     bd << " cdRead=" << bdCd.count.load(std::memory_order_relaxed)
                                                        << "/fail=" << bdCd.failCount.load(std::memory_order_relaxed)
                                                        << "/maxUs=" << bdCd.maxUs.load(std::memory_order_relaxed)
                                                        << "/lastLbn=0x" << std::hex
                                                        << bdCd.lastLbn.load(std::memory_order_relaxed)
                                                        << std::dec
                                                        << "/lastSectors=" << bdCd.lastSectors.load(std::memory_order_relaxed)
                                                        << "/lastPc=0x" << std::hex
                                                        << bdCd.lastPc.load(std::memory_order_relaxed)
                                                        << std::dec;
                                                     const auto &bdRh = ps2BlockDiag::readHostAgg();
                                                     bd << " readHost=" << bdRh.count.load(std::memory_order_relaxed)
                                                        << "/maxUs=" << bdRh.maxUs.load(std::memory_order_relaxed)
                                                        << "/lastOff=" << bdRh.lastOffset.load(std::memory_order_relaxed)
                                                        << "/lastBytes=" << bdRh.lastBytes.load(std::memory_order_relaxed);
                                                     const uint32_t bdPathLen = ps2BlockDiag::lastPathLen().load(std::memory_order_relaxed);
                                                     if (bdPathLen > 0u)
                                                     {
                                                         bd << " lastPath=" << std::string(ps2BlockDiag::lastPathBuf(), bdPathLen);
                                                     }
                                                     const auto &bdPages = ps2BlockDiag::branchPages();
                                                     for (int i = 0; i < 64; ++i)
                                                     {
                                                         const uint64_t c = bdPages[i].load(std::memory_order_relaxed);
                                                         if (c != 0u)
                                                         {
                                                             bd << " br[0x" << std::hex
                                                                << (0x29A000u + static_cast<uint32_t>(i) * 0x100u)
                                                                << "]=0x" << c << std::dec;
                                                         }
                                                     }
                                                     bd << " brTotal=0x" << std::hex
                                                        << ps2BlockDiag::branchTotal().load(std::memory_order_relaxed)
                                                        << " brYield=0x" << ps2BlockDiag::branchYield().load(std::memory_order_relaxed)
                                                        << " slowLogs=" << std::dec
                                                        << ps2BlockDiag::slowLogCount().load(std::memory_order_relaxed);
                                                     std::cerr << bd.str() << std::endl;
                                                 }
                                             }
                                         }
                                     }
                                 }
                                 if (s_slotTrace && stTraceCount < 20)
                                {
                                    const uint32_t stCur = stRead32(0x2FC7E4u);
                                    if (stFirst)
                                    {
                                        stLast8774 = stCur;
                                        stFirst = false;
                                    }
                                    else if (stCur != stLast8774)
                                    {
                                        ++stTraceCount;
                                        const double stEl = std::chrono::duration<double>(ftNow - ftStart).count();
                                        std::cerr << "[slot-trace] vblank=" << vb << " elapsed_s=" << stEl
                                                  << " req8774=" << stLast8774 << "->" << stCur
                                                  << " state9c=" << stRead32(0x39249Cu)
                                                  << " stage_a0=" << stRead32(0x3924A0u)
                                                  << " retry_a4=" << stRead32(0x3924A4u)
                                                  << " retry_a8=" << stRead32(0x3924A8u)
                                                  << " inflight_b4=" << stRead32(0x3924B4u)
                                                  << " cdA_78a0=" << stRead32(0x2FC7D0u)
                                                  << " cdB_7d78=" << stRead32(0x2FC2F8u)
                                                  << " handle_e70=" << stRead32(0x398E70u)
                                                  << " handle_e74=" << stRead32(0x398E74u)
                                                  << " handle_e78=" << stRead32(0x398E78u)
                                                  << std::endl;
                                        stLast8774 = stCur;
                                    }
                                }
                                std::this_thread::sleep_for(std::chrono::milliseconds(20));
                            }
                        });
                    }
                    // Online 60fps sim-tick pacing (user requirement 2026-12-12): monotonic-clock
                    // fixed tick aligning both seats' frame progression to a fixed rate.
                    // PS2X_ONLINE_TICK_US>0 enables (16667 = 60fps); unset/0 = free-run (default,
                    // behavior unchanged). Paces frame-progression timing ONLY - per-frame simulation
                    // state/determinism is untouched (scheduler stays deterministic). Catch-up: behind
                    // by <1 period the tick chains (next frame may run immediately = burst); behind by
                    // >=1 period it re-anchors to now (no unbounded backlog; mirrors EeScheduler's
                    // non-deterministic vblank re-anchor). Display vsync (PS2X_PCSX2GS_VSYNC) is a
                    // separate optional; this pacing does not depend on it or on any peer refresh rate.
                    const uint64_t onlineTickUs = []() -> uint64_t
                    {
                        const char *tickEnv = std::getenv("PS2X_ONLINE_TICK_US");
                        return tickEnv != nullptr ? std::strtoull(tickEnv, nullptr, 10) : 0ull;
                    }();
                    const bool tickPacingEnabled = (onlineTickUs > 0);
                    const std::chrono::microseconds tickPeriod{static_cast<int64_t>(onlineTickUs)};
                    auto tickNext = std::chrono::steady_clock::now();
                    auto paceToNextTick = [&]()
                    {
                        if (!tickPacingEnabled)
                        {
                            return;
                        }
                        const auto paceNow = std::chrono::steady_clock::now();
                        if (paceNow < tickNext)
                        {
                            std::this_thread::sleep_until(tickNext);
                        }
                        const auto paceAfter = std::chrono::steady_clock::now();
                        const auto tickBase = (paceAfter - tickNext > tickPeriod) ? paceAfter : tickNext;
                        tickNext = tickBase + tickPeriod;
                    };
                    if (tickPacingEnabled)
                    {
                        std::cerr << "[online] tick pacing enabled tick_us=" << onlineTickUs << std::endl;
                    }
                    // Online loop-level timing (PS2X_ONLINE_LOOP_TIMING=1): decomposes BATTLE
                    // iteration wall time into pumpNetwork / advanceOneFrame / peer-wait barrier.
                    // Env-gated, measurement-only, default OFF = unchanged behavior. Added
                    // 2026-12-12 after step2brk_battle showed a ~1.5s/frame unmeasured residual
                    // (phase:adv totals ~65ms mean vs ~1.6s/frame battle wall) with zero rc=4
                    // barrier events and near-idle CPU - the residual is outside phase:adv.
                    const bool loopTimingEnabled = []() -> bool
                    {
                        const char *loopEnv = std::getenv("PS2X_ONLINE_LOOP_TIMING");
                        return loopEnv != nullptr && loopEnv[0] != '\0' && loopEnv[0] != '0';
                    }();
                    uint64_t ltIters = 0;
                    uint64_t ltPumpTotalUs = 0;
                    uint64_t ltPumpMaxUs = 0;
                    uint64_t ltIterTotalUs = 0;
                    uint64_t ltIterMaxUs = 0;
                    uint64_t ltBarrierEvents = 0;
                    uint64_t ltBarrierRetries = 0;
                    int64_t ltBarrierTotalMs = 0;
                    // --- Stall countermeasures (task 2026-12-17, user-approved;
                    // all env default OFF = zero production impact). E window
                    // feed (PS2X_STALL_DIAG), D2 cu-free starvation fail-fast
                    // (PS2X_STALL_GUARD), A3 pacing throttle (PS2X_GGPO_PACING).
                    // The session caches its own gates; these drive the main-loop
                    // call sites so an OFF run costs one cached-bool check/frame.
                    const bool stallDiagEnabled = []() -> bool
                    {
                        const char *v = std::getenv("PS2X_STALL_DIAG");
                        return v != nullptr && std::strcmp(v, "1") == 0;
                    }();
                    const bool stallGuardEnabled = []() -> bool
                    {
                        const char *v = std::getenv("PS2X_STALL_GUARD");
                        return v != nullptr && std::strcmp(v, "1") == 0;
                    }();
                    const bool pacingEnabled = []() -> bool
                    {
                        const char *v = std::getenv("PS2X_GGPO_PACING");
                        return v != nullptr && std::strcmp(v, "1") == 0;
                    }();
                    const long stallGuardH = []() -> long
                    {
                        const char *v = std::getenv("PS2X_STALL_GUARD_H");
                        if (v != nullptr) { const long h = std::atol(v); if (h > 0) { return h; } }
                        return 200L;
                    }();
                    const long stallGuardS = []() -> long
                    {
                        const char *v = std::getenv("PS2X_STALL_GUARD_S");
                        if (v != nullptr) { const long s = std::atol(v); if (s > 0) { return s; } }
                        return 2500L;
                    }();
                    bool stallGuardArmed = false;  // set at battle entry (inBattle=true)
                    uint64_t stallGuardMark = 0;   // lastCleanMark: last mark-eligible cu frame (or entry)
                    uint64_t stallGuardStreak = 0; // cu-free frame streak
                    uint64_t stallGuardCuTotal = 0; // cu count while armed (fire-line diagnostic)
                    if (stallDiagEnabled || stallGuardEnabled || pacingEnabled)
                    {
                        std::cerr << "[online] stall countermeasures: STALL_DIAG="
                                  << (stallDiagEnabled ? 1 : 0) << " STALL_GUARD="
                                  << (stallGuardEnabled ? 1 : 0) << "(H=" << stallGuardH
                                  << " S=" << stallGuardS << ") PACING="
                                  << (pacingEnabled ? 1 : 0) << std::endl;
                    }
                    if (loopTimingEnabled)
                    {
                        std::cerr << "[online] loop timing enabled" << std::endl;
                    }
                    // Stderr-free frame-time histogram (user directive 2026-12-15):
                    // aggregate per-frame wall time in memory (main-thread-only
                    // accumulation: no observer thread, no locks, no per-frame
                    // writes), single end-of-run flush. Env-gated PS2X_FRAME_HISTO
                    // (default off = one bool check per iteration, no production
                    // impact). Motivation: stderr-writing observers (frame-timing)
                    // block ~1-2s per write (KI-46 slow-write mechanism) and
                    // serialize on the cerr mutex, crawling the run they measure.
                    const bool frameHistoEnabled = []() -> bool
                    {
                        const char *v = std::getenv("PS2X_FRAME_HISTO");
                        return v != nullptr && v[0] != '\0' && v[0] != '0';
                    }();
                    uint64_t histoLocalN = 0, histoSessionN = 0;
                    uint64_t histoLocal[16] = {0};
                    uint64_t histoSession[16] = {0};
                    uint64_t histoLocalSum = 0, histoSessionSum = 0;
                    uint64_t histoLocalMax = 0, histoSessionMax = 0;
                    struct HistoTop { long long us = -1; uint64_t frame = 0; long long tsMs = 0; };
                    HistoTop histoTopLocal[8], histoTopSession[8];
                    const long long kHistoBoundsUs[15] = {250, 500, 1000, 2000, 4000,
                                                          8000, 16000, 32000, 64000, 128000,
                                                          256000, 512000, 1048576, 2097152,
                                                          4194304};
                    auto histoBucket = [&kHistoBoundsUs](long long us) -> int {
                        for (int i = 0; i < 15; ++i) { if (us < kHistoBoundsUs[i]) { return i; } }
                        return 15;
                    };
                    auto histoNote = [](HistoTop (&top)[8], long long us, uint64_t frame, long long tsMs) {
                        if (us <= top[7].us) { return; }
                        // Insertion into descending top-8: shift elements
                        // smaller than us right, insert at p where the element
                        // above is >= us (fix 2026-12-15: previous unconditional
                        // top[0] overwrite on early break lost top[0] and let
                        // fast frames into the top-8 list).
                        int p = 7;
                        while (p > 0 && top[p - 1].us < us) { top[p] = top[p - 1]; p--; }
                        top[p] = HistoTop{us, frame, tsMs};
                    };
                    if (frameHistoEnabled)
                    {
                        std::cerr << "[online] frame-histo enabled" << std::endl;
                    }
                    // === Scene-enum trace state (env-gated PS2X_ONLINE_SCENE_TRACE, default OFF) ===
                    // Diagnostic for the VS 2P post-combat / rematch-select screen where the
                    // scene-based battle-end detection (scene!=2, below) does not fire. Logs the
                    // raw scene enum quad (0x30bfc1 stride 0x10) on change to discriminate
                    // scene=2 (trusted) vs untrusted read. Observation-only; no behavior change.
                    const bool s_sceneTraceEnabled = []() {
                        const char *v = std::getenv("PS2X_ONLINE_SCENE_TRACE");
                        return v != nullptr && v[0] != '\0' && v[0] != '0';
                    }();
                    uint64_t sceneTraceLastKey = 0xFFFFFFFFFFFFFFFFull;
                    int sceneTraceCount = 0;
                    // === Raw RDRAM multi-frame dump (env-gated PS2X_ONLINE_RDRAM_DUMP_FRAMES, default OFF) ===
                    // Runtime-differential observation for match-end signal determination (task
                    // 2026-12-16): write the raw rdram at each frame in the list for offline
                    // battle-vs-post-combat diffing. Snapshot-only; no per-frame cerr. No behavior change.
                    const char *const rdramDumpFramesC = std::getenv("PS2X_ONLINE_RDRAM_DUMP_FRAMES");
                    const char *const rdramDumpDirC = std::getenv("PS2X_ONLINE_RDRAM_DUMP_DIR");
                    std::vector<uint64_t> rdramDumpFrames;
                    if (rdramDumpFramesC != nullptr && rdramDumpDirC != nullptr)
                    {
                        std::string s(rdramDumpFramesC);
                        size_t pos = 0;
                        while (pos < s.size())
                        {
                            size_t comma = s.find(',', pos);
                            if (comma == std::string::npos) { comma = s.size(); }
                            const std::string tok = s.substr(pos, comma - pos);
                            if (!tok.empty()) { rdramDumpFrames.push_back(std::strtoull(tok.c_str(), nullptr, 10)); }
                            pos = comma + 1;
                        }
                        if (!rdramDumpFrames.empty())
                        {
                            std::cerr << "[rdram-dump] enabled frames=" << rdramDumpFrames.size()
                                      << " dir=" << rdramDumpDirC << std::endl;
                        }
                    }
                    while (frameNo < onlineFrames)
                    {
                        paceToNextTick();
                        uint8_t scene = 0;
                        const bool trusted = readScene(scene);
                        if (s_sceneTraceEnabled && rdram != nullptr)
                        {
                            const uint8_t se0 = rdram[0x30bfc1ull];
                            const uint8_t se1 = rdram[0x30bfc1ull + 0x10];
                            const uint8_t se2 = rdram[0x30bfc1ull + 0x20];
                            const uint8_t se3 = rdram[0x30bfc1ull + 0x30];
                            const bool st = (se0 == se1 && se1 == se2 && se2 == se3);
                            const uint8_t sv = st ? se0 : 0xFFu;
                            const uint64_t skey = ((uint64_t)(st ? 1u : 0u) << 8) | sv;
                            if (skey != sceneTraceLastKey && sceneTraceCount < 512)
                            {
                                ++sceneTraceCount;
                                sceneTraceLastKey = skey;
                                std::cerr << "[scene-trace] frame=" << frameNo
                                          << " trusted=" << (st ? 1 : 0)
                                          << " enum=" << (st ? static_cast<int>(sv) : -1)
                                          << " raw=" << static_cast<int>(se0) << ","
                                          << static_cast<int>(se1) << ","
                                          << static_cast<int>(se2) << ","
                                          << static_cast<int>(se3)
                                          << " inBattle=" << inBattle
                                          << std::endl;
                            }
                        }
                        if (!rdramDumpFrames.empty() && rdram != nullptr)
                        {
                            for (uint64_t df : rdramDumpFrames)
                            {
                                if (frameNo == df)
                                {
                                    const std::string dpath = std::string(rdramDumpDirC) + "/rdram_" + std::to_string(df) + ".bin";
                                    std::ofstream dout(dpath, std::ios::binary);
                                    if (dout) { dout.write(reinterpret_cast<const char *>(rdram), PS2_RAM_SIZE); }
                                    std::cerr << "[rdram-dump] frame=" << frameNo << " wrote " << dpath << std::endl;
                                }
                            }
                        }
                        if (!inBattle)
                        {
                            // Session start policy: entry (default) = first
                            // trusted scene-enum-2 frame; ready = blackout
                            // release (done-state edge while scene enum=2).
                            // See sessionAtReady setup above the loop.
                            bool sessionTrigger = false;
                            if (sessionAtReady)
                            {
                                const uint32_t st9c = readState32(0x39249Cu);
                                if (st9c != readyLastState)
                                {
                                    readyLastState = st9c;
                                    if (readyTraceCount < 128)
                                    {
                                        ++readyTraceCount;
                                        std::cerr << "[ready-trace] frame=" << frameNo
                                                  << " state9c=" << st9c
                                                  << " scene=" << (trusted ? static_cast<int>(scene) : -1)
                                                  << " done=" << ((st9c == 0x13u || st9c == 0xdU) ? 1 : 0)
                                                  << std::endl;
                                    }
                                }
                                const bool doneNow = (st9c == 0x13u || st9c == 0xdU);
                                const bool doneEdge = doneNow && !readyWasDone;
                                readyWasDone = doneNow;
                                sessionTrigger = trusted && scene == 2 && doneEdge;
                            }
                            else
                            {
                                sessionTrigger = trusted && scene == 2;
                            }
                            if (sessionTrigger)
                            {
                                // Entry checksum gate (design point 3, 2026-12-15):
                                // at blackout release (battle entry) exchange each
                                // seat's entry-state hash over the charselect-sync
                                // control channel. Proceed to GGPO on match; on
                                // mismatch abort (do not play a desynced match);
                                // fail-open on timeout/channel-dead so channel
                                // health never blocks the match. With frame-tagged
                                // input + common snapshot a mismatch is not expected;
                                // snapshot re-sync insurance is NOT implemented (no
                                // battle-entry asset; abort is safer than desync —
                                // recorded as a future option in the task log).
                                if (csSyncActive)
                                {
                                    const uint64_t entryHash = fnv1a64(rdram, PS2_RAM_SIZE);
                                    csSync.sendChecksum(entryHash);
                                    uint64_t peerHash = 0;
                                    bool gotPeer = false;
                                    const auto gateT0 = std::chrono::steady_clock::now();
                                    const long long kGateTimeoutMs = 20000;
                                    while (std::chrono::duration_cast<std::chrono::milliseconds>(
                                               std::chrono::steady_clock::now() - gateT0).count() < kGateTimeoutMs)
                                    {
                                        if (csSync.takeChecksum(peerHash))
                                        {
                                            gotPeer = true;
                                            break;
                                        }
                                        if (csSync.dead())
                                        {
                                            break;
                                        }
                                        std::this_thread::sleep_for(std::chrono::milliseconds(2));
                                    }
                                    if (gotPeer && peerHash != entryHash)
                                    {
                                        std::cerr << "[entry-gate] checksum MISMATCH frame=" << frameNo
                                                  << " local=0x" << std::hex << entryHash
                                                  << " peer=0x" << peerHash << std::dec
                                                  << " -> aborting (no desynced match)" << std::endl;
                                        std::_Exit(2);
                                    }
                                    else if (gotPeer)
                                    {
                                        std::cerr << "[entry-gate] checksum MATCH frame=" << frameNo
                                                  << " hash=0x" << std::hex << entryHash << std::dec
                                                  << " -> starting GGPO" << std::endl;
                                    }
                                    else
                                    {
                                        std::cerr << "[entry-gate] checksum exchange incomplete (timeout/dead)"
                                                  << " frame=" << frameNo
                                                  << " -> proceeding without gate (fail-open)" << std::endl;
                                    }
                                }
                                // NAT traversal (default off = unchanged direct peer
                                // via PS2X_GGPO_PEER). Resolve once at battle entry:
                                // rendezvous returns the peer's observed public endpoint
                                // (hole-punch target) and the room's relay port
                                // (fallback). Design: docs/ai/reference/nat-traversal-
                                // design.md.
                                const ggpoNat::Config natCfg = ggpoNat::configFromEnv();
                                ggpoNat::Result natRes;
                                std::string sessIp = peerIpOnline;
                                unsigned short sessPort = peerPort;
                                bool usedRelay = false;
                                bool usedFallbackRelay = false;
                                if (natCfg.mode != ggpoNat::Mode::Off)
                                {
                                    std::cerr << "[online] nat resolve mode="
                                              << ggpoNat::modeName(natCfg.mode)
                                              << " room=" << natCfg.room
                                              << " frame=" << frameNo << std::endl;
                                    if (!ggpoNat::resolve(natCfg, localSeat, port, natRes))
                                    {
                                        std::cerr << "[online] nat resolve failed at battle entry frame="
                                                  << frameNo << std::endl;
                                        break;
                                    }
                                    if (natCfg.mode == ggpoNat::Mode::Relay)
                                    {
                                        usedRelay = true;
                                        sessIp = natRes.relayIp;
                                        sessPort = static_cast<unsigned short>(natRes.relayPort);
                                    }
                                    else
                                    {
                                        // Punch target: peer public IP + peer GGPO bind
                                        // port (reported via rendezvous JOIN). Works when
                                        // NATs preserve port numbers; otherwise the sync
                                        // times out and auto mode falls back to relay.
                                        sessIp = natRes.peerIp;
                                        sessPort = static_cast<unsigned short>(natRes.peerGgpoPort);
                                    }
                                }
                                if (!ggpo.startSession(2, port, frameDelay, localSeat,
                                                       sessIp.c_str(), sessPort))
                                {
                                    std::cerr << "[online] session start failed at battle entry frame="
                                              << frameNo << std::endl;
                                    break;
                                }
                                sessionStarted = true;
                                const int syncTimeoutMs =
                                    (!usedRelay && natCfg.mode == ggpoNat::Mode::Auto)
                                        ? natCfg.punchTimeoutMs
                                        : connectTimeoutMs;
                                bool synced = ggpo.waitForPeerSync(syncTimeoutMs);
                                if (!synced && !usedRelay && natCfg.mode == ggpoNat::Mode::Auto)
                                {
                                    // Hole punch did not connect (e.g. symmetric NAT):
                                    // restart the session against the room's relay port.
                                    usedFallbackRelay = true;
                                    std::cerr << "[online] nat punch sync timeout; relay fallback "
                                              << natRes.relayIp << ":" << natRes.relayPort << std::endl;
                                    ggpo.shutdown();
                                    sessionStarted = false;
                                    if (!ggpo.startSession(2, port, frameDelay, localSeat,
                                                           natRes.relayIp.c_str(),
                                                           static_cast<unsigned short>(natRes.relayPort)))
                                    {
                                        std::cerr << "[online] relay session start failed frame="
                                                  << frameNo << std::endl;
                                        break;
                                    }
                                    sessionStarted = true;
                                    synced = ggpo.waitForPeerSync(connectTimeoutMs);
                                }
                                if (!synced)
                                {
                                    std::cerr << "[online] peer sync failed at battle entry frame="
                                              << frameNo << std::endl;
                                    ggpo.shutdown();
                                    sessionStarted = false;
                                    break;
                                }
                                inBattle = true;
                                // IOP gate (PS2X_IOP_GATE default OFF, task 2026-12-19-native-first-
                                // audit-replan): freeze IOP code execution for the battle window
                                // (native-first step reduction — gate mechanical IOP repro to the
                                // scope the game actually uses). One-shot event (not per-frame); env
                                // read here. Unfreeze at battle end. Determinism gate verifies.
                                if (std::getenv("PS2X_IOP_GATE") != nullptr)
                                {
                                    runtime.eeScheduler().setIopGateFreeze(true);
                                    std::cerr << "[online] IOP gate FREEZE at battle entry frame="
                                              << frameNo << std::endl;
                                }
                                // D2 arm: battle entry -> start the cu-free
                                // starvation watch (lastCleanMark = entry frame;
                                // streak = 0). Disarm at battle end (inBattle=false).
                                if (stallGuardEnabled)
                                {
                                    stallGuardArmed = true;
                                    stallGuardMark = frameNo;
                                    stallGuardStreak = 0;
                                }
                                if (sessionAtReady)
                                {
                                    // One-shot start-state record (aggregate):
                                    // both seats log the same fields at session
                                    // start so post-run comparison verifies
                                    // alignment (GGPO does not cross-check
                                    // state, §15.1).
                                    std::cerr << "[online] session start at ready frame=" << frameNo
                                              << " vblank=" << runtime.eeScheduler().currentVSyncTick()
                                              << " state9c=" << readState32(0x39249Cu)
                                              << " inflight_b4=" << readState32(0x3924B4u)
                                              << " req_8774=" << readState32(0x2FC7E4u)
                                              << " gate_874c=" << readState32(0x2FC7BCu)
                                              << " handle_e78=" << readState32(0x398E78u)
                                              << std::endl;
                                }
                                // Connection-mode badge (user requirement 2026-12-11:
                                // never fall back to relay silently; show the mode at
                                // match start and keep a subtle corner mark during the
                                // match). "RELAY!" marks a punch->relay fallback.
                                runtime.setConnectionBadge(
                                    usedFallbackRelay ? "RELAY!" : (usedRelay ? "RELAY" : "P2P"));
                                std::cerr << "[online] battle entry frame=" << frameNo
                                          << " session established" << std::endl;
                                // PS2X_SAVE_PROFILE probe: battle-window snapshot for
                                // the end-of-run [save-prof] dump (inert when unset).
                                ps2FrameProf::markSaveProfileBattleEntry();
                                // PS2X_STEP_DEEP probe: battle-window snapshot for the
                                // end-of-run [step-deep] dump (inert when unset).
                                ps2FrameProf::markStepDeepBattleEntry();
                                // PS2X_PERF_PC_TIME probe: battle-window snapshot for the
                                // end-of-run [step-deep] pc_time dump (inert when unset).
                                ps2FrameProf::markPerfPcTimeBattleEntry();
                                // PS2X_LABEL_FREQ probe: battle-window snapshot for the
                                // end-of-run [step-deep] label_freq dump (inert when unset).
                                ps2FrameProf::markLabelFreqBattleEntry();
                                continue;
                            }
                            if (rtAt != 0 && frameNo == rtAt && !rtSaved)
                            {
                                runtime.saveState(rtSavedState);
                                rtSaved = true;
                                std::cerr << "[state-rt] saved frame=" << frameNo
                                          << " hash=0x" << std::hex << fnv1a64(rdram, PS2_RAM_SIZE)
                                          << std::dec << std::endl;
                            }
                            if (rtSaved && rtK != 0 && frameNo == rtAt + rtK && rtHashFirst == 0)
                            {
                                rtHashFirst = fnv1a64(rdram, PS2_RAM_SIZE);
                                std::cerr << "[state-rt] probe-first frame=" << frameNo
                                          << " hash=0x" << std::hex << rtHashFirst << std::dec << std::endl;
                            }
                            if (rtSaved && rtTo != 0 && frameNo == rtTo && !rtLoaded)
                            {
                                runtime.loadState(rtSavedState);
                                rtLoaded = true;
                                std::cerr << "[state-rt] loaded frame=" << frameNo
                                          << " tick-rewound-to=" << rtAt << std::endl;
                            }
                            if (rtLoaded && rtK != 0 && frameNo == rtTo + rtK && rtHashAfter == 0)
                            {
                                rtHashAfter = fnv1a64(rdram, PS2_RAM_SIZE);
                                std::cerr << "[state-rt] probe-after frame=" << frameNo
                                          << " tick=" << (rtAt + rtK)
                                          << " hash=0x" << std::hex << rtHashAfter << std::dec
                                          << " match=" << (rtHashFirst == rtHashAfter ? 1 : 0) << std::endl;
                            }
                            // Charselect snapshot dump/load hooks (addendum 55/57 step 2).
                            // Phase B (c) chrono (decisions/2026-12-15): measure saveState
                            // and writeToFile separately (dump), readFromFile and loadState
                            // separately (load) -> snapshot save/restore cost in ms.
                            if (dumpAt != 0 && !dumpPath.empty() && frameNo == dumpAt && !dumped)
                            {
                                dumped = true;
                                GameState dumpState{};
                                const auto dumpT0 = std::chrono::steady_clock::now();
                                runtime.saveState(dumpState);
                                const auto dumpT1 = std::chrono::steady_clock::now();
                                const bool ok = state_dump::writeToFile(dumpState, dumpPath);
                                const auto dumpT2 = std::chrono::steady_clock::now();
                                const long long saveMs =
                                    std::chrono::duration_cast<std::chrono::milliseconds>(dumpT1 - dumpT0).count();
                                const long long writeMs =
                                    std::chrono::duration_cast<std::chrono::milliseconds>(dumpT2 - dumpT1).count();
                                std::cerr << "[state-dump] frame=" << frameNo << " ok=" << (ok ? 1 : 0)
                                          << " save_ms=" << saveMs << " write_ms=" << writeMs
                                          << " rdram=0x" << std::hex << fnv1a64(rdram, PS2_RAM_SIZE) << std::dec
                                          << " vblank=" << runtime.eeScheduler().currentVSyncTick()
                                          << " path=" << dumpPath << std::endl;
                                if (cdRegDump)
                                {
                                    std::vector<ps2_stubs::CdRegistryEntry> reg;
                                    uint32_t nextLbn = 0;
                                    ps2_stubs::getCdRegistrySnapshot(reg, nextLbn);
                                    std::ofstream regOut(dumpPath + ".cdreg");
                                    for (const auto &row : reg)
                                    {
                                        regOut << row.key << '|' << row.hostPath << '|' << row.sizeBytes
                                               << '|' << row.baseLbn << '|' << row.sectors << '\n';
                                    }
                                    regOut << "#nextPseudoLbn=" << nextLbn << '\n';
                                    std::cerr << "[cd-reg] sidecar dumped entries=" << reg.size()
                                              << " path=" << (dumpPath + ".cdreg") << std::endl;
                                }
                            }
                            if (!loadPath.empty() && !loadedFromFile &&
                                ((loadAt != 0 && frameNo == loadAt) ||
                                 (loadAtMc && ps2_stubs::mcFirstReadComplete())))
                            {
                                loadedFromFile = true;
                                GameState loadState{};
                                const auto loadT0 = std::chrono::steady_clock::now();
                                const bool readOk = state_dump::readFromFile(loadState, loadPath);
                                const auto loadT1 = std::chrono::steady_clock::now();
                                if (readOk)
                                {
                                    if (cdRegRestore)
                                    {
                                        // Pre-register the dump-time CD registry (sidecar)
                                        // so charselect asset reads resolve even at early
                                        // load frames (registry is guest-driven otherwise).
                                        restoreCdRegistrySidecar(loadPath, frameNo);
                                    }
                                    runtime.loadState(loadState);
                                    const auto loadT2 = std::chrono::steady_clock::now();
                                    const long long readMs =
                                        std::chrono::duration_cast<std::chrono::milliseconds>(loadT1 - loadT0).count();
                                    const long long loadMs =
                                        std::chrono::duration_cast<std::chrono::milliseconds>(loadT2 - loadT1).count();
                                    const long long elapsedMs =
                                        std::chrono::duration_cast<std::chrono::milliseconds>(loadT2 - processStartT0).count();
                                    std::cerr << "[state-load] frame=" << frameNo << " ok=1"
                                              << " read_ms=" << readMs << " load_ms=" << loadMs
                                              << " elapsed_ms=" << elapsedMs
                                              << " rdram=0x" << std::hex << fnv1a64(rdram, PS2_RAM_SIZE) << std::dec
                                              << " vblank=" << runtime.eeScheduler().currentVSyncTick()
                                              << " path=" << loadPath << std::endl;
                                }
                                else
                                {
                                    const long long readMs =
                                        std::chrono::duration_cast<std::chrono::milliseconds>(loadT1 - loadT0).count();
                                    std::cerr << "[state-load] frame=" << frameNo << " ok=0 (read/parse failed)"
                                              << " read_ms=" << readMs
                                              << " path=" << loadPath << std::endl;
                                }
                            }
                            uint16_t p1Mask = 0xFFFFu;
                            uint16_t p2Mask = 0xFFFFu;
                            bool useP2 = false;
                            if (csSyncActive)
                            {
                                // Frame-tagged charselect input (design point 2,
                                // 2026-12-15): sample own input, tag it applyFrame =
                                // frameNo + csDelay, store into the own-seat buffer and
                                // send to the peer. Drain peer events into the peer-seat
                                // buffer. Apply both ports from the buffers at frameNo
                                // (always injected -- the csP2Applied "confirm gating"
                                // asymmetry is gone). Seat-fixed mapping is inherent:
                                // own -> own-seat buffer, peer -> peer-seat buffer.
                                const uint64_t applyFrame = frameNo + csDelay;
                                const uint16_t own = onlineLocalButtons(frameNo);
                                if (localSeat >= 2)
                                {
                                    csBufP2[applyFrame] = own;
                                }
                                else
                                {
                                    csBufP1[applyFrame] = own;
                                }
                                csSync.sendInput(applyFrame, own);
                                if (csSync.dead())
                                {
                                    std::cerr << "[charselect-sync] dead at frame=" << frameNo
                                              << " (stopping; charselect window has no recovery)"
                                              << std::endl;
                                    break;
                                }
                                std::vector<charselect_sync::Event> csEvts;
                                csEvts.clear();
                                if (csSync.drainEvents(csEvts) > 0)
                                {
                                    for (const auto &ev : csEvts)
                                    {
                                        if (localSeat >= 2)
                                        {
                                            csBufP1[ev.applyFrame] = ev.mask; // peer = seat1
                                        }
                                        else
                                        {
                                            csBufP2[ev.applyFrame] = ev.mask; // peer = seat2
                                        }
                                    }
                                }
                                // Bounded wait for the peer input at the current frame.
                                // Own buffer was filled at frameNo - csDelay (always
                                // present). The peer's event tagged frameNo is sent by
                                // the peer at the peer's frameNo - csDelay; if the peer
                                // is briefly behind we wait (re-aligns the two machines).
                                // Before the first peer event (not yet connected) there
                                // is nothing to wait for: skip and apply the released
                                // default (the common-snapshot LOAD resets pre-connect
                                // skew).
                                if (frameNo >= csDelay && csSync.receivedCount() > 0)
                                {
                                    const bool peerIsP1 = (localSeat >= 2);
                                    const auto csWaitT0 = std::chrono::steady_clock::now();
                                    while (true)
                                    {
                                        const bool have = peerIsP1
                                                              ? csBufP1.count(frameNo) != 0
                                                              : csBufP2.count(frameNo) != 0;
                                        if (have || csSync.dead())
                                        {
                                            break;
                                        }
                                        const long long waitedMs =
                                            std::chrono::duration_cast<std::chrono::milliseconds>(
                                                std::chrono::steady_clock::now() - csWaitT0).count();
                                        if (waitedMs >= csWaitTimeoutMs)
                                        {
                                            if (csMissingLogged < 8)
                                            {
                                                ++csMissingLogged;
                                                std::cerr << "[charselect-sync] peer input missing at frame="
                                                          << frameNo << " after " << waitedMs
                                                          << "ms (applying released default)" << std::endl;
                                            }
                                            break;
                                        }
                                        std::this_thread::sleep_for(std::chrono::milliseconds(1));
                                        csEvts.clear();
                                        if (csSync.drainEvents(csEvts) > 0)
                                        {
                                            for (const auto &ev : csEvts)
                                            {
                                                if (localSeat >= 2)
                                                {
                                                    csBufP1[ev.applyFrame] = ev.mask;
                                                }
                                                else
                                                {
                                                    csBufP2[ev.applyFrame] = ev.mask;
                                                }
                                            }
                                        }
                                    }
                                }
                                const auto it1 = csBufP1.find(frameNo);
                                const auto it2 = csBufP2.find(frameNo);
                                p1Mask = it1 != csBufP1.end() ? it1->second : 0xFFFFu;
                                p2Mask = it2 != csBufP2.end() ? it2->second : 0xFFFFu;
                                useP2 = true; // always inject both ports
                            }
                            else
                            {
                                // Non-csSync single-machine path (unchanged): P2a script
                                // or released default; seat-fixed swap does not apply.
                                useP2 = !scriptEventsP2.empty();
                                p1Mask = onlineLocalButtons(frameNo);
                                p2Mask = useP2 ? onlineP2Buttons(frameNo) : 0xFFFFu;
                            }
                            const auto hlT0 = std::chrono::steady_clock::now();
                            if (!runtime.step(PS2Runtime::FrameInput{frameNo, p1Mask, p2Mask, useP2}))
                            {
                                std::cerr << "[online] LOCAL step failed frame=" << frameNo << std::endl;
                                break;
                            }
                            if (frameHistoEnabled)
                            {
                                const auto hlT1 = std::chrono::steady_clock::now();
                                const long long us = static_cast<long long>(
                                    std::chrono::duration_cast<std::chrono::microseconds>(hlT1 - hlT0).count());
                                const long long tsMs = static_cast<long long>(
                                    std::chrono::duration_cast<std::chrono::milliseconds>(
                                        hlT1.time_since_epoch()).count());
                                ++histoLocalN;
                                histoLocal[histoBucket(us)]++;
                                if (static_cast<uint64_t>(us) > histoLocalMax) { histoLocalMax = static_cast<uint64_t>(us); }
                                histoLocalSum += static_cast<uint64_t>(us);
                                histoNote(histoTopLocal, us, frameNo, tsMs);
                            }
                            ++frameNo;
                        }
                        else
                        {
                            const auto lbT0 = std::chrono::steady_clock::now();
                            ggpo.pumpNetwork(0);
                            const auto lbT1 = std::chrono::steady_clock::now();
                            bool advanced = ggpo.advanceOneFrame(onlineLocalButtons(frameNo));
                            const auto lbT2 = std::chrono::steady_clock::now();
                            bool hadBarrier = false;
                            bool cuOccurred = false; // E/D2: barrier recovery (cu) this iteration
                            long long barrierMs = 0;
                            long long barrierRetries = 0;
                            if (!advanced)
                            {
                                hadBarrier = true;
                                // §5.2 peer-wait barrier: rc=4 (PREDICTION_THRESHOLD)
                                // means the peer lags; pumpNetwork keeps answering the
                                // peer's sync requests and retry until recovery or
                                // timeout. Never advance with a guessed input.
                                const int kPeerWaitTimeoutMs = 60000;
                                const auto peerWaitT0 = std::chrono::steady_clock::now();
                                bool recovered = false;
                                while (true)
                                {
                                    const long long waitedMs = std::chrono::duration_cast<std::chrono::milliseconds>(
                                                                   std::chrono::steady_clock::now() - peerWaitT0).count();
                                    if (waitedMs >= kPeerWaitTimeoutMs)
                                    {
                                        break;
                                    }
                                    ++barrierRetries;
                                    ggpo.pumpNetwork(10);
                                    std::this_thread::sleep_for(std::chrono::milliseconds(peerWaitSleepMs));
                                    if (ggpo.advanceOneFrame(onlineLocalButtons(frameNo)))
                                    {
                                        recovered = true;
                                        break;
                                    }
                                }
                                barrierMs = std::chrono::duration_cast<std::chrono::milliseconds>(
                                                std::chrono::steady_clock::now() - peerWaitT0).count();
                                if (!recovered)
                                {
                                    std::cerr << "[online] advanceOneFrame failed frame=" << frameNo
                                              << " (peer wait timeout - stopping)" << std::endl;
                                    break;
                                }
                                cuOccurred = true;
                                ggpo.notePeerCaughtUp(frameNo); // E/F-routed cu line (production: direct cerr, byte-identical)
                            }
                            // E (PS2X_STALL_DIAG): per-iteration loop wall feed +
                            // window boundary. Computed independent of LOOP_TIMING
                            // (design: barrier/iter/pump counted LOOP_TIMING-
                            // independently); no-op when off.
                            if (stallDiagEnabled)
                            {
                                const auto lbNowE = std::chrono::steady_clock::now();
                                const uint64_t pumpUsE = static_cast<uint64_t>(
                                    std::chrono::duration_cast<std::chrono::microseconds>(lbT1 - lbT0).count());
                                const uint64_t iterUsE = static_cast<uint64_t>(
                                    std::chrono::duration_cast<std::chrono::microseconds>(lbNowE - lbT0).count());
                                ggpo.stallDiagNoteFrame(frameNo, iterUsE, pumpUsE, barrierMs,
                                                        static_cast<int>(barrierRetries));
                            }
                            // D2 (PS2X_STALL_GUARD): cu-free starvation fail-fast
                            // (task 2026-12-17 D2 section). Mark rule per the
                            // design's confirmed fire-frame table (all 8 doomed
                            // rows + annotations reproduce exactly under it):
                            // - A cu whose preceding cu-free streak reached >= H
                            //   is mark-eligible and refreshes lastCleanMark;
                            //   the streak then resets.
                            // - Fire = frameNo - mark >= S AND current streak < H
                            //   (oscillation ongoing: cu's close together, but no
                            //   eligible refresh for S frames = frozen mark).
                            // Clean runs: cu gaps >= 201f (>= H) -> every cu is
                            // eligible -> mark = last cu -> fire would need
                            // streak >= S and streak < H at once (impossible);
                            // the sketch's literal every-frame "streak>=H ->
                            // mark" reading would hold frameNo-mark at 0 and
                            // never fire, contradicting the confirmed table.
                            // The streak<H gate is required by abr3_n60_1 (its
                            // 3415f healthy cu-free stretch must NOT fire at
                            // entry+S; the design's fire frame 11427 = the
                            // healthy-terminating eligible cu + S).
                            if (stallGuardEnabled && stallGuardArmed)
                            {
                                if (cuOccurred)
                                {
                                    if (static_cast<long>(stallGuardStreak) >= stallGuardH)
                                    {
                                        stallGuardMark = frameNo;
                                    }
                                    ++stallGuardCuTotal;
                                    stallGuardStreak = 0;
                                }
                                else
                                {
                                    ++stallGuardStreak;
                                }
                                if (static_cast<long>(frameNo - stallGuardMark) >= stallGuardS
                                    && static_cast<long>(stallGuardStreak) < stallGuardH)
                                {
                                    std::cerr << "[online] stall-guard fire frame=" << frameNo
                                              << " c=" << (frameNo - stallGuardMark)
                                              << " mark=" << stallGuardMark
                                              << " cu_streak=" << stallGuardStreak
                                              << " cu_total=" << stallGuardCuTotal << std::endl;
                                    ggpo.flushPeerStats();
                                    ggpo.flushChecksumLog();
                                    ggpo.flushSeatLog();
                                    ggpo.flushInputTrace();
                                    ggpo.flushStallDiag();
                                    ggpo.flushStallBuf();
                                    std::cerr.flush();
                                    std::_Exit(3);
                                }
                            }
                            if (loopTimingEnabled)
                            {
                                const auto lbNow = std::chrono::steady_clock::now();
                                const long long pumpUs = std::chrono::duration_cast<std::chrono::microseconds>(lbT1 - lbT0).count();
                                const long long advUs = std::chrono::duration_cast<std::chrono::microseconds>(lbT2 - lbT1).count();
                                const long long iterUs = std::chrono::duration_cast<std::chrono::microseconds>(lbNow - lbT0).count();
                                ++ltIters;
                                ltPumpTotalUs += static_cast<uint64_t>(pumpUs);
                                if (static_cast<uint64_t>(pumpUs) > ltPumpMaxUs)
                                {
                                    ltPumpMaxUs = static_cast<uint64_t>(pumpUs);
                                }
                                ltIterTotalUs += static_cast<uint64_t>(iterUs);
                                if (static_cast<uint64_t>(iterUs) > ltIterMaxUs)
                                {
                                    ltIterMaxUs = static_cast<uint64_t>(iterUs);
                                }
                                if (hadBarrier)
                                {
                                    ++ltBarrierEvents;
                                    ltBarrierTotalMs += barrierMs;
                                    ltBarrierRetries += static_cast<uint64_t>(barrierRetries);
                                }
                                std::cerr << "[online:loop] frame=" << frameNo
                                          << " pump_us=" << pumpUs << " adv_us=" << advUs
                                          << " barrier_ms=" << barrierMs
                                           << " barrier_retries=" << barrierRetries
                                           << " iter_us=" << iterUs << std::endl;
                            }
                            // Item 1 (2026-12-14): per-frame peer confirmed-frame
                            // observable (env-gated inside logPeerStats: master
                            // PS2X_ONLINE_INPUT_LOG or PS2X_ONLINE_OBS_PEERSTATS).
                            ggpo.logPeerStats(frameNo);
                            // A3 (PS2X_GGPO_PACING): direct lag throttle. Consumed
                            // every iteration after logPeerStats (fresh lag) and
                            // before the scene read, on all paths (success / post
                            // barrier recovery). No-op when off (session-gated).
                            if (pacingEnabled)
                            {
                                ggpo.applyPacingThrottle();
                            }
                            uint8_t sceneAfter = 0;
                            if (readScene(sceneAfter) && sceneAfter != 2)
                            {
                                std::cerr << "[online] battle end frame=" << frameNo
                                          << " session shutdown" << std::endl;
                                ggpo.shutdown();
                                runtime.setConnectionBadge("");
                                inBattle = false;
                                // IOP gate: unfreeze IOP at battle end (restore normal IOP execution).
                                if (runtime.eeScheduler().iopGateFreeze())
                                {
                                    runtime.eeScheduler().setIopGateFreeze(false);
                                    std::cerr << "[online] IOP gate unfreeze at battle end frame="
                                              << frameNo << std::endl;
                                }
                                stallGuardArmed = false; // D2 disarm at battle end
                                sessionStarted = false;
                                continue;
                            }
                            if (frameHistoEnabled)
                            {
                                // Session iteration wall time = pumpNetwork +
                                // advanceOneFrame (incl. internal rollback
                                // re-simulation) + peer-stats + scene read.
                                const auto hsT1 = std::chrono::steady_clock::now();
                                const long long us = static_cast<long long>(
                                    std::chrono::duration_cast<std::chrono::microseconds>(hsT1 - lbT0).count());
                                const long long tsMs = static_cast<long long>(
                                    std::chrono::duration_cast<std::chrono::milliseconds>(
                                        hsT1.time_since_epoch()).count());
                                ++histoSessionN;
                                histoSession[histoBucket(us)]++;
                                if (static_cast<uint64_t>(us) > histoSessionMax) { histoSessionMax = static_cast<uint64_t>(us); }
                                histoSessionSum += static_cast<uint64_t>(us);
                                histoNote(histoTopSession, us, frameNo, tsMs);
                            }
                            ++frameNo;
                        }
                    }
                    frameTimingStop.store(true, std::memory_order_release);
                    if (frameTimingThread.joinable())
                    {
                        frameTimingThread.join();
                    }
                    if (loopTimingEnabled)
                    {
                        std::cerr << "[online:loop-agg] iters=" << ltIters
                                  << " pump_total_ms=" << (ltPumpTotalUs / 1000)
                                  << " pump_max_us=" << ltPumpMaxUs
                                  << " iter_total_ms=" << (ltIterTotalUs / 1000)
                                  << " iter_max_us=" << ltIterMaxUs
                                  << " barrier_events=" << ltBarrierEvents
                                  << " barrier_total_ms=" << ltBarrierTotalMs
                                  << " barrier_retries=" << ltBarrierRetries << std::endl;
                    }
                    std::cerr << "[online] loop end frames=" << frameNo << " inBattle=" << inBattle << std::endl;
                    ggpo.flushPeerStats(); // run-end flush of buffered peer-stats lines (addendum 51/54)
                    ggpo.flushChecksumLog(); // run-end flush of buffered checksum lines (KI-46 fix, 2026-12-15)
                    ggpo.flushSeatLog(); // run-end flush of buffered [ggpo:seat] lines (KI-46 SeatLog sibling fix, 2026-12-15)
                    ggpo.flushInputTrace(); // run-end flush of buffered [ggpo:itrace] lines (INPUT_TRACE instrumentation, 2026-12-16)
                    ggpo.flushStallDiag(); // run-end flush of buffered [stall-diag] window lines (E, 2026-12-17)
                    ggpo.flushStallBuf(); // run-end flush of buffered stall-observation lines (F, 2026-12-17)
                    ggpo.flushSemanticLoadLog(); // C-f fix completion (2026-12-18): run-end flush of buffered [ggpo:semantic] load lines. The _Exit(0) below skips ~Ps2GgpoSession (destructor flush at ggpo_session.cpp:435), and the sibling buffers above are flushed explicitly here while semantic was not — so a run with fewer than kSemanticLoadFlushEvery (256) appends would lose its buffered lines via valve-only flush. Observation-only: writes the accumulated string to cerr; no simulation / guest-state / determinism impact (same pattern as flushChecksumLog/flushSeatLog above).
                    if (frameHistoEnabled)
                    {
                        // Single end-of-run flush (one line per phase): bucket
                        // counts + sum + max + top-8 slowest (us@frame:tsMs).
                        auto dumpHisto = [&](const char *phase, uint64_t n, const uint64_t (&h)[16],
                                             uint64_t sum, uint64_t maxUs, HistoTop (&top)[8]) {
                            std::cerr << "[frame-histo] phase=" << phase << " n=" << n
                                      << " sum_us=" << sum << " max_us=" << maxUs << " buckets=";
                            for (int i = 0; i < 16; ++i) {
                                std::cerr << (i ? "," : "") << h[i];
                            }
                            std::cerr << " top8=";
                            for (int i = 0; i < 8; ++i) {
                                if (top[i].us < 0) { break; }
                                std::cerr << (i ? "|" : "") << top[i].us << "@" << top[i].frame
                                          << ":" << top[i].tsMs;
                            }
                            std::cerr << std::endl;
                        };
                        dumpHisto("local", histoLocalN, histoLocal, histoLocalSum, histoLocalMax, histoTopLocal);
                        dumpHisto("session", histoSessionN, histoSession, histoSessionSum, histoSessionMax, histoTopSession);
                    }
                    runtime.setConnectionBadge("");
                    if (sessionStarted)
                    {
                        ggpo.shutdown();
                    }
                    ggpo.printTimingSummary();
                    ps2RdramWriteTraceDump();
                    std::cout.flush();
                    std::cerr.flush();
                    std::_Exit(0);
                }
                const bool peerMode = !peerIp.empty() && ggpoMode != "synctest";
                const int numPlayers = peerMode ? 2 : 1;
                Ps2GgpoSession ggpo(runtime);
                bool started = false;
                if (ggpoMode == "synctest")
                {
                    started = ggpo.startSynctest(numPlayers, 1);
                }
                else
                {
                    unsigned short port = 25500;
                    if (const char *portEnv = std::getenv("PS2X_GGPO_PORT"))
                    {
                        port = static_cast<unsigned short>(std::atoi(portEnv));
                    }
                    started = ggpo.startSession(numPlayers, port, frameDelay, localSeat,
                                                peerMode ? peerIp.c_str() : nullptr, peerPort);
                }
                if (!started)
                {
                    std::cerr << "[ggpo] session start failed (mode=" << ggpoMode << ")" << std::endl;
                    std::_Exit(1);
                }
                // Connection gate (3.1.3): hold the frame loop until the peer
                // handshake + sync completes (GGPO_EVENTCODE_RUNNING). Solo
                // sessions never leave the synchronizing state (KI-20261209-41),
                // so the gate is peer-mode only.
                if (peerMode)
                {
                    int connectTimeoutMs = 30000;
                    if (const char *ctEnv = std::getenv("PS2X_GGPO_CONNECT_TIMEOUT_MS"))
                    {
                        connectTimeoutMs = std::atoi(ctEnv);
                    }
                    std::cerr << "[ggpo] connection gate: waiting for peer sync (timeout="
                              << connectTimeoutMs << "ms)" << std::endl;
                    if (!ggpo.waitForPeerSync(connectTimeoutMs))
                    {
                        std::cerr << "[ggpo] peer sync failed - frame loop not started" << std::endl;
                        ggpo.shutdown();
                        std::_Exit(1);
                    }
                }
                // Step-driven loop replaces run()'s host loop: perform the same
                // simulation-only boot run() does (stub resets + EE kernel init +
                // scheduler reset) so step() starts from a clean boot state
                // (prepareSimulationBoot, mirrors runDeterminismTest's boot).
                runtime.prepareSimulationBoot();
                std::cerr << "[ggpo] driver loop: mode=" << ggpoMode << " target_frames=" << targetFrames
                          << " frame_delay=" << ggpo.frameDelay() << std::endl;
                // Per-process test input (online stage 3.1.3 R2 seat verification):
                //   PS2X_GGPO_TEST_INPUT        base value, hex (default 0xFFFF = released)
                //   PS2X_GGPO_TEST_INPUT_BIT   bit index to toggle (default -1 = constant)
                //   PS2X_GGPO_TEST_INPUT_PERIOD toggle period in frames (default 0 = constant)
                // Toggling a bit forces GGPO prediction errors -> rollback (load n > 0);
                // distinct bits per seat make the seat->queue->step mapping observable.
                uint32_t baseTestInput = 0xFFFFu;
                if (const char *ti = std::getenv("PS2X_GGPO_TEST_INPUT"))
                {
                    baseTestInput = static_cast<uint32_t>(std::strtoul(ti, nullptr, 16));
                }
                int testInputBit = -1;
                if (const char *tb = std::getenv("PS2X_GGPO_TEST_INPUT_BIT"))
                {
                    testInputBit = std::atoi(tb);
                }
                int testInputPeriod = 0;
                if (const char *tp = std::getenv("PS2X_GGPO_TEST_INPUT_PERIOD"))
                {
                    testInputPeriod = std::atoi(tp);
                }
                std::cerr << "[ggpo] test input: base=0x" << std::hex << baseTestInput
                          << " bit=" << std::dec << testInputBit << " period=" << testInputPeriod
                          << std::endl;
                // Per-frame wall-time collection (perf verification, user request
                // 2026-12-09): each iteration = pumpNetwork + advanceOneFrame
                // (including any rollback re-simulation GGPO triggers inside).
                // Summary at loop end: min/avg/max/p95/p99 + fps-equivalent vs
                // the 60fps budget (16,667 us/frame). NOTE: synctest runs each
                // frame twice (prediction + verify, §3.4) - the session-mode
                // per-frame cost is roughly half the synctest figure for the
                // step/save portion. Session timing (save/load/step per op) is
                // printed by printTimingSummary() below.
                std::vector<uint64_t> frameUs;
                frameUs.reserve(static_cast<size_t>(std::min<uint64_t>(targetFrames, 65536u)));
                const char *phaseEnv = std::getenv("PS2X_GGPO_PHASE_TIMING");
                const bool phaseTiming = phaseEnv != nullptr && std::strcmp(phaseEnv, "1") == 0;
                const auto loopT0 = std::chrono::steady_clock::now();
                for (uint64_t f = 0; f < targetFrames; ++f)
                {
                    const auto t0 = std::chrono::steady_clock::now();
                    const auto tp0 = std::chrono::steady_clock::now();
                    ggpo.pumpNetwork(0); // ggpo_idle: packet transfer + rollback (§12.7)
                    const auto tp1 = std::chrono::steady_clock::now();
                    // Per-frame test input: toggle the configured bit every period frames
                    // (R2 seat verification; constant when no bit/period configured).
                    uint32_t testInput = baseTestInput;
                    if (testInputBit >= 0 && testInputPeriod > 0 &&
                        ((f / static_cast<uint64_t>(testInputPeriod)) % 2) == 1u)
                    {
                        testInput ^= (1u << testInputBit);
                    }
                    const auto ta0 = std::chrono::steady_clock::now();
                    const bool advanced = ggpo.advanceOneFrame(testInput);
                    const auto ta1 = std::chrono::steady_clock::now();
                    const uint64_t frameUsVal = static_cast<uint64_t>(
                        std::chrono::duration_cast<std::chrono::microseconds>(ta1 - t0).count());
                    frameUs.push_back(frameUsVal);
                    if (phaseTiming)
                    {
                        std::cerr << "[ggpo:phase:loop] frame=" << f
                                  << " pump=" << static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(tp1 - tp0).count())
                                  << " adv=" << static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(ta1 - ta0).count())
                                  << " total=" << frameUsVal << std::endl;
                    }
                    if (!advanced)
                    {
                        // §7.4: prediction barrier / peer disconnect - GGPO reports a
                        // stop; do NOT advance state with a guessed input.
                        //
                        // Peer-wait (2026-12-10, live sync asymmetry fix): the synced
                        // seat used to exit here and strand the peer before its own
                        // handshake completed (one-way sync -> peer waitForPeerSync
                        // timeout -> session dead). advanceOneFrame returns false
                        // BEFORE stepping when ggpo_add_local_input rejects the frame
                        // (rc=4 PREDICTION_THRESHOLD: frames_behind >= 8 while the
                        // peer lags), so retrying never advances state with a guessed
                        // input. Hold the session instead: pumpNetwork keeps answering
                        // the peer's sync requests (UdpProtocol::OnSyncRequest has no
                        // state gate; the magic matches once the handshake completed),
                        // and the barrier clears when the peer's confirmed inputs
                        // arrive. Retry until recovery or timeout, then stop as before.
                        // The sleep keeps the retry cycle ~45-55ms: ggpo_idle returns
                        // immediately when idle, so a bare pump loop would busy-spin
                        // and flood stderr with rc=4 lines.
                        const int kPeerWaitTimeoutMs = 60000;
                        const auto peerWaitT0 = std::chrono::steady_clock::now();
                        bool recovered = false;
                        long long waitAttempts = 0;
                        while (true)
                        {
                            const long long waitedMs = std::chrono::duration_cast<std::chrono::milliseconds>(
                                                           std::chrono::steady_clock::now() - peerWaitT0).count();
                            if (waitedMs >= kPeerWaitTimeoutMs)
                            {
                                break;
                            }
                            ggpo.pumpNetwork(10);
                            std::this_thread::sleep_for(std::chrono::milliseconds(peerWaitSleepMs));
                            ++waitAttempts;
                            if (ggpo.advanceOneFrame(testInput))
                            {
                                recovered = true;
                                break;
                            }
                        }
                        const long long totalWaitedMs = std::chrono::duration_cast<std::chrono::milliseconds>(
                                                            std::chrono::steady_clock::now() - peerWaitT0).count();
                        if (recovered)
                        {
                            std::cerr << "[ggpo] peer caught up at frame " << f << " after "
                                      << totalWaitedMs << "ms (" << waitAttempts
                                      << " attempts) - resuming frame loop" << std::endl;
                        }
                        else
                        {
                            std::cerr << "[ggpo] advanceOneFrame failed at frame " << f
                                      << " (stopping - not advancing with guessed input; peer wait "
                                      << totalWaitedMs << "ms, attempts=" << waitAttempts << ")" << std::endl;
                            break;
                        }
                    }
                }
                const auto loopT1 = std::chrono::steady_clock::now();
                if (!frameUs.empty())
                {
                    std::sort(frameUs.begin(), frameUs.end());
                    const size_t n = frameUs.size();
                    uint64_t sumUs = 0;
                    for (const uint64_t v : frameUs)
                    {
                        sumUs += v;
                    }
                    const double avgUs = static_cast<double>(sumUs) / static_cast<double>(n);
                    const uint64_t p95Us = frameUs[std::min(n - 1, (n * 95) / 100)];
                    const uint64_t p99Us = frameUs[std::min(n - 1, (n * 99) / 100)];
                    std::cerr << "[ggpo:timing] loop mode=" << ggpoMode
                              << " frames=" << n
                              << " total_s=" << std::chrono::duration<double>(loopT1 - loopT0).count()
                              << " us min/avg/max=" << frameUs.front() << "/" << avgUs << "/" << frameUs.back()
                              << " p95/p99=" << p95Us << "/" << p99Us
                              << " fps_equiv=" << (avgUs > 0.0 ? 1000000.0 / avgUs : 0.0)
                              << " (60fps budget=16667us)" << std::endl;
                }
                ggpo.printTimingSummary();
                ggpo.shutdown();
                ps2RdramWriteTraceDump(); // KI-42 diagnostic: flush before _Exit
                std::cout.flush();
                std::cerr.flush();
                std::_Exit(0);
            }
        }
#endif

        runtime.run();

        if (r012BootProbeShouldStop("after-run"))
        {
            std::cerr.flush();
            std::_Exit(0);
        }

        runtime.logHeapCallbackMarginSummary();

#ifdef _DEBUG
        ps2_log::print_saved_location();
#endif
        ps2RdramWriteTraceDump(); // KI-42 diagnostic: flush before _Exit
        std::cout.flush();
        std::cerr.flush();
        std::_Exit(0);
    }
    catch (const std::exception &e)
    {
        std::cerr << "[main] fatal exception: " << e.what() << std::endl;
    }
    catch (...)
    {
        std::cerr << "[main] fatal exception: unknown" << std::endl;
    }

    std::cout.flush();
    std::cerr.flush();
    std::_Exit(1);
}
