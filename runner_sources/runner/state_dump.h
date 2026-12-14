#pragma once

// GameState binary dump/load for charselect snapshot transfer (addendum 55/57,
// user-approved 2026-12-14 step 2). GGPO's own save path keeps state in an
// in-memory ring (GgpoStateHandle{frame}) and never serializes to bytes, so a
// cross-process snapshot needs an explicit GameState <-> file codec.
//
// Observation tooling only: driven by env-gated hooks in main.cpp
// (PS2X_STATE_DUMP_AT/PATH, PS2X_STATE_LOAD_AT/PATH). Unset = no behavior
// change; the production online path never calls these.
//
// Format: 8-byte magic "PS2XGSD1" + native-endian field stream (single-machine
// transfer; .104 loopback / LAN same-arch). Fixed-size sub-structs are written
// as raw blobs (they are zero-initialized POD mirrors by design); heap-owning
// members (vectors/strings/maps) are length-prefixed. unordered_map contents
// are key-sorted on write so the file is deterministic.

#include <string>

struct GameState;

namespace state_dump
{
    bool writeToFile(const GameState &state, const std::string &path);
    bool readFromFile(GameState &state, const std::string &path);
} // namespace state_dump