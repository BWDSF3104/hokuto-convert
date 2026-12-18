#include "runtime/ps2_pad.h"
#include "runtime/ps2_hid_pad_backend.h"
#include "runtime/ps2_controller_map.h"
#include "ps2_host_backend.h"
#include "ps2_log.h"

#include <cstdlib>
#include <cstring>
#include <iomanip>
#include <memory>
#include <string>

namespace
{
    constexpr uint8_t kPadAnalogMarker = 0x73;
    constexpr uint8_t kPadStickCenter = 0x80;

    constexpr uint16_t PAD_LEFT = 0x0080u;
    constexpr uint16_t PAD_DOWN = 0x0040u;
    constexpr uint16_t PAD_RIGHT = 0x0020u;
    constexpr uint16_t PAD_UP = 0x0010u;
    constexpr uint16_t PAD_START = 0x0008u;
    constexpr uint16_t PAD_R3 = 0x0004u;
    constexpr uint16_t PAD_L3 = 0x0002u;
    constexpr uint16_t PAD_SELECT = 0x0001u;
    constexpr uint16_t PAD_SQUARE = 0x8000u;
    constexpr uint16_t PAD_CROSS = 0x4000u;
    constexpr uint16_t PAD_CIRCLE = 0x2000u;
    constexpr uint16_t PAD_TRIANGLE = 0x1000u;
    constexpr uint16_t PAD_R1 = 0x0800u;
    constexpr uint16_t PAD_L1 = 0x0400u;
    constexpr uint16_t PAD_R2 = 0x0200u;
    constexpr uint16_t PAD_L2 = 0x0100u;

    uint16_t scenarioButtonMask(const std::string &name)
    {
        if (name == "UP")
            return PAD_UP;
        if (name == "DOWN")
            return PAD_DOWN;
        if (name == "LEFT")
            return PAD_LEFT;
        if (name == "RIGHT")
            return PAD_RIGHT;
        if (name == "START")
            return PAD_START;
        if (name == "SELECT")
            return PAD_SELECT;
        if (name == "L3")
            return PAD_L3;
        if (name == "R3")
            return PAD_R3;
        if (name == "SQUARE")
            return PAD_SQUARE;
        if (name == "CROSS")
            return PAD_CROSS;
        if (name == "CIRCLE")
            return PAD_CIRCLE;
        if (name == "TRIANGLE")
            return PAD_TRIANGLE;
        if (name == "L1")
            return PAD_L1;
        if (name == "R1")
            return PAD_R1;
        if (name == "L2")
            return PAD_L2;
        if (name == "R2")
            return PAD_R2;
        return 0u;
    }

    std::string scenarioButtonNames(const std::vector<PSPadBackend::ScenarioItem> &items, uint64_t vblank)
    {
        std::string out;
        for (const auto &item : items)
        {
            if (vblank < item.startVblank || vblank >= item.startVblank + item.durationVblank)
            {
                continue;
            }
            if (!out.empty())
            {
                out += ",";
            }
            out += item.buttonName;
        }
        return out;
    }
}

PSPadBackend::PSPadBackend()
    : m_hidEnabled(ps2_log::hid_pad_backend_enabled()),
      m_forceKeyboard(ps2_log::pad_force_keyboard_enabled()),
      m_hidBackend(std::make_unique<PSPadHidBackend>())
{
    // Outlook 3: warm the controller map once at construction so the load is
    // logged before the first pad poll and the HID backend never pays the
    // lazy-init cost mid-run. PS2X_CONTROLLER_MAP_DUMP=1 additionally logs
    // the full effective binding table (verification aid).
    const hokuto_input::ControllerMap &map = hokuto_input::EffectiveControllerMap();
    int bound = 0;
    for (int i = 0; i < hokuto_input::kPs2ButtonCount; ++i)
    {
        if (!map.bindings[i].empty())
            ++bound;
    }
    RUNTIME_LOG("[pad-map] status=loaded source=" << map.source
                                                  << " bound=" << bound
                                                  << "/" << hokuto_input::kPs2ButtonCount << "\n");
    const char *dump = std::getenv("PS2X_CONTROLLER_MAP_DUMP");
    if (dump != nullptr && dump[0] != '\0' && dump[0] != '0')
    {
        for (int i = 0; i < hokuto_input::kPs2ButtonCount; ++i)
        {
            RUNTIME_LOG("[pad-map] button=" << hokuto_input::kPs2Buttons[i].name
                                            << " bindings=" << hokuto_input::FormatBindings(map, i) << "\n");
        }
    }
}

PSPadBackend::~PSPadBackend() = default;

void PSPadBackend::setCurrentVblank(uint64_t vblank)
{
    m_currentVblank = vblank;
}

PSPadBackend::DiagState PSPadBackend::diagState() const
{
    DiagState state;
    state.readCount = m_readCount;
    state.lastBtns = m_lastBtns;
    state.hidEnabled = m_hidEnabled;
    state.hidBackendAlive = (m_hidBackend != nullptr);
    return state;
}

void PSPadBackend::setAutoOpMask(uint16_t mask, bool active)
{
    // Release store pairs with the acquire load in readState so the guest
    // thread never observes active=true with a stale mask.
    m_autoOpMask.store(mask, std::memory_order_release);
    m_autoOpActive.store(active, std::memory_order_release);
}

void PSPadBackend::setInjectedMask(uint16_t mask, bool active)
{
    // Same release/acquire pairing as setAutoOpMask (ggpo-rollback-design §14.2).
    m_injectedMask.store(mask, std::memory_order_release);
    m_injectedActive.store(active, std::memory_order_release);
}

void PSPadBackend::setInjectedMaskP2(uint16_t mask, bool active)
{
    // Same release/acquire pairing as setInjectedMask (item 1, 2026-12-14).
    m_injectedMaskP2.store(mask, std::memory_order_release);
    m_injectedP2Active.store(active, std::memory_order_release);
}

bool PSPadBackend::readHidDirect(int port, uint16_t &btns)
{
    // Real-controller online local input (2026-12-14): bypasses the readState
    // priority chain (injected > auto-op > scenario > hid > keyboard) and reads
    // the SDL GameController backend directly, because in online/step mode
    // readState is injection-driven and never reaches its HID branch. The
    // returned mask uses the same active-low representation as readState's
    // btns and the injected masks, so it is a drop-in local-input value.
    btns = 0xFFFFu;
    if (!m_hidEnabled || !m_hidBackend)
    {
        return false;
    }
    std::string identity;
    int controllerCount = 0;
    uint8_t rx = 0x80;
    uint8_t ry = 0x80;
    uint8_t lx = 0x80;
    uint8_t ly = 0x80;
    return m_hidBackend->readController(port, btns, rx, ry, lx, ly, identity, controllerCount);
}

bool PSPadBackend::parseScenario()
{
    m_scenarioParsed = true;
    const char *pattern = std::getenv("PS2X_INPUT_SCENARIO");
    if (!pattern || pattern[0] == '\0')
    {
        m_scenarioEnabled = false;
        return false;
    }

    const char *timing = std::getenv("PS2X_INPUT_SCENARIO_TIMING");
    if (timing && timing[0] != '\0' && std::string(timing) != "vblank")
    {
        RUNTIME_LOG("[input-scenario] status=unsupported_timing timing=" << timing << "\n");
        m_scenarioEnabled = false;
        return false;
    }

    std::string patternText(pattern);
    if (!patternText.empty() && patternText.front() == '"' && patternText.back() == '"')
    {
        patternText.erase(0, 1);
        patternText.pop_back();
    }

    m_scenarioPattern = patternText;
    m_scenarioItems.clear();
    const char *p = m_scenarioPattern.c_str();
    int invalid = 0;
    while (*p != '\0')
    {
        char *end = nullptr;
        const uint64_t startVblank = std::strtoull(p, &end, 10);
        if (!end || *end != ':')
        {
            ++invalid;
            break;
        }

        p = end + 1;
        const char *buttonStart = p;
        while (*p != '\0' && *p != ':' && *p != '|')
        {
            ++p;
        }
        if (*p != ':')
        {
            ++invalid;
            break;
        }

        const std::string buttonName(buttonStart, static_cast<size_t>(p - buttonStart));
        ++p;

        const uint64_t durationVblank = std::strtoull(p, &end, 10);
        if (!end || durationVblank == 0u)
        {
            ++invalid;
            break;
        }
        p = end;

        const uint16_t buttonMask = scenarioButtonMask(buttonName);
        if (buttonMask == 0u || durationVblank == 0u)
        {
            ++invalid;
            continue;
        }

        ScenarioItem item;
        item.startVblank = startVblank;
        item.durationVblank = durationVblank;
        item.buttonMask = buttonMask;
        item.buttonName = buttonName;
        m_scenarioItems.push_back(item);

        if (*p == '|')
        {
            ++p;
        }
    }

    m_scenarioEnabled = !m_scenarioItems.empty();
    RUNTIME_LOG("[input-scenario] status=parse pattern=" << m_scenarioPattern
                                                        << " entries=" << m_scenarioItems.size()
                                                        << " invalid=" << invalid
                                                        << "\n");
    return m_scenarioEnabled;
}

// Diagnostic log cap for scenario mask changes. Raised from 32 so verification
// runs capture every injection (a 200-entry pattern yields ~400 changes); the
// mask application itself was never capped, only the log was.
static constexpr uint32_t kScenarioLogMax = 4096u;

// Same rationale for the auto-op mask-application log: verification runs need
// every injection visible. Auto-op only ever emits START in v1, so the volume
// is one line per press/release edge.
static constexpr uint32_t kAutoOpLogMax = 4096u;

void PSPadBackend::updateScenario()
{
    uint16_t nextMask = 0xFFFFu;
    for (const auto &item : m_scenarioItems)
    {
        if (m_currentVblank >= item.startVblank &&
            m_currentVblank < item.startVblank + item.durationVblank)
        {
            nextMask = static_cast<uint16_t>(nextMask & ~item.buttonMask);
        }
    }

    if (nextMask != m_scenarioMask && m_scenarioLogCount < kScenarioLogMax)
    {
        ++m_scenarioLogCount;
        RUNTIME_LOG("[input-scenario] status=change vblank=" << m_currentVblank
                                                            << " old_mask=0x" << std::hex << static_cast<unsigned>(m_scenarioMask)
                                                            << " new_mask=0x" << static_cast<unsigned>(nextMask)
                                                            << std::dec
                                                            << " buttons=" << scenarioButtonNames(m_scenarioItems, m_currentVblank)
                                                            << "\n");
    }
    m_scenarioMask = nextMask;
}

uint16_t PSPadBackend::scenarioButtons() const
{
    return m_scenarioMask;
}

void PSPadBackend::logRead(int port, int slot, const char *source, uint16_t btns, bool changed)
{
    if (!ps2_log::pad_read_diag_enabled())
    {
        return;
    }
    const bool periodic = (m_readCount % 256u) == 0u;
    if (!changed && !periodic)
    {
        return;
    }
    if (m_readLogCount >= 128u)
    {
        return;
    }

    ++m_readLogCount;
    const uint16_t pressed = static_cast<uint16_t>(~btns & 0xFFFFu);
    const int controllerCount = m_hidBackend ? m_hidBackend->controllerCount() : 0;
    RUNTIME_LOG("[padread] vblank=" << m_currentVblank
                                   << " port=" << port
                                   << " slot=" << slot
                                   << " source=" << source
                                   << " btns=0x" << std::hex << static_cast<unsigned>(btns)
                                   << " pressed=0x" << static_cast<unsigned>(pressed)
                                   << std::dec
                                   << " read=" << m_readCount
                                   << " controllers=" << controllerCount
                                   << "\n");
}

bool PSPadBackend::readState(int port, int slot, uint8_t *data, size_t size)
{
    if (!data || size < 32)
        return false;

    std::memset(data, 0, 32);
    data[0] = 0x01;
    data[1] = kPadAnalogMarker;
    data[2] = 0xFF;
    data[3] = 0xFF;
    data[4] = data[5] = data[6] = data[7] = kPadStickCenter;

    if (!m_scenarioParsed)
    {
        parseScenario();
    }

    if (m_hidEnabled && m_hidBackend)
    {
        static bool initLogged = false;
        if (!initLogged)
        {
            initLogged = true;
            RUNTIME_LOG("[pad-hid] status=init initialized=" << (m_hidBackend->initialized() ? 1 : 0)
                                                            << " controllers=" << m_hidBackend->controllerCount()
                                                            << "\n");
        }
    }

    uint16_t btns = 0xFFFFu;
    uint8_t rx = kPadStickCenter;
    uint8_t ry = kPadStickCenter;
    uint8_t lx = kPadStickCenter;
    uint8_t ly = kPadStickCenter;
    const char *source = "keyboard";

    if (m_injectedActive.load(std::memory_order_acquire))
    {
        // Determinism step injection (ggpo-rollback-design §14.2): frame-locked
        // logical input takes top priority. step() drives this. Per-port (item 1,
        // 2026-12-14): port 1 (P2) uses the P2 override when armed; port 0 (P1)
        // and disarmed port 1 use the global mask (legacy single-mask behavior).
        btns = (port == 1 && m_injectedP2Active.load(std::memory_order_acquire))
                   ? m_injectedMaskP2.load(std::memory_order_relaxed)
                   : m_injectedMask.load(std::memory_order_relaxed);
        source = "injected";
    }
    else if (m_autoOpActive.load(std::memory_order_acquire))
    {
        // Auto-op closed loop (v1, 2026-12-08): a trusted scene action is
        // present, so the auto-op mask takes priority over the scenario mask.
        // While auto-op is inactive (attract/battle observation or untrusted
        // detection) the existing path below runs unchanged, so scenario
        // injection during attract is not killed. Single-mask limitation kept
        // as in v1: the same mask is returned for every port.
        btns = m_autoOpMask.load(std::memory_order_relaxed);
        source = "auto-op";
        if (btns != m_autoOpLastLoggedMask && m_autoOpLogCount < kAutoOpLogMax)
        {
            ++m_autoOpLogCount;
            RUNTIME_LOG("[auto-op] status=apply vblank=" << m_currentVblank
                                                         << " port=" << port
                                                         << " old_mask=0x" << std::hex << static_cast<unsigned>(m_autoOpLastLoggedMask)
                                                         << " new_mask=0x" << static_cast<unsigned>(btns)
                                                         << std::dec
                                                         << " buttons=" << (((btns & PAD_START) == 0u) ? "START" : "idle")
                                                         << "\n");
        }
        m_autoOpLastLoggedMask = btns;
    }
    else if (m_scenarioEnabled)
    {
        updateScenario();
        btns = scenarioButtons();
        source = "scenario";
    }
    else if (m_hidEnabled && !m_forceKeyboard && m_hidBackend)
    {
        std::string identity;
        int controllerCount = 0;
        if (m_hidBackend->readController(port, btns, rx, ry, lx, ly, identity, controllerCount))
        {
            source = "hid";
            if (m_hidIdentityLogCount < 8u)
            {
                ++m_hidIdentityLogCount;
                RUNTIME_LOG("[pad-hid] status=poll port=" << port
                                                          << " controllers=" << controllerCount
                                                          << " identity=" << identity
                                                          << " btns=0x" << std::hex << static_cast<unsigned>(btns)
                                                          << std::dec
                                                          << "\n");
            }
        }
        else if (port > 0)
        {
            // No physical controller is mapped to this port (e.g. P2 with only
            // one pad attached). Report it idle/disconnected for this port and
            // do NOT fall through to the raylib gamepad/keyboard path below:
            // that path reads the same host device the HID backend already uses
            // for P1 and would re-introduce the P1->P2 mirror this removes.
            source = "disconnected";
        }
    }

    if (source == "keyboard")
    {
        constexpr int kGamepad = 0;
        const bool useGamepad = !m_forceKeyboard && IsGamepadAvailable(kGamepad);
        auto clearBit = [&btns](uint16_t mask)
        { btns &= ~mask; };

        if (useGamepad)
        {
            if (IsGamepadButtonDown(kGamepad, GAMEPAD_BUTTON_LEFT_FACE_UP))
                clearBit(PAD_UP);
            if (IsGamepadButtonDown(kGamepad, GAMEPAD_BUTTON_LEFT_FACE_DOWN))
                clearBit(PAD_DOWN);
            if (IsGamepadButtonDown(kGamepad, GAMEPAD_BUTTON_LEFT_FACE_LEFT))
                clearBit(PAD_LEFT);
            if (IsGamepadButtonDown(kGamepad, GAMEPAD_BUTTON_LEFT_FACE_RIGHT))
                clearBit(PAD_RIGHT);
            if (IsGamepadButtonDown(kGamepad, GAMEPAD_BUTTON_RIGHT_FACE_DOWN))
                clearBit(PAD_CROSS);
            if (IsGamepadButtonDown(kGamepad, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT))
                clearBit(PAD_CIRCLE);
            if (IsGamepadButtonDown(kGamepad, GAMEPAD_BUTTON_RIGHT_FACE_LEFT))
                clearBit(PAD_SQUARE);
            if (IsGamepadButtonDown(kGamepad, GAMEPAD_BUTTON_RIGHT_FACE_UP))
                clearBit(PAD_TRIANGLE);
            if (IsGamepadButtonDown(kGamepad, GAMEPAD_BUTTON_LEFT_TRIGGER_1))
                clearBit(PAD_L1);
            if (IsGamepadButtonDown(kGamepad, GAMEPAD_BUTTON_RIGHT_TRIGGER_1))
                clearBit(PAD_R1);
            if (IsGamepadButtonDown(kGamepad, GAMEPAD_BUTTON_LEFT_TRIGGER_2))
                clearBit(PAD_L2);
            if (IsGamepadButtonDown(kGamepad, GAMEPAD_BUTTON_RIGHT_TRIGGER_2))
                clearBit(PAD_R2);
            if (IsGamepadButtonDown(kGamepad, GAMEPAD_BUTTON_MIDDLE_RIGHT))
                clearBit(PAD_START);
            if (IsGamepadButtonDown(kGamepad, GAMEPAD_BUTTON_MIDDLE_LEFT))
                clearBit(PAD_SELECT);
            if (IsGamepadButtonDown(kGamepad, GAMEPAD_BUTTON_LEFT_THUMB))
                clearBit(PAD_L3);
            if (IsGamepadButtonDown(kGamepad, GAMEPAD_BUTTON_RIGHT_THUMB))
                clearBit(PAD_R3);

            float axisX = GetGamepadAxisMovement(kGamepad, GAMEPAD_AXIS_LEFT_X);
            float axisY = GetGamepadAxisMovement(kGamepad, GAMEPAD_AXIS_LEFT_Y);
            float axisRx = GetGamepadAxisMovement(kGamepad, GAMEPAD_AXIS_RIGHT_X);
            float axisRy = GetGamepadAxisMovement(kGamepad, GAMEPAD_AXIS_RIGHT_Y);
            lx = static_cast<uint8_t>(128 + axisX * 127);
            ly = static_cast<uint8_t>(128 + axisY * 127);
            rx = static_cast<uint8_t>(128 + axisRx * 127);
            ry = static_cast<uint8_t>(128 + axisRy * 127);
        }
        else
        {
            auto clearIfDown = [&](int key, uint16_t mask)
            {
                if (IsKeyDown(key))
                {
                    clearBit(mask);
                }
            };

            if (IsKeyDown(KEY_UP) || IsKeyDown(KEY_W))
                clearBit(PAD_UP);
            if (IsKeyDown(KEY_DOWN) || IsKeyDown(KEY_S))
                clearBit(PAD_DOWN);
            if (IsKeyDown(KEY_LEFT) || IsKeyDown(KEY_A))
                clearBit(PAD_LEFT);
            if (IsKeyDown(KEY_RIGHT) || IsKeyDown(KEY_D))
                clearBit(PAD_RIGHT);
            clearIfDown(KEY_X, PAD_CROSS);
            clearIfDown(KEY_SPACE, PAD_CROSS);
            clearIfDown(KEY_C, PAD_CIRCLE);
            clearIfDown(KEY_ESCAPE, PAD_CIRCLE);
            clearIfDown(KEY_Z, PAD_SQUARE);
            clearIfDown(KEY_KP_0, PAD_SQUARE);
            clearIfDown(KEY_V, PAD_TRIANGLE);
            clearIfDown(KEY_KP_1, PAD_TRIANGLE);
            clearIfDown(KEY_Q, PAD_L1);
            clearIfDown(KEY_E, PAD_R1);
            clearIfDown(KEY_LEFT_SHIFT, PAD_L2);
            clearIfDown(KEY_RIGHT_SHIFT, PAD_R2);
            clearIfDown(KEY_ENTER, PAD_START);
            clearIfDown(KEY_TAB, PAD_SELECT);
        }
    }

    data[2] = static_cast<uint8_t>(btns & 0xFF);
    data[3] = static_cast<uint8_t>(btns >> 8);
    data[4] = rx;
    data[5] = ry;
    data[6] = lx;
    data[7] = ly;

    ++m_readCount;
    const bool changed = btns != m_lastBtns;
    logRead(port, slot, source, btns, changed);
    m_lastBtns = btns;
    return true;
}
