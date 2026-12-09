// GGPO rollback session bridge implementation (Phase 09). See ggpo_session.h.
//
// The real implementation is guarded by PS2X_GGPO_AVAILABLE (set by CMake when
// third_party/ggpo/{lib,bin} artifacts are vendored); a stub fallback keeps the
// runner target linkable when GGPO is absent (fresh clone without third_party).

#include "ggpo_session.h"

#include <chrono>
#include <iostream>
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
    uint64_t ggpoSessionRdramHash64(const std::vector<uint8_t> &rdram)
    {
        constexpr uint64_t kPrime = 0x100000001b3ull;
        constexpr uint64_t kOffset = 0xcbf29ce484222325ull;
        const size_t n = rdram.size();
        if (n == 0)
        {
            return kOffset;
        }
        const uint64_t *const words = reinterpret_cast<const uint64_t *>(rdram.data());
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
        const uint8_t *const tail = rdram.data() + wordCount * sizeof(uint64_t);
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
        if (info != nullptr)
        {
            std::cerr << "[ggpo:event] code=" << static_cast<int>(info->code);
            switch (info->code)
            {
            case GGPO_EVENTCODE_SYNCHRONIZING_WITH_PEER:
                std::cerr << " progress=" << info->u.synchronizing.count << "/" << info->u.synchronizing.total;
                break;
            case GGPO_EVENTCODE_TIMESYNC:
                std::cerr << " frames_ahead=" << info->u.timesync.frames_ahead;
                break;
            default:
                break;
            }
            std::cerr << std::endl;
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

Ps2GgpoSession::Ps2GgpoSession(PS2Runtime &runtime) : _runtime(runtime) {}

Ps2GgpoSession::~Ps2GgpoSession() { shutdown(); }

bool Ps2GgpoSession::startSession(int numPlayers, unsigned short localPort, int frameDelay)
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
    _numPlayers = numPlayers;
    _frameDelay = frameDelay;
    _synctestMode = false;
    _framesSimulated = 0;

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
              << " port=" << localPort << " frame_delay=" << _frameDelay << std::endl;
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
        // held frame (which erases the side-table entry) while still active.
        ggpo_close_session(_session);
        _session = nullptr;
    }
    if (ggpoSession_active == this)
    {
        ggpoSession_active = nullptr;
    }
    _sideTable.clear();
    _localPlayerHandle = -1;
    _framesSimulated = 0;
}

bool Ps2GgpoSession::advanceOneFrame(uint32_t localButtons)
{
    if (_session == nullptr)
    {
        return false;
    }
    // Submit this frame's local input, then synchronize to obtain the inputs to
    // use (this may trigger a rollback internally, re-simulating via onAdvanceFrame).
    GGPOErrorCode rc = ggpo_add_local_input(_session, static_cast<GGPOPlayerHandle>(_localPlayerHandle),
                                            &localButtons, static_cast<int>(sizeof(localButtons)));
    if (!GGPO_SUCCEEDED(rc))
    {
        std::cerr << "[ggpo] add_local_input failed rc=" << static_cast<int>(rc) << std::endl;
        return false;
    }

    uint32_t inputs[GGPO_MAX_PLAYERS] = {0};
    int disconnectFlags = 0;
    rc = ggpo_synchronize_input(_session, inputs, static_cast<int>(sizeof(inputs)), &disconnectFlags);
    if (!GGPO_SUCCEEDED(rc))
    {
        std::cerr << "[ggpo] synchronize_input failed rc=" << static_cast<int>(rc) << std::endl;
        return false;
    }

    PS2Runtime::FrameInput fi;
    fi.frameNumber = _framesSimulated++;
    fi.buttons = inputs[0];
    const auto tStep0 = std::chrono::steady_clock::now();
    const bool stepped = _runtime.step(fi);
    _stepTiming.add(ggpoElapsedUs(tStep0, std::chrono::steady_clock::now()));
    if (!stepped)
    {
        std::cerr << "[ggpo] step did not advance (frame=" << fi.frameNumber << ")" << std::endl;
        return false;
    }
    ggpo_advance_frame(_session);
    return true;
}

void Ps2GgpoSession::pumpNetwork(int timeoutMs)
{
    if (_session != nullptr)
    {
        ggpo_idle(_session, timeoutMs);
    }
}

bool Ps2GgpoSession::onBeginGame(const char * /*game*/)
{
    // Deprecated by GGPO; must be implemented but carries no state.
    return true;
}

bool Ps2GgpoSession::onSaveGameState(unsigned char **buffer, int *len, int *checksum, int frame)
{
    if (buffer == nullptr || len == nullptr || checksum == nullptr)
    {
        return false;
    }
    // Timing: saveState + checksum = the per-frame save cost (perf verification,
    // user request 2026-12-09: rollback-overhead measurement).
    const auto tSave0 = std::chrono::steady_clock::now();
    // Snapshot the full deterministic state for this frame into the side table.
    GameState &state = _sideTable[static_cast<uint32_t>(frame)];
    _runtime.saveState(state);

    // Checksum: rdram always; full subsystem coverage in synctest mode (where GGPO
    // compares predicted-vs-actual checksums to validate determinism/rollback).
    uint64_t h = ggpoSessionRdramHash64(state.rdram);
    if (_synctestMode)
    {
        SaveStatePartsHash parts{};
        _runtime.computeSaveStatePartsHash(parts);
        h ^= parts.aggregate;
    }
    _saveTiming.add(ggpoElapsedUs(tSave0, std::chrono::steady_clock::now()));

    auto *handle = new GgpoStateHandle{static_cast<uint32_t>(frame)};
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
    auto it = _sideTable.find(frame);
    if (it == _sideTable.end())
    {
        std::cerr << "[ggpo:load] frame " << frame << " not found in side table" << std::endl;
        return false;
    }
    const auto tLoad0 = std::chrono::steady_clock::now();
    _runtime.loadState(it->second);
    _loadTiming.add(ggpoElapsedUs(tLoad0, std::chrono::steady_clock::now()));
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
    _sideTable.erase(handle->frame);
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
    uint32_t inputs[GGPO_MAX_PLAYERS] = {0};
    int disconnectFlags = 0;
    GGPOErrorCode rc = ggpo_synchronize_input(_session, inputs, static_cast<int>(sizeof(inputs)), &disconnectFlags);
    if (!GGPO_SUCCEEDED(rc))
    {
        std::cerr << "[ggpo:advance_frame] synchronize_input failed rc=" << static_cast<int>(rc) << std::endl;
        return false;
    }
    PS2Runtime::FrameInput fi;
    fi.frameNumber = _framesSimulated++;
    fi.buttons = inputs[0];
    const auto tStep0 = std::chrono::steady_clock::now();
    const bool stepped = _runtime.step(fi);
    _stepTiming.add(ggpoElapsedUs(tStep0, std::chrono::steady_clock::now()));
    if (!stepped)
    {
        std::cerr << "[ggpo:advance_frame] step did not advance (frame=" << fi.frameNumber << ")" << std::endl;
        return false;
    }
    ggpo_advance_frame(_session);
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
    line("save", _saveTiming);
    line("load", _loadTiming);
    line("step", _stepTiming);
}

#else // !PS2X_GGPO_AVAILABLE — stub fallback (GGPO artifacts not vendored)

Ps2GgpoSession::Ps2GgpoSession(PS2Runtime &runtime) : _runtime(runtime) {}

Ps2GgpoSession::~Ps2GgpoSession() = default;

bool Ps2GgpoSession::startSession(int, unsigned short, int)
{
    std::cerr << "[ggpo] GGPO unavailable (third_party/ggpo artifacts missing); session not started. "
                 "Vendor via docs/ai/tmp/ggpo_vendor_stage1.ps1"
              << std::endl;
    return false;
}

bool Ps2GgpoSession::startSynctest(int, int)
{
    std::cerr << "[ggpo] GGPO unavailable (third_party/ggpo artifacts missing); synctest not started." << std::endl;
    return false;
}

void Ps2GgpoSession::shutdown() {}

bool Ps2GgpoSession::advanceOneFrame(uint32_t) { return false; }

void Ps2GgpoSession::pumpNetwork(int) {}

bool Ps2GgpoSession::onBeginGame(const char *) { return true; }

bool Ps2GgpoSession::onSaveGameState(unsigned char **, int *, int *, int) { return false; }

bool Ps2GgpoSession::onLoadGameState(unsigned char *, int) { return false; }

bool Ps2GgpoSession::onLogGameState(char *, unsigned char *, int) { return true; }

void Ps2GgpoSession::onFreeBuffer(void *) {}

bool Ps2GgpoSession::onAdvanceFrame(int) { return false; }

void Ps2GgpoSession::printTimingSummary() {}

#endif // PS2X_GGPO_AVAILABLE