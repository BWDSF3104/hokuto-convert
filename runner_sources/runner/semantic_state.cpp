// Semantic state capture/restore/re-derivation implementation. See semantic_state.h.
//
// Host-side rdram read/write only (no guest code change). Segment layout mirrors
// tools/analysis/semantic_capture_validator.py (full-slot 11 seg / 16,947 B) and
// the round-trip-verified build_capture in tools/analysis/semantic_roundtrip_verify.py.

#include "semantic_state.h"

#include <cstring>
#include <cstdlib>

namespace semantic_state
{
    namespace
    {
        constexpr uint64_t kFnvPrime = 0x100000001b3ull;
        constexpr uint64_t kFnvOffset = 0xcbf29ce484222325ull;

        // Byte-wise FNV-1a 64 (semantic hash over the 16,947 B capture concat).
        uint64_t fnv1a64Bytes(const uint8_t *data, size_t n)
        {
            uint64_t h = kFnvOffset;
            for (size_t i = 0; i < n; ++i)
            {
                h ^= data[i];
                h *= kFnvPrime;
            }
            return h;
        }

        inline uint32_t rdramU32(const uint8_t *rdram, uint32_t addr)
        {
            uint32_t v = 0;
            std::memcpy(&v, rdram + addr, sizeof(v));
            return v;
        }

        inline int16_t rdramI16(const uint8_t *rdram, uint32_t addr)
        {
            int16_t v = 0;
            std::memcpy(&v, rdram + addr, sizeof(v));
            return v;
        }

        inline bool inRange(uint32_t addr, uint32_t size)
        {
            return (uint64_t)addr + size <= (uint64_t)kRamSize;
        }

        // Resolved capture layout (addresses + validity). Shared by capture/hash.
        struct Layout
        {
            uint32_t bandP1 = 0; // from [kSlotPtrP1]
            uint32_t bandP2 = 0; // from [kSlotPtrP2]
            uint32_t p64P1 = 0;  // from [kRecP1+0x64]
            uint32_t p64P2 = 0;  // from [kRecP2+0x64]
            bool valid = false;
        };

        Layout resolveLayout(const uint8_t *rdram)
        {
            Layout L;
            L.bandP1 = rdramU32(rdram, kSlotPtrP1);
            L.bandP2 = rdramU32(rdram, kSlotPtrP2);
            L.p64P1 = rdramU32(rdram, kRecP1 + kRecP64Off);
            L.p64P2 = rdramU32(rdram, kRecP2 + kRecP64Off);
            L.valid = inRange(L.bandP1, kSlotFull) && inRange(L.bandP2, kSlotFull)
                      && L.bandP1 != 0 && L.bandP2 != 0
                      && inRange(L.p64P1, 8) && L.p64P1 != 0
                      && inRange(L.p64P2, 8) && L.p64P2 != 0
                      && inRange(kTimer, 1)
                      && inRange(kHealthP1, 1) && inRange(kHealthP2, 1)
                      && inRange(kRecP1, kRecSize) && inRange(kRecP2, kRecSize);
            return L;
        }

        // Capture-order segment byte offsets within the 16,947 B buffer.
        // order: slotptr_p1, slotptr_p2, band_p1, band_p2, timer,
        //        health_p1, health_p2, p64_p1, p64_p2, record_p1, record_p2.
        constexpr size_t kOffBandP1 = 8;
        constexpr size_t kOffBandP2 = 8 + kSlotFull;
        constexpr size_t kOffTimer = 8 + 2 * kSlotFull;
        constexpr size_t kOffHealthP1 = kOffTimer + 1;
        constexpr size_t kOffHealthP2 = kOffHealthP1 + 1;
        constexpr size_t kOffP64P1 = kOffHealthP2 + 1;
        constexpr size_t kOffP64P2 = kOffP64P1 + 8;
        constexpr size_t kOffRecordP1 = kOffP64P2 + 8;
        constexpr size_t kOffRecordP2 = kOffRecordP1 + kRecSize;
    } // namespace

    bool envSemanticEnabled()
    {
        const char *e = std::getenv("PS2X_SEMANTIC_STATE");
        // Default flipped to ON (semantic new format) on 2026-12-18 by user decision;
        // PS2X_SEMANTIC_STATE=0 reverts to the old format immediately (instant
        // rollback). Still resolved exactly ONCE at session construction
        // (ggpo_session.cpp ctor) into the cached _semanticMode bool -- no getenv in
        // the per-frame hot path (user condition 2, design §6).
        if (e == nullptr || e[0] == '\0')
        {
            return true; // unset/empty -> semantic (new default)
        }
        return e[0] != '0'; // "0..." -> old format; any other value -> semantic
    }

    bool envRollbackTestEnabled()
    {
        const char *e = std::getenv("PS2X_SEMANTIC_ROLLBACK_TEST");
        return e != nullptr && e[0] != '\0' && e[0] != '0';
    }

    uint64_t fullRdramHash(const uint8_t *rdram, uint32_t size)
    {
        // Word-based 4-lane FNV-1a 64 (identical family to ggpoSessionRdramHash64
        // in ggpo_session.cpp): hashes uint64 words with independent lanes for ILP.
        if (rdram == nullptr || size == 0)
        {
            return kFnvOffset;
        }
        const uint64_t *const words = reinterpret_cast<const uint64_t *>(rdram);
        const size_t wordCount = size / sizeof(uint64_t);
        uint64_t h0 = kFnvOffset, h1 = kFnvOffset, h2 = kFnvOffset, h3 = kFnvOffset;
        size_t i = 0;
        for (; i + 4 <= wordCount; i += 4)
        {
            h0 = (h0 ^ words[i]) * kFnvPrime;
            h1 = (h1 ^ words[i + 1]) * kFnvPrime;
            h2 = (h2 ^ words[i + 2]) * kFnvPrime;
            h3 = (h3 ^ words[i + 3]) * kFnvPrime;
        }
        for (; i < wordCount; ++i)
        {
            h0 = (h0 ^ words[i]) * kFnvPrime;
        }
        const uint8_t *const tail = rdram + wordCount * sizeof(uint64_t);
        const size_t tailCount = size - wordCount * sizeof(uint64_t);
        for (size_t b = 0; b < tailCount; ++b)
        {
            h0 ^= tail[b];
            h0 *= kFnvPrime;
        }
        uint64_t h = h0;
        h = (h ^ h1) * kFnvPrime;
        h = (h ^ h2) * kFnvPrime;
        h = (h ^ h3) * kFnvPrime;
        return h;
    }

    const uint8_t *bonePage(const uint8_t *rdram)
    {
        return rdram != nullptr ? rdram + kBonePageAddr : nullptr;
    }

    uint64_t bonePageHash(const uint8_t *rdram)
    {
        const uint8_t *p = bonePage(rdram);
        return p != nullptr ? fnv1a64Bytes(p, kBonePageLen) : 0;
    }

    Capture captureFullSlot(const uint8_t *rdram, uint32_t frame, bool computeFullCrc)
    {
        Capture cap;
        cap.frame = frame;
        if (rdram == nullptr)
        {
            return cap;
        }
        const Layout L = resolveLayout(rdram);
        if (!L.valid)
        {
            return cap; // valid stays false; bytes empty
        }
        cap.slotBaseP1 = L.bandP1;
        cap.slotBaseP2 = L.bandP2;
        cap.p64P1 = L.p64P1;
        cap.p64P2 = L.p64P2;
        cap.bytes.resize(kFullSlotTotal);
        uint8_t *const b = cap.bytes.data();
        // slotptr (4B each)
        std::memcpy(b + 0, rdram + kSlotPtrP1, 4);
        std::memcpy(b + 4, rdram + kSlotPtrP2, 4);
        // band (0x2020 each)
        std::memcpy(b + kOffBandP1, rdram + L.bandP1, kSlotFull);
        std::memcpy(b + kOffBandP2, rdram + L.bandP2, kSlotFull);
        // timer (1B)
        std::memcpy(b + kOffTimer, rdram + kTimer, 1);
        // health (1B each)
        std::memcpy(b + kOffHealthP1, rdram + kHealthP1, 1);
        std::memcpy(b + kOffHealthP2, rdram + kHealthP2, 1);
        // p64 struct (8B each)
        std::memcpy(b + kOffP64P1, rdram + L.p64P1, 8);
        std::memcpy(b + kOffP64P2, rdram + L.p64P2, 8);
        // record (236B each)
        std::memcpy(b + kOffRecordP1, rdram + kRecP1, kRecSize);
        std::memcpy(b + kOffRecordP2, rdram + kRecP2, kRecSize);
        cap.semHash = fnv1a64Bytes(b, cap.bytes.size());
        // fullCrc is diagnostic-only (load-side leak conjunction); the GGPO
        // save path skips the 32 MB hash unless PS2X_SEMANTIC_FULL_CRC is set.
        if (computeFullCrc)
        {
            cap.fullCrc = fullRdramHash(rdram);
        }
        cap.valid = true;
        return cap;
    }

    uint64_t semanticHash(const uint8_t *rdram)
    {
        if (rdram == nullptr)
        {
            return 0;
        }
        const Layout L = resolveLayout(rdram);
        if (!L.valid)
        {
            return 0;
        }
        // Hash the capture-set bytes in capture order without retaining a buffer.
        // The band already covers health/p64, but the hash input is the full
        // capture concat (16,947 B) to match captureFullSlot's semHash exactly.
        std::vector<uint8_t> buf(kFullSlotTotal);
        uint8_t *const b = buf.data();
        std::memcpy(b + 0, rdram + kSlotPtrP1, 4);
        std::memcpy(b + 4, rdram + kSlotPtrP2, 4);
        std::memcpy(b + kOffBandP1, rdram + L.bandP1, kSlotFull);
        std::memcpy(b + kOffBandP2, rdram + L.bandP2, kSlotFull);
        std::memcpy(b + kOffTimer, rdram + kTimer, 1);
        std::memcpy(b + kOffHealthP1, rdram + kHealthP1, 1);
        std::memcpy(b + kOffHealthP2, rdram + kHealthP2, 1);
        std::memcpy(b + kOffP64P1, rdram + L.p64P1, 8);
        std::memcpy(b + kOffP64P2, rdram + L.p64P2, 8);
        std::memcpy(b + kOffRecordP1, rdram + kRecP1, kRecSize);
        std::memcpy(b + kOffRecordP2, rdram + kRecP2, kRecSize);
        return fnv1a64Bytes(b, buf.size());
    }

    bool restoreFullSlot(uint8_t *rdram, const Capture &cap)
    {
        if (rdram == nullptr || !cap.valid || cap.bytes.size() != kFullSlotTotal)
        {
            return false;
        }
        const uint8_t *const b = cap.bytes.data();
        // Validate every destination before any store (no partial write).
        if (!inRange(kSlotPtrP1, 4) || !inRange(kSlotPtrP2, 4)
            || !inRange(cap.slotBaseP1, kSlotFull) || !inRange(cap.slotBaseP2, kSlotFull)
            || !inRange(kTimer, 1)
            || !inRange(kRecP1, kRecSize) || !inRange(kRecP2, kRecSize))
        {
            return false;
        }
        // Dependency order (structures-first): slotptr -> band (covers health/p64)
        // -> timer -> record. health/p64 lie inside the band, so the band write
        // restores them; explicit re-write would be redundant (same bytes).
        std::memcpy(rdram + kSlotPtrP1, b + 0, 4);
        std::memcpy(rdram + kSlotPtrP2, b + 4, 4);
        std::memcpy(rdram + cap.slotBaseP1, b + kOffBandP1, kSlotFull);
        std::memcpy(rdram + cap.slotBaseP2, b + kOffBandP2, kSlotFull);
        std::memcpy(rdram + kTimer, b + kOffTimer, 1);
        std::memcpy(rdram + kRecP1, b + kOffRecordP1, kRecSize);
        std::memcpy(rdram + kRecP2, b + kOffRecordP2, kRecSize);
        return true;
    }

    bool rederiveAction(const uint8_t *rdram, int player, uint32_t actionId,
                        uint32_t *outEntry, uint32_t *outBounds)
    {
        if (rdram == nullptr || (player != 0 && player != 1))
        {
            return false;
        }
        const uint32_t tb = rdramU32(rdram, kTypeTableBasePtr);
        if (tb == 0 || !inRange(tb, kTypeEntryStride * 2u))
        {
            return false;
        }
        const uint32_t typeEntry = tb + static_cast<uint32_t>(player) * kTypeEntryStride;
        const uint32_t typeSub = rdramU32(rdram, typeEntry + kTypeSubOff);
        if (typeSub == 0 || !inRange(typeSub, kActTableOff + 4u))
        {
            return false;
        }
        const int bounds = rdramI16(rdram, typeSub + kActBoundsOff);
        if (bounds <= 0)
        {
            return false;
        }
        if (actionId >= static_cast<uint32_t>(bounds))
        {
            return false;
        }
        const uint32_t entry = rdramU32(rdram, typeSub + kActTableOff + actionId * 4u);
        if (outEntry != nullptr)
        {
            *outEntry = entry;
        }
        if (outBounds != nullptr)
        {
            *outBounds = static_cast<uint32_t>(bounds);
        }
        return true;
    }
} // namespace semantic_state