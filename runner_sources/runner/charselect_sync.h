// Charselect event-order exchange channel (item 2, 2026-12-14; frame-tagged
// redesign 2026-12-15). Design: docs/ai/reference/charselect-event-order-design.md
// and the charselect-sync mainline design (task addendum 72). Ordered, reliable
// TCP transport on its own port (default 25502), separate from the GGPO UDP
// session ports: seat 1 binds/listens, seat 2 connects with retry.
//
// Frame-tagged application (2026-12-15 redesign): every input event carries the
// guest frame at which it takes effect (applyFrame = sampleFrame + delay). Both
// seats buffer own+peer inputs by applyFrame and apply them at that guest frame,
// so the two machines apply an identical input sequence at identical frames and
// the arrival-order asymmetry (own immediate / peer on-arrival) that caused the
// charselect entry drift is eliminated. A bounded wait covers a peer that is
// briefly behind; the common-snapshot LOAD at charselect start (Phase B) resets
// any pre-connect skew.
//
// Wire format (17 bytes, little-endian): [u8 type][u64 a][u64 b]
//   type 0 (input):   a = applyFrame, b = mask (low 16 bits, active-low)
//   type 1 (checksum): a = 0,         b = entry-state hash (u64)  [entry gate]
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
    // One seat's button mask tagged with the guest frame at which it applies.
    struct Event
    {
        uint64_t applyFrame = 0;
        uint16_t mask = 0xFFFFu; // active-low desired port state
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
        // Send an input event tagged with its application frame. Sent on every
        // call (the receiver buffers per applyFrame; change-edge suppression
        // would leave gap frames un-buffered and force a default). No-op when
        // dead or the peer is not connected yet (the edge is simply not sent;
        // the receiver's buffer stays empty for that frame and falls back to
        // the released default, which the snapshot LOAD resets).
        void sendInput(uint64_t applyFrame, uint16_t mask);
        // Drain all buffered INPUT events (wire type 0) into `out` in arrival
        // order. Checksum control messages (type 1) are left in the inbox for
        // takeChecksum(). Returns the number of input events drained.
        size_t drainEvents(std::vector<Event> &out);
        // Entry checksum gate (design point 3): send this seat's entry-state
        // hash as a control message (wire type 1). No-op when dead.
        void sendChecksum(uint64_t hash);
        // Take the peer's checksum control message if one is queued. Returns
        // false when none is present (caller retries until its deadline).
        bool takeChecksum(uint64_t &hash);
        // True after connect/accept/send/recv failure (the run should stop).
        bool dead() const { return m_dead.load(std::memory_order_acquire); }
        // True once the peer socket is established (server: accepted; client:
        // connected). The start barrier (main.cpp) holds the frame loop until
        // both seats are connected, so no tagged input is sent pre-connect:
        // pre-connect tags are dropped (sendRaw no-op when m_conn == 0), and a
        // seat that loops while the peer is still connecting loses that window's
        // tags -> the peer waits csWaitTimeoutMs (5s) per lost-tag frame and
        // skew x 5s = hours (LAN addendum 73, attempt 3). Bounded fail-open
        // barrier on connected() eliminates the lost-tag window.
        bool connected() const { return m_conn.load(std::memory_order_acquire) != 0; }
        uint64_t sentCount() const { return m_sent.load(std::memory_order_relaxed); }
        uint64_t receivedCount() const { return m_received.load(std::memory_order_relaxed); }
        void shutdown();

    private:
        // Received-message record (inbox element). type 0 = input (a=applyFrame,
        // b=mask), type 1 = checksum (a unused, b=hash).
        struct RxMsg
        {
            uint8_t type = 0;
            uint64_t a = 0;
            uint64_t b = 0;
        };
        void runServer(uint16_t port);
        void runClient(uint16_t port, const std::string &peerHost);
        void recvLoop(uintptr_t sock);
        bool sendRaw(uint8_t type, uint64_t a, uint64_t b);

        mutable std::mutex m_mtx;
        std::vector<RxMsg> m_inbox;
        std::atomic<bool> m_started{false};
        std::atomic<bool> m_dead{false};
        std::atomic<uint64_t> m_sent{0};
        std::atomic<uint64_t> m_received{0};
        std::atomic<uintptr_t> m_conn{0}; // connected socket (0 = none)
        uintptr_t m_listenSock = 0;      // server listen socket (start thread)
        int m_seat = 0;                  // log tag (set in start)
        std::thread m_thr;
    };
} // namespace charselect_sync