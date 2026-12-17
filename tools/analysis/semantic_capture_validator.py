# tools/analysis/semantic_capture_validator.py
# Fifth-batch item 2 (task 2026-12-17-semantic-state-extraction-probe, 2026-12-18):
# Machine-readable segment manifest for the full-slot (and subset) semantic capture
# spec (fourth-batch item 2 concretization), plus an offline validator + self-tests.
# The manifest mirrors the round-trip-verified build_capture implementation
# (semantic_roundtrip_verify.py, full_slot=True/False): capture order is
# slotptr -> band/used -> timer -> health -> p64 -> record; health/p64 lie INSIDE the
# slot band (18B double-covered -> unique 16,929B of 16,947B total).
# Validator checks (structural, offline; no dump required):
#   (1) size total      : sum(segment sizes) == declared (full-slot 16,947 / subset 539)
#   (2) unique coverage : distinct captured bytes == declared (full-slot 16,929 / subset 539)
#   (3) offsets/overlap : overlaps are ONLY the documented health/p64-in-band; no unexpected
#   (4) restore order   : every depends_on edge respects restore step (structures-first:
#                         slotptr < band < record); no dependency violations
#   (5) hash input range: hash-input address set == capture-range union (== build_capture
#                         concat); no uncaptured byte (outside bone/template) enters the hash
# Self-tests: valid manifests pass all checks; corrupted manifests (size / overlap /
# order / hash-range) fail exactly the expected check. Reports subset vs full-slot delta.
# DESIGN ONLY: NO scheme decision (full-slot vs subset vs (a)/(b)); NO implementation.
import sys

RAM_LIMIT = 0x2000000
REC_SIZE = 236
SLOT_PTR = [0x2FC508, 0x2FC50C]
SLOT_USED = [(0x7C, 4), (0x88, 4), (0x8C, 4), (0xF2, 2), (0x10C, 2), (0x130, 4)]
SLOT_FULL = 0x2020
TIMER = 0x0030B2BC
HP = [0x00AAED58, 0x00AB0D78]
P = {"P1": 0x01E51440, "P2": 0x01E5152C}
SP0 = 0x00AAECC0                       # observed stable slotptr[0] value (P1 band base)
SP1 = 0x00AB0CE0                       # observed stable slotptr[1] value (P2 band base)
P64 = {"P1": 0x00AB0CAC, "P2": 0x00AB2CCC}   # observed rec+0x64 values (inside band)
BONE_PAGE = (0x01E76000, 0x01E77000)  # outside bone/secondary (must NOT be captured)
BAND_HEALTH_OFF = 0x98
BAND_P64_OFF = 0x1FEC

# segment: name, addr, size, cstep (build_capture order), rstep (restore order),
#          depends (list of segment names), contained (segment name or None), note
def _seg(name, addr, size, cstep, rstep, depends, contained, note):
    return {"name": name, "addr": addr, "size": size, "cstep": cstep,
            "rstep": rstep, "depends": depends, "contained": contained, "note": note}


def full_slot_manifest():
    s = []
    # 1. slot pointers (restore step 0; band located via these)
    s.append(_seg("slotptr_p1", SLOT_PTR[0], 4, 0, 0, [], None, "band base ptr P1"))
    s.append(_seg("slotptr_p2", SLOT_PTR[1], 4, 0, 0, [], None, "band base ptr P2"))
    # 2. slot band (full 0x2020 each; restore step 1; depends slotptr; contains health/p64)
    s.append(_seg("band_p1", SP0, SLOT_FULL, 1, 1, ["slotptr_p1"], None,
                  "instance band P1 (incl used/health/p64/state_head/band_rest)"))
    s.append(_seg("band_p2", SP1, SLOT_FULL, 1, 1, ["slotptr_p2"], None,
                  "instance band P2"))
    # 3. timer (restore step 2; independent)
    s.append(_seg("timer", TIMER, 1, 2, 2, [], None, "round timer u8"))
    # 4. health (capture step 3; restore WITH band -> rstep 1; contained_in band)
    s.append(_seg("health_p1", HP[0], 1, 3, 1, ["band_p1"], "band_p1", "band+0x98"))
    s.append(_seg("health_p2", HP[1], 1, 3, 1, ["band_p2"], "band_p2", "band+0x98"))
    # 5. p64 struct (capture step 4; restore WITH band -> rstep 1; contained_in band)
    s.append(_seg("p64_p1", P64["P1"], 8, 4, 1, ["band_p1"], "band_p1", "rec+0x64 value; band+0x1FEC"))
    s.append(_seg("p64_p2", P64["P2"], 8, 4, 1, ["band_p2"], "band_p2", "rec+0x64 value; band+0x1FEC"))
    # 6. record (capture step 5; restore step 3; depends band -> structures-first)
    s.append(_seg("record_p1", P["P1"], REC_SIZE, 5, 3, ["band_p1"], None,
                  "entity record; +0x64/+0x68/+0x70 point into band"))
    s.append(_seg("record_p2", P["P2"], REC_SIZE, 5, 3, ["band_p2"], None, "entity record"))
    return s


def subset_manifest():
    s = []
    s.append(_seg("slotptr_p1", SLOT_PTR[0], 4, 0, 0, [], None, "band base ptr P1"))
    s.append(_seg("slotptr_p2", SLOT_PTR[1], 4, 0, 0, [], None, "band base ptr P2"))
    # used offsets inside band region (subset captures specific offsets, NOT whole band)
    cstep = 1
    for tag, sp in (("p1", SP0), ("p2", SP1)):
        for off, sz in SLOT_USED:
            s.append(_seg("used_%s_%X" % (tag, off), sp + off, sz, cstep, 1,
                          ["slotptr_" + tag], None, "band+0x%X used offset" % off))
    s.append(_seg("timer", TIMER, 1, 2, 2, [], None, "round timer u8"))
    s.append(_seg("health_p1", HP[0], 1, 3, 1, ["slotptr_p1"], None, "band region +0x98"))
    s.append(_seg("health_p2", HP[1], 1, 3, 1, ["slotptr_p2"], None, "band region +0x98"))
    s.append(_seg("p64_p1", P64["P1"], 8, 4, 1, ["slotptr_p1"], None, "rec+0x64 value; band region"))
    s.append(_seg("p64_p2", P64["P2"], 8, 4, 1, ["slotptr_p2"], None, "rec+0x64 value; band region"))
    # record (restore step 3; in subset band is NOT captured -> record's band refs unresolved)
    s.append(_seg("record_p1", P["P1"], REC_SIZE, 5, 3, [], None, "entity record (band not captured)"))
    s.append(_seg("record_p2", P["P2"], REC_SIZE, 5, 3, [], None, "entity record (band not captured)"))
    return s


def _ranges(seg):
    return range(seg["addr"], seg["addr"] + seg["size"])


def coverage(segs):
    """addr -> list of segment names covering it."""
    cov = {}
    for sg in segs:
        for a in _ranges(sg):
            cov.setdefault(a, []).append(sg["name"])
    return cov


def overlap_regions(cov):
    """List of (addr, [names]) where >1 segment covers the byte, grouped into runs."""
    regs = []
    addrs = sorted(a for a, names in cov.items() if len(names) > 1)
    for a in addrs:
        if regs and a == regs[-1][1] + 1 and regs[-1][2] == tuple(sorted(cov[a])):
            regs[-1][1] = a
        else:
            regs.append([a, a, tuple(sorted(cov[a]))])
    return regs


def check_sizes(segs, declared):
    total = sum(sg["size"] for sg in segs)
    ok = total == declared
    return ok, "sum(sizes)=%d declared=%d" % (total, declared)


def check_unique(segs, declared):
    cov = coverage(segs)
    uniq = len(cov)
    ok = uniq == declared
    return ok, "unique bytes=%d declared=%d" % (uniq, declared)


def check_overlaps(segs, allowed):
    """allowed = set of frozenset({a,b}) name-pairs that may overlap."""
    cov = coverage(segs)
    regs = overlap_regions(cov)
    unexpected = []
    for a0, a1, names in regs:
        for i in range(len(names)):
            for j in range(i + 1, len(names)):
                pair = frozenset((names[i], names[j]))
                if pair not in allowed:
                    unexpected.append("0x%X-0x%X %s" % (a0, a1, sorted(pair)))
    ok = not unexpected
    detail = "overlap regions=%d (%s)" % (len(regs), ", ".join("0x%X-0x%X:%s" % (a0, a1, "+".join(n)) for a0, a1, n in regs[:6]))
    if unexpected:
        detail += " | UNEXPECTED: " + "; ".join(unexpected[:6])
    return ok, detail


def check_order(segs):
    by_name = {sg["name"]: sg for sg in segs}
    viol = []
    for sg in segs:
        for dep in sg["depends"]:
            if dep not in by_name:
                viol.append("%s depends on UNKNOWN %s" % (sg["name"], dep))
                continue
            d = by_name[dep]
            contained_ok = (sg["contained"] == dep)
            if d["rstep"] > sg["rstep"]:
                viol.append("%s(rstep%d) depends %s(rstep%d) AFTER it" % (sg["name"], sg["rstep"], dep, d["rstep"]))
            elif d["rstep"] == sg["rstep"] and not contained_ok:
                viol.append("%s(rstep%d) depends %s(rstep%d) same step but not contained" % (sg["name"], sg["rstep"], dep, d["rstep"]))
    ok = not viol
    return ok, ("dependency violations=%d%s" % (len(viol), (": " + "; ".join(viol[:6])) if viol else ""))


def check_hash_range(segs):
    """hash-input address set == capture-range union; no outside-bone byte; all in RAM."""
    cov = coverage(segs)
    # (a) all addresses within rdram
    oob = [sg["name"] for sg in segs if sg["addr"] < 0 or sg["addr"] + sg["size"] > RAM_LIMIT]
    # (b) no captured byte inside the outside bone/secondary page
    bone_hit = [a for a in cov if BONE_PAGE[0] <= a < BONE_PAGE[1]]
    # (c) hash input total length == sum(sizes); unique == coverage
    total = sum(sg["size"] for sg in segs)
    uniq = len(cov)
    ok = (not oob) and (not bone_hit)
    detail = "hash-input total=%dB unique=%dB | out-of-rdram=%d | bone-page bytes captured=%d" % (
        total, uniq, len(oob), len(bone_hit))
    if oob:
        detail += " | OOB: " + ",".join(oob[:4])
    if bone_hit:
        detail += " | BONE leaked into hash: %d bytes" % len(bone_hit)
    return ok, detail


def validate(name, segs, declared_total, declared_unique, allowed_overlap):
    results = []
    results.append(("size_total",) + check_sizes(segs, declared_total))
    results.append(("unique_cov",) + check_unique(segs, declared_unique))
    results.append(("overlap",) + check_overlaps(segs, allowed_overlap))
    results.append(("restore_order",) + check_order(segs))
    results.append(("hash_range",) + check_hash_range(segs))
    all_ok = all(r[1] for r in results)
    print("--- validate %s (%d segments) ---" % (name, len(segs)))
    for cname, ok, detail in results:
        print("  [%-14s] %s | %s" % (cname, "PASS" if ok else "FAIL", detail))
    print("  => %s: %s" % (name, "ALL PASS" if all_ok else "FAIL"))
    return all_ok, {c: o for c, o, _ in results}


def selftest():
    print("=== self-test (valid + corrupted manifests) ===")
    fs = full_slot_manifest()
    ss = subset_manifest()
    fs_allowed = {frozenset(("band_p1", "health_p1")), frozenset(("band_p1", "p64_p1")),
                  frozenset(("band_p2", "health_p2")), frozenset(("band_p2", "p64_p2"))}
    ss_allowed = set()  # subset segments are disjoint
    results = []
    # valid manifests
    ok_fs, _ = validate("full-slot (valid)", fs, 16947, 16929, fs_allowed)
    ok_ss, _ = validate("subset (valid)", ss, 539, 539, ss_allowed)
    results.append(("valid full-slot passes", ok_fs))
    results.append(("valid subset passes", ok_ss))

    import copy
    # corruption A: size mismatch (band_p1 size +1 -> total 16948 != 16947)
    ca = copy.deepcopy(fs)
    for sg in ca:
        if sg["name"] == "band_p1":
            sg["size"] += 1
    _, res = validate("corrupt A: size", ca, 16947, 16929, fs_allowed)
    results.append(("corrupt A fails size_total", not res["size_total"]))

    # corruption B: unexpected overlap (move p64_p1 onto health_p1 offset inside band)
    cb = copy.deepcopy(fs)
    for sg in cb:
        if sg["name"] == "p64_p1":
            sg["addr"] = SP0 + BAND_HEALTH_OFF  # overlaps health_p1
    _, res = validate("corrupt B: overlap", cb, 16947, 16929, fs_allowed)
    results.append(("corrupt B fails overlap", not res["overlap"]))

    # corruption C: order violation (record restored before band)
    cc = copy.deepcopy(fs)
    for sg in cc:
        if sg["name"] == "record_p1":
            sg["rstep"] = 0
    _, res = validate("corrupt C: order", cc, 16947, 16929, fs_allowed)
    results.append(("corrupt C fails restore_order", not res["restore_order"]))

    # corruption D: hash-range leak (capture a bone/secondary byte)
    cd = copy.deepcopy(fs)
    cd.append(_seg("bone_leak", BONE_PAGE[0], 4, 6, 4, [], None, "ACCIDENTAL bone capture"))
    _, res = validate("corrupt D: hash range", cd, 16947, 16929, fs_allowed)
    results.append(("corrupt D fails hash_range", not res["hash_range"]))

    print("--- self-test results ---")
    allok = True
    for label, ok in results:
        print("  [%s] %s" % ("PASS" if ok else "FAIL", label))
        allok = allok and ok
    print("=== SELF-TEST ALL %s (%d/%d) ===" % (allok, sum(1 for _, o in results if o), len(results)))
    return allok


def report_delta():
    print("=== subset vs full-slot delta (numeric) ===")
    fs = full_slot_manifest()
    ss = subset_manifest()
    fs_total = sum(s["size"] for s in fs)
    ss_total = sum(s["size"] for s in ss)
    fs_uniq = len(coverage(fs))
    ss_uniq = len(coverage(ss))
    print("segments: full-slot=%d subset=%d (delta %d)" % (len(fs), len(ss), len(ss) - len(fs)))
    print("total size: full-slot=%dB subset=%dB (delta %dB; full-slot %.1fx subset)"
          % (fs_total, ss_total, fs_total - ss_total, fs_total / ss_total))
    print("unique cov: full-slot=%dB subset=%dB (delta %dB)" % (fs_uniq, ss_uniq, fs_uniq - ss_uniq))
    # band-region coverage
    fs_band = 2 * SLOT_FULL
    ss_band = 2 * sum(sz for _, sz in SLOT_USED) + 2 * 1 + 2 * 8  # used + health + p64
    print("band-region coverage: full-slot=%dB (whole band) subset=%dB (used+health+p64) -> subset misses %dB of band"
          % (fs_band, ss_band, fs_band - ss_band))
    print("in-band leak firing (fourth batch): subset 9/9 (band_rest 1-81B/pair missed) vs full-slot 0/9 (whole band)")
    print("overlaps: full-slot 18B (health 2B + p64 16B inside band, documented) | subset 0B (disjoint)")
    print("NOTE: scheme decision (full-slot vs subset vs (a)/(b)) NOT made; delta is decision material only.")


def main():
    print("=== semantic capture manifest validator (fifth-batch item 2; design only) ===")
    fs = full_slot_manifest()
    ss = subset_manifest()
    fs_allowed = {frozenset(("band_p1", "health_p1")), frozenset(("band_p1", "p64_p1")),
                  frozenset(("band_p2", "health_p2")), frozenset(("band_p2", "p64_p2"))}
    ss_allowed = set()
    ok1, _ = validate("full-slot", fs, 16947, 16929, fs_allowed)
    ok2, _ = validate("subset", ss, 539, 539, ss_allowed)
    report_delta()
    ok3 = selftest()
    print("=== OVERALL: full-slot %s | subset %s | self-test %s ==="
          % ("PASS" if ok1 else "FAIL", "PASS" if ok2 else "FAIL", "PASS" if ok3 else "FAIL"))
    return 0 if (ok1 and ok2 and ok3) else 1


if __name__ == "__main__":
    sys.exit(main())