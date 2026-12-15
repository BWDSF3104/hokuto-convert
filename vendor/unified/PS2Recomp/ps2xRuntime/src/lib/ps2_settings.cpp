#include "runtime/ps2_settings.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <string>

namespace hokuto_config
{
namespace
{
    enum class ValueType
    {
        Int,
        Bool,
        String
    };

    struct KeyDef
    {
        const char *section;
        const char *friendly;
        const char *env;
        ValueType type;
    };

    // User-facing settings surface. Diagnostic / development environment
    // variables (R004 dispatch, determinism, phase timing, online capture,
    // PCSX2GS DLL paths, seed logging, etc.) are intentionally excluded; they
    // remain environment-only. The [nat] section maps the five NAT-traversal
    // variables read by ggpo_nat.cpp configFromEnv(); the default mode off
    // keeps the direct-peer behavior unchanged.
    const KeyDef kKeys[] = {
        // [session] -- GGPO online session
        { "session",    "mode",                 "PS2X_GGPO_MODE",                 ValueType::String },
        { "session",    "peer",                 "PS2X_GGPO_PEER",                 ValueType::String },
        { "session",    "seat",                 "PS2X_GGPO_SEAT",                 ValueType::Int    },
        { "session",    "port",                 "PS2X_GGPO_PORT",                 ValueType::Int    },
        { "session",    "frame_delay",          "PS2X_GGPO_FRAME_DELAY",          ValueType::Int    },
        { "session",    "target_frames",        "PS2X_GGPO_TARGET_FRAMES",        ValueType::Int    },
        { "session",    "online_target_frames", "PS2X_GGPO_ONLINE_TARGET_FRAMES", ValueType::Int    },
        { "session",    "connect_timeout_ms",   "PS2X_GGPO_CONNECT_TIMEOUT_MS",   ValueType::Int    },
        { "session",    "peer_wait_sleep_ms",   "PS2X_PEER_WAIT_SLEEP_MS",        ValueType::Int    },
        { "session",    "session_at",           "PS2X_ONLINE_SESSION_AT",         ValueType::Int    },
        { "session",    "nav",                  "PS2X_ONLINE_NAV",                ValueType::String },
        // [charselect] -- character-select synchronization
        { "charselect", "sync",                 "PS2X_ONLINE_CHARSELECT_SYNC",    ValueType::Bool   },
        { "charselect", "port",                 "PS2X_ONLINE_CHARSELECT_PORT",    ValueType::Int    },
        { "charselect", "peer",                 "PS2X_ONLINE_CHARSELECT_PEER",    ValueType::String },
        { "charselect", "delay",                "PS2X_ONLINE_CHARSELECT_DELAY",   ValueType::Int    },
        // [nat] -- NAT traversal (rendezvous/relay resolution; ggpo_nat.cpp)
        { "nat",        "mode",               "PS2X_GGPO_NAT",                    ValueType::String },
        { "nat",        "server",             "PS2X_GGPO_NAT_SERVER",             ValueType::String },
        { "nat",        "room",               "PS2X_GGPO_ROOM",                   ValueType::String },
        { "nat",        "punch_timeout_ms",   "PS2X_GGPO_PUNCH_TIMEOUT_MS",       ValueType::Int    },
        { "nat",        "resolve_timeout_ms", "PS2X_GGPO_NAT_RESOLVE_TIMEOUT_MS", ValueType::Int    },
        // [input] -- controller / input
        { "input",      "local_input",    "PS2X_ONLINE_LOCAL_INPUT",     ValueType::Bool   },
        { "input",      "pad_vid_pid",    "PS2X_PAD_CONTROLLER_VID_PID", ValueType::String },
        { "input",      "pad_index",      "PS2X_PAD_CONTROLLER_INDEX",   ValueType::Int    },
        { "input",      "controller_map", "PS2X_CONTROLLER_MAP",         ValueType::String },
        // [display] -- window / display
        { "display",    "mode",       "PS2X_DISPLAY_MODE",    ValueType::String },
        { "display",    "width",      "PS2X_DISPLAY_WIDTH",   ValueType::Int    },
        { "display",    "height",     "PS2X_DISPLAY_HEIGHT",  ValueType::Int    },
        { "display",    "window_x",   "PS2X_WINDOW_X",        ValueType::Int    },
        { "display",    "window_y",   "PS2X_WINDOW_Y",        ValueType::Int    },
        { "display",    "target_fps", "PS2X_HOST_TARGET_FPS", ValueType::Int    },
        // [graphics] -- PCSX2 GS backend
        { "graphics",   "scale",   "PS2X_PCSX2GS_SCALE",   ValueType::String },
        { "graphics",   "vsync",   "PS2X_PCSX2GS_VSYNC",   ValueType::Bool   },
        { "graphics",   "stretch", "PS2X_PCSX2GS_STRETCH", ValueType::Bool   },
    };

    std::string Trim(const std::string &s)
    {
        const char *ws = " \t\r\n";
        const size_t b = s.find_first_not_of(ws);
        if (b == std::string::npos)
            return std::string();
        const size_t e = s.find_last_not_of(ws);
        return s.substr(b, e - b + 1);
    }

    std::string ToLower(const std::string &s)
    {
        std::string r = s;
        std::transform(r.begin(), r.end(), r.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return r;
    }

    bool FileExists(const std::string &path)
    {
        std::ifstream f(path);
        return static_cast<bool>(f);
    }

    // Parses a multi-section INI file. Keys are lower-cased for case-insensitive
    // matching against KeyDef::friendly. '#' and ';' start a comment.
    bool ParseIniFile(const std::string &path,
                      std::map<std::string, std::map<std::string, std::string>> &out,
                      std::string &err)
    {
        std::ifstream in(path);
        if (!in)
        {
            err = "cannot open";
            return false;
        }

        std::string line;
        std::string section;
        int lineNo = 0;
        while (std::getline(in, line))
        {
            ++lineNo;
            const size_t comment = line.find_first_of("#;");
            if (comment != std::string::npos)
                line = line.substr(0, comment);
            line = Trim(line);
            if (line.empty())
                continue;

            if (line.front() == '[' && line.back() == ']')
            {
                section = Trim(line.substr(1, line.size() - 2));
                if (section.empty())
                {
                    err = "line " + std::to_string(lineNo) + ": empty section name";
                    return false;
                }
                continue;
            }

            const size_t eq = line.find('=');
            if (eq == std::string::npos)
            {
                err = "line " + std::to_string(lineNo) + ": expected 'key = value'";
                return false;
            }
            const std::string key = Trim(line.substr(0, eq));
            const std::string value = Trim(line.substr(eq + 1));
            if (key.empty())
            {
                err = "line " + std::to_string(lineNo) + ": empty key";
                return false;
            }
            if (section.empty())
            {
                err = "line " + std::to_string(lineNo) + ": key '" + key + "' appears before any [section]";
                return false;
            }
            out[section][ToLower(key)] = value;
        }
        return true;
    }

    bool ValidateValue(ValueType type, const std::string &value, std::string &reason)
    {
        if (value.empty())
        {
            reason = "empty value";
            return false;
        }
        switch (type)
        {
        case ValueType::Int:
        {
            char *end = nullptr;
            std::strtol(value.c_str(), &end, 10);
            if (end == value.c_str() || *end != '\0')
            {
                reason = "not a base-10 integer";
                return false;
            }
            return true;
        }
        case ValueType::Bool:
        {
            const std::string lv = ToLower(value);
            if (lv == "0" || lv == "1" || lv == "true" || lv == "false" ||
                lv == "on" || lv == "off" || lv == "yes" || lv == "no")
                return true;
            reason = "not a boolean (use 0/1, true/false, on/off, yes/no)";
            return false;
        }
        case ValueType::String:
            return true;
        }
        reason = "unknown type";
        return false;
    }

    // Publishes a value into the current process environment so the runner's
    // std::getenv observes it. _putenv_s updates the CRT environment block that
    // backs getenv; SetEnvironmentVariableA alone may not be visible to getenv.
    void SetEnvVar(const std::string &name, const std::string &value)
    {
#ifdef _WIN32
        _putenv_s(name.c_str(), value.c_str());
#else
        setenv(name.c_str(), value.c_str(), 1);
#endif
    }
} // namespace

std::string DefaultConfigPath()
{
    return "runner_config/settings.ini";
}

void LoadSettings()
{
    const std::string path = DefaultConfigPath();
    std::map<std::string, std::map<std::string, std::string>> fileValues;
    const bool haveFile = FileExists(path);

    if (haveFile)
    {
        std::string err;
        if (!ParseIniFile(path, fileValues, err))
        {
            std::printf("[settings] %s: parse error: %s -- ignoring file values\n",
                        path.c_str(), err.c_str());
            fileValues.clear();
        }
    }

    int appliedFromFile = 0;
    int alreadyInEnv = 0;
    int usingDefault = 0;
    int rejected = 0;

    for (const KeyDef &key : kKeys)
    {
        const std::string envName = key.env;
        if (std::getenv(envName.c_str()) != nullptr)
        {
            ++alreadyInEnv;
            continue;
        }

        std::string fileValue;
        bool found = false;
        const auto secIt = fileValues.find(key.section);
        if (secIt != fileValues.end())
        {
            const auto kvIt = secIt->second.find(key.friendly);
            if (kvIt != secIt->second.end())
            {
                fileValue = kvIt->second;
                found = true;
            }
        }

        if (!found || fileValue.empty())
        {
            ++usingDefault;
            continue;
        }

        std::string reason;
        if (!ValidateValue(key.type, fileValue, reason))
        {
            std::printf("[settings] %s.%s: rejected '%s' (%s) -- using runner default\n",
                        key.section, key.friendly, fileValue.c_str(), reason.c_str());
            ++rejected;
            continue;
        }

        SetEnvVar(envName, fileValue);
        std::printf("[settings] %s.%s = %s (from file)\n",
                    key.section, key.friendly, fileValue.c_str());
        ++appliedFromFile;
    }

    std::printf("[settings] %s: %d applied from file, %d already in env, %d default, %d rejected\n",
                haveFile ? path.c_str() : "(no settings.ini; using runner defaults)",
                appliedFromFile, alreadyInEnv, usingDefault, rejected);
}

} // namespace hokuto_config