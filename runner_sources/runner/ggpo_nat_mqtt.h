// Minimal MQTT 3.1.1 client for NAT traversal address exchange.
// Design: docs/ai/decisions/2026-12-29-nat-stun-mqtt-design.md.
// Winsock-free header; socket code lives in ggpo_nat_mqtt.cpp (own
// unity-excluded TU, like ggpo_nat.cpp).
#pragma once

#include <set>
#include <string>

namespace ggpoNat
{
    struct MqttAnnouncement
    {
        int seat = 0;
        int ggpoPort = 0;
        std::string externalIp;
        int externalPort = 0;
        std::string senderId;
        std::string natType;
    };

    // Builds a signed announcement payload for the given fields. The
    // signature is HMAC-SHA256 over the canonical field string keyed by
    // the room secret. Returns "" if the secret is empty (legacy unsigned
    // payload, kept for loopback tests without a secret).
    std::string signAnnouncementPayload(const std::string &senderId, int seat,
                                        int ggpoPort, const std::string &externalIp,
                                        int externalPort, const std::string &natType,
                                        const std::string &nonce, long long timestamp,
                                        const std::string &secret);

    // Verifies a received payload against the secret. Rejects tampered
    // payloads, expired timestamps (+/-60s), and reused nonces.
    // seenNonces is the caller's session cache. Returns false when the
    // secret is empty and the payload carries no signature (legacy).
    bool verifyAnnouncementPayload(const std::string &payload, const std::string &secret,
                                  std::set<std::string> &seenNonces, MqttAnnouncement &out);

    // Connects to broker ("host:port"), subscribes to
    // "hokuto/room/<room>/+/info", publishes own announcement to
    // "hokuto/room/<room>/<seat>/info" with retain=true, then waits up to
    // timeoutMs for a peer announcement (different seat). When a secret
    // is given, announcements are HMAC-signed and verified. Returns false
    // on timeout or protocol error. Default-off: only invoked in
    // stun-mqtt mode.
    bool mqttExchange(const std::string &broker, const std::string &room, int seat,
                      int ownGgpoPort, const std::string &ownExternalIp, int ownExternalPort,
                      int timeoutMs, const std::string &secret, MqttAnnouncement &peer);

    // Publishes an empty retain message to the seat's own topic to clear
    // a stale retained announcement. Returns false on connection error.
    bool mqttRetainDelete(const std::string &broker, const std::string &room, int seat);
} // namespace ggpoNat
