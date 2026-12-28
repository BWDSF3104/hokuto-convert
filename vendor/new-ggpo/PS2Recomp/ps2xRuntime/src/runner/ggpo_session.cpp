// GGPO rollback session bridge implementation (Phase 09). See ggpo_session.h.
//
// The real implementation is guarded by PS2X_GGPO_AVAILABLE (set by CMake when
// third_party/ggpo/{lib,bin} artifacts are vendored); a stub fallback keeps the
// runner target linkable when GGPO is absent (fresh clone without third_party).
//
// Winsock bootstrap (WSAStartup) lives in ggpo_wsa.cpp - a separate unity-excluded
// TU - because winsock2.h/windows.h must not leak into this unity TU (raylib.h
// and std::min conflicts; see ggpo_wsa.h).

#include "ggpo_session.h"

#include "ggpo_wsa.h"
#include "../lib/ps2_frame_prof.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <sstream>
#include <thread>
#include <vector>

#ifdef PS2X_GGPO_AVAILABLE

#include "ggponet.h"

namespace
{
    // Microseconds between two steady_clock time points (timing aggregates).
    uint64_t ggpoElapsedUs(const std::chrono::steady_clock::time_point &t0,
                           const std::chrono::steady_clock::time_point &t1)
    {
        return static_cast<uint64_t>(
            std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count());
    }
    // Single active session: the GGPO C callbacks carry no user context, so a
    // file-static pointer dispatches to the owning Ps2GgpoSession.
    Ps2GgpoSession *ggpoSession_active = nullptr;

    // Opaque save-state handle handed to GGPO. sync.cpp only stores/passes/frees
    // the buffer pointer (never inspects contents), so the handle carries the
    // side-table key; ASSERT(state->buf && state->cbuf) needs a non-null pointer
    // and a non-zero len (sizeof(handle) == 4).
    struct GgpoStateHandle
    {
        uint32_t frame;
    };

    // Fast full-coverage rdram hash (word-based 4-lane FNV-1a 64). The canonical
    // r011Fnv1a (EeScheduler.cpp) is byte-wise (~45ms over 32MB) and runs once per
    // D1-D4 iteration; the GGPO checksum is computed every frame, so this hashes
    // uint64 words with independent lanes for ILP (~3ms). Deterministic and
    // sensitive to any byte change (every byte lies in some word). rdram.data() is
    // 16-byte aligned for a 32MB vector under the MSVC allocator; x86-64 tolerates
    // unaligned uint64 loads regardless.
    uint64_t ggpoSessionRdramHash64(const uint8_t *data, size_t n)
    {
        constexpr uint64_t kPrime = 0x100000001b3ull;
        constexpr uint64_t kOffset = 0xcbf29ce484222325ull;
        if (n == 0)
        {
            return kOffset;
        }
        const uint64_t *const words = reinterpret_cast<const uint64_t *>(data);
        const size_t wordCount = n / sizeof(uint64_t);
        uint64_t h0 = kOffset, h1 = kOffset, h2 = kOffset, h3 = kOffset;
        size_t i = 0;
        for (; i + 4 <= wordCount; i += 4)
        {
            h0 = (h0 ^ words[i]) * kPrime;
            h1 = (h1 ^ words[i + 1]) * kPrime;
            h2 = (h2 ^ words[i + 2]) * kPrime;
            h3 = (h3 ^ words[i + 3]) * kPrime;
        }
        for (; i < wordCount; ++i)
        {
            h0 = (h0 ^ words[i]) * kPrime;
        }
        // Tail bytes (rdram is 32MB == 0 mod 8, so normally none; handled for safety).
        const uint8_t *const tail = data + wordCount * sizeof(uint64_t);
        const size_t tailCount = n - wordCount * sizeof(uint64_t);
        for (size_t b = 0; b < tailCount; ++b)
        {
            h0 ^= tail[b];
            h0 *= kPrime;
        }
        uint64_t h = h0;
        h = (h ^ h1) * kPrime;
        h = (h ^ h2) * kPrime;
        h = (h ^ h3) * kPrime;
        return h;
    }

    // §14.1-E rolling-base interval: a full saveState every N frames, deltas in
    // between. N matches the GGPO state-ring depth (free_buffer runs ~10 frames
    // behind); two bases are retained (the newer one plus B-N) so rollback targets
    // below the newest base still reconstruct from base B-N plus its delta chain.
    // PS2X_GGPO_BASE_INTERVAL overrides N (default 10; clamped to [1,240], invalid
    // values fall back to the default). Perf-shortfall candidate knob (task
    // 2026-12-16-perf-shortfall-candidates, candidate #1): larger N amortizes the
    // full-save cost over more frames but lengthens the rollback reconstruct chain
    // (up to N-1 deltas per load).
    // PS2X_LOAD_CHAIN_FINAL_REMAINDER (presence, default OFF): intermediate
    // chain deltas apply rdram pages + IOP only; full remainder once from
    // the target frame. Unset = per-delta full remainder (bit-identical).
    bool loadChainFinalRemainderEnabled()
    {
        static const bool enabled = std::getenv("PS2X_LOAD_CHAIN_FINAL_REMAINDER") != nullptr;
        return enabled;
    }
    bool loadProfEnabled()
    {
        static const bool enabled = std::getenv("PS2X_LOAD_PROF") != nullptr;
        return enabled;
    }
    // PS2X_LOAD_CHAIN_IOP_FINAL (presence, default OFF): intermediate chain
    // deltas restore IOP memory RAM only; all other IOP state is absolute and
    // restored once from the final delta (see PS2X_LOAD_CHAIN_FINAL_REMAINDER).
    bool loadChainIopFinalEnabled()
    {
        static const bool enabled = std::getenv("PS2X_LOAD_CHAIN_IOP_FINAL") != nullptr;
        return enabled;
    }
    // PS2X_SEMANTIC_LOAD_CHECK (presence, default OFF): the onLoadGameState
    // semantic fidelity / leak-conjunction check is observation-only
    // (restore already done; two 32MB hashes per load). Default OFF skips
    // it in the load path; =1 restores the diagnostic lines.
    bool semanticLoadCheckEnabled()
    {
        static const bool enabled = std::getenv("PS2X_SEMANTIC_LOAD_CHECK") != nullptr;
        return enabled;
    }
    // PS2X_SEMANTIC_FULL_CRC (presence, default OFF): compute the 32 MB
    // fullCrc in captureFullSlot on the GGPO save path. Diagnostic only
    // (load-side leak conjunction); =1 restores it (pair with
    // PS2X_SEMANTIC_LOAD_CHECK=1). Unset = skip the ~1.7-2.2 ms hash/save.
    bool semanticFullCrcEnabled()
    {
        static const bool enabled = std::getenv("PS2X_SEMANTIC_FULL_CRC") != nullptr;
        return enabled;
    }
    // PS2X_SEMANTIC_CAPTURE (presence, default OFF): GGPO save-path semantic
    // capture. The only consumer (onLoadGameState fidelity check) is itself
    // default OFF (PS2X_SEMANTIC_LOAD_CHECK), so by default capture has no
    // consumer; unset skips the ~21 us/save copy+hash entirely. The rollback
    // harness calls captureFullSlot directly and is unaffected.
    bool semanticCaptureEnabled()
    {
        static const bool enabled = std::getenv("PS2X_SEMANTIC_CAPTURE") != nullptr;
        return enabled;
    }

    // PS2X_BASE_DELTA (default ON since user decision 2026-12-20 21:00 JST):
    // full rdram anchors only every min(baseInterval*2, 32) frames; other
    // base-interval frames are saved as deltas against the previous frame
    // (rdram dirty bitmap, pre-capture chokepoint-derived). Load walks back
    // to the nearest full anchor. Rollback: PS2X_BASE_DELTA=0.
    bool baseDeltaEnabled()
    {
        static const bool enabled = []()
        {
            const char *v = std::getenv("PS2X_BASE_DELTA");
            return !(v != nullptr && v[0] == '0' && v[1] == '\0');
        }();
        return enabled;
    }
    uint32_t ggpoAnchorInterval(uint32_t baseInterval)
    {
        return baseDeltaEnabled() ? std::min<uint32_t>(baseInterval * 2u, 32u) : baseInterval;
    }

    // Default 60 (user decision 2026-12-20 12:01 JST; re-verified in
    // baseinterval_ab_2: save -265.1 us/F, gates 3/3 PASS). Env override
    // PS2X_GGPO_BASE_INTERVAL still wins; rollback to the old default is
    // PS2X_GGPO_BASE_INTERVAL=10.
    uint32_t ggpoBaseInterval()
    {
        const char *env = std::getenv("PS2X_GGPO_BASE_INTERVAL");
        if (env == nullptr)
        {
            return 60u;
        }
        const uint32_t n = static_cast<uint32_t>(std::strtoul(env, nullptr, 10));
        return (n >= 1u && n <= 240u) ? n : 60u;
    }

    // State-ring slot count (ggpo_session.h _stateRing), derived from the base
    // interval. Retention safety: the full base B below rollback target T is
    // overwritten when frame B+slots is saved, so a load fails once the rollback
    // depth reaches slots-N+2 (worst case T-B = N-1). 64 slots keep the worst-case
    // depth budget >= 36 for N <= 30 (GGPO window ~[cur-10,cur] -> margin >= 23);
    // for N > 30 the ring scales to 2N+8 (N=60 -> 128 -> budget >= 70). Memory
    // grows with the delta slots (full bases are 1/N of the ring).
    uint32_t ggpoStateRingSlotsFor(uint32_t baseInterval)
    {
        return (baseInterval <= 30u) ? 64u : (2u * baseInterval + 8u);
    }

    // Delta save gate (§14.1-E / §12.8). PS2X_GGPO_DELTA=0 explicitly opts out
    // (full saveState fallback); default ON since iso11 (2026-12-11). The session
    // re-verification passed on BOTH seats (200f, live==recon, missed 0, identical
    // reconHash at frames 197-199), the KI-42 boot-window marking gap is resolved,
    // and the page-907 (0x38b000) MC write-back marking gap is fixed (MemoryCard.cpp
    // markMcRdramWriteback). User-approved immediate flip on iso11 pass — supersedes
    // the 2026-12-09 M4 default-OFF hold (runner-job-mistake-prevention.md); KI-40
    // (MC host-state save coverage) is explicitly NOT a gate blocker per the
    // 2026-12-11 user instruction. Residual caveat: battle-window marking completeness
    // is unverified (KI-42) — desync detection (§7.6) is the backstop. Note: this
    // file's save-time-check fix and this gate flip live in the scratch tree only;
    // the vendor/unified sync is deferred (remaining issue, per the 2026-12-11 scope).
    bool ggpoDeltaSaveEnabled()
    {
        const char *env = std::getenv("PS2X_GGPO_DELTA");
        return env == nullptr || std::strcmp(env, "0") != 0;
    }

    // §14.1-E chain diagnostic (PS2X_GGPO_DEBUG=1): per-frame rdram-only hash at
    // save time + dirty-page counts, compared against the reconstructed rdram hash
    // after load, to localize delta-chain faults (frame-2 synctest bisect).
    bool ggpoDebugEnabled()
    {
        const char *env = std::getenv("PS2X_GGPO_DEBUG");
        return env != nullptr && std::strcmp(env, "1") == 0;
    }

    // R2 seat-verification log (PS2X_GGPO_SEAT_LOG=1): per forward frame, dump the
    // seat model - local seat, the input this side sent, both queue inputs from
    // synchronize_input, and the input actually passed to step(). Confirms seat s
    // steps with inputs[s-1] (its own seat) and that peer inputs land in the other
    // queue (online stage 3.1.3).
    bool ggpoSeatLogEnabled()
    {
        const char *env = std::getenv("PS2X_GGPO_SEAT_LOG");
        return env != nullptr && std::strcmp(env, "1") == 0;
    }

    // INPUT_TRACE instrumentation (PS2X_GGPO_INPUT_TRACE=1, 2026-12-16,
    // user-approved): logical-frame-aligned input log for the divergence
    // mechanism discrimination of task 2026-12-16-perf-shortfall-candidates:
    // (i) rollback re-simulation consuming an unfilled input slot, (ii)
    // cross-seat input confirmation timing race, (iii) guest-side slot
    // assignment flip. Forward and re-simulation paths log the same per-slot
    // lines under one lframe space, so a resim line can be cross-referenced
    // against the fwd line of the same logical frame.
    bool ggpoInputTraceEnabled()
    {
        const char *env = std::getenv("PS2X_GGPO_INPUT_TRACE");
        return env != nullptr && std::strcmp(env, "1") == 0;
    }

    // Item 1 input-reflection log (PS2X_ONLINE_INPUT_LOG=1, 2026-12-14):
    // per-frame rdram state checksum ([ggpo:state-checksum], the cross-seat
    // fingerprint for the "confirmed-frame state hash match" judgment),
    // rollback events with depth ([ggpo:rollback]), and peer sync stats
    // (logPeerStats). Off by default = no behavior change.
    bool ggpoInputLogEnabled()
    {
        const char *env = std::getenv("PS2X_ONLINE_INPUT_LOG");
        return env != nullptr && std::strcmp(env, "1") == 0;
    }

    // Remote-input hold (PS2X_GGPO_REMOTE_INPUT_HOLD_FRAMES, default 0 =
    // off): forward path only; the remote slot fed to step() is the raw
    // input from N synchronize_input calls ago, so its effect is delayed
    // by N frames. Parsed once (static); invalid/unset = disabled.
    uint32_t ggpoRemoteInputHoldFrames()
    {
        static const uint32_t parsed = []() {
            const char *env = std::getenv("PS2X_GGPO_REMOTE_INPUT_HOLD_FRAMES");
            if (env == nullptr || env[0] == '\0') return 0u;
            char *end = nullptr;
            const unsigned long v = std::strtoul(env, &end, 10);
            if (end == env || v == 0u) return 0u;
            return static_cast<uint32_t>(v);
        }();
        return parsed;
    }

    // Per-observation-element gates (addendum 50 element split, 2026-12-14):
    // PS2X_ONLINE_INPUT_LOG=1 stays the master (all legacy logs on). The
    // standalone gates let split runs isolate per-frame write cost:
    // PS2X_ONLINE_OBS_CHECKSUM=1 enables only [ggpo:state-checksum],
    // PS2X_ONLINE_OBS_PEERSTATS=1 enables only peer-stats. Off by default.
    bool ggpoChecksumLogEnabled()
    {
        if (ggpoInputLogEnabled())
        {
            return true;
        }
        const char *env = std::getenv("PS2X_ONLINE_OBS_CHECKSUM");
        return env != nullptr && std::strcmp(env, "1") == 0;
    }

    bool ggpoPeerStatsLogEnabled()
    {
        if (ggpoInputLogEnabled())
        {
            return true;
        }
        const char *env = std::getenv("PS2X_ONLINE_OBS_PEERSTATS");
        return env != nullptr && std::strcmp(env, "1") == 0;
    }

    // Per-frame phase timing diagnostic (PS2X_GGPO_PHASE_TIMING=1): splits each
    // frame's wall time into addInput / syncInput / seatLog / step / advanceFrame
    // to localize the intermittent ~970ms/frame gap observed in R4. The GGPO call
    // path is non-blocking in code, so the gap is expected to be OS-level wait
    // (memory pressure / descheduling); this shows which phase it lands in.
    // Diagnostic only; default off, no behavior change.
    bool ggpoPhaseTimingEnabled()
    {
        const char *env = std::getenv("PS2X_GGPO_PHASE_TIMING");
        return env != nullptr && std::strcmp(env, "1") == 0;
    }

    // --- Stall countermeasure env gates (task 2026-12-17, all default off) ---
    // E instrumentation (PS2X_STALL_DIAG): kill-survivable periodic window dump.
    bool ggpoStallDiagEnabled()
    {
        const char *env = std::getenv("PS2X_STALL_DIAG");
        return env != nullptr && std::strcmp(env, "1") == 0;
    }
    uint64_t ggpoStallDiagInterval()
    {
        const char *env = std::getenv("PS2X_STALL_DIAG_INTERVAL");
        if (env != nullptr)
        {
            const int v = std::atoi(env);
            if (v > 0)
            {
                return static_cast<uint64_t>(v);
            }
        }
        return 60u;
    }
    // E valve cadence (windows between flushes): default 5 (design baseline,
    // kill-survival loss <= 5 windows); Phase 3 (H4 judgment) sets 1 to bound
    // the tail-window loss to <= 1 window (task 2026-12-17 valve mitigation).
    uint64_t ggpoStallDiagValveN()
    {
        const char *env = std::getenv("PS2X_STALL_DIAG_VALVE_N");
        if (env != nullptr)
        {
            const int v = std::atoi(env);
            if (v > 0)
            {
                return static_cast<uint64_t>(v);
            }
        }
        return 5u;
    }
    // F event-line buffering (PS2X_STALL_BUF): buffer rc4/rollback/event/cu
    // lines instead of per-event cerr writes (KI-46 sibling pattern).
    bool ggpoStallBufEnabled()
    {
        const char *env = std::getenv("PS2X_STALL_BUF");
        return env != nullptr && std::strcmp(env, "1") == 0;
    }
    // A3 direct lag throttle (PS2X_GGPO_PACING): sleep to hold the peer lag
    // under the threshold before rc=4.
    bool ggpoPacingEnabled()
    {
        const char *env = std::getenv("PS2X_GGPO_PACING");
        return env != nullptr && std::strcmp(env, "1") == 0;
    }
    int ggpoPacingLag()
    {
        const char *env = std::getenv("PS2X_GGPO_PACING_LAG");
        if (env != nullptr)
        {
            const int v = std::atoi(env);
            if (v >= 0)
            {
                return v;
            }
        }
        return 4; // < GGPO_MAX_PREDICTION_FRAMES (8): act before rc=4
    }
    int ggpoPacingCapMs()
    {
        const char *env = std::getenv("PS2X_GGPO_PACING_CAP_MS");
        if (env != nullptr)
        {
            const int v = std::atoi(env);
            if (v > 0)
            {
                return v;
            }
        }
        return 50; // bound a single iteration's runaway sleep
    }

    bool __cdecl ggpoSession_beginGame(const char *game)
    {
        return ggpoSession_active != nullptr ? ggpoSession_active->onBeginGame(game) : true;
    }

    bool __cdecl ggpoSession_saveState(unsigned char **buffer, int *len, int *checksum, int frame)
    {
        return ggpoSession_active != nullptr
                   ? ggpoSession_active->onSaveGameState(buffer, len, checksum, frame)
                   : false;
    }

    bool __cdecl ggpoSession_loadState(unsigned char *buffer, int len)
    {
        return ggpoSession_active != nullptr ? ggpoSession_active->onLoadGameState(buffer, len) : false;
    }

    bool __cdecl ggpoSession_logState(char *filename, unsigned char *buffer, int len)
    {
        return ggpoSession_active != nullptr ? ggpoSession_active->onLogGameState(filename, buffer, len) : true;
    }

    void __cdecl ggpoSession_freeBuffer(void *buffer)
    {
        if (ggpoSession_active != nullptr)
        {
            ggpoSession_active->onFreeBuffer(buffer);
        }
    }

    bool __cdecl ggpoSession_advanceFrame(int flags)
    {
        return ggpoSession_active != nullptr ? ggpoSession_active->onAdvanceFrame(flags) : false;
    }

    bool __cdecl ggpoSession_onEvent(GGPOEvent *info)
    {
        if (info == nullptr)
        {
            return true;
        }
        Ps2GgpoSession *const active = ggpoSession_active;
        // Connection gate + E timesync accumulation happen for every event
        // regardless of the E/F line-observation gates (they are not logging).
        if (active != nullptr)
        {
            if (info->code == GGPO_EVENTCODE_RUNNING)
            {
                // All endpoints synchronized (CheckInitialSync done): release the
                // waitForPeerSync connection gate (online stage 3.1.3).
                active->notePeerSynchronized();
            }
            else if (info->code == GGPO_EVENTCODE_TIMESYNC)
            {
                active->stallDiagNoteTimesync(info->u.timesync.frames_ahead);
            }
        }
        // Build the event line as one string: the production write stays
        // byte-identical to the original multi-cerr sequence (and is actually
        // more atomic), F buffers it, E times it via noteEventLine.
        std::ostringstream evLine;
        evLine << "[ggpo:event] code=" << static_cast<int>(info->code);
        switch (info->code)
        {
        case GGPO_EVENTCODE_SYNCHRONIZING_WITH_PEER:
            evLine << " progress=" << info->u.synchronizing.count << "/" << info->u.synchronizing.total;
            break;
        case GGPO_EVENTCODE_RUNNING:
            evLine << " (peer synchronized)";
            break;
        case GGPO_EVENTCODE_TIMESYNC:
            evLine << " frames_ahead=" << info->u.timesync.frames_ahead;
            break;
        default:
            break;
        }
        if (active != nullptr && active->stallObsEnabled())
        {
            active->noteEventLine(evLine.str()); // F buffer / E-time / (F off) cerr
        }
        else
        {
            std::cerr << evLine.str() << std::endl; // production direct write
        }
        return true;
    }

    void ggpoSession_fillCallbacks(GGPOSessionCallbacks &cb)
    {
        cb.begin_game = &ggpoSession_beginGame;
        cb.save_game_state = &ggpoSession_saveState;
        cb.load_game_state = &ggpoSession_loadState;
        cb.log_game_state = &ggpoSession_logState;
        cb.free_buffer = &ggpoSession_freeBuffer;
        cb.advance_frame = &ggpoSession_advanceFrame;
        cb.on_event = &ggpoSession_onEvent;
    }
} // namespace

Ps2GgpoSession::Ps2GgpoSession(PS2Runtime &runtime) : _runtime(runtime)
{
    // Cache stall-countermeasure env gates once at construction (default off =
    // production zero-impact: a single cached-bool check per frame, no getenv in
    // the hot path). Task 2026-12-17-stall-vulnerability-investigation.
    _sdEnabled = ggpoStallDiagEnabled();
    _sdInterval = ggpoStallDiagInterval();
    _sdValveN = ggpoStallDiagValveN();
    _stallBufEnabled = ggpoStallBufEnabled();
    _pacingEnabled = ggpoPacingEnabled();
    _pacingLag = ggpoPacingLag();
    _pacingCapMs = ggpoPacingCapMs();
    // Periodic checksum (decisions/2026-12-16-periodic-checksum-n10-design.md):
    // resolve PS2X_PERIODIC_CHECKSUM_N ONCE at construction. 0 (default) = off;
    // >0 = emit [checksum:N] every N frames (observation-only, hash reused).
    // No getenv in the hot path.
    {
        const char *e = std::getenv("PS2X_PERIODIC_CHECKSUM_N");
        _periodicChecksumN = e != nullptr ? std::atoi(e) : 0;
        if (_periodicChecksumN < 0) { _periodicChecksumN = 0; }
    }
    // Semantic new-format switch (design §6): resolve PS2X_SEMANTIC_STATE ONCE at
    // construction into the cached _semanticMode bool. Default ON = semantic new
    // format (flipped 2026-12-18); PS2X_SEMANTIC_STATE=0 reverts to the old format
    // (existing full-save path). No getenv in the save/load/frame hot path -- the
    // dispatch is a single predictable branch on this cached bool (user condition 2).
    _semanticMode = semantic_state::envSemanticEnabled();
    if (_semanticMode)
    {
        std::cerr << "[ggpo:cfg] semantic_state=ON (new format; default since 2026-12-18; PS2X_SEMANTIC_STATE=0 for old format)" << std::endl;
    }
    else
    {
        std::cerr << "[ggpo:cfg] semantic_state=OFF (old format; PS2X_SEMANTIC_STATE=0)" << std::endl;
    }
}

Ps2GgpoSession::~Ps2GgpoSession()
{
    flushStallDiag(); // E: run-end flush of buffered [stall-diag] lines
    flushStallBuf();  // F: run-end flush of buffered event lines
    flushInputTrace();
    flushSeatLog();
    flushChecksumLog();
    flushPeerStats();
    flushSemanticLoadLog(); // C-f fix: run-end flush of buffered [ggpo:semantic] load lines
    shutdown();
}

bool Ps2GgpoSession::startSession(int numPlayers, unsigned short localPort, int frameDelay,
                                  int localSeat, const char *peerIp, unsigned short peerPort)
{
    if (_session != nullptr)
    {
        std::cerr << "[ggpo] startSession: session already active" << std::endl;
        return false;
    }
    if (numPlayers < 1 || numPlayers > GGPO_MAX_PLAYERS)
    {
        std::cerr << "[ggpo] startSession: num_players out of range (" << numPlayers << ")" << std::endl;
        return false;
    }
    if (localSeat < 1 || localSeat > numPlayers)
    {
        std::cerr << "[ggpo] startSession: local_seat out of range (" << localSeat
                  << " of " << numPlayers << ")" << std::endl;
        return false;
    }
    _numPlayers = numPlayers;
    _frameDelay = frameDelay;
    _localSeat = localSeat;
    _peerSynced = false;
    _synctestMode = false;
    _framesSimulated = 0;
    _remotePlayerHandle = -1;
    _lastSavedFrame = 0xFFFFFFFFu;
    _remoteHoldQueue.clear();
    _remoteHoldLogged = false;

    // State ring: fixed-size slots with persistent rdram buffers (warm saves).
    // Sized once per session (slot count derived from PS2X_GGPO_BASE_INTERVAL via
    // ggpoStateRingSlotsFor); a restart reuses the existing buffers (frame tags
    // reset to the sentinel so stale slots are never mistaken for live frames).
    _baseInterval = ggpoBaseInterval();
    _ringSlots = ggpoStateRingSlotsFor(_baseInterval);
    std::cerr << "[ggpo:cfg] base_interval=" << _baseInterval
              << " ring_slots=" << _ringSlots << std::endl;
    _stateRing.resize(_ringSlots);
    for (std::unique_ptr<StateSlot> &ringSlot : _stateRing)
    {
        if (ringSlot)
        {
            ringSlot->frame = 0xFFFFFFFFu;
        }
        else
        {
            ringSlot = std::make_unique<StateSlot>();
        }
    }

    // Winsock bootstrap (online stage 3.1.3 diagnosis 2026-12-09): GGPO.dll uses
    // Winsock (socket/bind/sendto/recvfrom in udp.cpp) but never calls WSAStartup
    // itself (its DllMain only seeds srand). Without it, socket() fails ->
    // CreateSocket returns INVALID_SOCKET (no UDP bind) -> the first sendto (peer
    // SyncRequest from AddRemotePlayer) hits ASSERT(FALSE) in Udp::SendTo ->
    // Platform::AssertFailed -> MessageBoxA modal dialog blocks the main thread
    // forever in headless runs (the peer-mode hang: no "[ggpo] session started"
    // log, no bound UDP port, low CPU). Solo sessions never send (add_local_input
    // returns rc=6 before any send - KI-20261209-41) and masked this.
    // ggpoWsaEnsure() is idempotent (ggpo_wsa.cpp, unity-excluded TU).
    if (!ggpoWsaEnsure())
    {
        return false;
    }

    GGPOSessionCallbacks cb{};
    ggpoSession_fillCallbacks(cb);

    GGPOErrorCode rc = ggpo_start_session(&_session, &cb, "HokutoConvert", numPlayers,
                                          static_cast<int>(sizeof(uint32_t)), localPort);
    if (!GGPO_SUCCEEDED(rc))
    {
        std::cerr << "[ggpo] start_session failed rc=" << static_cast<int>(rc) << std::endl;
        _session = nullptr;
        return false;
    }

    GGPOPlayer player{};
    player.size = sizeof(GGPOPlayer);
    player.type = GGPO_PLAYERTYPE_LOCAL;
    player.player_num = localSeat;
    GGPOPlayerHandle handle = GGPO_INVALID_HANDLE;
    rc = ggpo_add_player(_session, &player, &handle);
    if (!GGPO_SUCCEEDED(rc))
    {
        std::cerr << "[ggpo] add_player failed rc=" << static_cast<int>(rc) << std::endl;
        ggpo_close_session(_session);
        _session = nullptr;
        return false;
    }
    _localPlayerHandle = handle;

    // Online stage 3.1.3 step 1: remote player at the other seat (manual peer
    // exchange via PS2X_GGPO_PEER). Both sides add local+remote consistently so
    // the queue mapping matches (seat s <-> queue s-1 on both sides). The peer
    // handshake/sync then runs on ggpo_idle (waitForPeerSync gate).
    if (peerIp != nullptr && peerIp[0] != '\0')
    {
        if (numPlayers < 2)
        {
            std::cerr << "[ggpo] startSession: peer requested but num_players < 2" << std::endl;
            ggpo_close_session(_session);
            _session = nullptr;
            _localPlayerHandle = -1;
            return false;
        }
        int remoteSeat = (localSeat == 1) ? 2 : 1;
        if (remoteSeat > numPlayers)
        {
            remoteSeat = (localSeat == numPlayers) ? localSeat - 1 : localSeat + 1;
        }
        GGPOPlayer remote{};
        remote.size = sizeof(GGPOPlayer);
        remote.type = GGPO_PLAYERTYPE_REMOTE;
        remote.player_num = remoteSeat;
        std::strncpy(remote.u.remote.ip_address, peerIp, sizeof(remote.u.remote.ip_address) - 1);
        remote.u.remote.ip_address[sizeof(remote.u.remote.ip_address) - 1] = '\0';
        remote.u.remote.port = peerPort;
        GGPOPlayerHandle remoteHandle = GGPO_INVALID_HANDLE;
        rc = ggpo_add_player(_session, &remote, &remoteHandle);
        if (!GGPO_SUCCEEDED(rc))
        {
            std::cerr << "[ggpo] add_player (remote seat " << remoteSeat << " " << peerIp << ":"
                      << peerPort << ") failed rc=" << static_cast<int>(rc) << std::endl;
            ggpo_close_session(_session);
            _session = nullptr;
            _localPlayerHandle = -1;
            return false;
        }
        // Item 1: keep the peer handle for logPeerStats (ggpo_get_network_stats).
        _remotePlayerHandle = remoteHandle;
    }

    // Frame delay must be set before the first ggpo_synchronize_input (design §12.4).
    rc = ggpo_set_frame_delay(_session, _localPlayerHandle, _frameDelay);
    if (!GGPO_SUCCEEDED(rc))
    {
        std::cerr << "[ggpo] set_frame_delay failed rc=" << static_cast<int>(rc) << std::endl;
        ggpo_close_session(_session);
        _session = nullptr;
        _localPlayerHandle = -1;
        return false;
    }

    ggpoSession_active = this;
    std::cerr << "[ggpo] session started: players=" << numPlayers << " input_size=" << sizeof(uint32_t)
              << " port=" << localPort << " frame_delay=" << _frameDelay
              << " seat=" << localSeat;
    if (peerIp != nullptr && peerIp[0] != '\0')
    {
        std::cerr << " peer=" << peerIp << ":" << peerPort;
    }
    std::cerr << std::endl;
    std::cerr << "[ggpo] delta-save gate: " << (ggpoDeltaSaveEnabled() ? "ON" : "OFF") << std::endl;
    return true;
}

bool Ps2GgpoSession::waitForPeerSync(int timeoutMs)
{
    if (_session == nullptr)
    {
        return false;
    }
    if (_peerSynced)
    {
        return true;
    }
    const auto t0 = std::chrono::steady_clock::now();
    // ggpo_idle drives the UDP handshake/sync (sync packets + CheckInitialSync);
    // GGPO_EVENTCODE_RUNNING arrives via the on_event trampoline.
    while (!_peerSynced)
    {
        pumpNetwork(10);
        const auto elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(
                                   std::chrono::steady_clock::now() - t0).count();
        if (elapsedMs >= timeoutMs)
        {
            std::cerr << "[ggpo] waitForPeerSync: timeout after " << timeoutMs
                      << "ms (peer never reached RUNNING state)" << std::endl;
            return false;
        }
    }
    std::cerr << "[ggpo] waitForPeerSync: peer synchronized (RUNNING)" << std::endl;
    return true;
}

bool Ps2GgpoSession::startSynctest(int numPlayers, int frames)
{
    if (_session != nullptr)
    {
        std::cerr << "[ggpo] startSynctest: session already active" << std::endl;
        return false;
    }
    if (numPlayers < 1 || numPlayers > GGPO_MAX_PLAYERS)
    {
        std::cerr << "[ggpo] startSynctest: num_players out of range (" << numPlayers << ")" << std::endl;
        return false;
    }
    _numPlayers = numPlayers;
    _synctestMode = true; // full-coverage checksum (partsHash + rdram)
    _frameDelay = 0;      // synctest verifies immediately; no input delay
    _framesSimulated = 0;
    _remoteHoldQueue.clear();
    _remoteHoldLogged = false;

    // State ring init (mirrors startSession): synctest shares the save/load ring
    // via onSaveGameState/onLoadGameState (the synctest checksum is computed in
    // onSaveGameState). Without this the ring stays empty and the first save
    // indexes _stateRing[f % _ringSlots] out of bounds -> access violation
    // at frame 0. The state-ring pooling change added this init to startSession
    // only; startSynctest was missed (regression).
    _baseInterval = ggpoBaseInterval();
    _ringSlots = ggpoStateRingSlotsFor(_baseInterval);
    _stateRing.resize(_ringSlots);
    for (std::unique_ptr<StateSlot> &ringSlot : _stateRing)
    {
        if (ringSlot)
        {
            ringSlot->frame = 0xFFFFFFFFu;
        }
        else
        {
            ringSlot = std::make_unique<StateSlot>();
        }
    }

    GGPOSessionCallbacks cb{};
    ggpoSession_fillCallbacks(cb);

    // ggpo_start_synctest takes `char *game` (non-const, ggponet.h:372 — asymmetric
    // with ggpo_start_session's `const char *game`); a string literal would fail
    // /Zc:strictStrings, so pass a mutable array.
    char gameName[] = "HokutoConvert";
    GGPOErrorCode rc = ggpo_start_synctest(&_session, &cb, gameName, numPlayers,
                                           static_cast<int>(sizeof(uint32_t)), frames);
    if (!GGPO_SUCCEEDED(rc))
    {
        std::cerr << "[ggpo] start_synctest failed rc=" << static_cast<int>(rc) << std::endl;
        _session = nullptr;
        return false;
    }

    GGPOPlayer player{};
    player.size = sizeof(GGPOPlayer);
    player.type = GGPO_PLAYERTYPE_LOCAL;
    player.player_num = 1;
    GGPOPlayerHandle handle = GGPO_INVALID_HANDLE;
    rc = ggpo_add_player(_session, &player, &handle);
    if (!GGPO_SUCCEEDED(rc))
    {
        std::cerr << "[ggpo] add_player failed rc=" << static_cast<int>(rc) << std::endl;
        ggpo_close_session(_session);
        _session = nullptr;
        return false;
    }
    _localPlayerHandle = handle;

    ggpoSession_active = this;
    std::cerr << "[ggpo] synctest started: players=" << numPlayers << " frames=" << frames
              << " (full-coverage checksum)" << std::endl;
    return true;
}

void Ps2GgpoSession::shutdown()
{
    if (_session != nullptr)
    {
        // ggpo_close_session frees the state ring, invoking free_buffer for each
        // held frame while still active (handles released; side-table entries are
        // cleared explicitly below, since free_buffer no longer evicts them).
        ggpo_close_session(_session);
        _session = nullptr;
    }
    if (ggpoSession_active == this)
    {
        ggpoSession_active = nullptr;
    }
    _stateRing.clear();
    _debugRdramHash.clear();
    _localPlayerHandle = -1;
    _remotePlayerHandle = -1;
    _localSeat = 1;
    _peerSynced = false;
    _framesSimulated = 0;
    _lastSavedFrame = 0xFFFFFFFFu;
    _remoteHoldQueue.clear();
    _remoteHoldLogged = false;
}

bool Ps2GgpoSession::advanceOneFrame(uint32_t localButtons)
{
    if (_session == nullptr)
    {
        return false;
    }
    const bool phaseTiming = ggpoPhaseTimingEnabled();
    const auto phT0 = std::chrono::steady_clock::now();
    // Submit this frame's local input, then synchronize to obtain the inputs to
    // use (this may trigger a rollback internally, re-simulating via onAdvanceFrame).
    GGPOErrorCode rc = ggpo_add_local_input(_session, static_cast<GGPOPlayerHandle>(_localPlayerHandle),
                                            &localButtons, static_cast<int>(sizeof(localButtons)));
    const auto phT1 = std::chrono::steady_clock::now();
    if (!GGPO_SUCCEEDED(rc))
    {
        if (_sdEnabled)
        {
            ++_sd.rc4N; // E: rc=4 (PREDICTION_THRESHOLD) stall-signal counter
        }
        if (_sdEnabled || _stallBufEnabled)
        {
            std::ostringstream rc4Line;
            rc4Line << "[ggpo] add_local_input failed rc=" << static_cast<int>(rc);
            sdEmitEventLine(rc4Line.str()); // F buffer / E-time / production cerr
        }
        else
        {
            std::cerr << "[ggpo] add_local_input failed rc=" << static_cast<int>(rc) << std::endl;
        }
        return false;
    }

    // Released default for slots synchronize_input does not fill (active-low
    // masks: 0 would mean "every button pressed").
    uint32_t inputs[GGPO_MAX_PLAYERS];
    for (uint32_t i = 0; i < GGPO_MAX_PLAYERS; ++i)
    {
        inputs[i] = 0xFFFFu;
    }
    int disconnectFlags = 0;
    rc = ggpo_synchronize_input(_session, inputs, static_cast<int>(sizeof(inputs)), &disconnectFlags);
    const auto phT2 = std::chrono::steady_clock::now();
    if (!GGPO_SUCCEEDED(rc))
    {
        std::cerr << "[ggpo] synchronize_input failed rc=" << static_cast<int>(rc) << std::endl;
        return false;
    }
    // Remote-input hold (forward path only): feed the remote slot with the
    // raw input from N calls ago, delaying its effect by N frames. The
    // re-simulation path (onAdvanceFrame) keeps raw confirmed inputs, so
    // rollback still re-simulates with the true input (prediction semantics).
    const uint32_t holdFrames = ggpoRemoteInputHoldFrames();
    if (holdFrames > 0u && _numPlayers >= 2)
    {
        const int remoteSlot = (_localSeat == 1) ? 1 : 0;
        _remoteHoldQueue.push_back(inputs[remoteSlot]);
        if (_remoteHoldQueue.size() > holdFrames)
        {
            inputs[remoteSlot] = _remoteHoldQueue.front();
            _remoteHoldQueue.pop_front();
        }
        else
        {
            inputs[remoteSlot] = 0xFFFFu; // no held input yet: released default
        }
        if (!_remoteHoldLogged)
        {
            _remoteHoldLogged = true;
            std::cerr << "[ggpo:remote-hold] seat=" << _localSeat
                      << " hold_frames=" << holdFrames << std::endl;
        }
    }

    PS2Runtime::FrameInput fi;
    fi.frameNumber = _framesSimulated++;
    if (_numPlayers >= 2)
    {
        // Per-port input model (item 1, 2026-12-14): a 2-player session drives
        // P1 (pad port 0) with inputs[0] and P2 (pad port 1) with inputs[1] on
        // BOTH seats, so every simulation consumes the full confirmed input set
        // (seat s <-> queue s-1; online stage 3.1.3). The historical
        // local-seat-only single mask made the two seats' simulations diverge
        // whenever their inputs differed (GGPO never cross-checks state, §15.1).
        fi.buttons = inputs[0];
        fi.buttons2 = static_cast<uint16_t>(inputs[1]);
        fi.useButtons2 = true;
    }
    else
    {
        // Solo/synctest: historical local-seat behavior (inputs[seatIdx]).
        const int seatIdx = (_localSeat >= 1 && _localSeat <= GGPO_MAX_PLAYERS) ? (_localSeat - 1) : 0;
        fi.buttons = inputs[seatIdx];
    }
    if (ggpoSeatLogEnabled())
    {
        // KI-46 SeatLog sibling fix (2026-12-15, user directive): buffer the
        // [ggpo:seat] line instead of a per-frame cerr write. Same per-frame
        // cerr-write slow mechanism as the checksum fix (input_refl run wall
        // 317s was dominated by ~1.3s/frame unbuffered [ggpo:seat] writes).
        // Same pattern as peer-stats (f322610) and checksum (0fd7b9a):
        // accumulate in memory, one-shot flush at run end (destructor +
        // online-loop end) plus a kill-safety valve every kSeatLogFlushEvery
        // appends. Line format unchanged so item1_input_check still parses it.
        // Observation-only; default off (no behavior change when SeatLog unset).
        constexpr uint64_t kSeatLogFlushEvery = 256;
        std::ostringstream line;
        line << "[ggpo:seat] frame=" << fi.frameNumber << " seat=" << _localSeat
             << " sent=0x" << std::hex << localButtons << " in0=0x" << inputs[0]
             << " in1=0x" << inputs[1] << " stepped=0x" << fi.buttons;
        if (fi.useButtons2)
        {
            line << " p2=0x" << fi.buttons2;
        }
        line << std::dec << '\n';
        m_seatLogBuf += line.str();
        ++m_seatLogAppends;
        if (m_seatLogAppends % kSeatLogFlushEvery == 0)
        {
            flushSeatLog();
        }
    }
    const auto phT3 = std::chrono::steady_clock::now();
    const bool stepped = _runtime.step(fi);
    const auto phT4 = std::chrono::steady_clock::now();
    const uint64_t stepUs = ggpoElapsedUs(phT3, phT4);
    _stepTiming.add(stepUs);
    if (_sdEnabled)
    {
        ++_sd.stepN;
        _sd.stepSumUs += stepUs;
        if (stepUs > _sd.stepMaxUs) { _sd.stepMaxUs = stepUs; }
    }
    if (!stepped)
    {
        std::cerr << "[ggpo] step did not advance (frame=" << fi.frameNumber << ")" << std::endl;
        return false;
    }
    ggpo_advance_frame(_session);
    const auto phT5 = std::chrono::steady_clock::now();
    if (ggpoInputTraceEnabled())
    {
        // After advance_frame the just-simulated frame has been saved, so
        // _lastSavedFrame carries this frame's GGPO frame (session space, same
        // as [ggpo:state-checksum]). Slot 1 is logged only for 2P sessions
        // (per-port model; solo/synctest consumes inputs[seatIdx]).
        const uint32_t lframe = (_lastSavedFrame == 0xFFFFFFFFu) ? 0u : _lastSavedFrame;
        writeInputTrace("fwd", lframe, 0, inputs[0]);
        if (_numPlayers >= 2)
        {
            writeInputTrace("fwd", lframe, 1, inputs[1]);
        }
    }
    if (phaseTiming)
    {
        // Aggregated window writes (PS2X_PHASE_TIMING_AGG_MS>0; user directive 2026-12-13):
        // buffer per-phase samples and write one [ggpo:phase:agg] line per window instead
        // of per-frame [ggpo:phase:adv] writes. Legacy (unset/0) keeps per-frame writes.
        static const uint64_t kPhaseAggMs = []() -> uint64_t
        {
            const char *v = std::getenv("PS2X_PHASE_TIMING_AGG_MS");
            if (v == nullptr || *v == '\0') { return 0ull; }
            const unsigned long parsed = std::strtoul(v, nullptr, 10);
            return parsed > 0ul ? static_cast<uint64_t>(parsed) : 0ull;
        }();
        if (kPhaseAggMs == 0ull)
        {
            std::cerr << "[ggpo:phase:adv] frame=" << fi.frameNumber
                      << " addInput=" << ggpoElapsedUs(phT0, phT1)
                      << " syncInput=" << ggpoElapsedUs(phT1, phT2)
                      << " seatLog=" << ggpoElapsedUs(phT2, phT3)
                      << " step=" << ggpoElapsedUs(phT3, phT4)
                      << " advFrame=" << ggpoElapsedUs(phT4, phT5)
                      << std::endl;
        }
        else
        {
            static uint64_t aggAdd = 0, aggSync = 0, aggSeat = 0, aggStep = 0, aggAdv = 0;
            static uint64_t aggStepMax = 0, aggAdvMax = 0;
            static uint64_t aggFrames = 0;
            static auto aggStart = std::chrono::steady_clock::now();
            aggAdd += ggpoElapsedUs(phT0, phT1);
            aggSync += ggpoElapsedUs(phT1, phT2);
            aggSeat += ggpoElapsedUs(phT2, phT3);
            const uint64_t stepUs = ggpoElapsedUs(phT3, phT4);
            const uint64_t advUs = ggpoElapsedUs(phT4, phT5);
            aggStep += stepUs;
            aggAdv += advUs;
            if (stepUs > aggStepMax) { aggStepMax = stepUs; }
            if (advUs > aggAdvMax) { aggAdvMax = advUs; }
            ++aggFrames;
            const auto nowAgg = std::chrono::steady_clock::now();
            const double winS = std::chrono::duration<double>(nowAgg - aggStart).count();
            if (winS * 1000.0 >= static_cast<double>(kPhaseAggMs))
            {
                const double f = aggFrames > 0 ? static_cast<double>(aggFrames) : 1.0;
                std::cerr << "[ggpo:phase:agg] frames=" << aggFrames
                          << " win_s=" << winS
                          << " addInput_avg_us=" << (aggAdd / f)
                          << " syncInput_avg_us=" << (aggSync / f)
                          << " seatLog_avg_us=" << (aggSeat / f)
                          << " step_avg_us=" << (aggStep / f)
                          << " step_max_us=" << aggStepMax
                          << " advFrame_avg_us=" << (aggAdv / f)
                          << " advFrame_max_us=" << aggAdvMax << std::endl;
                aggAdd = aggSync = aggSeat = aggStep = aggAdv = 0;
                aggStepMax = aggAdvMax = 0;
                aggFrames = 0;
                aggStart = nowAgg;
            }
        }
    }
    return true;
}

void Ps2GgpoSession::pumpNetwork(int timeoutMs)
{
    if (_session != nullptr)
    {
        ggpo_idle(_session, timeoutMs);
    }
}

void Ps2GgpoSession::logPeerStats(uint64_t driverFrame)
{
    // Item 1 (2026-12-14): peer running-frame observable for the input-
    // reflection record ("opponent seat confirmed frame"). Env-gated; silent
    // when there is no session or no remote player (solo/synctest).
    if (!ggpoPeerStatsLogEnabled() || _session == nullptr)
    {
        return;
    }
    if (_remotePlayerHandle == GGPO_INVALID_HANDLE)
    {
        return;
    }
    GGPONetworkStats stats{};
    const GGPOErrorCode rc = ggpo_get_network_stats(
        _session, static_cast<GGPOPlayerHandle>(_remotePlayerHandle), &stats);
    if (!GGPO_SUCCEEDED(rc))
    {
        return;
    }
    // remote_frames_behind = our running frame - remote running frame
    // (ggponet.h timesync docs), so the peer's frame in the caller's space is
    // driverFrame - remote_behind. local_frames_behind = remote - ours.
    const long long peerFrame =
        static_cast<long long>(driverFrame) - stats.timesync.remote_frames_behind;
    // Addendum 51/54 (2026-12-14): buffer the line instead of a per-frame cerr
    // write (the measured 0.3 frame/s cost source). One-shot flush at run end
    // plus a kill-safety valve every kPeerStatsFlushEvery appends; line format
    // unchanged so item1_input_check still parses it.
    constexpr uint64_t kPeerStatsFlushEvery = 300;
    std::ostringstream line;
    line << "[ggpo:peer-stats] frame=" << driverFrame
         << " local_behind=" << stats.timesync.local_frames_behind
         << " remote_behind=" << stats.timesync.remote_frames_behind
         << " peer_frame=" << peerFrame
         << " ping_ms=" << stats.network.ping
         << " send_q=" << stats.network.send_queue_len
         << " recv_q=" << stats.network.recv_queue_len << '\n';
    m_peerStatsBuf += line.str();
    ++m_peerStatsAppends;
    if (m_peerStatsAppends % kPeerStatsFlushEvery == 0)
    {
        flushPeerStats();
    }
}

void Ps2GgpoSession::flushPeerStats()
{
    if (m_peerStatsBuf.empty())
    {
        return;
    }
    std::cerr << m_peerStatsBuf;
    m_peerStatsBuf.clear();
}

void Ps2GgpoSession::flushChecksumLog()
{
    if (m_checksumBuf.empty())
    {
        return;
    }
    std::cerr << m_checksumBuf;
    m_checksumBuf.clear();
}

void Ps2GgpoSession::flushSeatLog()
{
    if (m_seatLogBuf.empty())
    {
        return;
    }
    std::cerr << m_seatLogBuf;
    m_seatLogBuf.clear();
}

void Ps2GgpoSession::flushInputTrace()
{
    if (m_inputTraceBuf.empty())
    {
        return;
    }
    std::cerr << m_inputTraceBuf;
    m_inputTraceBuf.clear();
}

void Ps2GgpoSession::flushSemanticLoadLog()
{
    if (m_semanticLoadBuf.empty())
    {
        return;
    }
    std::cerr << m_semanticLoadBuf;
    m_semanticLoadBuf.clear();
}

void Ps2GgpoSession::writeInputTrace(const char *kind, uint32_t lframe, int slot, uint32_t btn)
{
    // KI-46 sibling buffering: accumulate lines in memory, one-shot flush at run
    // end (destructor + online-loop end), kill-safety valve every
    // kInputTraceFlushEvery appends. Per-slot lines (slot=0/1) per the approved
    // design; st approximates confirmed/predicted as filled/unfilled against the
    // 0xFFFF released default (the GGPO API exposes no per-slot status).
    constexpr uint64_t kInputTraceFlushEvery = 256;
    std::ostringstream line;
    line << "[ggpo:itrace] kind=" << kind << " lframe=" << lframe
         << " seat=" << _localSeat << " slot=" << slot
         << " btn=0x" << std::hex << btn
         << " st=" << (btn == 0xFFFFu ? "unfilled" : "filled") << std::dec << '\n';
    m_inputTraceBuf += line.str();
    ++m_inputTraceAppends;
    if (m_inputTraceAppends % kInputTraceFlushEvery == 0)
    {
        flushInputTrace();
    }
}

bool Ps2GgpoSession::onBeginGame(const char * /*game*/)
{
    // Deprecated by GGPO; must be implemented but carries no state.
    return true;
}

GameState *Ps2GgpoSession::findState(uint32_t frame)
{
    if (_stateRing.empty())
    {
        return nullptr;
    }
    const std::unique_ptr<StateSlot> &slot = _stateRing[frame % _ringSlots];
    if (!slot)
    {
        return nullptr;
    }
    return (slot->frame == frame) ? &slot->state : nullptr;
}

bool Ps2GgpoSession::onSaveGameState(unsigned char **buffer, int *len, int *checksum, int frame)
{
    if (buffer == nullptr || len == nullptr || checksum == nullptr)
    {
        return false;
    }
    // Timing: save + checksum = the per-frame save cost (perf verification,
    // user request 2026-12-09: rollback-overhead measurement).
    const auto tSave0 = std::chrono::steady_clock::now();
    const uint32_t f = static_cast<uint32_t>(frame);
    // Ring slot reuse: the slot's rdram buffer persists, so saveState re-copies
    // into an already-32MB vector (warm ~3.5ms) instead of cold-allocating 32MB
    // per frame (the old std::map inserted a fresh empty GameState per key).
    const std::unique_ptr<StateSlot> &slot = _stateRing[f % _ringSlots];
    slot->frame = f;
    GameState &state = slot->state;
    const bool useDelta = ggpoDeltaSaveEnabled();
    const bool isBase = useDelta && (f % ggpoAnchorInterval(_baseInterval)) == 0u;
    const bool dbg = ggpoDebugEnabled();
    uint32_t dbgPages = 0;
    if (useDelta && isBase)
    {
        // §14.1-E rolling base: full snapshot every N frames. Reset dirty tracking
        // right after so the following delta captures exactly the writes since
        // this base (saveState itself does not consume the bitmap).
        _runtime.saveState(state);
        _runtime.resetRdramDirtyTracking();
    }
    else if (useDelta)
    {
        // §14.1-E delta: dirty-page rdram list (bitmap consumed) + always-full
        // remainder; state.rdram stays empty for delta entries.
        if (dbg)
        {
            dbgPages = _runtime.rdramDirtyPageCount();
        }
        _runtime.saveStateDelta(state);
    }
    else
    {
        // Bisect mode (PS2X_GGPO_DELTA=0): full save for every frame (no delta,
        // no base rotation, no eviction — short diagnostic runs only).
        _runtime.saveState(state);
    }
    const auto tSave1 = std::chrono::steady_clock::now();

    // Checksum: hash the LIVE runtime rdram, not state.rdram — delta entries carry
    // an empty rdram vector, so hashing the stored state would yield a constant
    // and defeat synctest verification (design §14.5). Full subsystem coverage in
    // synctest mode (where GGPO compares predicted-vs-actual checksums).
    // DEFERRED when no consumer needs it (perf: ~2.2ms/frame for the 32MB hash).
    // The GGPO core does NOT read the per-frame checksum in normal (non-synctest)
    // mode: sync.cpp:211 only stores it into FrameInfo, and synctest.cpp:117-150
    // is the sole consumer (predicted-vs-actual verify). The runner's own consumers
    // are all env-gated — ggpoChecksumLogEnabled (item1 cross-seat fingerprint),
    // ggpoDebugEnabled (_debugRdramHash chain diag, also read on the load side),
    // _synctestMode. needChecksum uses those same gates, so in pure production
    // (none set) the hash is skipped and *checksum=0 — unread by GGPO in normal
    // mode and not sent on the wire. Hashing is read-only w.r.t. state (does not
    // mutate rdram), so state evolution / determinism (drift 0) is unaffected, and
    // every gated consumer still gets hr whenever it is enabled.
    const bool needChecksum =
        _synctestMode || ggpoDebugEnabled() || ggpoChecksumLogEnabled() ||
        (_periodicChecksumN > 0 && (f % static_cast<uint32_t>(_periodicChecksumN)) == 0u);
    uint64_t hr = needChecksum
                      ? ggpoSessionRdramHash64(_runtime.memory().getRDRAM(), PS2_RAM_SIZE)
                      : 0u;
    uint64_t h = hr;
    if (_synctestMode)
    {
        SaveStatePartsHash parts{};
        _runtime.computeSaveStatePartsHash(parts);
        h ^= parts.aggregate;
    }
    const auto tSave2 = std::chrono::steady_clock::now();
    // save-timing split: saveState copy vs checksum hash (cold-alloc analysis).
    const uint64_t saveUs = ggpoElapsedUs(tSave0, tSave1);
    const uint64_t cksumUs = ggpoElapsedUs(tSave1, tSave2);
    _saveStateTiming.add(saveUs);
    _checksumTiming.add(cksumUs);
    if (_sdEnabled)
    {
        ++_sd.saveN;
        _sd.saveSumUs += saveUs;
        if (saveUs > _sd.saveMaxUs) { _sd.saveMaxUs = saveUs; }
        ++_sd.cksumN;
        _sd.cksumSumUs += cksumUs;
        if (cksumUs > _sd.cksumMaxUs) { _sd.cksumMaxUs = cksumUs; }
    }
    // Item 1 (2026-12-14): rollback-depth baseline + per-frame cross-seat state
    // fingerprint (the live rdram hash GGPO already computes; PS2X_ONLINE_INPUT_LOG).
    _lastSavedFrame = f;
    if (ggpoChecksumLogEnabled())
    {
        // KI-46 fix (2026-12-15): buffer the line instead of a per-frame cerr
        // write inside the save span. Controlled ON/OFF runs (ki46_obs1-4)
        // measured this single line write as the ~880-950ms/frame slow-mode
        // source (ON save avg 880/915ms vs OFF 5.2ms, identical hash work).
        // Same pattern as peer-stats (f322610): accumulate in memory, one-shot
        // flush at run end (destructor + online-loop end) plus a kill-safety
        // valve every kChecksumFlushEvery appends. Line format unchanged so
        // item1_input_check still parses it.
        constexpr uint64_t kChecksumFlushEvery = 256;
        std::ostringstream line;
        line << "[ggpo:state-checksum] frame=" << f << " seat=" << _localSeat
             << " rdram=0x" << std::hex << hr << std::dec << '\n';
        m_checksumBuf += line.str();
        ++m_checksumAppends;
        if (m_checksumAppends % kChecksumFlushEvery == 0)
        {
            flushChecksumLog();
        }
    }
    // Periodic checksum (decisions/2026-12-16-periodic-checksum-n10-design.md):
    // every N frames, observation-only [checksum:N] line reusing hr above
    // (same live-rdram scope as [ggpo:state-checksum]). Buffered into the
    // same checksum buffer (KI-46 valve pattern); OFF (default) emits nothing.
    if (_periodicChecksumN > 0 && (f % static_cast<uint32_t>(_periodicChecksumN)) == 0u)
    {
        std::ostringstream line;
        line << "[checksum:N] frame=" << f << " seat=" << _localSeat
             << " hash=0x" << std::hex << hr << std::dec << '\n';
        m_checksumBuf += line.str();
        ++m_checksumAppends;
        if (m_checksumAppends % 256 == 0)
        {
            flushChecksumLog();
        }
    }
    if (dbg)
    {
        _debugRdramHash[f] = hr;
        std::cerr << "[ggpo:dbg] save frame=" << f
                  << " mode=" << (!useDelta ? "full" : (isBase ? "base" : "delta"))
                  << " pages=" << dbgPages
                  << " deltaStoredPages=" << state.rdramDirtyPages.size()
                  << " rdramHash=0x" << std::hex << hr << std::dec << std::endl;
        // Save-time completeness self-check (corrected 2026-12-11). The previous
        // version reconstructed base(b) + delta(f) ALONE, but delta(f) is per-frame
        // (saveStateDelta consumes the bitmap at every save), so pages written
        // earlier in the base interval — correctly captured by the chain deltas
        // delta(b+1)..delta(f-1) — were falsely reported as "missed". That
        // diagnostic artifact is what made iso9 conclude "delta LOSSY" / heap-gp-
        // runtime marking gaps, even though the load-time chain restore in
        // onLoadGameState matched (match=1) and the DELTA determinism test was
        // divergent=0. Correct check: reconstruct base(b) + the FULL chain
        // delta(b+1)..delta(f) — the same cumulative reconstruction onLoadGameState
        // performs for rollback — and compare against live rdram. match=1 +
        // diffPages=0 proves the chain fully reconstructs live state => marking
        // complete; any diffPages>0 are real missed chokepoints (writer regions).
        if (useDelta && !isBase)
        {
            const uint32_t b = f - (f % _baseInterval);
            GameState *const bitState = findState(b);
            if (bitState != nullptr && !bitState->rdramDeltaEncoded &&
                bitState->rdram.size() == PS2_RAM_SIZE)
            {
                std::vector<uint8_t> recon(bitState->rdram);
                bool chainOk = true;
                for (uint32_t t = b + 1u; t <= f; ++t)
                {
                    const GameState *const ds = (t == f) ? &state : findState(t);
                    if (ds == nullptr || !ds->rdramDeltaEncoded)
                    {
                        chainOk = false;
                        break;
                    }
                    for (size_t i = 0; i < ds->rdramDirtyPages.size(); ++i)
                    {
                        const uint32_t page = ds->rdramDirtyPages[i];
                        if (page < PS2_RAM_DIRTY_PAGE_COUNT)
                        {
                            std::memcpy(recon.data() + static_cast<size_t>(page) * 4096u,
                                        ds->rdramDirtyData.data() + i * 4096u, 4096u);
                        }
                    }
                }
                if (!chainOk)
                {
                    std::cerr << "[ggpo:dbg] selfcheck frame=" << f
                              << " chain-gap (a delta in base+1..frame is missing)"
                              << std::endl;
                }
                else
                {
                    const uint64_t rh = ggpoSessionRdramHash64(recon.data(), recon.size());
                    const uint8_t *const reconR = recon.data();
                    const uint8_t *const liveR = _runtime.memory().getRDRAM();
                    uint32_t diffCount = 0;
                    int logged = 0;
                    for (uint32_t page = 0; page < PS2_RAM_DIRTY_PAGE_COUNT; ++page)
                    {
                        if (std::memcmp(reconR + static_cast<size_t>(page) * 4096u,
                                        liveR + static_cast<size_t>(page) * 4096u,
                                        4096u) != 0)
                        {
                            ++diffCount;
                            if (logged < 64)
                            {
                                std::cerr << "[ggpo:dbg] missed page " << page << " (addr 0x"
                                          << std::hex << (static_cast<uint64_t>(page) * 4096u)
                                          << std::dec << ")";
                                if (logged < 6)
                                {
                                    const uint8_t *const ob =
                                        reconR + static_cast<size_t>(page) * 4096u;
                                    const uint8_t *const nb =
                                        liveR + static_cast<size_t>(page) * 4096u;
                                    std::cerr << " recon=";
                                    for (int i = 0; i < 16; ++i)
                                    {
                                        std::cerr << std::hex << static_cast<int>(ob[i]);
                                    }
                                    std::cerr << " live=";
                                    for (int i = 0; i < 16; ++i)
                                    {
                                        std::cerr << std::hex << static_cast<int>(nb[i]);
                                    }
                                }
                                std::cerr << std::dec << std::endl;
                                ++logged;
                            }
                        }
                    }
                    std::cerr << "[ggpo:dbg] selfcheck frame=" << f << " reconHash=0x"
                              << std::hex << rh << std::dec << " match=" << ((rh == hr) ? 1 : 0)
                              << " diffPages=" << diffCount << std::endl;
                }
            }
        }
    }
    _saveTiming.add(ggpoElapsedUs(tSave0, std::chrono::steady_clock::now()));

    // §14.1-E: the state ring (slot = frame % _ringSlots) reuses slots by
    // frame parity, so frames older than _ringSlots are implicitly dropped
    // (their slots overwritten) as the simulation advances. The slot count is
    // sized to exceed the retention window (ggpoStateRingSlotsFor: worst-case
    // rollback depth budget slots-N+2), so no live frame is evicted while
    // reachable. No explicit eviction needed.

    // Semantic new-format observation (design §6, semantic mode = default since 2026-12-18):
    // capture the full-slot semantic state (11 segments / 16,947 B) + semantic hash
    // + full crc into the ring slot, for leak-conjunction detection (semantic hash
    // unchanged while full crc changes = uncaptured state) and future memory
    // reduction. The full GameState save above remains the PRIMARY store, so GGPO
    // rollback stays correct: the semantic capture is rdram-only and does NOT carry
    // EE scheduler / IOP / GS state, so a semantic-only ring cannot reconstruct a
    // full rollback state on its own. Memory reduction (semantic-only ring) is
    // deferred until the bone re-derivation rollback test verifies semantic
    // sufficiency (condition 2, design §6/§8). Old format (PS2X_SEMANTIC_STATE=0,
    // _semanticMode false) skips this block entirely -- the old path is
    // byte-identical (C-a inertness gate, design §7). One cached-bool branch; no
    // per-frame getenv.
    if (_semanticMode && semanticCaptureEnabled())
    {
        const bool capProf = loadProfEnabled();
        const auto tCap0 = capProf ? std::chrono::steady_clock::now()
                                    : std::chrono::steady_clock::time_point{};
        slot->semantic = semantic_state::captureFullSlot(
            _runtime.memory().getRDRAM(), f, semanticFullCrcEnabled());
        if (capProf)
        {
            ++m_semCapN;
            m_semCapSumUs += ggpoElapsedUs(tCap0, std::chrono::steady_clock::now());
        }
    }

    auto *handle = new GgpoStateHandle{f};
    *buffer = reinterpret_cast<unsigned char *>(handle);
    *len = static_cast<int>(sizeof(GgpoStateHandle));
    *checksum = static_cast<int>(h ^ (h >> 32));
    return true;
}

bool Ps2GgpoSession::onLoadGameState(unsigned char *buffer, int /*len*/)
{
    if (buffer == nullptr)
    {
        return false;
    }
    const uint32_t frame = reinterpret_cast<const GgpoStateHandle *>(buffer)->frame;
    // Item 1 (2026-12-14): rollback event + depth (PS2X_ONLINE_INPUT_LOG).
    // depth = frames re-simulated to reach this load target (lastSaved - loaded).
    if (ggpoInputLogEnabled())
    {
        const uint32_t lastSaved = _lastSavedFrame;
        const long depth = (lastSaved != 0xFFFFFFFFu)
                               ? static_cast<long>(lastSaved) - static_cast<long>(frame)
                               : -1L;
        if (_sdEnabled || _stallBufEnabled)
        {
            std::ostringstream rbLine;
            rbLine << "[ggpo:rollback] seat=" << _localSeat << " loaded=" << frame
                   << " lastSaved=" << lastSaved << " depth=" << depth;
            sdEmitEventLine(rbLine.str()); // F buffer / E-time / (F off) cerr
        }
        else
        {
            std::cerr << "[ggpo:rollback] seat=" << _localSeat << " loaded=" << frame
                      << " lastSaved=" << lastSaved << " depth=" << depth << std::endl;
        }
    }
    GameState *const cur = findState(frame);
    if (cur == nullptr)
    {
        std::cerr << "[ggpo:load] frame " << frame << " not found in state ring" << std::endl;
        return false;
    }
    const auto tLoad0 = std::chrono::steady_clock::now();
    if (cur->rdramDeltaEncoded)
    {
        // §14.1-E chain restore: walk down to the retained full base, load it,
        // then apply each delta on top in order. loadStateDelta's contract is
        // "current rdram == the delta's base", which holds frame-by-frame along
        // the chain (base load, then delta B+1, B+2, ...).
        uint32_t base = frame;
        while (base > 0u)
        {
            GameState *const bitState = findState(base);
            if (bitState == nullptr || !bitState->rdramDeltaEncoded)
            {
                break;
            }
            --base;
        }
        GameState *const baseState = findState(base);
        if (baseState == nullptr || baseState->rdramDeltaEncoded)
        {
            std::cerr << "[ggpo:load] no full base retained for frame " << frame
                      << " (base=" << base << ")" << std::endl;
            return false;
        }
        const auto tBase0 = std::chrono::steady_clock::now();
        _runtime.loadState(*baseState);
        if (loadProfEnabled())
        {
            ++m_loadProfBaseN;
            m_loadProfBaseSumUs += ggpoElapsedUs(tBase0, std::chrono::steady_clock::now());
        }
        if (ggpoDebugEnabled())
        {
            const uint64_t bh = ggpoSessionRdramHash64(_runtime.memory().getRDRAM(), PS2_RAM_SIZE);
            const auto bhash = _debugRdramHash.find(base);
            std::cerr << "[ggpo:dbg] post-base-load frame=" << base << " liveHash=0x" << std::hex
                      << bh << std::dec << " savedBaseHash=0x"
                      << std::hex << (bhash != _debugRdramHash.end() ? bhash->second : 0) << std::dec
                      << " match=" << ((bhash != _debugRdramHash.end() && bhash->second == bh) ? 1 : 0)
                      << std::endl;
        }
        const bool finalRemainder = loadChainFinalRemainderEnabled();
        const bool iopFinal = loadChainIopFinalEnabled();
        for (uint32_t t = base + 1u; t <= frame; ++t)
        {
            GameState *const ditState = findState(t);
            if (ditState == nullptr || !ditState->rdramDeltaEncoded)
            {
                std::cerr << "[ggpo:load] delta chain gap at frame " << t << std::endl;
                return false;
            }
            const auto tDelta0 = std::chrono::steady_clock::now();
            if ((finalRemainder || iopFinal) && t < frame)
            {
                // Intermediate delta: rdram pages only, plus sequential IOP
                // state. The full remainder is absolute and overwritten by the
                // next delta; IOP RAM page-diff restore is sequential, so RAM
                // stays per-delta (all other IOP state is final-delta only
                // when PS2X_LOAD_CHAIN_IOP_FINAL is set).
                _runtime.loadStateDelta(*ditState, false);
                if (iopFinal)
                {
                    _runtime.restoreIopRamOnly(*ditState);
                }
                else
                {
                    _runtime.restoreIopSubsystemOnly(*ditState);
                }
            }
            else
            {
                _runtime.loadStateDelta(*ditState);
            }
            if (loadProfEnabled())
            {
                ++m_loadProfDeltaN;
                m_loadProfDeltaSumUs += ggpoElapsedUs(tDelta0, std::chrono::steady_clock::now());
            }
        }
    }
    else
    {
        _runtime.loadState(*cur);
    }
    // Semantic new-format restore-fidelity + leak-conjunction check (design §6,
    // semantic mode = default since 2026-12-18). The full restore above already
    // restored the semantic segments (they are part of rdram); verify the live
    // semantic hash and full crc match the saved capture (restore fidelity), and log
    // the conjunction (semantic hash unchanged while full crc changed since save =
    // uncaptured state). Observation-only: guest state is already restored; this
    // reads + logs. Old format (PS2X_SEMANTIC_STATE=0) skips it (byte-identical old
    // path). One cached-bool branch; the
    // full-rdram hash reuses the same FNV-1a family as the existing checksum.
    // The semantic capture lives on the StateSlot (not GameState); findState returned
    // &slot->state, so reach the slot via the ring index (the cur != nullptr check
    // above already validated the slot's frame tag).
    const auto tSemantic0 = loadProfEnabled() ? std::chrono::steady_clock::now()
                                              : std::chrono::steady_clock::time_point{};
    if (_semanticMode && semanticLoadCheckEnabled())
    {
        const std::unique_ptr<StateSlot> &semSlot = _stateRing[frame % _ringSlots];
        if (semSlot && semSlot->semantic.valid)
        {
            const uint8_t *const liveR = _runtime.memory().getRDRAM();
            const uint64_t liveSem = semantic_state::semanticHash(liveR);
            // When FULL_CRC capture is off, saved fullCrc is not computed, so
            // the crc comparison is meaningless: skip it (fidelity = semantic
            // only) instead of reporting a permanent false mismatch. This
            // keeps the load check cheap (~semHash only) for discrimination
            // runs; FULL_CRC on keeps the full conjunction check.
            const bool useCrc = semanticFullCrcEnabled();
            const uint64_t liveCrc = useCrc ? semantic_state::fullRdramHash(liveR) : 0u;
            const bool semFidelity = (liveSem == semSlot->semantic.semHash);
            const bool crcFidelity = !useCrc || (liveCrc == semSlot->semantic.fullCrc);
            const bool leakConj = useCrc && (liveSem == semSlot->semantic.semHash) &&
                                  (liveCrc != semSlot->semantic.fullCrc);
            // C-f fix (2026-12-18): buffer the [ggpo:semantic] load line instead of
            // a per-load cerr write. std::cerr is unitbuf — the ~10 << ops below were
            // ~10 immediate flushes per load (measured C-arm load avg 651/1901ms vs
            // A/B 4-10ms; KI-46 sibling mechanism). Same pattern as seat/checksum/
            // peer-stats: accumulate in memory, one-shot flush at run end (destructor)
            // plus kill-safety valve every kSemanticLoadFlushEvery appends. Line format
            // unchanged so semantic fidelity observation still parses. Observation-only;
            // semantic-mode only (old-format path skips this block — byte-identical).
            constexpr uint64_t kSemanticLoadFlushEvery = 256;
            std::ostringstream semLine;
            semLine << "[ggpo:semantic] load frame=" << frame
                    << " fidelity=" << ((semFidelity && crcFidelity) ? 1 : 0)
                    << " leakConj=" << (leakConj ? 1 : 0)
                    << " liveSem=0x" << std::hex << liveSem
                    << " savedSem=0x" << semSlot->semantic.semHash
                    << " liveCrc=0x" << liveCrc
                    << " savedCrc=0x" << semSlot->semantic.fullCrc
                    << std::dec << '\n';
            m_semanticLoadBuf += semLine.str();
            ++m_semanticLoadAppends;
            if (m_semanticLoadAppends % kSemanticLoadFlushEvery == 0)
            {
                flushSemanticLoadLog();
            }
        }
    }
    if (loadProfEnabled())
    {
        ++m_loadProfSemanticN;
        m_loadProfSemanticSumUs += ggpoElapsedUs(tSemantic0, std::chrono::steady_clock::now());
    }
    if (ggpoDebugEnabled())
    {
        const uint64_t hr = ggpoSessionRdramHash64(_runtime.memory().getRDRAM(), PS2_RAM_SIZE);
        const auto dit = _debugRdramHash.find(frame);
        const bool match = (dit != _debugRdramHash.end()) && (dit->second == hr);
        std::cerr << "[ggpo:dbg] load frame=" << frame
                  << " mode=" << (cur->rdramDeltaEncoded ? "chain" : "full")
                  << " recon=0x" << std::hex << hr << std::dec
                  << " saved=0x" << std::hex << (dit != _debugRdramHash.end() ? dit->second : 0) << std::dec
                  << " match=" << (match ? 1 : 0) << std::endl;
    }
    const uint64_t loadUs = ggpoElapsedUs(tLoad0, std::chrono::steady_clock::now());
    _loadTiming.add(loadUs);
    if (_sdEnabled)
    {
        ++_sd.loadN;
        _sd.loadSumUs += loadUs;
        if (loadUs > _sd.loadMaxUs) { _sd.loadMaxUs = loadUs; }
    }
    return true;
}

bool Ps2GgpoSession::onLogGameState(char *filename, unsigned char *buffer, int /*len*/)
{
    // Handle approach: the buffer is opaque, so log the frame it references. A full
    // human-readable state dump (design §3.4 log_game_state) is a diagnostic nicety
    // deferred; rollback correctness does not depend on it.
    uint32_t frame = 0;
    if (buffer != nullptr)
    {
        frame = reinterpret_cast<const GgpoStateHandle *>(buffer)->frame;
    }
    std::cerr << "[ggpo:log] frame=" << frame << (filename != nullptr ? " (file dump requested)" : "") << std::endl;
    return true;
}

void Ps2GgpoSession::onFreeBuffer(void *buffer)
{
    if (buffer == nullptr)
    {
        return;
    }
    auto *handle = static_cast<GgpoStateHandle *>(buffer);
    // §14.1-E: do NOT erase the side-table entry here. GGPO frees ring buffers
    // ~10 frames behind, but frames below the ring are still chain anchors or
    // chain steps for older live rollback targets (base B-N covers [B-N, B-1]).
    // Side-table eviction is owned by the rolling-base rotation in
    // onSaveGameState, which keeps exactly the retained window.
    delete handle;
}

bool Ps2GgpoSession::onAdvanceFrame(int /*flags*/)
{
    // Called by GGPO during a rollback to re-simulate exactly one frame. Per
    // ggponet.h: synchronize_input before the frame, ggpo_advance_frame after.
    if (_session == nullptr)
    {
        return false;
    }
    // Released default for slots synchronize_input does not fill (see advanceOneFrame).
    uint32_t inputs[GGPO_MAX_PLAYERS];
    for (uint32_t i = 0; i < GGPO_MAX_PLAYERS; ++i)
    {
        inputs[i] = 0xFFFFu;
    }
    int disconnectFlags = 0;
    GGPOErrorCode rc = ggpo_synchronize_input(_session, inputs, static_cast<int>(sizeof(inputs)), &disconnectFlags);
    if (!GGPO_SUCCEEDED(rc))
    {
        std::cerr << "[ggpo:advance_frame] synchronize_input failed rc=" << static_cast<int>(rc) << std::endl;
        return false;
    }
    PS2Runtime::FrameInput fi;
    fi.frameNumber = _framesSimulated++;
    if (_numPlayers >= 2)
    {
        // Per-port model (item 1, 2026-12-14): rollback re-simulation must use
        // the same full input set as the forward frame (P1=inputs[0],
        // P2=inputs[1]) or the re-simulated state would not match the saved one.
        fi.buttons = inputs[0];
        fi.buttons2 = static_cast<uint16_t>(inputs[1]);
        fi.useButtons2 = true;
    }
    else
    {
        // Solo/synctest: historical local-seat behavior (inputs[seatIdx]).
        const int seatIdx = (_localSeat >= 1 && _localSeat <= GGPO_MAX_PLAYERS) ? (_localSeat - 1) : 0;
        fi.buttons = inputs[seatIdx];
    }
    const auto tStep0 = std::chrono::steady_clock::now();
    const bool stepped = _runtime.step(fi);
    const uint64_t resimStepUs = ggpoElapsedUs(tStep0, std::chrono::steady_clock::now());
    _stepTiming.add(resimStepUs);
    if (_sdEnabled)
    {
        ++_sd.stepN;
        _sd.stepSumUs += resimStepUs;
        if (resimStepUs > _sd.stepMaxUs) { _sd.stepMaxUs = resimStepUs; }
    }
    if (!stepped)
    {
        std::cerr << "[ggpo:advance_frame] step did not advance (frame=" << fi.frameNumber << ")" << std::endl;
        return false;
    }
    ggpo_advance_frame(_session);
    if (ggpoInputTraceEnabled())
    {
        // Re-simulated frame: the save callback for this frame runs inside
        // advance_frame (re-save), so _lastSavedFrame carries this resim's GGPO
        // frame. Cross-referencing the fwd line at the same lframe reveals
        // candidate (i): a resim slot left at the 0xFFFF released default while
        // the original frame consumed a pressed mask.
        const uint32_t lframe = (_lastSavedFrame == 0xFFFFFFFFu) ? 0u : _lastSavedFrame;
        writeInputTrace("resim", lframe, 0, inputs[0]);
        if (_numPlayers >= 2)
        {
            writeInputTrace("resim", lframe, 1, inputs[1]);
        }
    }
    return true;
}

void Ps2GgpoSession::printTimingSummary() const
{
    // Perf-verification summary (user request 2026-12-09): count + min/avg/max
    // microseconds per op. save = saveState+checksum per saved frame; load =
    // loadState per rollback frame; step = guest-frame simulation (driver loop +
    // rollback re-simulation). 60fps budget reference: 16,667 us/frame.
    const auto line = [](const char *name, const OpTiming &t)
    {
        std::cerr << "[ggpo:timing] " << name
                  << " n=" << t.count
                  << " us min/avg/max=" << (t.count ? t.minUs : 0) << "/"
                  << static_cast<uint64_t>(t.avgUs()) << "/" << t.maxUs
                  << std::endl;
    };
    // Buffer the shutdown dump (2026-12-19 fix): per-line std::cerr flush on S: was
    // the shutdown rate limiter (OFF1: ~250 dump lines took ~4 min after loop end
    // with CPU idle; KI-46 per-line flush precedent). Accumulate in memory and
    // flush once; content and ordering unchanged (observation-only, no window effect).
    std::ostringstream shutdownDumpBuf;
    std::streambuf *const shutdownDumpOldBuf = std::cerr.rdbuf(shutdownDumpBuf.rdbuf());
    line("save", _saveTiming);
    line("saveState", _saveStateTiming);
    line("checksum", _checksumTiming);
    line("load", _loadTiming);
    line("step", _stepTiming);
    if (loadProfEnabled())
    {
        std::cerr << "[load-prof] base n=" << m_loadProfBaseN
                  << " avg_us=" << (m_loadProfBaseN ? m_loadProfBaseSumUs / m_loadProfBaseN : 0)
                  << " | delta n=" << m_loadProfDeltaN
                  << " avg_us=" << (m_loadProfDeltaN ? m_loadProfDeltaSumUs / m_loadProfDeltaN : 0)
                  << " | semantic n=" << m_loadProfSemanticN
                  << " avg_us=" << (m_loadProfSemanticN ? m_loadProfSemanticSumUs / m_loadProfSemanticN : 0)
                  << std::endl;
        std::cerr << "[semantic-cap] n=" << m_semCapN
                  << " avg_us=" << (m_semCapN ? m_semCapSumUs / m_semCapN : 0)
                  << " fullCrcEnabled=" << (semanticFullCrcEnabled() ? 1 : 0) << std::endl;
    }
    // PS2X_SAVE_PROFILE probe (perf item1): one-shot [save-prof] breakdown dump.
    ps2FrameProf::dumpSaveProfile();
    // PS2X_STEP_DEEP probe (task post-c1-step-prof-probe): one-shot [step-deep]
    // breakdown dump (dispatch hist / RPC traffic / dirty distribution; inert unless set).
    ps2FrameProf::dumpStepDeep();
    // PS2X_PERF_PC_TIME probe (task 2026-12-18-dispatch-optimization-investigation):
    // one-shot [step-deep] pc_time dump (per-target-PC execution time + mechanism
    // split; inert unless set).
    ps2FrameProf::dumpPerfPcTime();
    // PS2X_LABEL_FREQ probe (diagnostic, default OFF): one-shot label_freq dump.
    ps2FrameProf::dumpLabelFreq();
    // Remainder breakdown probe dump (inert unless PS2X_REMAINDER_PROF is set).
    _runtime.dumpRemainderProfile();
    // PS2X_DMA_PROF payload probe dump (inert unless set; task dispatch-optimization).
    ps2_dma_prof::dump();
    std::cerr.rdbuf(shutdownDumpOldBuf);
    std::cerr << shutdownDumpBuf.str();
}

// --- Stall countermeasure implementations (E/F/A3; task 2026-12-17) ---------
// All observation-only: clock reads + counters + buffering. The simulation
// state and rdram checksums are untouched (determinism-gate verified). Default
// off = production zero-impact (cached-bool checks only).

void Ps2GgpoSession::sdNoteEvwriteUs(uint64_t us)
{
    // H4 W signal: accumulate one event-line write-cost sample.
    ++_sd.evwriteN;
    _sd.evwriteSumUs += us;
    if (us > _sd.evwriteMaxUs)
    {
        _sd.evwriteMaxUs = us;
    }
}

void Ps2GgpoSession::stallDiagNoteTimesync(int framesAhead)
{
    if (!_sdEnabled)
    {
        return;
    }
    ++_sd.timesyncN;
    const uint64_t fa = static_cast<uint64_t>(framesAhead);
    if (_sd.faMin == 0 || fa < _sd.faMin) { _sd.faMin = fa; }
    if (fa > _sd.faMax) { _sd.faMax = fa; }
    _sd.faSum += fa;
}

void Ps2GgpoSession::sdEmitWindow(uint64_t frameNo)
{
    // Window-boundary network sample (E lag/ping/sendq signal; OBS_PEERSTATS
    // independent, 1 call/window). Read-only query.
    uint64_t lag = 0, ping = 0, sendq = 0;
    if (_session != nullptr && _remotePlayerHandle != GGPO_INVALID_HANDLE)
    {
        GGPONetworkStats stats{};
        const GGPOErrorCode rc = ggpo_get_network_stats(
            _session, static_cast<GGPOPlayerHandle>(_remotePlayerHandle), &stats);
        if (GGPO_SUCCEEDED(rc))
        {
            lag = static_cast<uint64_t>(stats.timesync.remote_frames_behind);
            ping = static_cast<uint64_t>(stats.network.ping);
            sendq = static_cast<uint64_t>(stats.network.send_queue_len);
        }
    }
    _sd.lagEnd = lag;
    if (ping > _sd.pingMax) { _sd.pingMax = ping; }
    if (sendq > _sd.sendqMax) { _sd.sendqMax = sendq; }

    const uint64_t nowUs = static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::microseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count());
    const double wallS = (nowUs >= _sd.winWallStartUs)
                             ? static_cast<double>(nowUs - _sd.winWallStartUs) / 1.0e6
                             : 0.0;
    const uint64_t frames = (frameNo >= _sd.winStart) ? (frameNo - _sd.winStart + 1) : 0;
    const double fps = (wallS > 0.0) ? (static_cast<double>(frames) / wallS) : 0.0;

    // Onset mark: first window with lag >= 20 (trigger-zone locator).
    int mark = 0;
    if (!_sdMarked && lag >= 20)
    {
        mark = 1;
        _sdMarked = true;
    }

    std::ostringstream line;
    line << "[stall-diag] win=" << _sdWinIndex
         << " frames=" << _sd.winStart << ".." << frameNo
         << " wall_s=" << wallS << " fps=" << fps
         << " step_n=" << _sd.stepN << " step_sum_us=" << _sd.stepSumUs << " step_max_us=" << _sd.stepMaxUs
         << " save_n=" << _sd.saveN << " save_sum_us=" << _sd.saveSumUs << " save_max_us=" << _sd.saveMaxUs
         << " cksum_n=" << _sd.cksumN << " cksum_sum_us=" << _sd.cksumSumUs << " cksum_max_us=" << _sd.cksumMaxUs
         << " load_n=" << _sd.loadN << " load_sum_us=" << _sd.loadSumUs << " load_max_us=" << _sd.loadMaxUs
         << " iter_n=" << _sd.iterN << " iter_sum_us=" << _sd.iterSumUs << " iter_max_us=" << _sd.iterMaxUs
         << " pump_sum_us=" << _sd.pumpSumUs << " pump_max_us=" << _sd.pumpMaxUs
         << " barrier_n=" << _sd.barrierN << " barrier_retries=" << _sd.barrierRetries
         << " barrier_wait_ms=" << _sd.barrierWaitMs
         << " rc4_n=" << _sd.rc4N
         << " timesync_n=" << _sd.timesyncN << " fa_min=" << _sd.faMin
         << " fa_max=" << _sd.faMax << " fa_sum=" << _sd.faSum
         << " lag=" << _sd.lagEnd << " ping_ms=" << _sd.pingMax << " sendq=" << _sd.sendqMax
         << " evwrite_n=" << _sd.evwriteN << " evwrite_sum_us=" << _sd.evwriteSumUs
         << " evwrite_max_us=" << _sd.evwriteMaxUs
         << " mark=" << mark << '\n';
    _sdBuf += line.str();
    ++_sdAppends;
    // Kill-survival valve: flush every _sdValveN windows (default 5; Phase 3
    // sets 1 to bound the tail-window loss).
    if (_sdAppends % _sdValveN == 0)
    {
        flushStallDiag();
    }

    // Reset for the next window.
    ++_sdWinIndex;
    _sd = StallDiagWindow{};
    _sd.winStart = frameNo + 1;
    _sd.winWallStartUs = nowUs;
}

void Ps2GgpoSession::stallDiagNoteFrame(uint64_t frameNo, uint64_t iterUs, uint64_t pumpUs,
                                        long long barrierMs, int barrierRetries)
{
    if (!_sdEnabled)
    {
        return;
    }
    // Lazy-init the window start on the first battle frame (winStart==0 unset).
    if (_sd.winStart == 0)
    {
        _sd.winStart = frameNo;
        _sd.winWallStartUs = static_cast<uint64_t>(
            std::chrono::duration_cast<std::chrono::microseconds>(
                std::chrono::steady_clock::now().time_since_epoch()).count());
    }
    // Feed the iteration wall breakdown.
    ++_sd.iterN;
    _sd.iterSumUs += iterUs;
    if (iterUs > _sd.iterMaxUs) { _sd.iterMaxUs = iterUs; }
    _sd.pumpSumUs += pumpUs;
    if (pumpUs > _sd.pumpMaxUs) { _sd.pumpMaxUs = pumpUs; }
    if (barrierRetries > 0) // hadBarrier (the barrier block always retries >=1)
    {
        ++_sd.barrierN;
        _sd.barrierRetries += static_cast<uint64_t>(barrierRetries);
        _sd.barrierWaitMs += static_cast<uint64_t>(barrierMs > 0 ? barrierMs : 0);
    }
    // Window boundary: emit once the window has accumulated _sdInterval frames.
    if (frameNo + 1 >= _sd.winStart + _sdInterval)
    {
        sdEmitWindow(frameNo);
    }
}

void Ps2GgpoSession::flushStallDiag()
{
    if (_sdBuf.empty())
    {
        return;
    }
    std::cerr << _sdBuf;
    _sdBuf.clear();
}

void Ps2GgpoSession::flushStallBuf()
{
    if (_stallBuf.empty())
    {
        return;
    }
    std::cerr << _stallBuf;
    _stallBuf.clear();
}

void Ps2GgpoSession::sdEmitEventLine(const std::string &line)
{
    // F/E-gated event-line emit (rc4/rollback/event/cu sites). Called only when
    // E or F is on (the sites keep the direct-cerr production path otherwise).
    // F on -> buffer (+kill-safety valve); else -> production cerr write.
    // E on -> time the output op into the evwrite accumulator (H4 W signal).
    const bool sdOn = _sdEnabled;
    std::chrono::steady_clock::time_point t0{};
    if (sdOn)
    {
        t0 = std::chrono::steady_clock::now();
    }
    if (_stallBufEnabled)
    {
        _stallBuf += line;
        _stallBuf += '\n';
        ++_stallBufAppends;
        if (_stallBufAppends % 256 == 0)
        {
            flushStallBuf();
        }
    }
    else
    {
        std::cerr << line << std::endl;
    }
    if (sdOn)
    {
        sdNoteEvwriteUs(ggpoElapsedUs(t0, std::chrono::steady_clock::now()));
    }
}

void Ps2GgpoSession::notePeerCaughtUp(uint64_t frameNo)
{
    // cu site (main.cpp "[online] peer caught up"), routed through the session
    // so F buffering + E evwrite timing apply. Production (E/F off): direct
    // cerr write, byte-identical to the original main.cpp line.
    if (_sdEnabled || _stallBufEnabled)
    {
        std::ostringstream line;
        line << "[online] peer caught up at frame " << frameNo;
        sdEmitEventLine(line.str());
    }
    else
    {
        std::cerr << "[online] peer caught up at frame " << frameNo << std::endl;
    }
}

void Ps2GgpoSession::applyPacingThrottle()
{
    // A3 (PS2X_GGPO_PACING): direct lag throttle. Sleep to pull the peer lag
    // (remote_frames_behind) back under the threshold before rc=4 can fire.
    // No-op when off / no session / no remote. Wall-clock sleep only: the
    // simulation state is unchanged (script runs checksum-identical ON/OFF).
    if (!_pacingEnabled || _session == nullptr || _remotePlayerHandle == GGPO_INVALID_HANDLE)
    {
        return;
    }
    GGPONetworkStats stats{};
    const GGPOErrorCode rc = ggpo_get_network_stats(
        _session, static_cast<GGPOPlayerHandle>(_remotePlayerHandle), &stats);
    if (!GGPO_SUCCEEDED(rc))
    {
        return;
    }
    const long long lag = static_cast<long long>(stats.timesync.remote_frames_behind);
    if (lag <= static_cast<long long>(_pacingLag))
    {
        return; // within threshold: no throttle
    }
    // sleep = min((lag - L)/60 * 1000, cap) ms
    const long long sleepMs = (lag - static_cast<long long>(_pacingLag)) * 1000 / 60;
    const long long capped = (sleepMs > static_cast<long long>(_pacingCapMs))
                                 ? static_cast<long long>(_pacingCapMs)
                                 : sleepMs;
    if (capped > 0)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(capped));
    }
}

#else // !PS2X_GGPO_AVAILABLE — stub fallback (GGPO artifacts not vendored)

Ps2GgpoSession::Ps2GgpoSession(PS2Runtime &runtime) : _runtime(runtime) {}

Ps2GgpoSession::~Ps2GgpoSession() = default;

bool Ps2GgpoSession::startSession(int, unsigned short, int, int, const char *, unsigned short)
{
    std::cerr << "[ggpo] GGPO unavailable (third_party/ggpo artifacts missing); session not started. "
                 "Vendor via docs/ai/tmp/ggpo_vendor_stage1.ps1"
              << std::endl;
    return false;
}

bool Ps2GgpoSession::waitForPeerSync(int) { return false; }

bool Ps2GgpoSession::startSynctest(int, int)
{
    std::cerr << "[ggpo] GGPO unavailable (third_party/ggpo artifacts missing); synctest not started." << std::endl;
    return false;
}

void Ps2GgpoSession::shutdown() {}

bool Ps2GgpoSession::advanceOneFrame(uint32_t) { return false; }

void Ps2GgpoSession::pumpNetwork(int) {}

void Ps2GgpoSession::logPeerStats(uint64_t) {}

void Ps2GgpoSession::flushPeerStats() {}

void Ps2GgpoSession::flushChecksumLog() {}

void Ps2GgpoSession::flushSeatLog() {}

void Ps2GgpoSession::flushInputTrace() {}

void Ps2GgpoSession::flushSemanticLoadLog() {}

bool Ps2GgpoSession::onBeginGame(const char *) { return true; }

bool Ps2GgpoSession::onSaveGameState(unsigned char **, int *, int *, int) { return false; }

bool Ps2GgpoSession::onLoadGameState(unsigned char *, int) { return false; }

bool Ps2GgpoSession::onLogGameState(char *, unsigned char *, int) { return true; }

void Ps2GgpoSession::onFreeBuffer(void *) {}

bool Ps2GgpoSession::onAdvanceFrame(int) { return false; }

void Ps2GgpoSession::printTimingSummary() {}

// Stall-countermeasure stubs (task 2026-12-17): no-ops when GGPO is absent
// (the online battle path that calls them is unreachable without a session).
void Ps2GgpoSession::stallDiagNoteFrame(uint64_t, uint64_t, uint64_t, long long, int) {}

void Ps2GgpoSession::flushStallDiag() {}

void Ps2GgpoSession::flushStallBuf() {}

void Ps2GgpoSession::notePeerCaughtUp(uint64_t) {}

void Ps2GgpoSession::applyPacingThrottle() {}

#endif // PS2X_GGPO_AVAILABLE