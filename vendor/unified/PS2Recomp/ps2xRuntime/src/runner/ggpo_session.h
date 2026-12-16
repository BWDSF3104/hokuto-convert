#ifndef PS2X_GGPO_SESSION_H
#define PS2X_GGPO_SESSION_H

// GGPO rollback netcode session bridge (Phase 09, ggpo-rollback-design §3/§4.2/§12).
//
// Wraps a GGPO session (pond3r/ggpo, MIT) around PS2Runtime's deterministic
// save/load/step primitives (P2-a/P2-b): save_game_state snapshots the frame's
// state into a side table (§14.1-E: full base every PS2X_GGPO_BASE_INTERVAL
// frames, default 10; saveStateDelta dirty-page rdram in between) and hands GGPO an opaque handle;
// load_game_state restores from it (delta entries reconstruct via base + delta
// chain); advance_frame re-simulates one guest frame during rollback.
//
// Handle approach (design §5.4裁量): GGPO's sync.cpp treats the save buffer as
// an opaque pointer (it only stores/passes/frees it, never inspects contents),
// so the buffer is a small heap handle {frame}; the real state lives in the
// ring slot _stateRing[frame % _ringSlots]. This avoids a full flat
// serialization of GameState (whose IOP/scheduler snapshots contain vectors/maps).
//
// Single active session: the GGPO C callbacks are plain __cdecl function
// pointers with no user context, so a file-static instance pointer dispatches
// to this object. One Ps2GgpoSession may own a session at a time.
//
// Compiled unconditionally (the runner glob picks up ggpo_session.cpp); the
// implementation in ggpo_session.cpp is guarded by PS2X_GGPO_AVAILABLE (defined
// by CMake when third_party/ggpo artifacts are present) with a stub fallback
// so the target always links.

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "ps2_runtime.h"

struct GGPOSession; // opaque session handle (ggponet.h); completed in the .cpp

class Ps2GgpoSession
{
public:
    explicit Ps2GgpoSession(PS2Runtime &runtime);
    ~Ps2GgpoSession();

    Ps2GgpoSession(const Ps2GgpoSession &) = delete;
    Ps2GgpoSession &operator=(const Ps2GgpoSession &) = delete;

    // Start a normal GGPO session. numPlayers: session capacity (1..4).
    // localPort: UDP bind port. frameDelay: local input delay applied via
    // ggpo_set_frame_delay before the first synchronize_input (design §12.4,
    // default 2). Adds one local player at player_num = localSeat (1-based);
    // when peerIp is non-null a remote player is added at the other seat with
    // the given address (online stage 3.1.3 step 1: manual peer exchange via
    // PS2X_GGPO_PEER; both sides assign seats consistently so queue mapping
    // matches - seat s <-> queue s-1). Requires the runtime to be initialized
    // with a deterministic scheduler (PS2X_SCHED_DETERMINISTIC=1).
    bool startSession(int numPlayers, unsigned short localPort, int frameDelay,
                      int localSeat = 1, const char *peerIp = nullptr,
                      unsigned short peerPort = 0);

    // Connection gate (online stage 3.1.3): pump the GGPO network until the
    // peer handshake + sync completes (GGPO_EVENTCODE_RUNNING via
    // notePeerSynchronized) or timeoutMs elapses. Returns true when the
    // session reached the running state. Must be called with a peer player
    // added (solo sessions never leave the synchronizing state - KI-20261209-41).
    bool waitForPeerSync(int timeoutMs);

    // Start a sync-test session (design §3.4): every frame runs twice
    // (prediction + verify) and checksums are compared, validating rollback /
    // determinism without a network peer. frames: prediction verify window
    // (recommended 1). Synctest mode enables the full-coverage checksum.
    bool startSynctest(int numPlayers, int frames);

    // Close the GGPO session (frees its state ring, releasing side-table
    // entries via free_buffer) and clear the side table. Safe to call when no
    // session is active.
    void shutdown();

    // Drive one guest frame from the main loop: submit localButtons via
    // ggpo_add_local_input, ggpo_synchronize_input (may roll back internally),
    // PS2Runtime::step with the synced input, then ggpo_advance_frame. Returns
    // false if synchronization failed or the frame did not advance.
    bool advanceOneFrame(uint32_t localButtons);

    // Process GGPO network / prediction work (rollbacks occur here). Call
    // periodically from the driver loop. timeoutMs: max ms GGPO may spend.
    void pumpNetwork(int timeoutMs);

    // Item 1 peer-sync stats (PS2X_ONLINE_INPUT_LOG=1): log local/remote
    // frames_behind + derived peer running frame (driverFrame - remote behind)
    // via ggpo_get_network_stats. No-op when the env is off, no session, or no
    // remote player (solo/synctest). driverFrame is the caller's frame counter
    // (online-loop frameNo), so peer_frame is expressed in that space.
    void logPeerStats(uint64_t driverFrame);
    // Peer-stats observation buffer flush (addendum 51/54, 2026-12-14):
    // peer-stats lines are buffered in memory and written in one shot at run
    // end (and every kPeerStatsFlushEvery appends as a kill-safety valve), so
    // the per-frame cerr write — the measured 0.3 frame/s cost source — leaves
    // the hot path. Observation-only; production behavior untouched.
    void flushPeerStats();

    // Checksum observation buffer flush (KI-46 fix, 2026-12-15): the per-frame
    // [ggpo:state-checksum] cerr write inside the save span was the measured
    // ~880-950ms/frame slow-mode source (ON/OFF controlled runs ki46_obs1-4:
    // ON save avg 880/915ms vs OFF 5.2ms, identical hash work both sides).
    // Same buffering pattern as peer-stats: lines accumulate in memory, one
    // shot flush at run end (destructor + online-loop end) plus a kill-safety
    // valve every kChecksumFlushEvery appends. Line format unchanged so
    // item1_input_check still parses it. Observation-only; default off.
    void flushChecksumLog();

    // SeatLog observation buffer flush (KI-46 SeatLog sibling fix, 2026-12-15,
    // user directive): the per-frame [ggpo:seat] cerr write in advanceOneFrame
    // shares the same per-frame-cerr-write slow mechanism (input_refl run wall
    // 317s dominated by ~1.3s/frame unbuffered writes). Same buffering pattern:
    // accumulate in memory, one-shot flush at run end (destructor + online-loop
    // end) plus a kill-safety valve every kSeatLogFlushEvery appends. Line
    // format unchanged so item1_input_check still parses it. Observation-only;
    // default off (PS2X_GGPO_SEAT_LOG unset = no behavior change).
    void flushSeatLog();

    // INPUT_TRACE observation buffer flush (2026-12-16, user-approved design,
    // task 2026-12-16-perf-shortfall-candidates parallel-work 3): [ggpo:itrace]
    // lines accumulate in memory; one-shot flush at run end (destructor +
    // online-loop end) plus a kill-safety valve every kInputTraceFlushEvery
    // appends (KI-46 sibling pattern). Observation-only; default off
    // (PS2X_GGPO_INPUT_TRACE unset = no behavior change).
    void flushInputTrace();

    uint32_t localPlayerHandle() const { return static_cast<uint32_t>(_localPlayerHandle); }
    bool isRunning() const { return _session != nullptr; }
    int frameDelay() const { return _frameDelay; }
    int localSeat() const { return _localSeat; }

    // GGPO event bridge (online stage 3.1.3): the on_event trampoline calls
    // notePeerSynchronized() on GGPO_EVENTCODE_RUNNING (all endpoints
    // synchronized, CheckInitialSync done), releasing waitForPeerSync.
    void notePeerSynchronized() { _peerSynced = true; }
    bool peerSynchronized() const { return _peerSynced; }

    // Per-op timing aggregates (GGPO-mode perf verification, user request
    // 2026-12-09): count + min/avg/max microseconds for save/load/step.
    // Printed by printTimingSummary() at driver-loop end (GGPO modes are
    // verification runs, so the summary is always emitted - no env gate).
    struct OpTiming
    {
        uint64_t count = 0;
        uint64_t totalUs = 0;
        uint64_t minUs = UINT64_MAX;
        uint64_t maxUs = 0;
        void add(uint64_t us)
        {
            ++count;
            totalUs += us;
            if (us < minUs) minUs = us;
            if (us > maxUs) maxUs = us;
        }
        double avgUs() const
        {
            return count ? static_cast<double>(totalUs) / static_cast<double>(count) : 0.0;
        }
    };
    void printTimingSummary() const;

    // --- GGPO C callback bridges -------------------------------------------
    // Invoked from the C trampolines in ggpo_session.cpp (which dispatch via a
    // file-static instance pointer); not intended for direct game-side use.
    bool onBeginGame(const char *game);
    bool onSaveGameState(unsigned char **buffer, int *len, int *checksum, int frame);
    bool onLoadGameState(unsigned char *buffer, int len);
    bool onLogGameState(char *filename, unsigned char *buffer, int len);
    void onFreeBuffer(void *buffer);
    bool onAdvanceFrame(int flags);

private:
    struct GGPOSession *_session = nullptr;
    PS2Runtime &_runtime;
    // Fixed ring of state slots (slot = frame % _ringSlots; the slot count is
    // derived from the base interval by ggpoStateRingSlotsFor in the .cpp). Each slot's rdram buffer persists across reuses, so saveState
    // re-copies into an already-32MB vector (warm ~3.5ms) instead of
    // cold-allocating 32MB per frame. The old std::map side table inserted a
    // fresh empty-GameState per frame key (~12ms cold saveState: alloc + page
    // faults) and grew unbounded in full-save mode (no eviction). The ring
    // bounds memory and reuses buffers. _ringSlots = 64 for base interval
    // N <= 30 (worst-case rollback depth budget slots-N+2 >= 36, far above the
    // ~10-13 GGPO window), 2N+8 for larger N (N=60 -> 128 -> budget >= 70), so
    // a live frame is never overwritten while reachable; findState validates the slot
    // still holds the frame (stale -> nullptr, a safe error, never corruption).
    // free_buffer does not evict (the ring wrap handles reuse); it only releases
    // the GGPO-side handle.
    struct StateSlot
    {
        uint32_t frame = 0xFFFFFFFFu; // sentinel: slot unused
        GameState state;
    };
    // Slots are heap-allocated (unique_ptr): GameState is non-copyable and
    // non-movable (a member blocks both), so std::vector<StateSlot> cannot be
    // used (resize/reallocation require MoveConstructible even when empty).
    // unique_ptr is movable; slots are default-constructed in place, never moved.
    uint32_t _baseInterval = 10u; // §14.1-E rolling-base interval (PS2X_GGPO_BASE_INTERVAL, default 10)
    uint32_t _ringSlots = 64u;    // slot count derived from _baseInterval (set at session start)
    std::vector<std::unique_ptr<StateSlot>> _stateRing;
    GameState *findState(uint32_t frame); // slot holding `frame`, else nullptr
    int _localPlayerHandle = -1; // GGPO_INVALID_HANDLE (ggponet.h not included here)
    int _remotePlayerHandle = -1; // peer handle (logPeerStats; -1 = GGPO_INVALID_HANDLE / none)
    int _frameDelay = 2;         // design §12.4 default
    int _numPlayers = 1;
    int _localSeat = 1;          // 1-based seat this side plays (online stage 3.1.3)
    bool _peerSynced = false;    // GGPO_EVENTCODE_RUNNING observed (waitForPeerSync gate)
    bool _synctestMode = false;
    uint64_t _framesSimulated = 0; // diagnostic frameNumber for PS2Runtime::step
    uint32_t _lastSavedFrame = 0xFFFFFFFFu; // last save_game_state frame (rollback depth baseline; item 1)
    std::string m_peerStatsBuf;             // buffered peer-stats lines (flushPeerStats)
    uint64_t m_peerStatsAppends = 0;        // appends since process start (flush cadence)
    std::string m_checksumBuf;              // buffered [ggpo:state-checksum] lines (flushChecksumLog; KI-46 fix)
    uint64_t m_checksumAppends = 0;         // appends since process start (flush cadence)
    std::string m_seatLogBuf;               // buffered [ggpo:seat] lines (flushSeatLog; KI-46 SeatLog sibling fix)
    uint64_t m_seatLogAppends = 0;          // appends since process start (flush cadence)
    std::string m_inputTraceBuf;            // buffered [ggpo:itrace] lines (flushInputTrace; 2026-12-16)
    uint64_t m_inputTraceAppends = 0;       // appends since process start (flush cadence)
    // INPUT_TRACE line writer (call sites are env-gated; buffers + valve flush).
    // lframe = the GGPO save-callback frame (_lastSavedFrame; same session space
    // as [ggpo:state-checksum]) — the cross-seat alignment key. st is a
    // filled/unfilled approximation: the GGPO API exposes no per-slot
    // confirmed/predicted status, and the 0xFFFF released default doubles as a
    // genuine all-released mask (cross-check the fwd line at the same lframe).
    void writeInputTrace(const char *kind, uint32_t lframe, int slot, uint32_t btn);
    // Timing aggregates (perf verification, 2026-12-09): save = save_game_state
    // (saveState + checksum), load = load_game_state (loadState), step =
    // PS2Runtime::step (driver loop + rollback re-simulation via onAdvanceFrame).
    OpTiming _saveTiming;
    // save-timing split (saveState copy vs checksum hash) for cold-alloc analysis.
    OpTiming _saveStateTiming;
    OpTiming _checksumTiming;
    OpTiming _loadTiming;
    OpTiming _stepTiming;
    // §14.1-E chain diagnostic (PS2X_GGPO_DEBUG=1): frame -> rdram-only hash at
    // save time, compared against the reconstructed rdram hash after load.
    std::map<uint32_t, uint64_t> _debugRdramHash;
};

#endif // PS2X_GGPO_SESSION_H