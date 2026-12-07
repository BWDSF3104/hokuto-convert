#ifndef PS2_PAD_H
#define PS2_PAD_H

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

    bool m_hidEnabled = false;
    bool m_scenarioEnabled = false;
    bool m_scenarioParsed = false;
    bool m_forceKeyboard = false;
    std::string m_scenarioPattern;
    std::vector<ScenarioItem> m_scenarioItems;

    std::unique_ptr<PSPadHidBackend> m_hidBackend;
};

#endif
