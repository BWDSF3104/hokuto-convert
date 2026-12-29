// Minimal MQTT 3.1.1 client (CONNECT/SUBSCRIBE/PUBLISH) for NAT
// traversal address exchange. Design:
// docs/ai/decisions/2026-12-29-nat-stun-mqtt-design.md.
// Default-off: only invoked in stun-mqtt mode.
#include "ggpo_nat_mqtt.h"

#include <winsock2.h>
#include <ws2tcpip.h>

#include <chrono>
#include <cmath>
#include <ctime>
#include <cstring>
#include <iostream>
#include <random>
#include <sstream>
#include <vector>

#pragma comment(lib, "ws2_32.lib")

namespace
{
    bool parseHostPort(const std::string &server, std::string &host, int &port)
    {
        const size_t colon = server.find(':');
        if (colon == std::string::npos || colon == 0 || colon + 1 >= server.size())
            return false;
        host = server.substr(0, colon);
        try
        {
            port = std::stoi(server.substr(colon + 1));
        }
        catch (...)
        {
            return false;
        }
        return port > 0 && port <= 65535;
    }

    void writeVarInt(std::vector<uint8_t> &buf, uint32_t value)
    {
        do
        {
            uint8_t b = static_cast<uint8_t>(value & 0x7Fu);
            value >>= 7;
            if (value)
                b |= 0x80u;
            buf.push_back(b);
        } while (value);
    }

    void writeString(std::vector<uint8_t> &buf, const std::string &s)
    {
        buf.push_back(static_cast<uint8_t>(s.size() >> 8));
        buf.push_back(static_cast<uint8_t>(s.size()));
        buf.insert(buf.end(), s.begin(), s.end());
    }

    // SHA-256 (FIPS 180-4) and HMAC-SHA256 (RFC 2104), self-contained.
    struct Sha256
    {
        static uint32_t rotr(uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }
        static uint32_t k[64];
        uint32_t h[8];
        uint64_t totalLen = 0;
        uint8_t buf[64];
        size_t bufLen = 0;
        void init()
        {
            h[0] = 0x6a09e667u; h[1] = 0xbb67ae85u; h[2] = 0x3c6ef372u; h[3] = 0xa54ff53au;
            h[4] = 0x510e527fu; h[5] = 0x9b05688cu; h[6] = 0x1f83d9abu; h[7] = 0x5be0cd19u;
        }
        void block(const uint8_t *p)
        {
            uint32_t w[64];
            for (int i = 0; i < 16; ++i)
                w[i] = (static_cast<uint32_t>(p[i * 4]) << 24) | (static_cast<uint32_t>(p[i * 4 + 1]) << 16) |
                       (static_cast<uint32_t>(p[i * 4 + 2]) << 8) | static_cast<uint32_t>(p[i * 4 + 3]);
            for (int i = 16; i < 64; ++i)
            {
                uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
                uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
                w[i] = w[i - 16] + s0 + w[i - 7] + s1;
            }
            uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
            for (int i = 0; i < 64; ++i)
            {
                uint32_t S1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
                uint32_t ch = (e & f) ^ (~e & g);
                uint32_t t1 = hh + S1 + ch + k[i] + w[i];
                uint32_t S0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
                uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
                uint32_t t2 = S0 + maj;
                hh = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
            }
            h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
        }
        void update(const uint8_t *data, size_t len)
        {
            totalLen += len;
            while (len)
            {
                size_t take = 64 - bufLen;
                if (take > len) take = len;
                std::memcpy(buf + bufLen, data, take);
                bufLen += take; data += take; len -= take;
                if (bufLen == 64) { block(buf); bufLen = 0; }
            }
        }
        std::vector<uint8_t> finish()
        {
            uint64_t bitLen = totalLen * 8;
            uint8_t pad = 0x80;
            update(&pad, 1);
            uint8_t zero = 0;
            while (bufLen != 56) update(&zero, 1);
            uint8_t lb[8];
            for (int i = 0; i < 8; ++i) lb[i] = static_cast<uint8_t>(bitLen >> (56 - 8 * i));
            update(lb, 8);
            std::vector<uint8_t> out(32);
            for (int i = 0; i < 8; ++i)
                for (int j = 0; j < 4; ++j)
                    out[i * 4 + j] = static_cast<uint8_t>(h[i] >> (24 - 8 * j));
            return out;
        }
    };
    // K constants are the fractional parts of the cube roots of the first
    // 64 primes, scaled by 2^32 (FIPS 180-4). Computed once to avoid
    // transcription errors.
    uint32_t Sha256::k[64] = {};
    struct KInit
    {
        KInit()
        {
            static const uint32_t primes[64] = {
                2, 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37, 41, 43, 47, 53,
                59, 61, 67, 71, 73, 79, 83, 89, 97, 101, 103, 107, 109, 113, 127, 131,
                137, 139, 149, 151, 157, 163, 167, 173, 179, 181, 191, 193, 197, 199, 211, 223,
                227, 229, 233, 239, 241, 251, 257, 263, 269, 271, 277, 281, 283, 293, 307, 311};
            for (int i = 0; i < 64; ++i)
            {
                long double cbrt = std::cbrt(static_cast<long double>(primes[i]));
                long double frac = cbrt - std::floor(cbrt);
                Sha256::k[i] = static_cast<uint32_t>(frac * 4294967296.0L);
            }
        }
    };
    static KInit kInit;

    std::vector<uint8_t> hmacSha256(const std::vector<uint8_t> &key, const std::string &msg)
    {
        std::vector<uint8_t> k = key;
        if (k.size() > 64)
        {
            Sha256 s; s.init(); s.update(k.data(), k.size());
            k = s.finish();
        }
        k.resize(64, 0);
        uint8_t ipad[64], opad[64];
        for (int i = 0; i < 64; ++i) { ipad[i] = static_cast<uint8_t>(k[i] ^ 0x36); opad[i] = static_cast<uint8_t>(k[i] ^ 0x5c); }
        Sha256 inner; inner.init();
        inner.update(ipad, 64);
        inner.update(reinterpret_cast<const uint8_t *>(msg.data()), msg.size());
        std::vector<uint8_t> ih = inner.finish();
        Sha256 outer; outer.init();
        outer.update(opad, 64);
        outer.update(ih.data(), ih.size());
        return outer.finish();
    }

    std::vector<uint8_t> hexDecode(const std::string &hex)
    {
        std::vector<uint8_t> out;
        if (hex.size() % 2 != 0) return out;
        auto nib = [](char c) -> int {
            if (c >= '0' && c <= '9') return c - '0';
            if (c >= 'a' && c <= 'f') return c - 'a' + 10;
            if (c >= 'A' && c <= 'F') return c - 'A' + 10;
            return -1;
        };
        for (size_t i = 0; i < hex.size(); i += 2)
        {
            int hi = nib(hex[i]), lo = nib(hex[i + 1]);
            if (hi < 0 || lo < 0) return {};
            out.push_back(static_cast<uint8_t>((hi << 4) | lo));
        }
        return out;
    }

    std::string hexEncode(const std::vector<uint8_t> &data)
    {
        static const char *digits = "0123456789abcdef";
        std::string out;
        for (uint8_t b : data) { out += digits[b >> 4]; out += digits[b & 0xF]; }
        return out;
    }

    std::string canonicalAnnouncement(const std::string &senderId, int seat, int ggpoPort,
                                      const std::string &externalIp, int externalPort,
                                      const std::string &natType, const std::string &nonce,
                                      long long timestamp)
    {
        return senderId + "|" + std::to_string(seat) + "|" + std::to_string(ggpoPort) + "|" +
               externalIp + "|" + std::to_string(externalPort) + "|" + natType + "|" + nonce + "|" +
               std::to_string(timestamp);
    }

    std::string makeNonce()
    {
        static std::mt19937_64 rng(std::random_device{}());
        uint64_t v = rng();
        char buf[17];
        std::snprintf(buf, sizeof(buf), "%016llx", static_cast<unsigned long long>(v));
        return buf;
    }

    bool readExact(SOCKET sock, uint8_t *dst, size_t len)
    {
        size_t got = 0;
        while (got < len)
        {
            const int n = recv(sock, reinterpret_cast<char *>(dst + got), static_cast<int>(len - got), 0);
            if (n <= 0)
                return false;
            got += static_cast<size_t>(n);
        }
        return true;
    }

    bool sendAll(SOCKET sock, const std::vector<uint8_t> &buf)
    {
        size_t sent = 0;
        while (sent < buf.size())
        {
            const int n = send(sock, reinterpret_cast<const char *>(buf.data() + sent),
                               static_cast<int>(buf.size() - sent), 0);
            if (n <= 0)
                return false;
            sent += static_cast<size_t>(n);
        }
        return true;
    }

    // Reads one remaining-length varint; returns false on EOF.
    bool readRemainingLength(SOCKET sock, uint32_t &len)
    {
        len = 0;
        int shift = 0;
        for (int i = 0; i < 4; ++i)
        {
            uint8_t b = 0;
            if (!readExact(sock, &b, 1))
                return false;
            len |= static_cast<uint32_t>(b & 0x7Fu) << shift;
            if (!(b & 0x80u))
                return true;
            shift += 7;
        }
        return false;
    }

    struct ParsedAnnouncement
    {
        ggpoNat::MqttAnnouncement fields;
        std::string senderId;
        std::string nonce;
        long long timestamp = 0;
        std::string sig;
        bool hasSig = false;
    };

    bool parseAnnouncement(const std::string &payload, ParsedAnnouncement &out)
    {
        // Format: sender=<id>;seat=<int>;ggpo=<int>;ip=<ip>;port=<int>;
        //         nat=<type>;nonce=<hex>;ts=<unix>;sig=<hex>
        std::stringstream ss(payload);
        std::string item;
        while (std::getline(ss, item, ';'))
        {
            const size_t eq = item.find('=');
            if (eq == std::string::npos)
                continue;
            const std::string key = item.substr(0, eq);
            const std::string val = item.substr(eq + 1);
            try
            {
                if (key == "sender") out.senderId = val;
                else if (key == "seat") out.fields.seat = std::stoi(val);
                else if (key == "ggpo") out.fields.ggpoPort = std::stoi(val);
                else if (key == "ip") out.fields.externalIp = val;
                else if (key == "port") out.fields.externalPort = std::stoi(val);
                else if (key == "nat") out.fields.natType = val;
                else if (key == "nonce") out.nonce = val;
                else if (key == "ts") out.timestamp = std::stoll(val);
                else if (key == "sig") { out.sig = val; out.hasSig = true; }
            }
            catch (...)
            {
            }
        }
        return !out.fields.externalIp.empty() && out.fields.ggpoPort > 0;
    }

    bool constantTimeEqual(const std::string &a, const std::string &b)
    {
        if (a.size() != b.size()) return false;
        uint8_t diff = 0;
        for (size_t i = 0; i < a.size(); ++i) diff |= static_cast<uint8_t>(a[i] ^ b[i]);
        return diff == 0;
    }
} // namespace

namespace ggpoNat
{
    std::string signAnnouncementPayload(const std::string &senderId, int seat,
                                        int ggpoPort, const std::string &externalIp,
                                        int externalPort, const std::string &natType,
                                        const std::string &nonce, long long timestamp,
                                        const std::string &secret)
    {
        if (secret.empty()) return "";
        std::vector<uint8_t> key = hexDecode(secret);
        if (key.empty()) key.assign(secret.begin(), secret.end());
        std::string canonical = canonicalAnnouncement(senderId, seat, ggpoPort, externalIp,
                                                     externalPort, natType, nonce, timestamp);
        return hexEncode(hmacSha256(key, canonical));
    }

    bool verifyAnnouncementPayload(const std::string &payload, const std::string &secret,
                                  std::set<std::string> &seenNonces, MqttAnnouncement &out)
    {
        ParsedAnnouncement parsed;
        if (!parseAnnouncement(payload, parsed))
            return false;
        if (secret.empty())
        {
            // Legacy unsigned payload (loopback tests without a secret).
            if (parsed.hasSig) return false;
            out = parsed.fields;
            return true;
        }
        if (!parsed.hasSig || parsed.nonce.empty())
            return false;
        const long long now = static_cast<long long>(std::time(nullptr));
        if (std::llabs(parsed.timestamp - now) > 60)
            return false;
        if (seenNonces.count(parsed.nonce) != 0)
            return false;
        std::string expected = signAnnouncementPayload(parsed.senderId, parsed.fields.seat,
                                                      parsed.fields.ggpoPort, parsed.fields.externalIp,
                                                      parsed.fields.externalPort, parsed.fields.natType,
                                                      parsed.nonce, parsed.timestamp, secret);
        if (!constantTimeEqual(expected, parsed.sig))
            return false;
        seenNonces.insert(parsed.nonce);
        out = parsed.fields;
        return true;
    }

    bool mqttExchange(const std::string &broker, const std::string &room, int seat,
                      int ownGgpoPort, const std::string &ownExternalIp, int ownExternalPort,
                      int timeoutMs, const std::string &secret, MqttAnnouncement &peer)
    {
        std::string host;
        int port = 0;
        if (!parseHostPort(broker, host, port))
        {
            std::cerr << "[ggpo-nat-mqtt] bad broker '" << broker << "'" << std::endl;
            return false;
        }
        const std::string ownTopic = "hokuto/room/" + room + "/" + std::to_string(seat) + "/info";
        const std::string subscribeTopic = "hokuto/room/" + room + "/+/info";

        WSADATA wsa;
        if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0)
            return false;
        struct WsaGuard
        {
            ~WsaGuard() { WSACleanup(); }
        } guard;

        addrinfo hints{};
        hints.ai_family = AF_INET;
        hints.ai_socktype = SOCK_STREAM;
        hints.ai_protocol = IPPROTO_TCP;
        addrinfo *addr = nullptr;
        if (getaddrinfo(host.c_str(), std::to_string(port).c_str(), &hints, &addr) != 0 || !addr)
        {
            std::cerr << "[ggpo-nat-mqtt] resolve failed for '" << host << "'" << std::endl;
            return false;
        }
        struct AddrGuard
        {
            addrinfo *p;
            ~AddrGuard() { freeaddrinfo(p); }
        } addrGuard{addr};

        SOCKET sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (sock == INVALID_SOCKET)
            return false;
        struct SockGuard
        {
            SOCKET s;
            ~SockGuard() { closesocket(s); }
        } sockGuard{sock};
        if (connect(sock, addr->ai_addr, static_cast<int>(addr->ai_addrlen)) != 0)
        {
            std::cerr << "[ggpo-nat-mqtt] connect failed to '" << broker << "'" << std::endl;
            return false;
        }

        timeval tv{};
        tv.tv_sec = timeoutMs / 1000;
        tv.tv_usec = (timeoutMs % 1000) * 1000;
        setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char *>(&tv), sizeof(tv));

        // CONNECT (MQTT 3.1.1), clean session, keepalive 30s.
        std::vector<uint8_t> body;
        writeString(body, "MQTT");
        body.push_back(4); // protocol level 3.1.1
        body.push_back(0x02); // clean session
        body.push_back(0);
        body.push_back(30);
        writeString(body, "hokuto-seat-" + std::to_string(seat));
        std::vector<uint8_t> pkt{0x10}; // CONNECT
        writeVarInt(pkt, static_cast<uint32_t>(body.size()));
        pkt.insert(pkt.end(), body.begin(), body.end());
        if (!sendAll(sock, pkt))
            return false;
        // CONNACK
        uint8_t header = 0;
        uint32_t remLen = 0;
        if (!readExact(sock, &header, 1) || header != 0x20 || !readRemainingLength(sock, remLen) || remLen < 2)
            return false;
        std::vector<uint8_t> connack(remLen);
        if (!readExact(sock, connack.data(), remLen) || connack[1] != 0)
        {
            std::cerr << "[ggpo-nat-mqtt] CONNACK refused" << std::endl;
            return false;
        }

        // SUBSCRIBE to the room wildcard topic (QoS 0).
        std::vector<uint8_t> subBody;
        subBody.push_back(0);
        subBody.push_back(1); // packet id
        writeString(subBody, subscribeTopic);
        subBody.push_back(0); // QoS 0
        std::vector<uint8_t> sub{0x82}; // SUBSCRIBE
        writeVarInt(sub, static_cast<uint32_t>(subBody.size()));
        sub.insert(sub.end(), subBody.begin(), subBody.end());
        if (!sendAll(sock, sub))
            return false;

        // PUBLISH own announcement with retain=true (QoS 0).
        const std::string senderId = "seat-" + std::to_string(seat);
        const std::string nonce = makeNonce();
        const long long timestamp = static_cast<long long>(std::time(nullptr));
        std::string payload = "sender=" + senderId + ";seat=" + std::to_string(seat) +
                              ";ggpo=" + std::to_string(ownGgpoPort) + ";ip=" + ownExternalIp +
                              ";port=" + std::to_string(ownExternalPort) + ";nat=";
        if (!secret.empty())
        {
            payload += ";nonce=" + nonce + ";ts=" + std::to_string(timestamp) +
                       ";sig=" + signAnnouncementPayload(senderId, seat, ownGgpoPort, ownExternalIp,
                                                        ownExternalPort, "", nonce, timestamp, secret);
        }
        std::vector<uint8_t> pubBody;
        writeString(pubBody, ownTopic);
        pubBody.insert(pubBody.end(), payload.begin(), payload.end());
        std::vector<uint8_t> pub{0x31}; // PUBLISH, retain flag set
        writeVarInt(pub, static_cast<uint32_t>(pubBody.size()));
        pub.insert(pub.end(), pubBody.begin(), pubBody.end());
        if (!sendAll(sock, pub))
            return false;
        std::cerr << "[ggpo-nat-mqtt] published own announcement to '" << ownTopic << "'" << std::endl;

        // Wait for a peer announcement (different seat) until deadline.
        std::set<std::string> seenNonces;
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
        while (std::chrono::steady_clock::now() < deadline)
        {
            if (!readExact(sock, &header, 1))
            {
                // Socket timeout: keep waiting until the deadline.
                if (std::chrono::steady_clock::now() >= deadline)
                    break;
                continue;
            }
            if (!readRemainingLength(sock, remLen))
            {
                if (std::chrono::steady_clock::now() >= deadline)
                    break;
                continue;
            }
            std::vector<uint8_t> payloadBuf(remLen);
            if (!readExact(sock, payloadBuf.data(), remLen))
            {
                if (std::chrono::steady_clock::now() >= deadline)
                    break;
                continue;
            }
            if ((header & 0xF0u) != 0x30u) // not PUBLISH
                continue;
            if (remLen < 2)
                continue;
            const uint16_t topicLen = static_cast<uint16_t>((payloadBuf[0] << 8) | payloadBuf[1]);
            if (2u + topicLen > remLen)
                continue;
            const std::string msgTopic(reinterpret_cast<const char *>(payloadBuf.data() + 2), topicLen);
            // Accept only per-seat info topics under this room.
            const std::string prefix = "hokuto/room/" + room + "/";
            if (msgTopic.rfind(prefix, 0) != 0 || msgTopic.size() < prefix.size() + 5 ||
                msgTopic.substr(msgTopic.size() - 5) != "/info")
                continue;
            const std::string msg(reinterpret_cast<const char *>(payloadBuf.data() + 2 + topicLen),
                                  remLen - 2 - topicLen);
            MqttAnnouncement cand;
            if (verifyAnnouncementPayload(msg, secret, seenNonces, cand) && cand.seat != seat)
            {
                peer = cand;
                std::cerr << "[ggpo-nat-mqtt] peer announcement: seat=" << peer.seat
                          << " ip=" << peer.externalIp << ":" << peer.externalPort
                          << " ggpo=" << peer.ggpoPort << std::endl;
                // Clear our retained announcement now that the peer has
                // received it; stale entries must not outlive the exchange.
                if (!mqttRetainDelete(broker, room, seat))
                    std::cerr << "[nat:mqtt] retain delete failed for seat=" << seat << std::endl;
                return true;
            }
        }
        std::cerr << "[ggpo-nat-mqtt] no peer announcement within " << timeoutMs << "ms" << std::endl;
        return false;
    }

    bool mqttRetainDelete(const std::string &broker, const std::string &room, int seat)
    {
        std::string host;
        int port = 0;
        if (!parseHostPort(broker, host, port))
            return false;
        WSADATA wsa;
        if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0)
            return false;
        struct WsaGuard
        {
            ~WsaGuard() { WSACleanup(); }
        } guard;
        addrinfo hints{};
        hints.ai_family = AF_INET;
        hints.ai_socktype = SOCK_STREAM;
        hints.ai_protocol = IPPROTO_TCP;
        addrinfo *addr = nullptr;
        if (getaddrinfo(host.c_str(), std::to_string(port).c_str(), &hints, &addr) != 0 || !addr)
            return false;
        struct AddrGuard
        {
            addrinfo *p;
            ~AddrGuard() { freeaddrinfo(p); }
        } addrGuard{addr};
        SOCKET sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (sock == INVALID_SOCKET)
            return false;
        struct SockGuard
        {
            SOCKET s;
            ~SockGuard() { closesocket(s); }
        } sockGuard{sock};
        if (connect(sock, addr->ai_addr, static_cast<int>(addr->ai_addrlen)) != 0)
            return false;
        std::vector<uint8_t> body;
        writeString(body, "MQTT");
        body.push_back(4);
        body.push_back(0x02);
        body.push_back(0);
        body.push_back(30);
        writeString(body, "hokuto-seat-" + std::to_string(seat));
        std::vector<uint8_t> pkt{0x10};
        writeVarInt(pkt, static_cast<uint32_t>(body.size()));
        pkt.insert(pkt.end(), body.begin(), body.end());
        if (!sendAll(sock, pkt))
            return false;
        uint8_t header = 0;
        uint32_t remLen = 0;
        if (!readExact(sock, &header, 1) || header != 0x20 || !readRemainingLength(sock, remLen) || remLen < 2)
            return false;
        std::vector<uint8_t> connack(remLen);
        if (!readExact(sock, connack.data(), remLen) || connack[1] != 0)
            return false;
        // Empty retained PUBLISH deletes the retained message.
        std::vector<uint8_t> pubBody;
        writeString(pubBody, "hokuto/room/" + room + "/" + std::to_string(seat) + "/info");
        std::vector<uint8_t> pub{0x31};
        writeVarInt(pub, static_cast<uint32_t>(pubBody.size()));
        pub.insert(pub.end(), pubBody.begin(), pubBody.end());
        return sendAll(sock, pub);
    }
} // namespace ggpoNat
