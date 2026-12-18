#ifndef PS2_PAD_H
#define PS2_PAD_H

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

class PSPadHidBackend;

class PSPadBackend
{
public:
    PSPadBackend();
    ~PSPadBackend();

    PSPadBackend(const PSPadBackend &) = delete;
    PSPadBackend &operator=(const PSPadBackend &) = delete;

    struct ScenarioItem
    {
        uint64_t startVblank = 0;
        uint64_t durationVblank = 0;
        uint16_t buttonMask = 0;
        std::string buttonName;
    };

    bool readState(int port, int slot, uint8_t *data, size_t size);
    void setCurrentVblank(uint64_t vblank);

    // Determinism diagnostics (2026-12-09): snapshot of backend state that is
    // not part of any save/restore path, for the D1 host-state probe.
    struct DiagState
    {
        uint32_t readCount = 0;
        uint16_t lastBtns = 0xFFFFu;
        bool hidEnabled = false;
        bool hidBackendAlive = false;
    };
    DiagState diagState() const;

    // Auto-op (closed-loop) mask injection, v1 (2026-12-08). The host loop
    // writes the mask at the R013 vblank sample point while readState runs on
    // the IOP/guest thread, so the pair is exchanged through atomics (release
    // store / acquire load). When active, the auto-op mask takes priority over
    // the scenario mask; when inactive (attract/battle observation or untrusted
    // detection), the existing scenario/HID/keyboard path is used unchanged.
    void setAutoOpMask(uint16_t mask, bool active);
    // Determinism step injection (ggpo-rollback-design §14.2): frame-locked
    // logical input, top priority over auto-op/scenario/hid/keyboard in readState.
    void setInjectedMask(uint16_t mask, bool active);
    // Per-port injection (item 1, 2026-12-14): P2 (pad port 1) override for
    // 2-player GGPO sessions. Active -> port 1 reads this mask; inactive ->
    // port 1 falls back to the global injected mask (legacy single-mask).
    void setInjectedMaskP2(uint16_t mask, bool active);

    // Direct HID read bypassing the readState injection/scenario priority
    // (real-controller online local input, 2026-12-14). Returns the active-low
    // button mask of `port` from the SDL GameController backend (same mask
    // representation as the injected masks and as readState's `btns`). Used by
    // the online local-input provider, where readState itself is injection-
    // driven and would never reach the HID branch. Returns false when the HID
    // backend is disabled/uninitialized or no device is mapped to `port`
    // (caller then fails safe to released). Thread note: call from the thread
    // that owns the backend (online loop thread); it pumps SDL events.
    bool readHidDirect(int port, uint16_t &btns);

private:
    bool parseScenario();
    void updateScenario();
    void logRead(int port, int slot, const char *source, uint16_t btns, bool changed);
    uint16_t scenarioButtons() const;

    uint64_t m_currentVblank = 0;
    uint32_t m_readCount = 0;
    uint16_t m_lastBtns = 0xFFFFu;
    uint16_t m_scenarioMask = 0xFFFFu;
    uint32_t m_readLogCount = 0;
    uint32_t m_scenarioLogCount = 0;
    uint32_t m_hidIdentityLogCount = 0;

    // Auto-op state is written by the host loop and read by readState on the
    // IOP/guest thread; the mask/active pair uses atomics, the two counters
    // below are readState-private (single IOP thread) like m_readLogCount.
    std::atomic<uint16_t> m_autoOpMask{0xFFFFu};
    std::atomic<bool> m_autoOpActive{false};
    uint16_t m_autoOpLastLoggedMask = 0xFFFFu;
    uint32_t m_autoOpLogCount = 0;
    std::atomic<uint16_t> m_injectedMask{0xFFFFu};
    std::atomic<bool> m_injectedActive{false};
    std::atomic<uint16_t> m_injectedMaskP2{0xFFFFu};
    std::atomic<bool> m_injectedP2Active{false};

    bool m_hidEnabled = false;
    bool m_scenarioEnabled = false;
    bool m_scenarioParsed = false;
    bool m_forceKeyboard = false;
    std::string m_scenarioPattern;
    std::vector<ScenarioItem> m_scenarioItems;

    std::unique_ptr<PSPadHidBackend> m_hidBackend;
};

#endif
