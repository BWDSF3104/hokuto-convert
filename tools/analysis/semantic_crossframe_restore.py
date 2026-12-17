# tools/analysis/semantic_crossframe_restore.py
# Item 3 (task 2026-12-17-semantic-state-extraction-probe, 2026-12-18 third
# batch): cross-frame capture/restore simulation on existing v5 dumps.
# Reads dump A (capture source) and dump B (writeback target), simulates
# writing A's captured bytes into B, and demonstrates:
#  (1) semantic hash after restore == capture source (A) semantic hash
#  (2) full crc after restore != writeback target (B) original full crc
#  (3) leak-conjunction condition: "semantic unchanged AND full crc changed"
#      holds ONLY for changes outside the capture set (cross-frame restore
#      changes BOTH hashes -> correctly NOT flagged as leak; external flip
#      changes only full crc -> flagged; internal flip changes semantic too)
#  (4) full-slot extra coverage over subset: dynamic byte counts per region
#      between frames A and B (quantifies what subset misses).
# Read-only; no runner changes.
import hashlib
import struct
import sys
import zlib
from pathlib import Path

DUMP_DIR = Path(r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\runs\sstate_localplay_v5_dump")
RAM_LIMIT = 0x2000000
P = {"P1": 0x01E51440, "P2": 0x01E5152C}
REC_SIZE = 236
SLOT_PTR = [0x2FC508, 0x2FC50C]
SLOT_USED = [(0x7C, 4), (0x88, 4), (0x8C, 4), (0xF2, 2), (0x10C, 2), (0x130, 4)]
SLOT_FULL = 0x2020
TIMER = 0x0030B2BC
HP = [0x00AAED58, 0x00AB0D78]
BAND_HEALTH_OFF = 0x98
BAND_P64_OFF = 0x1FEC
BAND_STATEHEAD_OFF = 0xD2C
STATEHEAD_LEN = 64


def u32(buf, addr):
    return struct.unpack_from("<I", buf, addr)[0]


def regions(data):
    """Ordered capture regions: name -> list of (addr, len)."""
    reg = []
    for nm in ("P1", "P2"):
        reg.append(("rec_" + nm, [(P[nm], REC_SIZE)]))
    reg.append(("slotptr", [(a, 4) for a in SLOT_PTR]))
    slot_ptrs = [u32(data, a) for a in SLOT_PTR]
    for i, sp in enumerate(slot_ptrs):
        used = [(sp + off, sz) for off, sz in SLOT_USED]
        reg.append(("slot_used_s%d" % i, used))
    reg.append(("timer", [(TIMER, 1)]))
    reg.append(("health", [(h, 1) for h in HP]))
    p64s = []
    for nm in ("P1", "P2"):
        p64 = u32(data, P[nm] + 0x64)
        p64s.append(p64)
        reg.append(("p64struct_" + nm, [(p64, 8)]))
    return reg, slot_ptrs, p64s


def full_slot_regions(data, slot_ptrs):
    reg = []
    for nm in ("P1", "P2"):
        reg.append(("rec_" + nm, [(P[nm], REC_SIZE)]))
    reg.append(("slotptr", [(a, 4) for a in SLOT_PTR]))
    for i, sp in enumerate(slot_ptrs):
        reg.append(("slotband_s%d" % i, [(sp, SLOT_FULL)]))
    reg.append(("timer", [(TIMER, 1)]))
    reg.append(("health", [(h, 1) for h in HP]))  # within band; dedup by addr set below
    return reg


def addrs_ranges(reg):
    out = []
    for _, ranges in reg:
        out.extend(ranges)
    return out


def semhash(data, reg):
    h = hashlib.sha256()
    for _, ranges in reg:
        for a, n in ranges:
            h.update(data[a:a + n])
    return h.hexdigest()


def full_crc(data):
    return zlib.crc32(data) & 0xFFFFFFFF


def diff_count(a_data, b_data, ranges):
    n = 0
    for a, ln in ranges:
        n += sum(1 for i in range(ln) if a_data[a + i] != b_data[a + i])
    return n


def main():
    pair = [(7000, 8215), (7000, 7160)]
    print("=== semantic cross-frame restore simulation ===")
    all_ok = True
    for fa, fb in pair:
        pa = DUMP_DIR / f"rdram_{fa}.bin"
        pb = DUMP_DIR / f"rdram_{fb}.bin"
        if not pa.exists() or not pb.exists():
            print(f"MISSING {fa} or {fb}")
            return 1
        A = pa.read_bytes()
        B = pb.read_bytes()
        print(f"--- pair A={fa} B={fb} ---")
        regA, slot_ptrsA, p64A = regions(A)
        regB, slot_ptrsB, p64B = regions(B)
        p64_stable = (p64A == p64B and slot_ptrsA == slot_ptrsB)
        print(f"slot/p64 pointers stable across frames: {p64_stable} (p64 A={hex(p64A[0])}/{hex(p64A[1])})")
        all_ok = all_ok and p64_stable

        for plan, reg_fn in (("subset", lambda d, sp: regions(d)[0]),
                             ("full-slot", lambda d, sp: full_slot_regions(d, sp))):
            reg = reg_fn(A, slot_ptrsA)
            addrs = addrs_ranges(reg)
            shA = semhash(A, reg)
            shB = semhash(B, reg)
            fcA = full_crc(A)
            fcB = full_crc(B)
            # (1)+(2) cross-frame restore: write A's capture bytes into B
            work = bytearray(B)
            for _, ranges in reg:
                for a, n in ranges:
                    work[a:a + n] = A[a:a + n]
            shW = semhash(bytes(work), reg)
            fcW = full_crc(bytes(work))
            ok1 = shW == shA
            ok2 = fcW != fcB
            # (3) conjunction condition
            leak_flag_restore = (shW == shB) and (fcW != fcB)  # semantic unchanged & fullcrc changed
            # external flip on B (outside capture)
            ext_addr = 0x00200000
            modB = bytearray(B)
            modB[ext_addr] ^= 0x01
            sh_ext = semhash(bytes(modB), reg)
            fc_ext = full_crc(bytes(modB))
            conj_ext = (sh_ext == shB) and (fc_ext != fcB)
            # internal flip on B (inside capture: rec_P1 X field)
            modB2 = bytearray(B)
            modB2[P["P1"] + 0x2C] ^= 0x01
            sh_int = semhash(bytes(modB2), reg)
            detected_int = sh_int != shB
            ok3 = (not leak_flag_restore) and conj_ext and detected_int
            ok = ok1 and ok2 and ok3
            all_ok = all_ok and ok
            print(f"  [{plan:9s}] restore: semhash==source {ok1} | fullcrc!=target {ok2} | "
                  f"conjunction: restore_flagged={leak_flag_restore}(expect False) "
                  f"external_leak={conj_ext}(expect True) internal_detected={detected_int}(expect True) -> {'OK' if ok else 'FAIL'}")
            print(f"             shA={shA[:12]} shB={shB[:12]} shW={shW[:12]} fcB={fcB:08X} fcW={fcW:08X}")

        # (4) dynamic byte counts per region (A vs B), subset plan regions
        print("  --- dynamic bytes A vs B (per region) ---")
        regB_sub, _, _ = regions(B)
        name_order = ["rec_P1", "rec_P2", "slotptr", "slot_used_s0", "slot_used_s1",
                      "timer", "health", "p64struct_P1", "p64struct_P2"]
        total_sub = 0
        for nm in name_order:
            ra = dict(regA)[nm]
            rb = dict(regB_sub)[nm]
            # use A's addresses (stable pointers); verify same addrs in B
            assert [a for a, _ in ra] == [a for a, _ in rb], f"addr mismatch {nm}"
            d = diff_count(A, B, ra)
            total_sub += d
            print(f"    {nm:16s}: {d} bytes differ")
        # full-slot extra: band regions minus subset-covered offsets
        sp0, sp1 = slot_ptrsA
        extra_ranges = []
        for sp in (sp0, sp1):
            extra_ranges.append((sp, SLOT_FULL))
        # subtract subset slot-covered addrs from the band diff count by explicit sub-ranges
        band_diff = diff_count(A, B, extra_ranges)
        used_diff = diff_count(A, B, [(sp + off, sz) for sp in (sp0, sp1) for off, sz in SLOT_USED])
        health_diff = diff_count(A, B, [(sp + BAND_HEALTH_OFF, 1) for sp in (sp0, sp1)])
        p64_diff = diff_count(A, B, [(sp + BAND_P64_OFF, 8) for sp in (sp0, sp1)])
        head_diff = diff_count(A, B, [(sp + BAND_STATEHEAD_OFF, STATEHEAD_LEN) for sp in (sp0, sp1)])
        band_rest_diff = band_diff - used_diff - health_diff - p64_diff - head_diff
        full_extra = band_diff - used_diff  # full-slot covers band; subset covers only used offsets in band
        print(f"    band_total(s0+s1): {band_diff} | slot_used(in band): {used_diff} | "
              f"health(in band): {health_diff} | p64(in band): {p64_diff} | state_head64: {head_diff} | band_rest: {band_rest_diff}")
        print(f"    FULL-SLOT extra over subset (band - used): {full_extra} bytes differ "
              f"(= health {health_diff} + p64 {p64_diff} + state_head {head_diff} + band_rest {band_rest_diff}; "
              f"health/p64 are ALSO explicitly in subset via HP/p64struct entries -> truly subset-missing dynamic = state_head {head_diff} + band_rest {band_rest_diff})")
        print(f"    subset total dynamic (rec+slotptr+slot_used+timer+health+p64): {total_sub}")
        # band_rest diff offset clustering (where the subset-missing dynamic bytes live)
        covered = set()
        for u, sz in SLOT_USED:
            covered.update(range(u, u + sz))
        covered.add(BAND_HEALTH_OFF)
        covered.update(range(BAND_P64_OFF, BAND_P64_OFF + 8))
        covered.update(range(BAND_STATEHEAD_OFF, BAND_STATEHEAD_OFF + STATEHEAD_LEN))
        rest_offs = []
        for off in range(SLOT_FULL):
            if off in covered:
                continue
            if A[sp0 + off] != B[sp0 + off] or A[sp1 + off] != B[sp1 + off]:
                rest_offs.append(off)
        groups = []
        for off in rest_offs:
            if groups and off == groups[-1][1] + 1:
                groups[-1][1] = off
            else:
                groups.append([off, off])
        gstr = ", ".join("0x%X-0x%X" % (a, b) for a, b in groups[:24])
        print(f"    band_rest diff offset groups ({len(groups)}): {gstr}")
    print("=== ALL OK: %s ===" % all_ok)
    return 0 if all_ok else 1


if __name__ == "__main__":
    sys.exit(main())