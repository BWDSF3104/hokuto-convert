# tools/analysis/semantic_roundtrip_verify.py
# Item 2 (task 2026-12-17-semantic-state-extraction-probe, 2026-12-18 second
# batch): offline capture/restore round-trip verification of the semantic
# state struct spec (audit-corrected capture scope). Read-only against the
# existing v5 dumps; the "restore" is an in-memory writeback simulation.
# Demonstrates:
#  (a) round-trip fidelity at all capture-set addresses
#  (b) capture-INTERNAL bit flips are detected by the semantic hash
#  (c) capture-EXTERNAL bit flips leave the semantic hash unchanged while the
#      full crc changes (leak-conjunction property)
#  (d) exact capture totals (record-subset + slot-used-offsets  vs  full-slot)
# Capture set (spec item 2, audit-corrected):
#  - entity record 236B x2 (P1 0x01E51440 / P2 0x01E5152C)
#  - slot pointers [0x2FC508]/[0x2FC50C] (2 x u32)
#  - slot used offsets +0x7C(4)/+0x88(4)/+0x8C(4)/+0xF2(2)/+0x10C(2)/+0x130(4)
#    per slot (20B x2; full-slot variant = 0x2020B x2 instead)
#  - round timer 0x0030B2BC (u8) + health 0x00AAED58 / 0x00AB0D78 (u8)
#  - per-instance pointer target: +0x64 struct content (2 x u32 at rec+0x64 value)
# Templates (type table / type_sub action table / state table head) are NOT
# captured (spec: re-derive/reference; deterministic heap).
import hashlib
import struct
import sys
import zlib
from pathlib import Path

DUMP_DIR = Path(r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\runs\sstate_localplay_v5_dump")
FRAMES = [7000, 7160, 8215, 8360]
RAM_LIMIT = 0x2000000

P = {"P1": 0x01E51440, "P2": 0x01E5152C}
REC_SIZE = 236
SLOT_PTR = [0x2FC508, 0x2FC50C]
SLOT_USED = [(0x7C, 4), (0x88, 4), (0x8C, 4), (0xF2, 2), (0x10C, 2), (0x130, 4)]
SLOT_FULL = 0x2020
TIMER = 0x0030B2BC
HP = [0x00AAED58, 0x00AB0D78]

# capture-external probe addresses (templates / mgmt / random rdram / unused slot)
EXT_ADDR = {
    "rdram_random_1": 0x00200000,
    "rdram_random_2": 0x01000000,
    "rdram_random_3": 0x00400000,
    "mgmt_gF18_P+0x24C": 0x00A8DEA0 + 0x24C,
    "type_entry0+0x10": 0x01E47E80 + 0x10,
    "state_head_P1(+0x68 target)": 0x00AAF9EC,
    "type_sub0_act_table": 0x012759E0 + 0x40,
    "slot0_unused+0x100": None,  # resolved per-frame from slot ptr
}


def u32(buf, addr):
    return struct.unpack_from("<I", buf, addr)[0]


def build_capture(data, full_slot=False):
    """Return ordered list of (addr, nbytes) covering the capture set."""
    cap = []
    # 1. slot pointers (structures/pointers first per restore order)
    for a in SLOT_PTR:
        cap.append((a, 4))
    # 2. slot structs (used offsets or full)
    slot_ptrs = [u32(data, a) for a in SLOT_PTR]
    for sp in slot_ptrs:
        if sp and 0 < sp < RAM_LIMIT - SLOT_FULL:
            if full_slot:
                cap.append((sp, SLOT_FULL))
            else:
                for off, sz in SLOT_USED:
                    cap.append((sp + off, sz))
        else:
            cap.append((0xFFFFFFFF, 0))  # marker: invalid slot ptr
    # 3. static timer + health
    cap.append((TIMER, 1))
    for h in HP:
        cap.append((h, 1))
    # 4. per-instance +0x64 struct content (8B at the p64 value)
    for nm in ("P1", "P2"):
        p64 = u32(data, P[nm] + 0x64)
        if p64 and 0 < p64 < RAM_LIMIT - 8:
            cap.append((p64, 8))
        else:
            cap.append((0xFFFFFFFF, 0))
    # 5. entity records last (restore order: structures before records)
    for nm in ("P1", "P2"):
        cap.append((P[nm], REC_SIZE))
    return cap


def capture_bytes(data, cap):
    out = []
    for a, n in cap:
        if n:
            out.append(bytes(data[a:a + n]))
    return b"".join(out)


def semantic_hash(data, cap):
    return hashlib.sha256(capture_bytes(data, cap)).hexdigest()


def full_crc(data):
    return zlib.crc32(data) & 0xFFFFFFFF


def restore(work, cap_addrs, cap_src):
    """Writeback simulation: structures-first order (cap list order already
    puts slot/ptr/static/timer/p64 before records)."""
    for (a, n), src in zip(cap_addrs, cap_src):
        if n:
            work[a:a + n] = src


def main():
    print("=== semantic capture/restore offline round-trip verify ===")
    all_ok = True
    totals = {}
    for f in FRAMES:
        p = DUMP_DIR / f"rdram_{f}.bin"
        if not p.exists():
            print(f"frame {f}: MISSING")
            continue
        data = p.read_bytes()
        print(f"--- frame {f} ---")
        for full_slot in (False, True):
            cap = build_capture(data, full_slot)
            valid = [(a, n) for a, n in cap if n]
            total = sum(n for _, n in valid)
            totals[("full" if full_slot else "subset", f)] = total
            sh = semantic_hash(data, cap)
            fc = full_crc(data)
            # (a) round-trip: dirty every capture byte, restore, compare
            work = bytearray(data)
            for a, n in valid:
                work[a:a + n] = bytes(b ^ 0xFF for b in data[a:a + n])
            cap_src = [bytes(data[a:a + n]) for a, n in valid]
            restore(work, valid, cap_src)
            rt_ok = all(work[a:a + n] == data[a:a + n] for a, n in valid)
            rt_hash_ok = semantic_hash(bytes(work), cap) == sh
            # (b) internal flips detected (sample addresses across regions)
            internal = [
                ("rec_P1+0x2C(X)", P["P1"] + 0x2C),
                ("rec_P1+0x04(type)", P["P1"] + 0x04),
                ("rec_P2+0x12(act)", P["P2"] + 0x12),
                ("rec_P2+0x5C(tick)", P["P2"] + 0x5C),
                ("rec_P1+0x64(p64)", P["P1"] + 0x64),
            ]
            sp0 = u32(data, SLOT_PTR[0])
            internal += [("slot0+0xF2(timerA)", sp0 + 0xF2), ("slot0+0x130(fcnt)", sp0 + 0x130)]
            internal += [("TIMER", TIMER), ("HP1", HP[0]), ("HP2", HP[1])]
            p64a = u32(data, P["P1"] + 0x64)
            internal.append(("p64_struct_P1+0x0", p64a))
            int_ok = True
            for nm, a in internal:
                mod = bytearray(data)
                mod[a] ^= 0x01
                if semantic_hash(bytes(mod), cap) == sh:
                    int_ok = False
                    print(f"  INTERNAL FLIP NOT DETECTED: {nm} @0x{a:08X}")
            # (c) external flips: semhash unchanged AND fullcrc changed
            ext = dict(EXT_ADDR)
            ext["slot0_unused+0x100"] = sp0 + 0x100
            ext_ok = True
            for nm, a in ext.items():
                if a is None or a >= RAM_LIMIT:
                    continue
                if full_slot and (sp0 <= a < sp0 + SLOT_FULL):
                    in_cap = True  # full-slot plan captures it; subset plan does not
                else:
                    in_cap = False
                mod = bytearray(data)
                mod[a] ^= 0x01
                sh_m = semantic_hash(bytes(mod), cap)
                fc_m = full_crc(bytes(mod))
                if full_slot and in_cap:
                    # under full-slot plan this address IS captured -> must be detected
                    if sh_m == sh:
                        ext_ok = False
                        print(f"  FULL-SLOT GAP: {nm} @0x{a:08X} not detected")
                else:
                    if sh_m != sh or fc_m == fc:
                        ext_ok = False
                        print(f"  EXTERNAL FLIP property violated: {nm} @0x{a:08X} "
                              f"sem_changed={sh_m != sh} fullcrc_changed={fc_m != fc}")
            ok = rt_ok and rt_hash_ok and int_ok and ext_ok
            all_ok = all_ok and ok
            print(f"  [{'full-slot' if full_slot else 'subset   '}] total={total}B "
                  f"segs={len(valid)} roundtrip={'OK' if rt_ok and rt_hash_ok else 'FAIL'} "
                  f"internal_detected={'OK' if int_ok else 'FAIL'} "
                  f"external_leak_conjunction={'OK' if ext_ok else 'FAIL'}")
        # p64 stability across frames
        p64 = {nm: hex(u32(data, P[nm] + 0x64)) for nm in ("P1", "P2")}
        print(f"  p64: P1={p64['P1']} P2={p64['P2']}")
    print("--- capture totals (B) ---")
    for f in FRAMES:
        s = totals.get(("subset", f))
        fu = totals.get(("full", f))
        if s is not None:
            print(f"frame {f}: subset={s}B full-slot={fu}B")
    print("=== ALL OK: %s ===" % all_ok)
    return 0 if all_ok else 1


if __name__ == "__main__":
    sys.exit(main())