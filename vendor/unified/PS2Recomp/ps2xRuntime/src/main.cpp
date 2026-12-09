#include "ps2_runtime.h"
#include "games_database.h"
#if defined(PS2X_ENABLE_DEBUG_UI) && !defined(PLATFORM_VITA)
#include "ps2_debug_panel.h"
#endif

#ifdef _DEBUG
#include "ps2_log.h"
#endif

#include <iostream>
#include <string>
#include <filesystem>
#include <exception>
#include <algorithm>
#include <cstdlib>
#include <cstring>

#ifdef PS2X_GGPO_AVAILABLE
// Phase 09 GGPO rollback bridge (src/runner/ggpo_session.h). Relative include so
// the runner entry needs no extra target_include_directories (avoids a full-TU
// recompile); MSVC resolves quoted includes from this file's dir (src/) even under
// the runner unity build. <chrono>/<vector>: per-frame timing aggregates for the
// GGPO driver loop (perf verification, 2026-12-09).
#include "runner/ggpo_session.h"
#include <chrono>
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

int main(int argc, char *argv[])
{
#if defined(__ANDROID__)
    redirectStdioToLogcat();
#endif
    setupTerminateLogger();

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
            std::cout.flush();
            std::cerr.flush();
            std::_Exit(0);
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
                int frameDelay = 2; // §12.4 default (initial = 2, fracture-priority)
                if (const char *fdEnv = std::getenv("PS2X_GGPO_FRAME_DELAY"))
                {
                    frameDelay = std::atoi(fdEnv);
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
                        std::cerr << "[ggpo] advanceOneFrame failed at frame " << f
                                  << " (stopping - not advancing with guessed input)" << std::endl;
                        break;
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
