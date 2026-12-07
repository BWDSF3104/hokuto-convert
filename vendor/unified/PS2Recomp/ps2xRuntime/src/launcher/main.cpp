// Hokuto launcher (Outlook 1/2/3 common foundation).
//
// Pre-game settings UI: display resolution (dynamically enumerated), window mode,
// frame-rate limit (default = original 60), VSync (default = off). Persists to
// launcher.ini, assembles the runner environment, and launches ps2EntryRunner.exe.
//
// This translation unit is the raylib+imgui UI only. All Win32 APIs (display
// enumeration, ini path, env assembly, process launch) live in launcher_win32.cpp
// so that raylib.h and <windows.h> are never included together (they collide).
//
// CLI modes (for automated verification without GUI interaction):
//   --selftest : enumerate resolutions + print the assembled env, then exit.
//   --launch   : load launcher.ini, launch the game, then exit.
// (no args)    : interactive GUI.
//
// English-only source comments (MSVC C4819 codepage avoidance / portability).

#include "launcher_win32.h"

#include "raylib.h"
#include "rlImGui.h"
#include "imgui.h"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include <vector>

using namespace hokuto_launcher;

namespace
{

// ---------------------------------------------------------------------------
// Settings + launcher.ini (flat key=value, '#' comments). Path from IniPath().
// ---------------------------------------------------------------------------
static void LoadIni(Settings &s)
{
    std::ifstream in(IniPath());
    if (!in)
        return;
    std::string line;
    while (std::getline(in, line))
    {
        const size_t hash = line.find('#');
        if (hash != std::string::npos)
            line = line.substr(0, hash);
        const size_t eq = line.find('=');
        if (eq == std::string::npos)
            continue;
        auto trim = [](std::string v)
        {
            size_t a = v.find_first_not_of(" \t\r\n");
            size_t b = v.find_last_not_of(" \t\r\n");
            return (a == std::string::npos) ? std::string() : v.substr(a, b - a + 1);
        };
        const std::string key = trim(line.substr(0, eq));
        const std::string val = trim(line.substr(eq + 1));
        if (key == "mode") s.mode = val;
        else if (key == "res_index") s.resIndex = std::atoi(val.c_str());
        else if (key == "fps_limit") s.fpsLimit = std::atoi(val.c_str());
        else if (key == "vsync") s.vsync = (val == "1" || val == "true");
        else if (key == "runner_exe") s.runnerExe = val;
        else if (key == "elf") s.elf = val;
        else if (key == "dll") s.dll = val;
        else if (key == "resources") s.resources = val;
        else if (key == "cache") s.cache = val;
    }
}

static void SaveIni(const Settings &s)
{
    std::ofstream out(IniPath(), std::ios::trunc);
    if (!out)
        return;
    out << "# Hokuto launcher settings (auto-generated)\n";
    out << "mode=" << s.mode << "\n";
    out << "res_index=" << s.resIndex << "\n";
    out << "fps_limit=" << s.fpsLimit << "\n";
    out << "vsync=" << (s.vsync ? 1 : 0) << "\n";
    out << "runner_exe=" << s.runnerExe << "\n";
    out << "elf=" << s.elf << "\n";
    out << "dll=" << s.dll << "\n";
    out << "resources=" << s.resources << "\n";
    out << "cache=" << s.cache << "\n";
}

// ---------------------------------------------------------------------------
// CLI modes (automated verification).
// ---------------------------------------------------------------------------
static int RunSelfTest(const Settings &s)
{
    const std::vector<Resolution> resolutions = EnumerateResolutions();
    std::printf("[launcher-selftest] enumerated %zu display resolutions:\n", resolutions.size());
    for (size_t i = 0; i < resolutions.size(); ++i)
        std::printf("[launcher-selftest]   [%zu] %s\n", i, FormatResolution(resolutions[i]).c_str());
    ApplyEnv(s, resolutions);
    PrintEnv();
    std::printf("[launcher-selftest] ini=%s\n", IniPath().c_str());
    return 0;
}

static int RunLaunch(const Settings &s)
{
    const std::vector<Resolution> resolutions = EnumerateResolutions();
    ApplyEnv(s, resolutions);
    std::string err;
    const bool ok = LaunchGame(s, err);
    std::printf("[launcher] launch %s\n", ok ? "ok" : ("failed: " + err).c_str());
    return ok ? 0 : 1;
}

// ---------------------------------------------------------------------------
// Interactive GUI.
// ---------------------------------------------------------------------------
static void RunGui(Settings &s)
{
    const std::vector<Resolution> resolutions = EnumerateResolutions();
    SetConfigFlags(FLAG_WINDOW_RESIZABLE);
    InitWindow(560, 380, "Hokuto Launcher");
    rlImGuiSetup(true);

    bool dirty = false;
    bool doLaunch = false;
    std::string launchErr;

    while (!WindowShouldClose())
    {
        BeginDrawing();
        ClearBackground(Color{24, 24, 28, 255});
        rlImGuiBegin();
        ImGui::SetNextWindowPos(ImVec2(12, 12));
        ImGui::Begin("Display & Performance");

        // Resolution (dynamic list + native/default option).
        const bool resOpen = ImGui::BeginCombo("Resolution",
            (s.resIndex >= 0 && s.resIndex < static_cast<int>(resolutions.size()))
                ? FormatResolution(resolutions[s.resIndex]).c_str()
                : "Native / default (640x448)");
        if (resOpen)
        {
            if (ImGui::Selectable("Native / default (640x448)", s.resIndex == -1))
            { s.resIndex = -1; dirty = true; }
            for (int i = 0; i < static_cast<int>(resolutions.size()); ++i)
            {
                if (ImGui::Selectable(FormatResolution(resolutions[i]).c_str(), s.resIndex == i))
                { s.resIndex = i; dirty = true; }
            }
            ImGui::EndCombo();
        }

        // Window mode.
        const char *modes[] = {"windowed", "borderless", "exclusive"};
        int modeIdx = 0;
        for (int i = 0; i < 3; ++i) if (s.mode == modes[i]) modeIdx = i;
        if (ImGui::BeginCombo("Window Mode", modes[modeIdx]))
        {
            for (int i = 0; i < 3; ++i)
            {
                if (ImGui::Selectable(modes[i], modeIdx == i)) { s.mode = modes[i]; dirty = true; }
            }
            ImGui::EndCombo();
        }
        if (s.mode == "borderless")
            ImGui::TextDisabled("borderless covers the desktop; resolution list applies to windowed.");

        // Frame-rate limit (default original 60).
        dirty |= ImGui::InputInt("FPS Limit", &s.fpsLimit, 1, 10);
        if (s.fpsLimit < 1) s.fpsLimit = 1;
        ImGui::TextDisabled("default = original (60 FPS)");

        // VSync (default off).
        dirty |= ImGui::Checkbox("VSync", &s.vsync);
        ImGui::TextDisabled("default = off");

        ImGui::Spacing();
        if (ImGui::Button("Launch Game", ImVec2(160, 32)))
            doLaunch = true;
        ImGui::SameLine();
        if (ImGui::Button("Save", ImVec2(80, 32)))
        { SaveIni(s); }
        ImGui::End();

        if (!launchErr.empty())
        {
            ImGui::SetNextWindowPos(ImVec2(12, 300));
            ImGui::Begin("##err", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize);
            ImGui::TextColored(ImVec4(1, 0.4f, 0.4f, 1), "%s", launchErr.c_str());
            ImGui::End();
        }
        rlImGuiEnd();
        EndDrawing();

        if (doLaunch)
        {
            doLaunch = false;
            SaveIni(s);
            const std::vector<Resolution> rr = EnumerateResolutions();
            ApplyEnv(s, rr);
            std::string err;
            if (LaunchGame(s, err))
            {
                launchErr.clear();
                // Game launched; close the launcher.
                break;
            }
            else
            {
                launchErr = err;
            }
        }
    }

    if (dirty)
        SaveIni(s);
    rlImGuiShutdown();
    CloseWindow();
}

} // namespace

int main(int argc, char **argv)
{
    Settings s;
    LoadIni(s);

    for (int i = 1; i < argc; ++i)
    {
        const std::string arg = argv[i];
        if (arg == "--selftest")
            return RunSelfTest(s);
        if (arg == "--launch")
            return RunLaunch(s);
    }

    RunGui(s);
    return 0;
}