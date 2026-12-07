#include "runtime/ps2_controller_map.h"

#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace hokuto_input
{

const Ps2ButtonDef kPs2Buttons[kPs2ButtonCount] = {
    // Canonical UI order: D-Pad, face buttons, shoulders/triggers, meta.
    {"UP", "D-Pad Up", 0x0010u},
    {"DOWN", "D-Pad Down", 0x0040u},
    {"LEFT", "D-Pad Left", 0x0080u},
    {"RIGHT", "D-Pad Right", 0x0020u},
    {"SQUARE", "Square", 0x8000u},
    {"CROSS", "Cross", 0x4000u},
    {"CIRCLE", "Circle", 0x2000u},
    {"TRIANGLE", "Triangle", 0x1000u},
    {"L1", "L1", 0x0400u},
    {"R1", "R1", 0x0800u},
    {"L2", "L2", 0x0100u},
    {"R2", "R2", 0x0200u},
    {"SELECT", "Select", 0x0001u},
    {"START", "Start", 0x0008u},
    {"L3", "L3", 0x0002u},
    {"R3", "R3", 0x0004u},
};

const HostInputDef kHostInputs[kHostInputCount] = {
    {"DPAD_UP", "DPad Up"},
    {"DPAD_DOWN", "DPad Down"},
    {"DPAD_LEFT", "DPad Left"},
    {"DPAD_RIGHT", "DPad Right"},
    {"A", "A"},
    {"B", "B"},
    {"X", "X"},
    {"Y", "Y"},
    {"L1", "L1"},
    {"R1", "R1"},
    {"L2", "L2 (Trigger)"},
    {"R2", "R2 (Trigger)"},
    {"L3", "L3 (Stick)"},
    {"R3", "R3 (Stick)"},
    {"SELECT", "Select"},
    {"START", "Start"},
    // Analog stick directions (digital: pressed while the stick is deflected
    // past the deadzone in that direction). These make the sticks usable as
    // button sources (e.g. L-Stick -> D-Pad) in games that never read analog.
    {"LSTICK_UP", "L-Stick Up"},
    {"LSTICK_DOWN", "L-Stick Down"},
    {"LSTICK_LEFT", "L-Stick Left"},
    {"LSTICK_RIGHT", "L-Stick Right"},
    {"RSTICK_UP", "R-Stick Up"},
    {"RSTICK_DOWN", "R-Stick Down"},
    {"RSTICK_LEFT", "R-Stick Left"},
    {"RSTICK_RIGHT", "R-Stick Right"},
};

namespace
{

std::string Trim(const std::string &s)
{
    const size_t a = s.find_first_not_of(" \t\r\n");
    const size_t b = s.find_last_not_of(" \t\r\n");
    return (a == std::string::npos) ? std::string() : s.substr(a, b - a + 1);
}

std::string ToUpper(const std::string &s)
{
    std::string out(s);
    for (char &c : out)
    {
        c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    }
    return out;
}

bool FileExists(const std::string &path)
{
    std::error_code ec;
    return std::filesystem::is_regular_file(path, ec);
}

// Default bindings: button index (kPs2Buttons order) -> host token.
// Mirrors the pre-Outlook-3 hardcoded mapping in ps2_hid_pad_backend.cpp.
const char *DefaultTokenForButton(int buttonIndex)
{
    static const char *const kTokens[kPs2ButtonCount] = {
        "DPAD_UP",  // UP
        "DPAD_DOWN", // DOWN
        "DPAD_LEFT", // LEFT
        "DPAD_RIGHT", // RIGHT
        "X",        // SQUARE
        "A",        // CROSS
        "B",        // CIRCLE
        "Y",        // TRIANGLE
        "L1",       // L1
        "R1",       // R1
        "L2",       // L2 (trigger axis)
        "R2",       // R2 (trigger axis)
        "SELECT",   // SELECT (SDL Back)
        "START",    // START
        "L3",       // L3 (left stick click)
        "R3",       // R3 (right stick click)
    };
    if (buttonIndex < 0 || buttonIndex >= kPs2ButtonCount)
        return nullptr;
    return kTokens[buttonIndex];
}

} // namespace

int Ps2ButtonIndexByName(const std::string &name)
{
    const std::string upper = ToUpper(Trim(name));
    for (int i = 0; i < kPs2ButtonCount; ++i)
    {
        if (upper == ToUpper(kPs2Buttons[i].name))
            return i;
    }
    return -1;
}

int HostInputIndexByToken(const std::string &token)
{
    const std::string upper = ToUpper(Trim(token));
    for (int i = 0; i < kHostInputCount; ++i)
    {
        if (upper == ToUpper(kHostInputs[i].token))
            return i;
    }
    return -1;
}

ControllerMap DefaultControllerMap()
{
    ControllerMap map;
    for (int i = 0; i < kPs2ButtonCount; ++i)
    {
        const char *token = DefaultTokenForButton(i);
        if (token != nullptr)
            map.bindings[i].emplace_back(token);
    }
    map.source = "defaults";
    return map;
}

namespace
{

// A parse failure discards the partially parsed file: the caller always gets
// the pure built-in default map plus a readable reason.
ControllerMap DefaultsParseError(const std::string &path, const std::string &err)
{
    ControllerMap map = DefaultControllerMap();
    map.source = "defaults (parse error in " + path + ": " + err + ")";
    return map;
}

} // namespace

ControllerMap ParseControllerMapFile(const std::string &path, std::string &err)
{
    err.clear();

    std::ifstream in(path);
    if (!in)
    {
        err = "cannot open file";
        ControllerMap map = DefaultControllerMap();
        map.source = "defaults (cannot open file: " + path + ")";
        return map;
    }

    ControllerMap map = DefaultControllerMap();
    bool inGamepadSection = false;
    std::string line;
    int lineNo = 0;
    while (std::getline(in, line))
    {
        ++lineNo;
        std::string text = Trim(line);
        if (text.empty() || text[0] == '#' || text[0] == ';')
            continue;

        if (text[0] == '[')
        {
            const size_t close = text.find(']');
            if (close == std::string::npos)
            {
                err = "malformed section header at line " + std::to_string(lineNo);
                return DefaultsParseError(path, err);
            }
            const std::string section = ToUpper(Trim(text.substr(1, close - 1)));
            if (section != "GAMEPAD")
            {
                err = "unsupported section '" + Trim(text.substr(1, close - 1)) + "' at line " + std::to_string(lineNo);
                return DefaultsParseError(path, err);
            }
            inGamepadSection = true;
            continue;
        }

        const size_t eq = text.find('=');
        if (eq == std::string::npos)
        {
            err = "malformed line at line " + std::to_string(lineNo);
            return DefaultsParseError(path, err);
        }
        if (!inGamepadSection)
        {
            err = "key '" + Trim(text.substr(0, eq)) + "' outside [gamepad] at line " + std::to_string(lineNo);
            return DefaultsParseError(path, err);
        }

        const std::string key = Trim(text.substr(0, eq));
        const int button = Ps2ButtonIndexByName(key);
        if (button < 0)
        {
            err = "unknown PS2 button '" + key + "' at line " + std::to_string(lineNo);
            return DefaultsParseError(path, err);
        }

        std::vector<std::string> tokens;
        const std::string value = Trim(text.substr(eq + 1));
        if (value != "-" && !value.empty())
        {
            std::stringstream ss(value);
            std::string item;
            while (std::getline(ss, item, ','))
            {
                const std::string token = Trim(item);
                if (token.empty() || token == "-")
                    continue;
                if (HostInputIndexByToken(token) < 0)
                {
                    err = "unknown host input '" + token + "' for button '" + key + "' at line " + std::to_string(lineNo);
                    return DefaultsParseError(path, err);
                }
                tokens.push_back(ToUpper(token));
            }
        }
        map.bindings[button] = std::move(tokens);
    }

    map.source = "file:" + path;
    return map;
}

bool SaveControllerMapFile(const ControllerMap &map, const std::string &path, std::string &err)
{
    err.clear();
    std::error_code ec;
    const std::filesystem::path target(path);
    const std::filesystem::path parent = target.parent_path();
    if (!parent.empty())
    {
        std::filesystem::create_directories(parent, ec);
        if (ec && !std::filesystem::is_directory(parent))
        {
            err = "cannot create directory '" + parent.string() + "'";
            return false;
        }
    }

    std::ofstream out(target, std::ios::trunc);
    if (!out)
    {
        err = "cannot open file for writing";
        return false;
    }

    out << "# Hokuto no Ken - controller map (Outlook 3)\n";
    out << "# PS2 button <- host gamepad input. One line per PS2 button:\n";
    out << "#   <PS2_BUTTON> = <HOST_TOKEN>[, <HOST_TOKEN>...]\n";
    out << "# '-' or empty = unbound (button never presses). Multiple tokens = OR.\n";
    out << "# PS2 buttons: UP DOWN LEFT RIGHT SQUARE CROSS CIRCLE TRIANGLE L1 R1 L2 R2 SELECT START L3 R3\n";
    out << "# Host tokens: DPAD_UP DPAD_DOWN DPAD_LEFT DPAD_RIGHT A B X Y L1 R1 L2 R2 L3 R3 SELECT START\n";
    out << "#              LSTICK_UP LSTICK_DOWN LSTICK_LEFT LSTICK_RIGHT RSTICK_UP RSTICK_DOWN RSTICK_LEFT RSTICK_RIGHT\n";
    out << "# (L2/R2 are the trigger axes: pressed when fully pulled. LSTICK_*/RSTICK_* are the\n";
    out << "#  stick directions: pressed while deflected past the deadzone. Token names follow the\n";
    out << "#  SDL_GameController layout; SELECT is the Back/View button.)\n";
    out << "# Buttons missing from this file keep the built-in default binding.\n";
    out << "# The runner loads this file at startup (env PS2X_CONTROLLER_MAP overrides).\n";
    out << "[gamepad]\n";
    for (int i = 0; i < kPs2ButtonCount; ++i)
    {
        out << kPs2Buttons[i].name << " = ";
        if (map.bindings[i].empty())
        {
            out << "-";
        }
        else
        {
            for (size_t t = 0; t < map.bindings[i].size(); ++t)
            {
                if (t > 0)
                    out << ", ";
                out << map.bindings[i][t];
            }
        }
        out << "\n";
    }

    if (!out)
    {
        err = "write failed";
        return false;
    }
    return true;
}

std::string DefaultConfigPath()
{
    return "runner_config/controller_map.ini";
}

ControllerMap LoadControllerMap(const std::string &envPath, std::string &status)
{
    if (!envPath.empty())
    {
        if (FileExists(envPath))
        {
            std::string err;
            ControllerMap map = ParseControllerMapFile(envPath, err);
            status = map.source;
            return map;
        }
        status = "defaults (config file not found: " + envPath + ")";
        ControllerMap map = DefaultControllerMap();
        map.source = status;
        return map;
    }

    const std::string defaultPath = DefaultConfigPath();
    if (FileExists(defaultPath))
    {
        std::string err;
        ControllerMap map = ParseControllerMapFile(defaultPath, err);
        status = map.source;
        return map;
    }
    status = "defaults (no config file at " + defaultPath + ")";
    ControllerMap map = DefaultControllerMap();
    map.source = status;
    return map;
}

const ControllerMap &EffectiveControllerMap()
{
    static const ControllerMap map = []()
    {
        const char *env = std::getenv("PS2X_CONTROLLER_MAP");
        const std::string envPath = (env != nullptr) ? std::string(env) : std::string();
        std::string status;
        return LoadControllerMap(envPath, status);
    }();
    return map;
}

std::string FormatBindings(const ControllerMap &map, int buttonIndex)
{
    if (buttonIndex < 0 || buttonIndex >= kPs2ButtonCount)
        return "?";
    if (map.bindings[buttonIndex].empty())
        return "unbound";
    std::string out;
    for (size_t i = 0; i < map.bindings[buttonIndex].size(); ++i)
    {
        if (i > 0)
            out += ", ";
        out += map.bindings[buttonIndex][i];
    }
    return out;
}

} // namespace hokuto_input