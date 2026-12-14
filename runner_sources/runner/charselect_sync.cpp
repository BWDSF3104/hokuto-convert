// Charselect event-order exchange channel implementation (item 2, 2026-12-14).
// Winsock TCP transport; see charselect_sync.h and
// docs/ai/reference/charselect-event-order-design.md. Wire format per event:
// [u64 seq][u16 mask] (10 bytes, active-low full-mask on change edges).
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
    constexpr size_t kEventBytes = 10;

    bool wsaReady()
    {
        static const bool ready = []()
        {
            WSADATA wd;
            return WSAStartup(MAKEWORD(2, 2), &wd) == 0;
        }();
        return ready;
    }
}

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

void Channel::runClient(uint16_t port, std::string peerHost)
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
    uint8_t buf[kEventBytes];
    size_t got = 0;
    while (!m_dead.load(std::memory_order_acquire))
    {
        const int n = recv(c, reinterpret_cast<char *>(buf + got),
                           static_cast<int>(kEventBytes - got), 0);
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
        if (got < kEventBytes)
        {
            continue;
        }
        got = 0;
        Event ev;
        std::memcpy(&ev.seq, buf, sizeof(ev.seq));
        std::memcpy(&ev.mask, buf + sizeof(ev.seq), sizeof(ev.mask));
        {
            std::lock_guard<std::mutex> lock(m_mtx);
            m_inbox.push_back(ev);
        }
        m_received.fetch_add(1, std::memory_order_relaxed);
    }
}

bool Channel::sendAll(uintptr_t sock, const uint8_t *data, size_t n)
{
    SOCKET c = static_cast<SOCKET>(sock);
    size_t off = 0;
    while (off < n)
    {
        const int s = send(c, reinterpret_cast<const char *>(data + off),
                           static_cast<int>(n - off), 0);
        if (s <= 0)
        {
            return false;
        }
        off += static_cast<size_t>(s);
    }
    return true;
}

void Channel::sendMask(uint16_t mask)
{
    if (!m_started.load(std::memory_order_acquire) || m_dead.load(std::memory_order_acquire))
    {
        return;
    }
    const uintptr_t c = m_conn.load(std::memory_order_acquire);
    if (c == 0)
    {
        return; // peer not connected yet; edge is re-sent on the next change
    }
    if (mask == m_lastSent)
    {
        return;
    }
    m_lastSent = mask;
    uint8_t buf[kEventBytes];
    const uint64_t seq = m_nextSeq++;
    std::memcpy(buf, &seq, sizeof(seq));
    std::memcpy(buf + sizeof(seq), &mask, sizeof(mask));
    if (!sendAll(c, buf, kEventBytes))
    {
        std::cerr << "[charselect-sync] send-failed sent=" << m_sent.load(std::memory_order_relaxed)
                  << std::endl;
        m_dead.store(true, std::memory_order_release);
        return;
    }
    m_sent.fetch_add(1, std::memory_order_relaxed);
}

bool Channel::drainApply(uint16_t &state)
{
    std::lock_guard<std::mutex> lock(m_mtx);
    if (m_inbox.empty())
    {
        return false;
    }
    state = m_inbox.back().mask;
    m_inbox.clear();
    if (state != m_lastApplied)
    {
        m_lastApplied = state;
        std::cerr << "[charselect-sync] apply seat=" << m_seat
                  << " mask=0x" << std::hex << state << std::dec
                  << " received=" << m_received.load(std::memory_order_relaxed) << std::endl;
    }
    return true;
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