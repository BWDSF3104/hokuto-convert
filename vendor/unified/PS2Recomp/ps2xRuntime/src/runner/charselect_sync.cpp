// Charselect event-order exchange channel implementation (item 2, 2026-12-14;
// frame-tagged redesign 2026-12-15). Winsock TCP transport; see charselect_sync.h
// and docs/ai/reference/charselect-event-order-design.md. Wire format (17 bytes,
// little-endian): [u8 type][u64 a][u64 b]; type 0 = input (a=applyFrame,
// b=mask), type 1 = entry checksum (b=hash).
#include "charselect_sync.h"

#include <winsock2.h>

#include <chrono>
#include <cstring>
#include <iostream>
#include <thread>

namespace charselect_sync
{
namespace
{
    constexpr size_t kMsgBytes = 17; // [u8 type][u64 a][u64 b]
    constexpr uint8_t kTypeInput = 0;
    constexpr uint8_t kTypeChecksum = 1;

    bool wsaReady()
    {
        static const bool ready = []()
        {
            WSADATA wd;
            return WSAStartup(MAKEWORD(2, 2), &wd) == 0;
        }();
        return ready;
    }
} // namespace

Channel::~Channel()
{
    shutdown();
}

bool Channel::start(int seat, uint16_t port, const std::string &peerHost)
{
    if (m_started.load())
    {
        return true;
    }
    m_seat = seat;
    if (!wsaReady())
    {
        std::cerr << "[charselect-sync] wsa-startup-failed seat=" << seat << std::endl;
        return false;
    }
    if (seat == 1)
    {
        SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (s == INVALID_SOCKET)
        {
            std::cerr << "[charselect-sync] socket-failed seat=1 err=" << WSAGetLastError() << std::endl;
            return false;
        }
        sockaddr_in addr;
        std::memset(&addr, 0, sizeof(addr));
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = htonl(INADDR_ANY);
        addr.sin_port = htons(port);
        if (bind(s, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)) != 0)
        {
            std::cerr << "[charselect-sync] bind-failed seat=1 port=" << port
                      << " err=" << WSAGetLastError() << std::endl;
            closesocket(s);
            return false;
        }
        if (listen(s, 1) != 0)
        {
            std::cerr << "[charselect-sync] listen-failed seat=1 port=" << port
                      << " err=" << WSAGetLastError() << std::endl;
            closesocket(s);
            return false;
        }
        m_listenSock = static_cast<uintptr_t>(s);
        std::cerr << "[charselect-sync] listening seat=1 port=" << port << std::endl;
    }
    m_started.store(true, std::memory_order_release);
    m_thr = std::thread([this, seat, port, peerHost]()
                        {
                            if (seat == 1)
                            {
                                runServer(port);
                            }
                            else
                            {
                                runClient(port, peerHost);
                            } });
    return true;
}

void Channel::runServer(uint16_t port)
{
    SOCKET c = accept(static_cast<SOCKET>(m_listenSock), nullptr, nullptr);
    if (c == INVALID_SOCKET)
    {
        std::cerr << "[charselect-sync] accept-failed seat=1 err=" << WSAGetLastError() << std::endl;
        m_dead.store(true, std::memory_order_release);
        return;
    }
    m_conn.store(static_cast<uintptr_t>(c), std::memory_order_release);
    std::cerr << "[charselect-sync] accepted seat=1 port=" << port << std::endl;
    recvLoop(static_cast<uintptr_t>(c));
    m_conn.store(0, std::memory_order_release);
}

void Channel::runClient(uint16_t port, const std::string &peerHost)
{
    sockaddr_in addr;
    std::memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    addr.sin_addr.s_addr = inet_addr(peerHost.c_str());
    if (addr.sin_addr.s_addr == INADDR_NONE)
    {
        std::cerr << "[charselect-sync] peer-parse-failed seat=2 peer=" << peerHost << std::endl;
        m_dead.store(true, std::memory_order_release);
        return;
    }
    // Connect with retry: a refused connect leaves the socket unusable on
    // Windows, so each attempt uses a fresh socket. ~30s budget covers the
    // seat launch skew of a loopback/LAN pair.
    SOCKET c = INVALID_SOCKET;
    for (int attempt = 0; attempt < 60; ++attempt)
    {
        if (m_dead.load(std::memory_order_acquire))
        {
            return;
        }
        c = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (c == INVALID_SOCKET)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
            continue;
        }
        if (connect(c, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)) == 0)
        {
            break;
        }
        closesocket(c);
        c = INVALID_SOCKET;
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }
    if (c == INVALID_SOCKET)
    {
        std::cerr << "[charselect-sync] connect-failed seat=2 peer=" << peerHost
                  << " port=" << port << std::endl;
        m_dead.store(true, std::memory_order_release);
        return;
    }
    m_conn.store(static_cast<uintptr_t>(c), std::memory_order_release);
    std::cerr << "[charselect-sync] connected seat=2 peer=" << peerHost << " port=" << port << std::endl;
    recvLoop(static_cast<uintptr_t>(c));
    m_conn.store(0, std::memory_order_release);
}

void Channel::recvLoop(uintptr_t sock)
{
    SOCKET c = static_cast<SOCKET>(sock);
    uint8_t buf[kMsgBytes];
    size_t got = 0;
    while (!m_dead.load(std::memory_order_acquire))
    {
        const int n = recv(c, reinterpret_cast<char *>(buf + got),
                           static_cast<int>(kMsgBytes - got), 0);
        if (n <= 0)
        {
            if (!m_dead.load(std::memory_order_acquire))
            {
                std::cerr << "[charselect-sync] recv-closed err=" << WSAGetLastError()
                          << " received=" << m_received.load(std::memory_order_relaxed) << std::endl;
                m_dead.store(true, std::memory_order_release);
            }
            return;
        }
        got += static_cast<size_t>(n);
        if (got < kMsgBytes)
        {
            continue;
        }
        got = 0;
        RxMsg msg;
        msg.type = buf[0];
        std::memcpy(&msg.a, buf + 1, sizeof(msg.a));
        std::memcpy(&msg.b, buf + 9, sizeof(msg.b));
        {
            std::lock_guard<std::mutex> lock(m_mtx);
            m_inbox.push_back(msg);
        }
        m_received.fetch_add(1, std::memory_order_relaxed);
    }
}

bool Channel::sendRaw(uint8_t type, uint64_t a, uint64_t b)
{
    if (!m_started.load(std::memory_order_acquire) || m_dead.load(std::memory_order_acquire))
    {
        return false;
    }
    const uintptr_t c = m_conn.load(std::memory_order_acquire);
    if (c == 0)
    {
        return false; // peer not connected yet; message is simply not sent
    }
    uint8_t buf[kMsgBytes];
    buf[0] = type;
    std::memcpy(buf + 1, &a, sizeof(a));
    std::memcpy(buf + 9, &b, sizeof(b));
    SOCKET s = static_cast<SOCKET>(c);
    size_t off = 0;
    while (off < kMsgBytes)
    {
        const int sent = send(s, reinterpret_cast<const char *>(buf + off),
                              static_cast<int>(kMsgBytes - off), 0);
        if (sent <= 0)
        {
            std::cerr << "[charselect-sync] send-failed sent=" << m_sent.load(std::memory_order_relaxed)
                      << std::endl;
            m_dead.store(true, std::memory_order_release);
            return false;
        }
        off += static_cast<size_t>(sent);
    }
    m_sent.fetch_add(1, std::memory_order_relaxed);
    return true;
}

void Channel::sendInput(uint64_t applyFrame, uint16_t mask)
{
    sendRaw(kTypeInput, applyFrame, static_cast<uint64_t>(mask));
}

void Channel::sendChecksum(uint64_t hash)
{
    sendRaw(kTypeChecksum, 0, hash);
}

size_t Channel::drainEvents(std::vector<Event> &out)
{
    std::lock_guard<std::mutex> lock(m_mtx);
    if (m_inbox.empty())
    {
        return 0;
    }
    size_t drained = 0;
    std::vector<RxMsg> keep;
    keep.reserve(m_inbox.size());
    for (const RxMsg &msg : m_inbox)
    {
        if (msg.type == kTypeInput)
        {
            Event ev;
            ev.applyFrame = msg.a;
            ev.mask = static_cast<uint16_t>(msg.b & 0xFFFFu);
            out.push_back(ev);
            ++drained;
        }
        else
        {
            // Checksum control message: keep for takeChecksum().
            keep.push_back(msg);
        }
    }
    m_inbox.swap(keep);
    return drained;
}

bool Channel::takeChecksum(uint64_t &hash)
{
    std::lock_guard<std::mutex> lock(m_mtx);
    for (size_t i = 0; i < m_inbox.size(); ++i)
    {
        if (m_inbox[i].type == kTypeChecksum)
        {
            hash = m_inbox[i].b;
            m_inbox.erase(m_inbox.begin() + static_cast<long>(i));
            return true;
        }
    }
    return false;
}

void Channel::shutdown()
{
    m_dead.store(true, std::memory_order_release);
    const uintptr_t c = m_conn.exchange(0, std::memory_order_acq_rel);
    if (c != 0)
    {
        closesocket(static_cast<SOCKET>(c));
    }
    if (m_listenSock != 0)
    {
        closesocket(static_cast<SOCKET>(m_listenSock));
        m_listenSock = 0;
    }
    if (m_thr.joinable())
    {
        m_thr.join();
    }
}

} // namespace charselect_sync