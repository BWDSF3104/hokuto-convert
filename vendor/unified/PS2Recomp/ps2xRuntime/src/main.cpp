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
