// NAT traversal client for GGPO online (rendezvous resolution).
// Design: docs/ai/reference/nat-traversal-design.md (2026-12-11).
// The header stays winsock-free so unity TUs (main.cpp) can include it; the
// socket code lives in ggpo_nat.cpp (own unity-excluded TU, like ggpo_wsa.cpp).
#pragma once

#include <string>

namespace ggpoNat
{
    enum class Mode
    {
        Off = 0,       // default: unchanged direct-peer behavior (PS2X_GGPO_PEER)
        Punch = 1,     // rendezvous -> peer public endpoint; no fallback
        Relay = 2,     // rendezvous -> relay endpoint (skip punch)
        Auto = 3,      // punch first; relay fallback on sync timeout
        StunMqtt = 4   // Google STUN external address + MQTT RoomId exchange;
                       // receive-time hole punch; UPnP fallback only (design
                       // 2026-12-29-nat-stun-mqtt-design.md)
    };

    struct Config
    {
        Mode mode = Mode::Off;
        std::string server;          // "host:port" rendezvous (+ relay) server
        std::string room;            // room id shared by both seats
        std::string roomSecret;      // HMAC key for stun-mqtt announcements (hex)
        std::string stunServer;      // "host:port" STUN server (default stun.l.google.com:19302)
        std::string mqttBroker;      // "host:port" MQTT broker (stun-mqtt only)
        bool upnp = false;           // UPnP fallback (stun-mqtt only; design only)
        int punchTimeoutMs = 20000;  // auto: sync wait before relay fallback
        int resolveTimeoutMs = 15000; // rendezvous JOIN deadline
    };

    struct Result
    {
        std::string peerIp;        // peer observed public address (punch target IP)
        int peerPort = 0;          // peer rendezvous control port (diagnostic only)
        int peerGgpoPort = 0;      // peer's GGPO bind port (punch target port;
                                   // NAT must preserve port numbers - see design doc)
        std::string relayIp;       // relay server address (fallback target)
        int relayPort = 0;         // per-room relay forwarding port
    };

    // Reads PS2X_GGPO_NAT / PS2X_GGPO_NAT_SERVER / PS2X_GGPO_ROOM /
    // PS2X_GGPO_PUNCH_TIMEOUT_MS / PS2X_GGPO_NAT_RESOLVE_TIMEOUT_MS.
    Config configFromEnv();

    // Blocking: JOIN the room on the rendezvous control port until the server
    // returns both observed public endpoints (peer) plus the peer's reported
    // GGPO port and the assigned relay port. ownGgpoPort is the local
    // PS2X_GGPO_PORT reported to the server. Returns false on timeout or
    // protocol error (mode Off -> true, no-op).
    bool resolve(const Config &cfg, int seat, int ownGgpoPort, Result &out);

    const char *modeName(Mode m);
} // namespace ggpoNat