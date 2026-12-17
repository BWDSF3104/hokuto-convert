# tools/analysis/semantic_outside_bone_quantify.py
# Fifth-batch item 1 (task 2026-12-17-semantic-state-extraction-probe, 2026-12-18):
# Offline quantification of the "outside bone/secondary (0x01E76xxx) re-derivation"
# concern left unconfirmed by the fourth batch. The full-slot semantic capture
# (rec 236B x2 + slot band 0x2020B x2 + timer) covers the per-player ENTITY state
# (physical source: position/velocity/grounded/action/tick), but NOT the derived
# pose/animation scratch at 0x01E76xxx (world_x / gait animation / bone-x / jump
# dip; bone = bone_delta*scale + Y_base per sub_0013AB40, task 補足 line 869).
# If bone/secondary is NOT deterministically re-derived from captured entity state,
# the leak-conjunction (full crc changed AND semantic hash unchanged) fires every
# frame -> frequent full-snapshot fallback.
# This script quantifies, on the existing 23 v5 dumps (read-only, all C(23,2)=253
# pairs + adjacent full-rdram diffs):
#   - bone/secondary page (0x01E76000-0x01E76FFF) diff byte count + stable segments
#   - correspondence with action/phase change and with candidate captured drivers
#     (rec+0x18 gF18 frame-counter snapshot, rec+0x5c tick; semantics undetermined)
#   - entity-identical/close pairs: does bone match? (re-derivability prior)
#   - "unexplained remainder": bone changes while captured entity state is static
#   - bone/secondary share of the full outside region (vs rendering/scratch)
#   - rollback-test pre-fix (decision criterion, required frame count, firing threshold)
# NO scheme decision; NO runner change; NO probe; NO implementation. Decision material.
import itertools
import struct
import sys
from pathlib import Path

DUMP_DIR = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(
    r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\runs\sstate_localplay_v5_dump")
RAM_LIMIT = 0x2000000
CHUNK = 1 << 19
FRAMES = [5000, 5500, 5600, 6000, 7000, 7100, 7160, 7200, 7240,
          8190, 8205, 8215, 8225, 8240, 8245, 8260, 8290,
          8305, 8315, 8325, 8340, 8345, 8360]
P = {"P1": 0x01E51440, "P2": 0x01E5152C}   # entity record (236B, fixed/deterministic)
REC_SIZE = 236
SLOT_PTR0 = 0x2FC508          # slot band base pointers (sp0/sp1)
SLOT_FULL = 0x2020
TIMER = 0x0030B2BC
HP = [0x00AAED58, 0x00AB0D78]
OFF = {"X": 0x2C, "prevX": 0x34, "velX": 0x7C, "Y": 0x30, "prevY": 0x38,
       "velY": 0x80, "grounded": 0x78, "action": 0x10}
REC_GF18 = 0x18               # candidate: gF18 frame-counter snapshot (semantics undetermined)
REC_TICK = 0x5C               # candidate: tick (semantics undetermined)
BONE_PAGE_BASE = 0x01E76000   # per-player pose/animation scratch page (bone/secondary proxy)
BONE_PAGE_LEN = 0x1000
BONE_BLOCKS = {               # confirmed per-player blocks within the page
    "P1_jump": (0x01E76A18, 0x3C),   # 0x01E76A18-A54 (jump-reaction transient)
    "P1_x":    (0x01E76A78, 0x3C),   # 0x01E76A78-B4  (world_x / gait / bone-x)
    "P2_jump": (0x01E76EA8, 0x54),   # 0x01E76EA8-EFC
    "P2_x":    (0x01E76F08, 0x38),   # 0x01E76F08-F40
}
POS_EPS = 1.0                 # world-unit epsilon for "position static"


def diff_bytes(a, b):
    return sum(1 for x, y in zip(a, b) if x != y)


def rdram_diff(a, b):
    n = 0
    for i in range(0, RAM_LIMIT, CHUNK):
        ca = a[i:i + CHUNK]
        cb = b[i:i + CHUNK]
        if ca == cb:
            continue
        n += sum(1 for x, y in zip(ca, cb) if x != y)
    return n


def extract(data):
    def f32(o):
        return struct.unpack_from("<f", data, o)[0]

    def u32(o):
        return struct.unpack_from("<I", data, o)[0]

    r = {}
    for tag, base in (("P1", P["P1"]), ("P2", P["P2"])):
        r[tag] = {"X": f32(base + OFF["X"]), "Y": f32(base + OFF["Y"]),
                  "velY": f32(base + OFF["velY"]),
                  "grounded": u32(base + OFF["grounded"]) & 1,
                  "action": u32(base + OFF["action"]),
                  "gF18": u32(base + REC_GF18), "tick": u32(base + REC_TICK)}
        r["rec_" + tag] = data[base:base + REC_SIZE]
    r["timer"] = data[TIMER]
    r["hp1"] = data[HP[0]]
    r["hp2"] = data[HP[1]]
    sp0 = u32(SLOT_PTR0)
    sp1 = u32(SLOT_PTR0 + 4)
    r["sp0"] = sp0
    r["sp1"] = sp1
    r["slotptr"] = data[SLOT_PTR0:SLOT_PTR0 + 8]
    r["band_P1"] = data[sp0:sp0 + SLOT_FULL]
    r["band_P2"] = data[sp1:sp1 + SLOT_FULL]
    r["bone_page"] = data[BONE_PAGE_BASE:BONE_PAGE_BASE + BONE_PAGE_LEN]
    for nm, (a, n) in BONE_BLOCKS.items():
        r["bone_" + nm] = data[a:a + n]
    return r


def captured_diff(A, B):
    """full-slot entity capture diff (rec + slotptr + whole band + timer)."""
    d = (diff_bytes(A["rec_P1"], B["rec_P1"]) + diff_bytes(A["rec_P2"], B["rec_P2"])
         + diff_bytes(A["slotptr"], B["slotptr"])
         + diff_bytes(A["band_P1"], B["band_P1"]) + diff_bytes(A["band_P2"], B["band_P2"])
         + diff_bytes(bytes([A["timer"]]), bytes([B["timer"]])))
    return d


def main():
    n_pair = len(FRAMES) * (len(FRAMES) - 1) // 2
    print("=== semantic outside bone/secondary offline quantification (fifth-batch item 1) ===")
    print("frames: %d | pairs: all C(%d,2)=%d | bone/secondary page 0x%08X-0x%08X (%dB)"
          % (len(FRAMES), len(FRAMES), n_pair, BONE_PAGE_BASE,
             BONE_PAGE_BASE + BONE_PAGE_LEN, BONE_PAGE_LEN))
    fr = {}
    for f in FRAMES:
        p = DUMP_DIR / ("rdram_%d.bin" % f)
        if not p.exists():
            print("MISSING %d" % f)
            return 1
        fr[f] = extract(p.read_bytes())

    # ---- bone/secondary page stability across ALL frames (template/static segments) ----
    stable = [i for i in range(BONE_PAGE_LEN)
              if len({fr[f]["bone_page"][i] for f in FRAMES}) == 1]
    ranges = []
    for i in stable:
        if ranges and i == ranges[-1][1] + 1:
            ranges[-1][1] = i
        else:
            ranges.append([i, i])
    print("--- bone/secondary page stability (across all %d frames) ---" % len(FRAMES))
    print("stable bytes: %d/%d (%.1f%%) | dynamic bytes: %d"
          % (len(stable), BONE_PAGE_LEN, 100.0 * len(stable) / BONE_PAGE_LEN,
             BONE_PAGE_LEN - len(stable)))
    print("stable ranges (page offsets): %s"
          % (", ".join("0x%X-0x%X" % (a, b) for a, b in ranges[:24]) or "(none)"))

    # ---- all pairs: cheap region metrics ----
    rows = []
    for fa, fb in itertools.combinations(FRAMES, 2):
        A, B = fr[fa], fr[fb]
        cd = captured_diff(A, B)
        bd = diff_bytes(A["bone_page"], B["bone_page"])
        bb = {nm: diff_bytes(A["bone_" + nm], B["bone_" + nm]) for nm in BONE_BLOCKS}
        act = (A["P1"]["action"] != B["P1"]["action"]) or (A["P2"]["action"] != B["P2"]["action"])
        pos = (abs(A["P1"]["X"] - B["P1"]["X"]) >= POS_EPS
               or abs(A["P1"]["Y"] - B["P1"]["Y"]) >= POS_EPS
               or abs(A["P2"]["X"] - B["P2"]["X"]) >= POS_EPS
               or abs(A["P2"]["Y"] - B["P2"]["Y"]) >= POS_EPS)
        hp = (A["hp1"] != B["hp1"]) or (A["hp2"] != B["hp2"])
        ent = act or pos or hp
        gf18 = (A["P1"]["gF18"] != B["P1"]["gF18"]) or (A["P2"]["gF18"] != B["P2"]["gF18"])
        tick = (A["P1"]["tick"] != B["P1"]["tick"]) or (A["P2"]["tick"] != B["P2"]["tick"])
        rows.append({"fa": fa, "fb": fb, "cd": cd, "bd": bd, "bb": bb, "act": act,
                     "pos": pos, "hp": hp, "ent": ent, "gf18": gf18, "tick": tick})

    bd_all = [r["bd"] for r in rows]
    print("--- bone/secondary page diff across all %d pairs ---" % len(rows))
    print("bone_page_diff: min=%d max=%d mean=%.1f (page %dB)"
          % (min(bd_all), max(bd_all), sum(bd_all) / len(bd_all), BONE_PAGE_LEN))
    for nm in BONE_BLOCKS:
        v = [r["bb"][nm] for r in rows]
        print("  block %-8s diff: min=%d max=%d mean=%.1f (size %dB)"
              % (nm, min(v), max(v), sum(v) / len(v), BONE_BLOCKS[nm][1]))

    # ---- correspondence with action/phase ----
    act_rows = [r for r in rows if r["act"]]
    noact = [r for r in rows if not r["act"]]
    print("--- bone/secondary diff vs action change ---")
    print("action CHANGED: %d pairs (mean bone_diff %.1f) | action SAME: %d pairs (mean bone_diff %.1f)"
          % (len(act_rows), sum(r["bd"] for r in act_rows) / max(1, len(act_rows)),
             len(noact), sum(r["bd"] for r in noact) / max(1, len(noact))))

    # ---- same-action pairs: re-derivability prior (bone moves w/o action change?) ----
    sameact = sorted(noact, key=lambda r: r["bd"])
    print("--- same-action pairs (action field unchanged): bone/secondary diff ---")
    print("count=%d | bone_diff min=%d max=%d mean=%.1f"
          % (len(sameact), min((r["bd"] for r in sameact), default=0),
             max((r["bd"] for r in sameact), default=0),
             sum(r["bd"] for r in sameact) / max(1, len(sameact))))
    for r in sameact[:8]:
        print("  f%d->f%d bone_diff=%d cap_diff=%d pos=%s hp=%s gF18=%s tick=%s"
              % (r["fa"], r["fb"], r["bd"], r["cd"], r["pos"], r["hp"], r["gf18"], r["tick"]))

    # ---- closest-entity pair ----
    closest = min(rows, key=lambda r: r["cd"])
    print("--- closest-entity pair (min captured/entity diff) ---")
    print("f%d->f%d captured_diff=%d bone_page_diff=%d act=%s pos=%s hp=%s"
          % (closest["fa"], closest["fb"], closest["cd"], closest["bd"],
             closest["act"], closest["pos"], closest["hp"]))

    # ---- unexplained remainder: entity static AND bone changed ----
    ent_static = [r for r in rows if not r["ent"]]
    unexp = [r for r in ent_static if r["bd"] > 0]
    print("--- unexplained bone change (captured entity STATIC but bone/secondary changed) ---")
    print("entity-static pairs: %d/%d | of which bone CHANGED: %d | bone static: %d"
          % (len(ent_static), len(rows), len(unexp), len(ent_static) - len(unexp)))
    for r in sorted(unexp, key=lambda r: -r["bd"])[:8]:
        print("  f%d->f%d bone_diff=%d cap_diff=%d gF18_ch=%s tick_ch=%s (gF18/tick = candidate captured drivers)"
              % (r["fa"], r["fb"], r["bd"], r["cd"], r["gf18"], r["tick"]))
    unexp_drv = [r for r in unexp if r["gf18"] or r["tick"]]
    unexp_nodrv = [r for r in unexp if not (r["gf18"] or r["tick"])]
    print("  unexplained WITH gF18/tick change (maybe explained by captured tick): %d" % len(unexp_drv))
    print("  unexplained with gF18/tick ALSO static (truly uncaptured driver): %d" % len(unexp_nodrv))

    # ---- adjacent full-rdram diff: bone/secondary share of outside ----
    print("--- adjacent-pair full-rdram diff & bone/secondary share ---")
    tot, bds = [], []
    for i in range(len(FRAMES) - 1):
        fa, fb = FRAMES[i], FRAMES[i + 1]
        A = (DUMP_DIR / ("rdram_%d.bin" % fa)).read_bytes()
        B = (DUMP_DIR / ("rdram_%d.bin" % fb)).read_bytes()
        td = rdram_diff(A, B)
        del A, B
        bd = [r for r in rows if r["fa"] == fa and r["fb"] == fb][0]["bd"]
        tot.append(td)
        bds.append(bd)
        print("  f%d->f%d total_diff=%d bone_page_diff=%d (bone=%.2f%% of total outside)"
              % (fa, fb, td, bd, 100.0 * bd / max(1, td)))
    print("adjacent total_diff: min=%d max=%d | bone share of total: min=%.2f%% max=%.2f%%"
          % (min(tot), max(tot), min(100.0 * b / max(1, t) for t, b in zip(tot, bds)),
             max(100.0 * b / max(1, t) for t, b in zip(tot, bds))))

    # ---- rollback-test pre-fix (decision material, NO implementation) ----
    print("--- rollback-test pre-fix (decision material; NO scheme/implementation decision) ---")
    print("question: is bone/secondary (0x01E76xxx) deterministically re-derived from captured entity state?")
    print("  decision criterion: restore full-slot entity state at frame T, re-derive/forward-simulate to T+k;")
    print("    bone/secondary page byte-identical to actual T+k snapshot => re-derivation CONFIRMED (no capture needed).")
    print("  required frames: cover every action/phase class x2 players (idle/walk/jump-prep/airborne/apex/descent/")
    print("    landing/hit-onset/hit-recovery) >= ~16 frames; existing 23 v5 dumps already span these; test k=1 and k=transition.")
    print("  firing-rate threshold: leak-conjunction (semantic hash unchanged AND bone/full crc changed) over rollback frames <= 1%;")
    print("    > 1% => bone has an uncaptured driver => capture bone/secondary in the semantic hash OR accept full-snapshot fallback.")
    print("  offline prior: 'unexplained' count above (bone changes while entity static) bounds the pre-rollback firing risk.")
    return 0


if __name__ == "__main__":
    sys.exit(main())