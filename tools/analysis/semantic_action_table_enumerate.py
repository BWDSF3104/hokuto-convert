# tools/analysis/semantic_action_table_enumerate.py
# Static enumeration of guest action-table entries from rdram dumps (read-only analysis).
# Chain (canonical: semantic-state-mapping 14w/14x corrections + main.cpp:818-900
# evidence instrumentation):
#   tb          = u32(0x30BA48)                 # type-table base pointer (BSS var -> heap table)
#   type_entry  = tb + idx*0x40                 # P1 idx=0, P2 idx=1 (per-player type/gender key)
#   type_sub    = u32(type_entry + 0x34)
#   bounds      = i16(type_sub + 0x10)          # P1 231 / P2 243 (mapping:876/879)
#   entry(id)   = u32(type_sub + 0x40 + id*4)   # = +0x70 derivation value (mapping:832)
# Cross-check (resolves mapping:838 "type_sub address unidentified -> dump compare not done"):
#   per dump/player: rec+0x70 == entry(rec+0x12 action)  [battle frames]
# Records: rec base P1=0x01E51440 / P2=0x01E5152C (semantic_outside_bone_quantify.py),
#   rec+0x04 type u16, rec+0x0C bit0 gender, rec+0x12 action u16, rec+0x70 u32.
# Invariance: (a) within a dump dir across frames; (b) across dump dirs when the chain
#   resolves and character (type/gender) and bounds match.
# NO runner change, NO probe, NO build, NO scheme decision. Read-only.
# Usage: python semantic_action_table_enumerate.py <dump_dir> [<dump_dir> ...] [--out FILE]
import struct
import sys
from pathlib import Path

RAM_LIMIT = 0x2000000
TB = 0x30BA48
TE_STRIDE = 0x40
SUB_OFF = 0x34
BOUNDS_OFF = 0x10
TABLE_OFF = 0x40
REC = {"P1": 0x01E51440, "P2": 0x01E5152C}
REC_TYPE, REC_GENDER, REC_ACT, REC_V70 = 0x04, 0x0C, 0x12, 0x70
MAX_BOUNDS = 0x10000  # sanity cap for the bounds field


def u16(d, o):
    return struct.unpack_from("<H", d, o)[0]


def u32(d, o):
    return struct.unpack_from("<I", d, o)[0]


def i16(d, o):
    return struct.unpack_from("<h", d, o)[0]


def resolve(d):
    """Return (tb, {"P1": (sub, bounds|None), "P2": ...}) or a reason string."""
    if len(d) != RAM_LIMIT:
        return "partial dump (%d bytes)" % len(d)
    tb = u32(d, TB)
    if tb == 0 or tb + TE_STRIDE + SUB_OFF + 4 > RAM_LIMIT:
        return "tb unresolved (0x%X)" % tb
    out = {}
    for p, idx in (("P1", 0), ("P2", 1)):
        s = u32(d, tb + idx * TE_STRIDE + SUB_OFF)
        if s == 0 or s + TABLE_OFF + 4 > RAM_LIMIT:
            out[p] = None
            continue
        b = i16(d, s + BOUNDS_OFF)
        out[p] = (s, b if 0 < b <= MAX_BOUNDS else None)
    return tb, out


def entries(d, sub, bounds):
    return [u32(d, sub + TABLE_OFF + i * 4) for i in range(bounds)]


def char_ids(d):
    out = {}
    for p, base in REC.items():
        if base + REC_V70 + 4 > RAM_LIMIT:
            out[p] = None
            continue
        out[p] = (u16(d, base + REC_TYPE), u16(d, base + REC_GENDER) & 1,
                  u16(d, base + REC_ACT), u32(d, base + REC_V70))
    return out


def frame_no(path):
    stem = path.stem  # rdram_<n>
    try:
        return int(stem.rsplit("_", 1)[1])
    except (IndexError, ValueError):
        return 0


def analyze_dir(ddir, rep):
    files = sorted(ddir.glob("rdram_*.bin"), key=frame_no)
    rep.append("=== DIR %s (%d dumps) ===" % (ddir, len(files)))
    if not files:
        rep.append("  no rdram_*.bin found")
        return None
    res = {}  # frame -> {"tb":int|str, "P1":(sub,bounds)|None, "P2":..., "char":{...}}
    for f in files:
        d = f.read_bytes()
        r = resolve(d)
        if isinstance(r, str):
            res[f] = {"reason": r}
            continue
        tb, subs = r
        ent = {}
        for p in ("P1", "P2"):
            sb = subs[p]
            ent[p] = entries(d, sb[0], sb[1]) if (sb and sb[1]) else None
        res[f] = {"tb": tb, "subs": subs, "ent": ent, "char": char_ids(d),
                  "data": d}
    resolved = [f for f in res if "tb" in res[f]]
    rep.append("  resolved frames: %d/%d %s" % (
        len(resolved), len(files),
        [frame_no(f) for f in resolved][:8] + (["..."] if len(resolved) > 8 else [])))
    unresolved = [f for f in res if "tb" not in res[f]]
    if unresolved:
        reasons = {}
        for f in unresolved:
            reasons.setdefault(res[f].get("reason", "?"), []).append(frame_no(f))
        for k, v in reasons.items():
            rep.append("  unresolved: %s -> frames %s" % (k, v[:12]))
    if not resolved:
        return None
    # tb / sub / bounds summary
    tbs = {}
    for f in resolved:
        tbs.setdefault(res[f]["tb"], []).append(frame_no(f))
    rep.append("  tb values: " + "; ".join("0x%X (frames %s%s)" % (
        t, v[:4], "..." if len(v) > 4 else "") for t, v in tbs.items()))
    for p in ("P1", "P2"):
        subs = {}
        for f in resolved:
            sb = res[f]["subs"][p]
            key = (sb[0] if sb else 0, sb[1] if sb else None)
            subs.setdefault(key, []).append(frame_no(f))
        rep.append("  %s type_sub/bounds: %s" % (p, "; ".join(
            "sub=0x%X bounds=%s (frames %s%s)" % (k[0], k[1], v[:4],
             "..." if len(v) > 4 else "") for k, v in subs.items())))
        ch = {}
        for f in resolved:
            c = res[f]["char"][p]
            ch.setdefault((c[0], c[1]) if c else None, []).append(frame_no(f))
        rep.append("  %s char (type,gender): %s" % (p, "; ".join(
            "%s (frames %s%s)" % (k, v[:4], "..." if len(v) > 4 else "")
            for k, v in ch.items())))
    # v70 cross-check: rec+0x70 == entry(rec+0x12)
    for p in ("P1", "P2"):
        match = mism = skip = 0
        mism_detail = []
        for f in resolved:
            sb = res[f]["subs"][p]
            if not (sb and sb[1]):
                skip += 1
                continue
            c = res[f]["char"][p]
            act, v70 = c[2], c[3]
            if act >= sb[1]:
                skip += 1
                continue
            e = res[f]["ent"][p][act]
            if e == v70:
                match += 1
            else:
                mism += 1
                if len(mism_detail) < 6:
                    mism_detail.append("f%d act=%d entry=0x%X v70=0x%X" % (
                        frame_no(f), act, e, v70))
        rep.append("  %s rec+0x70 vs entry(act): MATCH=%d MISMATCH=%d skipped=%d %s" % (
            p, match, mism, skip, mism_detail))
    # entry stats + within-dir invariance (ids over resolved frames with same bounds)
    for p in ("P1", "P2"):
        per_frame = {}
        for f in resolved:
            sb = res[f]["subs"][p]
            if sb and sb[1] and res[f]["ent"][p]:
                per_frame[frame_no(f)] = res[f]["ent"][p]
        if not per_frame:
            rep.append("  %s: no resolvable entry frames" % p)
            continue
        bounds_sets = {len(v) for v in per_frame.values()}
        n = min(len(v) for v in per_frame.values())
        stable = changed = 0
        changed_ids = []
        for i in range(n):
            vals = {v[i] for v in per_frame.values() if i < len(v)}
            if len(vals) == 1:
                stable += 1
            else:
                changed += 1
                if len(changed_ids) < 12:
                    changed_ids.append((i, sorted("0x%X" % x for x in vals)[:4]))
        base = per_frame[sorted(per_frame)[0]]
        zeros = sum(1 for x in base[:n] if x == 0)
        valid = sum(1 for x in base[:n] if 0 < x < RAM_LIMIT)
        rep.append("  %s entries: bounds=%s frames=%d ids compared=%d stable=%d changed=%d" % (
            p, sorted(bounds_sets), len(per_frame), n, stable, changed))
        rep.append("  %s entry stats: ids=%d zero=%d valid_ptr(0<v<0x%X)=%d" % (p, n, zeros, RAM_LIMIT, valid))
        if changed_ids:
            rep.append("  %s changed ids (frame-invariant? NO): %s" % (p, changed_ids))
    return res


def cross_compare(results, rep):
    dirs = [d for d in results if results[d]]
    rep.append("=== CROSS-DIR COMPARISON ===")
    if len(dirs) < 2:
        rep.append("  fewer than 2 resolvable dirs")
        return
    for i in range(len(dirs)):
        for j in range(i + 1, len(dirs)):
            a, b = dirs[i], dirs[j]
            # character compatibility: type/gender must match on all resolved frames
            def chars(res):
                out = {}
                for f in res:
                    if "tb" not in res[f]:
                        continue
                    for p in ("P1", "P2"):
                        c = res[f]["char"][p]
                        out.setdefault(p, set()).add((c[0], c[1]) if c else None)
                return out
            ca, cb = chars(results[a]), chars(results[b])
            for p in ("P1", "P2"):
                sa, sb2 = ca.get(p, set()), cb.get(p, set())
                if not sa or not sb2 or sa != sb2 or None in sa:
                    rep.append("  %s vs %s / %s: SKIP (char mismatch or unresolved: %s vs %s)" % (
                        Path(a).name, Path(b).name, p, sorted(map(str, sa)), sorted(map(str, sb2))))
                    continue
                # bounds compatibility + entry compare on common ids
                def entset(res):
                    out = []
                    for f in sorted(res, key=frame_no):
                        if "tb" not in res[f]:
                            continue
                        sb = res[f]["subs"][p]
                        if sb and sb[1] and res[f]["ent"][p]:
                            out.append((frame_no(f), res[f]["ent"][p]))
                    return out
                ea, eb = entset(results[a]), entset(results[b])
                if not ea or not eb:
                    rep.append("  %s vs %s / %s: SKIP (no entry frames)" % (Path(a).name, Path(b).name, p))
                    continue
                ba, bb = len(ea[0][1]), len(eb[0][1])
                if ba != bb:
                    rep.append("  %s vs %s / %s: SKIP (bounds %d vs %d)" % (
                        Path(a).name, Path(b).name, p, ba, bb))
                    continue
                n = min(ba, bb)
                ident = True
                diff_ids = []
                for i2 in range(n):
                    va = {v[i2] for _, v in ea}
                    vb = {v[i2] for _, v in eb}
                    if va != vb:
                        ident = False
                        if len(diff_ids) < 10:
                            diff_ids.append((i2, sorted("0x%X" % x for x in (va | vb))[:4]))
                rep.append("  %s vs %s / %s: bounds=%d ids=%d -> %s%s" % (
                    Path(a).name, Path(b).name, p, ba, n,
                    "IDENTICAL across dirs" if ident else "DIFFER",
                    "" if ident else " diff_ids=%s" % diff_ids))


def main():
    args = sys.argv[1:]
    out = None
    if "--out" in args:
        k = args.index("--out")
        out = args[k + 1]
        args = args[:k] + args[k + 2:]
    if not args:
        print(__doc__)
        return 2
    rep = []
    results = {}
    for d in args:
        ddir = Path(d)
        results[str(ddir)] = analyze_dir(ddir, rep) if ddir.is_dir() else None
        if not ddir.is_dir():
            rep.append("=== DIR %s NOT A DIRECTORY ===" % ddir)
    cross_compare(results, rep)
    text = "\n".join(rep)
    print(text)
    if out:
        Path(out).write_text(text + "\n", encoding="utf-8")
        print("[written] %s" % out)
    return 0


if __name__ == "__main__":
    sys.exit(main())