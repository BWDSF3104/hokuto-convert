#ifndef PS2_HID_PAD_BACKEND_H
#define PS2_HID_PAD_BACKEND_H

#include <cstdint>
#include <string>

class PSPadHidBackend
{
public:
    PSPadHidBackend();
    ~PSPadHidBackend();

    bool readController(int port, uint16_t &btns, uint8_t &rx, uint8_t &ry, uint8_t &lx, uint8_t &ly,
                        std::string &identity, int &controllerCount);

    bool initialized() const;
    int controllerCount() const;

private:
    void *m_context = nullptr;
    bool m_initialized = false;
    int m_controllerCount = 0;
};

#endif
