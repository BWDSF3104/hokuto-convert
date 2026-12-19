#ifndef PS2X_SEMANTIC_STATE_H
#define PS2X_SEMANTIC_STATE_H

// Semantic state capture/restore/re-derivation (host-side, scheme (b) re-derivation).
//
// Design canon: docs/ai/reference/semantic-implementation-design.md (2026-12-18,
// implementation-start approved). Decision: docs/ai/decisions/
// 2026-12-18-semantic-scheme-b-adopted-conditional.md.
//
// The segment manifest mirrors the offline-verified spec in
// tools/analysis/semantic_capture_validator.py (full-slot: 11 segments,
// 16,947 B total / 16,929 B unique; health/p64 lie INSIDE the slot band,
// 18 B double-covered) and the round-trip-verified build_capture order in
// tools/analysis/semantic_roundtrip_verify.py:
//   capture order : slotptr -> band -> timer -> health -> p64 -> record
//   restore order : slotptr -> band (incl health/p64) -> timer -> record
//                   (structures-first; band before the record that points into it)
//
// Everything here is HOST-side read/write of guest rdram only. NO guest code
// change (0 patches expected, design §3): the guest never sees derived values;
// the host writes the slot directly and the guest consumes it at its next
// natural read point.
//
// Env gate: PS2X_SEMANTIC_STATE (default ON = semantic new format since 2026-12-18;
// PS2X_SEMANTIC_STATE=0 reverts to old format). Resolved ONCE at session start
// (Ps2GgpoSession ctor) into a cached bool; NEVER getenv in the per-frame hot path
// (user condition 2, design §6). PS2X_SEMANTIC_ROLLBACK_TEST gates the localplay
// bone re-derivation harness (design §8), default OFF.
//
// Hash note: the runtime semantic/full hashes are FNV-1a 64 (fast, deterministic,
// byte-sensitive) for INTERNAL self-consistency (before/after comparison in the
// harness + leak conjunction). The offline tools use SHA256; the two are not
// required to match (the runtime hash is never compared against an offline hash).

#include <cstdint>
#include <vector>

namespace semantic_state
{
    // --- rdram geometry ---
    constexpr uint32_t kRamSize = 0x02000000u; // 32 MB guest rdram
    constexpr uint32_t kPageSize = 4096u;

    // --- bone/secondary page (NOT captured; rollback-test judgment target) ---
    constexpr uint32_t kBonePageAddr = 0x01E76000u;
    constexpr uint32_t kBonePageLen = 0x01000u; // 4 KB

    // --- segment manifest constants (full-slot; semantic_capture_validator.py) ---
    constexpr uint32_t kSlotPtrP1 = 0x002FC508u; // band base pointer P1
    constexpr uint32_t kSlotPtrP2 = 0x002FC50Cu; // band base pointer P2
    constexpr uint32_t kSlotFull = 0x2020u;      // per-player instance band size
    constexpr uint32_t kTimer = 0x0030B2BCu;     // round timer u8
    constexpr uint32_t kHealthP1 = 0x00AAED58u;  // P1 health u8 (inside band +0x98)
    constexpr uint32_t kHealthP2 = 0x00AB0D78u;  // P2 health u8 (inside band +0x98)
    constexpr uint32_t kRecP1 = 0x01E51440u;     // P1 entity record base
    constexpr uint32_t kRecP2 = 0x01E5152Cu;     // P2 entity record base
    constexpr uint32_t kRecSize = 236u;          // entity record size
    constexpr uint32_t kRecActionOff = 0x12u;    // rec+0x12 action id (u16)
    constexpr uint32_t kRecP64Off = 0x64u;       // rec+0x64 instance vtable pointer
    constexpr uint32_t kRecP68Off = 0x68u;       // rec+0x68 state table pointer
    constexpr uint32_t kRecP70Off = 0x70u;       // rec+0x70 phase substructure pointer

    // Observed stable values (validation cross-check only; real addresses are
    // resolved from slotptr / rec+0x64 at capture time, per run/character).
    constexpr uint32_t kSlotBaseP1Obs = 0x00AAECC0u;
    constexpr uint32_t kSlotBaseP2Obs = 0x00AB0CE0u;
    constexpr uint32_t kP64P1Obs = 0x00AB0CACu;
    constexpr uint32_t kP64P2Obs = 0x00AB2CCCu;

    constexpr uint32_t kFullSlotTotal = 16947u;  // sum of segment sizes
    constexpr uint32_t kFullSlotUnique = 16929u; // unique coverage (18 B overlap)

    // --- static action-table chain (scheme (b) re-derivation; mapping:876/879) ---
    constexpr uint32_t kTypeTableBasePtr = 0x0030BA48u; // tb = [0x30BA48]
    constexpr uint32_t kTypeEntryStride = 0x40u;        // type_entry = tb + idx*0x40
    constexpr uint32_t kTypeSubOff = 0x34u;             // type_sub = *(type_entry+0x34)
    constexpr uint32_t kActBoundsOff = 0x10u;           // bounds = i16*(type_sub+0x10)
    constexpr uint32_t kActTableOff = 0x40u;            // entry = u32*(type_sub+0x40+act*4)

    // One captured segment (address + size + restore step), for restore + diag.
    struct Segment
    {
        const char *name;
        uint32_t addr;
        uint32_t size;
        int restoreStep; // 0 slotptr, 1 band (incl health/p64), 2 timer, 3 record
    };

    // Full-slot capture snapshot (11 segments).
    struct Capture
    {
        uint32_t frame = 0;
        std::vector<uint8_t> bytes; // concatenated capture, capture order (16,947 B)
        uint64_t semHash = 0;       // FNV-1a 64 over `bytes`
        uint64_t fullCrc = 0;       // FNV-1a 64 over full rdram (32 MB)
        uint32_t slotBaseP1 = 0;    // resolved band base P1 (from slotptr)
        uint32_t slotBaseP2 = 0;    // resolved band base P2
        uint32_t p64P1 = 0;         // resolved rec+0x64 value P1
        uint32_t p64P2 = 0;         // resolved rec+0x64 value P2
        bool valid = false;         // false if any slotptr/p64 invalid (out of range)
    };

    // --- env gates (resolved once by the caller; cached) ---
    // PS2X_SEMANTIC_STATE: unset = semantic (new format, default since 2026-12-18);
    // 0 = old format (instant rollback); 1 = semantic.
    bool envSemanticEnabled();
    // PS2X_SEMANTIC_ROLLBACK_TEST: 1 = run the localplay bone re-derivation harness.
    bool envRollbackTestEnabled();

    // Full rdram hash (word-based 4-lane FNV-1a 64; ~3 ms over 32 MB). Same
    // algorithm family as the GGPO checksum (ggpo_session.cpp). Deterministic.
    uint64_t fullRdramHash(const uint8_t *rdram, uint32_t size = kRamSize);

    // Bone/secondary page pointer (4 KB at kBonePageAddr). Rollback-test target.
    const uint8_t *bonePage(const uint8_t *rdram);
    // Bone page hash (FNV-1a 64 over the 4 KB page). Per-frame conjunction input.
    uint64_t bonePageHash(const uint8_t *rdram);

    // Build the full-slot capture from live rdram. Resolves slotptr -> band base
    // and rec+0x64 -> p64 struct; marks valid=false if any address is out of range
    // (pre-spawn / non-battle frames). `bytes` holds the 16,947 B capture in
    // capture order; semHash is computed. computeFullCrc=false skips the
    // 32 MB fullCrc hash (diagnostic only; GGPO save path default OFF via
    // PS2X_SEMANTIC_FULL_CRC) and leaves fullCrc=0.
    Capture captureFullSlot(const uint8_t *rdram, uint32_t frame, bool computeFullCrc = true);

    // Semantic hash of the CURRENT rdram capture set (no buffer retained). Used
    // for restore-fidelity comparison (hash' == snapshot hash).
    uint64_t semanticHash(const uint8_t *rdram);

    // Restore a capture in dependency order (slotptr -> band -> timer -> record;
    // structures-first). Writes `cap.bytes` back to the resolved addresses.
    // Returns false if the capture is invalid or an address is out of range
    // (no partial write: validated before any store).
    bool restoreFullSlot(uint8_t *rdram, const Capture &cap);

    // Scheme (b) re-derivation (design §2.3): resolve the static action-table
    // chain for `player` (0=P1/idx0, 1=P2/idx1) and `actionId`, returning the
    // derived entry pointer (which the enumeration verified equals rec+0x70,
    // 21/21 MATCH). This VALIDATES the derivation chain; it does NOT write the
    // guest slot (field meanings +0x68/+0x70 are unconfirmed, decision 11b —
    // writing them is a documented extension point, not guessed here).
    // Returns false if the chain is invalid (tb/type_sub/bounds/action out of range).
    bool rederiveAction(const uint8_t *rdram, int player, uint32_t actionId,
                        uint32_t *outEntry, uint32_t *outBounds);
} // namespace semantic_state

#endif // PS2X_SEMANTIC_STATE_H