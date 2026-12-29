// NAT traversal client for GGPO online: rendezvous resolution (peer public
// endpoint + relay port assignment). Design: docs/ai/reference/nat-traversal-
// design.md (2026-12-11).
//
// Kept in its own unity-excluded TU: winsock2.h pulls in windows.h (min/max
// macros, ShowCursor/CloseWindow conflicts with raylib.h in the main unity
// TU - same reason as ggpo_wsa.cpp). ws2_32 is already linked (CMakeLists).
#include "ggpo_nat.h"

#include "ggpo_nat_mqtt.h"
#include "ggpo_wsa.h"

#include <winsock2.h>
#include <ws2tcpip.h>

#include <chrono>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>

namespace ggpoNat
{
    const char *modeName(Mode m)
    {
        switch (m)
        {
        case Mode::Punch:    return "punch";
        case Mode::Relay:    return "relay";
        case Mode::Auto:     return "auto";
        case Mode::StunMqtt: return "stun-mqtt";
        default:             return "off";
        }
    }

    Config configFromEnv()
    {
        Config cfg;
        if (const char *m = std::getenv("PS2X_GGPO_NAT"))
        {
            const std::string v(m);
            if (v == "punch")      cfg.mode = Mode::Punch;
            else if (v == "relay") cfg.mode = Mode::Relay;
            else if (v == "auto")  cfg.mode = Mode::Auto;
            else if (v == "stun-mqtt") cfg.mode = Mode::StunMqtt;
            // anything else (incl. "off") stays Off
        }
        if (const char *s = std::getenv("PS2X_GGPO_NAT_SERVER")) cfg.server = s;
        if (const char *r = std::getenv("PS2X_GGPO_ROOM"))       cfg.room = r;
        if (const char *s = std::getenv("PS2X_GGPO_ROOM_SECRET")) cfg.roomSecret = s;
        if (const char *s = std::getenv("PS2X_GGPO_STUN_SERVER")) cfg.stunServer = s;
        else cfg.stunServer = "stun.l.google.com:19302";
        if (const char *b = std::getenv("PS2X_GGPO_MQTT_BROKER")) cfg.mqttBroker = b;
        if (const char *u = std::getenv("PS2X_GGPO_UPNP")) cfg.upnp = (std::string(u) == "on");
        if (const char *t = std::getenv("PS2X_GGPO_PUNCH_TIMEOUT_MS"))
        {
            const int v = std::atoi(t);
            if (v > 0) cfg.punchTimeoutMs = v;
        }
        if (const char *t = std::getenv("PS2X_GGPO_NAT_RESOLVE_TIMEOUT_MS"))
        {
            const int v = std::atoi(t);
            if (v > 0) cfg.resolveTimeoutMs = v;
        }
        return cfg;
    }

    namespace
    {
        // Split a whitespace-separated message into tokens.
        std::vector<std::string> tokenize(const std::string &s)
        {
            std::vector<std::string> out;
            size_t pos = 0;
            while (pos < s.size())
            {
                while (pos < s.size() && (s[pos] == ' ' || s[pos] == '\r' || s[pos] == '\n')) ++pos;
                const size_t start = pos;
                while (pos < s.size() && s[pos] != ' ' && s[pos] != '\r' && s[pos] != '\n') ++pos;
                if (pos > start) out.push_back(s.substr(start, pos - start));
            }
            return out;
        }

        long long nowMs()
        {
            return std::chrono::duration_cast<std::chrono::milliseconds>(
                       std::chrono::steady_clock::now().time_since_epoch())
                .count();
        }
    } // namespace

    // STUN (shared GGPO socket, ggpoStun::query) + MQTT RoomId exchange;
    // the caller starts the session immediately on receipt (receive-time
    // hole punch). The STUN query needs the GGPO socket handle, which the
    // DLL does not expose yet (ggpo_get_local_address accessor is a
    // design decision - see nat-hole-punch-implementation-design-2026-12-24
    // sec. 4). Until then, resolveStunMqtt reports the dependency and
    // returns false without changing default behavior.
    bool resolveStunMqtt(const Config &cfg, int seat, int ownGgpoPort, Result &out)
    {
        (void)seat;
        (void)ownGgpoPort;
        (void)out;
        std::cerr << "[ggpo-nat] stun-mqtt not yet wired: STUN must run on the GGPO socket "
                  << "(ggpoStun::query) but the DLL exposes no socket accessor "
                  << "(ggpo_get_local_address design decision pending)"
                  << std::endl;
        return false;
    }

    bool resolve(const Config &cfg, int seat, int ownGgpoPort, Result &out)
    {
        if (cfg.mode == Mode::Off)
        {
            return true; // no-op: direct-peer behavior unchanged
        }
        if (cfg.mode == Mode::StunMqtt)
        {
            return resolveStunMqtt(cfg, seat, ownGgpoPort, out);
        }
        if (cfg.server.empty() || cfg.room.empty())
        {
            std::cerr << "[ggpo-nat] mode=" << modeName(cfg.mode)
                      << " requires PS2X_GGPO_NAT_SERVER and PS2X_GGPO_ROOM" << std::endl;
            return false;
        }
        if (!ggpoWsaEnsure())
        {
            std::cerr << "[ggpo-nat] WSAStartup failed" << std::endl;
            return false;
        }

        // Resolve the server host (IPv4 literal or hostname) and build the
        // destination address. "host:port" split on the last colon.
        const size_t colon = cfg.server.rfind(':');
        if (colon == std::string::npos || colon == 0)
        {
            std::cerr << "[ggpo-nat] bad PS2X_GGPO_NAT_SERVER '" << cfg.server << "'" << std::endl;
            return false;
        }
        const std::string host = cfg.server.substr(0, colon);
        const int port = std::atoi(cfg.server.c_str() + colon + 1);
        if (port <= 0 || port >= 65536)
        {
            std::cerr << "[ggpo-nat] bad port in PS2X_GGPO_NAT_SERVER '" << cfg.server << "'" << std::endl;
            return false;
        }
        addrinfo hints{};
        std::memset(&hints, 0, sizeof(hints));
        hints.ai_family = AF_INET;
        hints.ai_socktype = SOCK_DGRAM;
        addrinfo *res = nullptr;
        if (getaddrinfo(host.c_str(), nullptr, &hints, &res) != 0 || res == nullptr)
        {
            std::cerr << "[ggpo-nat] cannot resolve server host '" << host << "'" << std::endl;
            return false;
        }
        sockaddr_in dst{};
        std::memcpy(&dst, res->ai_addr, sizeof(sockaddr_in));
        dst.sin_port = htons(static_cast<u_short>(port));
        freeaddrinfo(res);

        SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        if (s == INVALID_SOCKET)
        {
            std::cerr << "[ggpo-nat] socket() failed wserr=" << WSAGetLastError() << std::endl;
            return false;
        }

        const long long deadline = nowMs() + cfg.resolveTimeoutMs;
        // JOIN carries the local GGPO bind port so the server can report the
        // peer's GGPO port (punch target port; NAT must preserve port numbers).
        const std::string joinMsg = "JOIN " + cfg.room + " " + std::to_string(seat) +
                                    " " + std::to_string(ownGgpoPort);
        long long lastSend = 0;
        bool ok = false;
        char buf[2048];
        while (!ok && nowMs() < deadline)
        {
            const long long now = nowMs();
            if (now - lastSend >= 500)
            {
                sendto(s, joinMsg.c_str(), static_cast<int>(joinMsg.size()), 0,
                       reinterpret_cast<sockaddr *>(&dst), sizeof(dst));
                lastSend = now;
            }
            fd_set rf;
            FD_ZERO(&rf);
            FD_SET(s, &rf);
            timeval tv{};
            tv.tv_sec = 0;
            tv.tv_usec = 450000; // re-check the JOIN cadence and deadline
            if (select(0, &rf, nullptr, nullptr, &tv) <= 0)
            {
                continue;
            }
            sockaddr_in from{};
            int flen = sizeof(from);
            const int n = recvfrom(s, buf, sizeof(buf) - 1, 0,
                                   reinterpret_cast<sockaddr *>(&from), &flen);
            if (n <= 0)
            {
                continue;
            }
            buf[n] = '\0';
            const std::string msg(buf, static_cast<size_t>(n));
            const std::vector<std::string> tok = tokenize(msg);
            // NAT_OK <room> <seat> <self_ip> <self_port> <peer_ip> <peer_port>
            //       <peer_ggpo_port> <relay_ip> <relay_port>   (10 tokens)
            if (tok.size() >= 10 && tok[0] == "NAT_OK" && tok[1] == cfg.room)
            {
                out.peerIp = tok[5];
                out.peerPort = std::atoi(tok[6].c_str());
                out.peerGgpoPort = std::atoi(tok[7].c_str());
                out.relayIp = tok[8];
                out.relayPort = std::atoi(tok[9].c_str());
                ok = true;
            }
            else if (tok.size() >= 1 && tok[0] == "NAT_WAIT")
            {
                // peer not in yet: keep JOINing until the deadline
            }
            else
            {
                std::cerr << "[ggpo-nat] unexpected rendezvous reply: " << msg << std::endl;
            }
        }
        closesocket(s);
        if (!ok)
        {
            std::cerr << "[ggpo-nat] rendezvous timeout (" << cfg.resolveTimeoutMs
                      << "ms) room=" << cfg.room << " seat=" << seat << std::endl;
        }
        else
        {
            std::cerr << "[ggpo-nat] resolved room=" << cfg.room << " seat=" << seat
                      << " peer=" << out.peerIp << ":" << out.peerGgpoPort
                      << " relay=" << out.relayIp << ":" << out.relayPort << std::endl;
        }
        return ok;
    }
} // namespace ggpoNat