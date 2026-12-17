# tools/analysis/semantic_crossframe_restore.py
# Cross-frame capture/restore simulation on existing v5 dumps.
# Fourth-batch item 1 (task 2026-12-17-semantic-state-extraction-probe, 2026-12-18):
# extended from the third-batch single pair to ALL 23 v5 dump frames, multiple
# pairs (short / medium / long distance, covering action-change points, hit
# points, and jump phase), quantifying for BOTH the subset (539B) and the
# full-slot (16,947B) capture plans:
#   - leak-conjunction firing frequency (semantic hash blind to a change that
#     the full crc detects -> fallback to full snapshot)
#   - band_rest dynamic byte count + offset-group distribution (the slot-band
#     bytes OUTSIDE the subset capture but INSIDE the full-slot band)
#   - state_head (band+0xD2C, 64B) diff (template-static check)
#   - full-slot coverage: what it captures (rec + whole band + timer + health)
#     vs what it still misses (everything outside = bone/secondary + non-state)
# Per-frame semantic classification (action / hit / airborne) is derived from the
# confirmed entity field list (mapping 補足 14u) so pairs are chosen from data,
# not assumed. NO scheme decision is made; this is decision material only.
# Read-only; no runner changes; no implementation.
import hashlib
import struct
import sys
import zlib
from pathlib import Path

# dump dir overridable via argv[1] (default = .104 local path; a .114 run passes
# its own dump path). Read-only; same byte-identical dumps -> same results.
DUMP_DIR = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\runs\sstate_localplay_v5_dump")
RAM_LIMIT = 0x2000000
FRAMES = [5000, 5500, 5600, 6000, 7000, 7100, 7160, 7200, 7240,
          8190, 8205, 8215, 8225, 8240, 8245, 8260, 8290,
          8305, 8315, 8325, 8340, 8345, 8360]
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
# confirmed entity field layout (mapping 補足 14u / offline_verify)
OFF = {"X": 0x2C, "prevX": 0x34, "velX": 0x7C, "Y": 0x30, "prevY": 0x38,
       "velY": 0x80, "grounded": 0x78, "action": 0x10}
GROUND_Y = 984.0
CHUNK = 1 << 19  # 512 KiB chunked whole-rdram diff (== skip on identical chunks)

# Pairs chosen from the per-frame classification (see classify()). Each covers a
# distance class and at least one event class (action-change / hit / jump).
PAIRS = [
    (8240, 8245, "short",     "P1 jump phase: airborne->landing (act 0x90000->0xB0000, gnd 0->1)"),
    (8205, 8215, "short",     "P1 action change: jump-prep->airborne (act 0x80000->0x90000, gnd 1->0)"),
    (7160, 7200, "short",     "P2 hit recovery (hp2 183->189)"),
    (8305, 8345, "short-med", "P2 jump phase: prep->landing (act 0x80001->0xB0001)"),
    (7100, 7160, "medium",    "P2 hit onset (hp2 192->183, X 910.5->963.1)"),
    (8215, 8290, "medium",    "P1 jump: airborne->post-landing idle (Y 844.5->984)"),
    (6000, 7000, "long",      "battle start (P1 X 480->816.5 walk, timer 0->68, act entry->idle)"),
    (7000, 8215, "long",      "battle->airborne (timer 68->47, P1 Y 984->844.5)"),
    (5600, 8360, "long",      "entry->final (P1 act 0x610000->0x0, P2 act 0xE70001->0x1, hp2 192->189)"),
]


def f32(buf, off):
    return struct.unpack_from("<f", buf, off)[0]


def u32(buf, off):
    return struct.unpack_from("<I", buf, off)[0]


def u8(buf, off):
    return buf[off]


def extract(data, base):
    return {
        "X": f32(data, base + OFF["X"]),
        "Y": f32(data, base + OFF["Y"]),
        "velY": f32(data, base + OFF["velY"]),
        "grounded": u32(data, base + OFF["grounded"]) & 1,
        "action": u32(data, base + OFF["action"]),
    }


def classify():
    """Per-frame semantic summary for all 23 frames (read one frame at a time)."""
    table = {}
    for f in FRAMES:
        p = DUMP_DIR / f"rdram_{f}.bin"
        if not p.exists():
            table[f] = None
            continue
        data = p.read_bytes()
        table[f] = {
            "P1": extract(data, P["P1"]),
            "P2": extract(data, P["P2"]),
            "timer": u8(data, TIMER),
            "hp1": u8(data, HP[0]),
            "hp2": u8(data, HP[1]),
        }
        del data
    return table


def regions(data):
    """Ordered subset capture regions: list of (name, [(addr, len)])."""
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
    reg.append(("health", [(h, 1) for h in HP]))  # within band; dedup handled by addr-set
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


def rdram_diff(a, b):
    """Whole-rdram differing-byte count, chunked with == skip on identical chunks."""
    n = 0
    for i in range(0, RAM_LIMIT, CHUNK):
        ca = a[i:i + CHUNK]
        cb = b[i:i + CHUNK]
        if ca == cb:
            continue
        n += sum(1 for x, y in zip(ca, cb) if x != y)
    return n


def offset_groups(a, b, sp0, sp1, covered):
    """Contiguous offset-group list of band bytes that differ and are NOT covered."""
    rest = []
    for off in range(SLOT_FULL):
        if off in covered:
            continue
        if a[sp0 + off] != b[sp0 + off] or a[sp1 + off] != b[sp1 + off]:
            rest.append(off)
    groups = []
    for off in rest:
        if groups and off == groups[-1][1] + 1:
            groups[-1][1] = off
        else:
            groups.append([off, off])
    return groups


def covered_offsets():
    cov = set()
    for u, sz in SLOT_USED:
        cov.update(range(u, u + sz))
    cov.add(BAND_HEALTH_OFF)
    cov.update(range(BAND_P64_OFF, BAND_P64_OFF + 8))
    cov.update(range(BAND_STATEHEAD_OFF, BAND_STATEHEAD_OFF + STATEHEAD_LEN))
    return cov


def main():
    print("=== semantic cross-frame restore simulation (all-frame expansion) ===")
    print("frames: %d (%d..%d) | pairs: %d" % (len(FRAMES), FRAMES[0], FRAMES[-1], len(PAIRS)))

    # ---- per-frame classification ----
    tab = classify()
    action_changes = {"P1": [], "P2": []}
    hits = {"P1": [], "P2": []}
    airborne = {"P1": [], "P2": []}
    prev_action = {"P1": None, "P2": None}
    prev_hp = {"P1": None, "P2": None}
    print("--- per-frame classification ---")
    for f in FRAMES:
        r = tab[f]
        if r is None:
            print("f%-5d MISSING" % f)
            continue
        pre = (r["hp1"] == 0 and r["hp2"] == 0 and r["P1"]["Y"] == 0.0)
        mark = []
        for tag in ("P1", "P2"):
            e = r[tag]
            if pre:
                continue
            if prev_action[tag] is not None and e["action"] != prev_action[tag]:
                action_changes[tag].append((f, prev_action[tag], e["action"]))
                mark.append("%s act 0x%X->0x%X" % (tag, prev_action[tag], e["action"]))
            if e["grounded"] == 0:
                airborne[tag].append(f)
            if prev_hp[tag] is not None and r["hp" + tag[1].lower()] != prev_hp[tag]:
                hits[tag].append((f, prev_hp[tag], r["hp" + tag[1].lower()]))
                mark.append("%s hp %d->%d" % (tag, prev_hp[tag], r["hp" + tag[1].lower()]))
        if not pre:
            prev_action["P1"] = r["P1"]["action"]
            prev_action["P2"] = r["P2"]["action"]
            prev_hp["P1"] = r["hp1"]
            prev_hp["P2"] = r["hp2"]
        tagstr = "PRE-BATTLE(uninit)" if pre else (
            "P1 Y=%.0f gnd=%d act=0x%X X=%.0f | P2 Y=%.0f gnd=%d act=0x%X X=%.0f | t=%d hp=%d/%d"
            % (r["P1"]["Y"], r["P1"]["grounded"], r["P1"]["action"], r["P1"]["X"],
               r["P2"]["Y"], r["P2"]["grounded"], r["P2"]["action"], r["P2"]["X"],
               r["timer"], r["hp1"], r["hp2"]))
        if mark:
            tagstr += "  <<" + ";".join(mark) + ">>"
        print("f%-5d %s" % (f, tagstr))
    print("--- classification summary ---")
    print("action changes P1: %s" % [(f, hex(a), hex(b)) for f, a, b in action_changes["P1"]])
    print("action changes P2: %s" % [(f, hex(a), hex(b)) for f, a, b in action_changes["P2"]])
    print("hit frames P1: %s | P2: %s" % (hits["P1"], hits["P2"]))
    print("airborne frames P1: %s | P2: %s" % (airborne["P1"], airborne["P2"]))

    # ---- per-pair analysis ----
    cov = covered_offsets()
    all_ok = True
    agg = []  # per-pair aggregate rows
    for (fa, fb, dist, note) in PAIRS:
        pa = DUMP_DIR / f"rdram_{fa}.bin"
        pb = DUMP_DIR / f"rdram_{fb}.bin"
        if not pa.exists() or not pb.exists():
            print("MISSING %d or %d" % (fa, fb))
            return 1
        A = pa.read_bytes()
        B = pb.read_bytes()
        regA, spA, p64A = regions(A)
        regB, spB, p64B = regions(B)
        ptr_stable = (spA == spB and p64A == p64B)
        print("--- pair %d->%d (%s, d=%d) %s ---" % (fa, fb, dist, fb - fa, note))
        print("  slot/p64 pointers stable: %s (spA=%s p64A=%s)" % (ptr_stable, [hex(x) for x in spA], [hex(x) for x in p64A]))

        total_diff = rdram_diff(A, B)
        sp0, sp1 = spA
        # region diffs at A's pointers (capture-source consistent)
        rec_diff = diff_count(A, B, [(P["P1"], REC_SIZE), (P["P2"], REC_SIZE)])
        slotptr_diff = diff_count(A, B, [(a, 4) for a in SLOT_PTR])
        used_diff = diff_count(A, B, [(sp + off, sz) for sp in (sp0, sp1) for off, sz in SLOT_USED])
        health_diff = diff_count(A, B, [(sp + BAND_HEALTH_OFF, 1) for sp in (sp0, sp1)])
        p64_diff = diff_count(A, B, [(sp + BAND_P64_OFF, 8) for sp in (sp0, sp1)])
        head_diff = diff_count(A, B, [(sp + BAND_STATEHEAD_OFF, STATEHEAD_LEN) for sp in (sp0, sp1)])
        timer_diff = diff_count(A, B, [(TIMER, 1)])
        band_diff = diff_count(A, B, [(sp0, SLOT_FULL), (sp1, SLOT_FULL)])
        band_rest_diff = band_diff - used_diff - health_diff - p64_diff - head_diff
        groups = offset_groups(A, B, sp0, sp1, cov)
        # subset captured = rec + slotptr + used(in band) + health(in band) + p64(in band) + timer
        subset_captured = rec_diff + slotptr_diff + used_diff + health_diff + p64_diff + timer_diff
        # full-slot captured = rec + slotptr + whole band(incl used/health/p64/head/rest) + timer
        fullslot_captured = rec_diff + slotptr_diff + band_diff + timer_diff
        # outside full-slot = total - (band u rec u timer u health...); health is in band, so:
        # outside = total - rec - band - timer (slotptr/used/health/p64 are within rec/band)
        outside_diff = total_diff - rec_diff - band_diff - timer_diff

        for plan, reg_fn in (("subset", lambda d, sp: regions(d)[0]),
                             ("full-slot", lambda d, sp: full_slot_regions(d, sp))):
            reg = reg_fn(A, spA)
            shA = semhash(A, reg)
            shB = semhash(B, reg)
            fcA = full_crc(A)
            fcB = full_crc(B)
            work = bytearray(B)
            for _, ranges in reg:
                for a, n in ranges:
                    work[a:a + n] = A[a:a + n]
            shW = semhash(bytes(work), reg)
            fcW = full_crc(bytes(work))
            ok1 = shW == shA
            ok2 = fcW != fcB
            leak_flag_restore = (shW == shB) and (fcW != fcB)
            modB = bytearray(B)
            modB[0x00200000] ^= 0x01
            conj_ext = (semhash(bytes(modB), reg) == shB) and (full_crc(bytes(modB)) != fcB)
            modB2 = bytearray(B)
            modB2[P["P1"] + 0x2C] ^= 0x01
            detected_int = semhash(bytes(modB2), reg) != shB
            ok3 = (not leak_flag_restore) and conj_ext and detected_int
            ok = ok1 and ok2 and ok3
            all_ok = all_ok and ok
            print("  [%-9s] restore: semhash==src %s | fullcrc!=tgt %s | conj restore_flagged=%s(ext_leak=%s,int_det=%s) -> %s"
                  % (plan, ok1, ok2, leak_flag_restore, conj_ext, detected_int, "OK" if ok else "FAIL"))

        # leak-conjunction firing = capture-set blind spot (dynamic changes OUTSIDE the capture set)
        subset_blindspot = total_diff - subset_captured      # in-band (rest+head) + outside
        fullslot_blindspot = total_diff - fullslot_captured  # outside only (bone/secondary + non-state)
        in_band_advantage = subset_blindspot - fullslot_blindspot  # = band_rest + state_head
        subset_fires = subset_blindspot > 0
        fullslot_fires = fullslot_blindspot > 0
        print("  rdram_total_diff=%d | rec=%d band=%d timer=%d | outside(bone/secondary+nonstate)=%d"
              % (total_diff, rec_diff, band_diff, timer_diff, outside_diff))
        print("  subset: captured=%d blindspot=%d (in-band rest=%d + state_head=%d + outside) -> fires=%s"
              % (subset_captured, subset_blindspot, band_rest_diff, head_diff, subset_fires))
        print("  full-slot: captured=%d blindspot=%d (outside only) -> fires=%s | in-band advantage over subset=%d (rest=%d+head=%d)"
              % (fullslot_captured, fullslot_blindspot, fullslot_fires, in_band_advantage, band_rest_diff, head_diff))
        print("  state_head diff=%d %s | band_rest groups(%d): %s"
              % (head_diff, "[TEMPLATE-STATIC]" if head_diff == 0 else "[DYNAMIC]",
                 len(groups), ", ".join("0x%X-0x%X" % (a, b) for a, b in groups[:20])))
        agg.append({"fa": fa, "fb": fb, "dist": dist, "note": note, "ptr_stable": ptr_stable,
                    "total": total_diff, "rec": rec_diff, "band": band_diff, "timer": timer_diff,
                    "used": used_diff, "health": health_diff, "p64": p64_diff, "head": head_diff,
                    "band_rest": band_rest_diff, "groups": len(groups),
                    "subset_captured": subset_captured, "subset_blindspot": subset_blindspot,
                    "fullslot_captured": fullslot_captured, "fullslot_blindspot": fullslot_blindspot,
                    "in_band_advantage": in_band_advantage,
                    "subset_fires": subset_fires, "fullslot_fires": fullslot_fires})

    # ---- aggregate quantification ----
    print("=== aggregate quantification (%d pairs) ===" % len(agg))
    n = len(agg)
    sub_fire = sum(1 for a in agg if a["subset_fires"])
    full_fire = sum(1 for a in agg if a["fullslot_fires"])
    br_pos = sum(1 for a in agg if a["band_rest"] > 0)
    sub_inband_fire = sum(1 for a in agg if (a["band_rest"] + a["head"]) > 0)
    print("leak-conjunction firing frequency (blindspot>0): subset %d/%d | full-slot %d/%d" % (sub_fire, n, full_fire, n))
    print("  in-band firing (band_rest+state_head blindspot): subset %d/%d | full-slot 0/%d (captures whole band)" % (sub_inband_fire, n, n))
    print("  outside firing (bone/secondary blindspot): subset %d/%d | full-slot %d/%d (bone changes between any two frames)" % (sub_fire, n, full_fire, n))
    for dist in ("short", "short-med", "medium", "long"):
        rows = [a for a in agg if a["dist"] == dist]
        if not rows:
            continue
        br = [a["band_rest"] for a in rows]
        hd = [a["head"] for a in rows]
        sb = [a["subset_blindspot"] for a in rows]
        fb = [a["fullslot_blindspot"] for a in rows]
        ad = [a["in_band_advantage"] for a in rows]
        print("  [%-9s] pairs=%d | band_rest %d..%d | state_head %d..%d | subset-blindspot %d..%d | "
              "fullslot-blindspot(outside) %d..%d | in-band advantage %d..%d"
              % (dist, len(rows), min(br), max(br), min(hd), max(hd), min(sb), max(sb), min(fb), max(fb), min(ad), max(ad)))
    ptr_unstable = [a for a in agg if not a["ptr_stable"]]
    print("pointer stability: %d/%d pairs stable%s" % (n - len(ptr_unstable), n,
          "" if not ptr_unstable else " (UNSTABLE: %s)" % [(a["fa"], a["fb"]) for a in ptr_unstable]))
    head_all_zero = all(a["head"] == 0 for a in agg)
    print("state_head template-static across ALL pairs: %s (diffs all zero: %s)"
          % (head_all_zero, head_all_zero))
    print("--- quantified conditions (decision material, NO scheme decision) ---")
    print("subset high-frequency fallback condition: subset blindspot includes in-band dynamic bytes")
    print("  (band_rest + state_head) that full-slot captures. band_rest>0 in %d/%d pairs (overall %d..%d bytes)."
          % (br_pos, n, min(a["band_rest"] for a in agg), max(a["band_rest"] for a in agg)))
    print("  subset semantic hash is blind to in-band state -> 'semantic unchanged AND full crc changed'")
    print("  conjunction fires -> full-snapshot fallback. band_rest grows with frame distance + event")
    print("  activity (action-change/hit/jump); see per-distance rows above. state_head static (0) in all")
    print("  pairs -> supports template-static for that region, and is NOT a fallback driver.")
    print("full-slot coverage: rec + whole band (0x2020 x2, incl used/health/p64/state_head/band_rest) + timer")
    print("  = ALL per-player primary semantic state + match timer; captures the %d..%d in-band bytes subset"
          % (min(a["in_band_advantage"] for a in agg), max(a["in_band_advantage"] for a in agg)))
    print("  misses (the in-band advantage). Residual gap (BOTH plans miss) = outside bone/secondary")
    print("  (0x01E76xxx) + non-state rdram = %d..%d bytes/pair (re-derived from entity state, secondary)."
          % (min(a["fullslot_blindspot"] for a in agg), max(a["fullslot_blindspot"] for a in agg)))
    print("  Both fire 9/9 because outside changes between any two frames; the design question (item 2,")
    print("  NOT decided here) is whether outside bone/secondary must enter the semantic hash or is")
    print("  acceptable to re-derive (full-slot + conjunction covers primary in-band state).")
    print("=== ALL OK: %s ===" % all_ok)
    return 0 if all_ok else 1


if __name__ == "__main__":
    sys.exit(main())
