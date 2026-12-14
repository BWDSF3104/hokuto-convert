// Charselect event-order exchange channel (item 2, 2026-12-14).
// Design: docs/ai/reference/charselect-event-order-design.md — ordered,
// reliable TCP transport on its own port (default 25502), separate from the
// GGPO UDP session ports: seat 1 binds/listens, seat 2 connects with retry.
// Senders emit the FULL active-low button mask on change edges only;
// receivers apply received masks to the P2 (pad port 1) button state in
// arrival order (no frame lockstep, no rollback in the charselect window).
// Winsock lives in charselect_sync.cpp, which stays out of the unity build
// (winsock2.h pulls windows.h macros that conflict in the unity TU — same
// reason as ggpo_wsa.cpp / ggpo_nat.cpp).
#pragma once

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace charselect_sync
{
    struct Event
    {
        uint64_t seq = 0;
        uint16_t mask = 0xFFFFu; // active-low desired port state at the edge
    };

    class Channel
    {
    public:
        Channel() = default;
        ~Channel();
        Channel(const Channel &) = delete;
        Channel &operator=(const Channel &) = delete;

        // seat 1 = server (bind/listen/accept), seat 2 = client (connect with
        // retry). Returns false on immediate setup failure (wsa/socket/bind/
        // listen); connect/accept failures mark dead() asynchronously.
        bool start(int seat, uint16_t port, const std::string &peerHost);
        // Send `mask` only when it differs from the last sent mask (change
        // edge) and the peer connection exists. No-op when dead.
        void sendMask(uint16_t mask);
        // Drain queued events in arrival order into `state` (last event wins).
        // Returns true when at least one event was drained.
        bool drainApply(uint16_t &state);
        // True after connect/accept/send/recv failure (the run should stop).
        bool dead() const { return m_dead.load(std::memory_order_acquire); }
        uint64_t sentCount() const { return m_sent.load(std::memory_order_relaxed); }
        uint64_t receivedCount() const { return m_received.load(std::memory_order_relaxed); }
        void shutdown();

    private:
        void runServer(uint16_t port);
        void runClient(uint16_t port, std::string peerHost);
        void recvLoop(uintptr_t sock);
        bool sendAll(uintptr_t sock, const uint8_t *data, size_t n);

        mutable std::mutex m_mtx;
        std::vector<Event> m_inbox;
        std::atomic<bool> m_started{false};
        std::atomic<bool> m_dead{false};
        std::atomic<uint64_t> m_sent{0};
        std::atomic<uint64_t> m_received{0};
        std::atomic<uintptr_t> m_conn{0}; // connected socket (0 = none)
        uintptr_t m_listenSock = 0;      // server listen socket (start thread)
        int m_seat = 0;                  // log tag (set in start)
        uint16_t m_lastApplied = 0xFFFFu; // last applied mask (m_mtx-guarded)
        uint64_t m_nextSeq = 1;
        uint16_t m_lastSent = 0xFFFFu;   // sender-thread only
        std::thread m_thr;
    };
}