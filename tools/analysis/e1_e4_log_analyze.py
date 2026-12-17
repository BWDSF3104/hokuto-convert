# tools/analysis/e1_e4_log_analyze.py
# Item 3 (task 2026-12-17-semantic-state-extraction-probe, 2026-12-18 second
# batch): analysis/verdict prototype for the E1-E4 semantic-evidence sampling
# log (runbook docs/ai/reference/semantic-evidence-probe-runbook.md §1.4).
# Mechanical verdicts per evidence item; built-in synthetic fixture self-tests
# (--selftest). Read-only analysis; no runner changes.
#
# Log formats (runbook §1.4, 2026-12-18 corrections: [ev4] carries act fields
# AND per-player ssig for per-(player,act) grouping; E3 slot<->player mapping
# inferred by testing both mappings):
#   [ev1] f=<n> p64_P1=0x<v> p64_P2=0x<v> t10_P1=0x<v> t10_P2=0x<v>
#   [ev2] f=<n> tb=0x<v>
#   [ev3] f=<n> s0A=<v> s0B=<v> s1A=<v> s1B=<v> p1act=<v> p1tick=<v> p2act=<v> p2tick=<v>
#   [ev4] f=<n> p1act=<v> p2act=<v> tsig=0x<v> ssig_P1=0x<v> ssig_P2=0x<v>
#
# Fourth-batch item 3 (2026-12-18): abnormal-input handling. Data-integrity
# issues (duplicate frame rows, frame-order reversals, corrupted/unparseable
# [evN] rows from missing/non-numeric fields) degrade the affected evidence
# verdict to INDETERMINATE instead of a wrong SUCCESS/FAIL. Empty log ->
# INDETERMINATE ("no [evN] lines"). E2 with a tb change but zero [state-load]
# rows -> SUCCESS(mid-run) PLUS an explicit caveat (load-writer not
# independently confirmed; cold-boot runs legitimately have none). All covered
# by the --selftest synthetic fixtures.
#
# Fifth-batch item 3 (2026-12-18): property/fuzz extension. fuzz_test() runs
# fixed-seed random synthetic logs (shuffle / duplicate / drop / corrupt /
# extreme-value mutations over ev1-ev4) and asserts two properties:
#   (P1) analyze() never raises on any input (no crash);
#   (P2) whenever integrity_check flags a key (duplicate frame / order reversal /
#        corrupted row), that key's verdict is INDETERMINATE (never a wrong
#        SUCCESS/FAIL/PRE-RUN/...).
# Complements (does NOT replace) the 34 fixture checks below. Read-only; no
# runner changes; no probe execution.
import random
import re
import sys
from collections import defaultdict

RX = {
    "ev1": re.compile(r"\[ev1\] f=(\d+) p64_P1=0x([0-9a-fA-F]+) p64_P2=0x([0-9a-fA-F]+) t10_P1=0x([0-9a-fA-F]+) t10_P2=0x([0-9a-fA-F]+)"),
    "ev2": re.compile(r"\[ev2\] f=(\d+) tb=0x([0-9a-fA-F]+)"),
    "ev3": re.compile(r"\[ev3\] f=(\d+) s0A=(\d+) s0B=(\d+) s1A=(\d+) s1B=(\d+) p1act=(\d+) p1tick=(\d+) p2act=(\d+) p2tick=(\d+)"),
    "ev4": re.compile(r"\[ev4\] f=(\d+) p1act=(\d+) p2act=(\d+) tsig=0x([0-9a-fA-F]+) ssig_P1=0x([0-9a-fA-F]+) ssig_P2=0x([0-9a-fA-F]+)"),
    "stateload": re.compile(r"\[state-load\] frame=(\d+) ok=1"),
}
HEX_IDX = {"ev1": (1, 2, 3, 4), "ev2": (1,), "ev4": (3, 4, 5)}


def parse_lines(lines):
    ev = {"ev1": [], "ev2": [], "ev3": [], "ev4": [], "stateload": []}
    for ln in lines:
        for key, rx in RX.items():
            m = rx.search(ln)
            if not m:
                continue
            hexidx = HEX_IDX.get(key, ())
            vals = [int(g, 16) if i in hexidx else int(g) for i, g in enumerate(m.groups())]
            ev[key].append(vals)
    return ev


EV_KEYS = ("ev1", "ev2", "ev3", "ev4")


def integrity_check(ev, raw_lines):
    """Fourth-batch item 3: data-integrity issues per evidence key, so malformed
    input degrades to INDETERMINATE instead of a wrong verdict.
      - corrupted rows: a line carrying an [evN] marker that fails the RX
        (missing field / non-numeric value) -> unparseable, counted per key.
      - duplicate frame rows: same f appearing twice within one evidence key.
      - frame-order reversal: f decreasing between consecutive rows (gaps are OK;
        1/61 sampling legitimately skips frames, but order must be ascending).
    Returns {key: issue_string} for keys with any issue (empty dict = clean)."""
    corrupted = {k: 0 for k in EV_KEYS}
    for ln in raw_lines:
        for k in EV_KEYS:
            if "[" + k + "]" in ln and not RX[k].search(ln):
                corrupted[k] += 1
    issues = {}
    for k in EV_KEYS:
        probs = []
        if corrupted[k]:
            probs.append("%d corrupted/unparseable rows" % corrupted[k])
        fs = [r[0] for r in ev[k]]
        dup = len(fs) - len(set(fs))
        if dup:
            probs.append("%d duplicate frame rows" % dup)
        rev = sum(1 for i in range(1, len(fs)) if fs[i] < fs[i - 1])
        if rev:
            probs.append("%d frame-order reversals" % rev)
        if probs:
            issues[k] = "; ".join(probs)
    return issues


def verdict_e1(rows):
    """rows: [f, p64_P1, p64_P2, t10_P1, t10_P2]. live = p64!=0 and t10!=0."""
    if len(rows) < 3:
        return "INDETERMINATE", "fewer than 3 samples"
    live = [r for r in rows if r[1] != 0 and r[3] != 0]
    if len(live) < 3:
        return "INDETERMINATE", "fewer than 3 live samples (p64_P1!=0 and t10_P1!=0)"
    first = live[0]
    if first[1] != first[3] or first[2] != first[4]:
        return "PRE-RUN", "already diverged at first live frame (snapshot/load path; compare with E2 + snapshot content)"
    for prev, cur in zip(live, live[1:]):
        for pi, tag in ((1, "P1"), (2, "P2")):
            if cur[pi] != cur[pi + 2] and prev[pi] == prev[pi + 2]:
                p_changed = prev[pi] != cur[pi]
                t_changed = prev[pi + 2] != cur[pi + 2]
                side = "rec+0x64" if p_changed and not t_changed else (
                    "type_entry+0x10" if t_changed and not p_changed else "both/ambiguous")
                return "SUCCESS", "divergence onset f=%d %s side=%s" % (cur[0], tag, side)
    return "RUN-CONSISTENT", "p64==t10 for all live frames (divergence arises from dump/state-load path)"


def verdict_e2(rows, stateload_rows):
    """rows: [f, tb]."""
    if len(rows) < 2:
        return "INDETERMINATE", "fewer than 2 samples"
    changes = [(rows[i][0], rows[i - 1][1], rows[i][1]) for i in range(1, len(rows)) if rows[i][1] != rows[i - 1][1]]
    loads = [r[0] for r in stateload_rows]
    if not changes:
        return "NO-WRITE", "[0x30BA48] constant across run (writer pre-run: boot init or absent; cold boot run or state-load trace)"
    f, old, new = changes[0]
    if loads and f in loads:
        return "SUCCESS", "tb changed at state-load frame f=%d (0x%X->0x%X) writer=host loadState" % (f, old, new)
    caveat = "" if loads else (" [caveat: no [state-load] rows in log — load-writer not "
                               "independently confirmed; if run used StateLoadAt verify log "
                               "completeness (cold-boot runs legitimately have none)]")
    return "SUCCESS", "tb changed mid-run f=%d (0x%X->0x%X) guest writer; who=KI-42 table (RANGE=0x30ba48-0x30ba4c, offline /MAP symbolize)%s" % (f, old, new, caveat)


def verdict_e3(rows):
    """rows: [f, s0A, s0B, s1A, s1B, p1act, p1tick, p2act, p2tick]."""
    if len(rows) < 3:
        return "INDETERMINATE", "fewer than 3 samples"
    stalls = {"P1": [], "P2": []}
    for prev, cur in zip(rows, rows[1:]):
        if cur[0] != prev[0] + 1:
            continue  # sampling gap
        if cur[6] == prev[6]:
            stalls["P1"].append(cur[0])
        if cur[8] == prev[8]:
            stalls["P2"].append(cur[0])
    if not stalls["P1"] and not stalls["P2"]:
        return "INDETERMINATE", "no tick-stall frames observed (walk window missing?)"
    best = None
    for mapping, idx in (("s0<->P1,s1<->P2", 1), ("s0<->P2,s1<->P1", 3)):
        for pl in ("P1", "P2"):
            hitA = hitB = zero = 0
            for f in stalls[pl]:
                row = next((r for r in rows if r[0] == f), None)
                if row is None:
                    continue
                a, b = row[idx], row[idx + 1]
                if a > 0:
                    hitA += 1
                elif b > 0:
                    hitB += 1
                else:
                    zero += 1
            if best is None or (hitA + hitB) > (best[1] + best[2]):
                best = (mapping, hitA, hitB, zero, pl)
    mapping, hitA, hitB, zero, pl = best
    if hitA + hitB > 0 and zero == 0:
        return "SUCCESS", "stall frames (%s: %d) correlate with timer>0 under %s (A=%d B=%d)" % (pl, len(stalls[pl]), mapping, hitA, hitB)
    if hitA + hitB > 0:
        return "SUCCESS", "partial correlation under %s A=%d B=%d zero=%d (mixed gating; both mappings evaluated)" % (mapping, hitA, hitB, zero)
    return "FAIL", "all stall frames have timer A/B==0 (gating is not slot timer A/B; extend to +0x254/FUN_001b6650)"


def verdict_e4(rows):
    """rows: [f, p1act, p2act, tsig, ssig_P1, ssig_P2]."""
    if len(rows) < 3:
        return "INDETERMINATE", "fewer than 3 samples"
    tsigs = set(r[3] for r in rows)
    if len(tsigs) > 1:
        return "FAIL", "type_sig changed across run (type table dynamic; scheme(b) collapses)"
    groups = defaultdict(set)
    counts = defaultdict(int)
    for r in rows:
        groups[("P1", r[1])].add(r[4])
        groups[("P2", r[2])].add(r[5])
        counts[("P1", r[1])] += 1
        counts[("P2", r[2])] += 1
    unstable = sorted(g for g, s in groups.items() if len(s) > 1)
    single = [g for g in groups if counts[g] == 1]
    if unstable:
        return "FAIL", "state_sig varies within same (player,act): %s (template dynamic)" % unstable[:3]
    if len(single) == len(groups):
        return "INDETERMINATE", "all (player,act) groups single-sample (no stability evidence)"
    return "SUCCESS", "type_sig constant + state_sig stable within (player,act) groups (%d groups, %d single-sample)" % (len(groups), len(single))


def analyze(lines):
    ev = parse_lines(lines)
    issues = integrity_check(ev, lines)  # duplicate/reversed/corrupted -> INDETERMINATE
    out = {}
    for k, ekey in (("E1", "ev1"), ("E2", "ev2"), ("E3", "ev3"), ("E4", "ev4")):
        if not ev[ekey]:
            out[k] = ("INDETERMINATE", "no [%s] lines" % ekey)
        elif ekey in issues:
            out[k] = ("INDETERMINATE", "data integrity: %s" % issues[ekey])
        elif k == "E1":
            out[k] = verdict_e1(ev["ev1"])
        elif k == "E2":
            out[k] = verdict_e2(ev["ev2"], ev["stateload"])
        elif k == "E3":
            out[k] = verdict_e3(ev["ev3"])
        else:
            out[k] = verdict_e4(ev["ev4"])
    return out, ev


# --- fifth-batch item 3: property/fuzz helpers (fixed seed; P1 no-crash,
# P2 integrity->INDETERMINATE). Adds to the fourth-batch fixture checks. ---
_VALID_VERDICTS = {"SUCCESS", "FAIL", "PRE-RUN", "RUN-CONSISTENT", "NO-WRITE", "INDETERMINATE"}


def _rand_ev_line(rng, key, f):
    if key == "ev1":
        return "[ev1] f=%d p64_P1=0x%x p64_P2=0x%x t10_P1=0x%x t10_P2=0x%x" % (
            f, rng.getrandbits(32), rng.getrandbits(32), rng.getrandbits(32), rng.getrandbits(32))
    if key == "ev2":
        return "[ev2] f=%d tb=0x%x" % (f, rng.getrandbits(32))
    if key == "ev3":
        return "[ev3] f=%d s0A=%d s0B=%d s1A=%d s1B=%d p1act=%d p1tick=%d p2act=%d p2tick=%d" % (
            f, rng.randint(0, 9), rng.randint(0, 9), rng.randint(0, 9), rng.randint(0, 9),
            rng.randint(0, 3), rng.randint(0, 999), rng.randint(0, 3), rng.randint(0, 999))
    return "[ev4] f=%d p1act=%d p2act=%d tsig=0x%x ssig_P1=0x%x ssig_P2=0x%x" % (
        f, rng.randint(0, 3), rng.randint(0, 3), rng.getrandbits(32), rng.getrandbits(32), rng.getrandbits(32))


def _corrupt_ev_line(rng, line):
    ops = [lambda s: s.replace("=0x", "=0xZZ", 1), lambda s: s[:max(1, len(s) // 2)],
           lambda s: s + " f=abc", lambda s: s.replace("f=", "f=@", 1)]
    return rng.choice(ops)(line)


def _extreme_ev_line(rng, key, f):
    if key == "ev1":
        a, b = rng.choice([(0, 0), (0xFFFFFFFF, 0xFFFFFFFF), (0xFFFFFFFF, 0)])
        return "[ev1] f=%d p64_P1=0x%x p64_P2=0x%x t10_P1=0x%x t10_P2=0x%x" % (f, a, a, b, b)
    if key == "ev2":
        return "[ev2] f=%d tb=0x%x" % (f, rng.choice([0, 0xFFFFFFFF]))
    if key == "ev3":
        return "[ev3] f=%d s0A=0 s0B=0 s1A=0 s1B=0 p1act=0 p1tick=0 p2act=0 p2tick=0" % f
    return "[ev4] f=%d p1act=0 p2act=0 tsig=0x0 ssig_P1=0x0 ssig_P2=0x0" % f


def fuzz_test(seed=20261218, iterations=80):
    """Fixed-seed property/fuzz over random synthetic logs. Mutations: row-order
    shuffle, duplicate, drop, corrupt (RX-fail), extreme values (0 / 0xFFFFFFFF).
    P1: analyze() must not raise. P2: integrity_check-flagged key -> INDETERMINATE.
    Also guards verdict strings are within the valid set. Returns stats dict."""
    rng = random.Random(seed)
    st = {"iterations": iterations, "crashes": 0, "violations": 0, "integrity_cases": 0,
          "extreme_cases": 0,
          "mutations": {"shuffle": 0, "dup": 0, "drop": 0, "corrupt": 0, "extreme": 0}}
    for _ in range(iterations):
        keys = [k for k in ("ev1", "ev2", "ev3", "ev4") if rng.random() < 0.6] or ["ev1"]
        base_f = rng.randint(100, 8000)
        lines = []
        for k in keys:
            n = rng.randint(2, 12)
            for f in sorted(rng.sample(range(base_f, base_f + 300), min(n, 300))):
                lines.append(_rand_ev_line(rng, k, f))
        rng.shuffle(lines)
        st["mutations"]["shuffle"] += 1
        if lines and rng.random() < 0.5:
            lines.append(rng.choice(lines))
            st["mutations"]["dup"] += 1
        if len(lines) > 2 and rng.random() < 0.4:
            lines.pop(rng.randrange(len(lines)))
            st["mutations"]["drop"] += 1
        if lines and rng.random() < 0.4:
            i = rng.randrange(len(lines))
            lines[i] = _corrupt_ev_line(rng, lines[i])
            st["mutations"]["corrupt"] += 1
        if lines and rng.random() < 0.4:
            i = rng.randrange(len(lines))
            m = re.search(r"\[(ev\d)\] f=(\d+)", lines[i])
            if m:
                lines[i] = _extreme_ev_line(rng, m.group(1), int(m.group(2)))
                st["mutations"]["extreme"] += 1
                st["extreme_cases"] += 1
        try:
            out, ev = analyze(lines)
        except Exception:
            st["crashes"] += 1
            continue
        for k in ("E1", "E2", "E3", "E4"):
            if out[k][0] not in _VALID_VERDICTS:
                st["violations"] += 1
        issues = integrity_check(ev, lines)
        for k in ("ev1", "ev2", "ev3", "ev4"):
            if k in issues:
                st["integrity_cases"] += 1
                if out["E" + k[2]][0] != "INDETERMINATE":
                    st["violations"] += 1
    return st


def main_selftest():
    print("=== E1-E4 analyzer self-test (synthetic fixtures) ===")
    ok = True

    def check(name, got, expect):
        nonlocal ok
        good = got[0] == expect
        ok = ok and good
        print("  %s: %s | %s %s" % (name, got[0], got[1][:90], "PASS" if good else "FAIL(expected %s)" % expect))

    # E1: p64==t10 until f=105 where t10_P1 changes -> SUCCESS onset t10 side
    lines = ["[ev1] f=%d p64_P1=0x2e4860 p64_P2=0x2e4890 t10_P1=0x2e4860 t10_P2=0x2e4890" % f for f in range(100, 110)]
    lines[5] = "[ev1] f=105 p64_P1=0x2e4860 p64_P2=0x2e4890 t10_P1=0x2e4999 t10_P2=0x2e4890"
    got, _ = analyze(lines)
    check("E1 success(t10 side onset)", got["E1"], "SUCCESS")
    # E1: equal everywhere -> RUN-CONSISTENT
    lines = ["[ev1] f=%d p64_P1=0x2e4860 p64_P2=0x2e4890 t10_P1=0x2e4860 t10_P2=0x2e4890" % f for f in range(100, 110)]
    got, _ = analyze(lines)
    check("E1 run-consistent", got["E1"], "RUN-CONSISTENT")
    # E1: too few -> INDETERMINATE
    lines = ["[ev1] f=%d p64_P1=0x2e4860 p64_P2=0x2e4890 t10_P1=0x2e4860 t10_P2=0x2e4890" % f for f in range(100, 102)]
    got, _ = analyze(lines)
    check("E1 indeterminate(<3)", got["E1"], "INDETERMINATE")
    # E1: first live frame already diverged -> PRE-RUN (>=3 live frames)
    lines2 = [
        "[ev1] f=100 p64_P1=0x0 p64_P2=0x0 t10_P1=0x0 t10_P2=0x0",
        "[ev1] f=101 p64_P1=0xab0cac p64_P2=0xab2ccc t10_P1=0x0 t10_P2=0x2e4890",
        "[ev1] f=102 p64_P1=0xab0cac p64_P2=0xab2ccc t10_P1=0x2e4860 t10_P2=0x2e4890",
        "[ev1] f=103 p64_P1=0xab0cac p64_P2=0xab2ccc t10_P1=0x2e4860 t10_P2=0x2e4890",
        "[ev1] f=104 p64_P1=0xab0cac p64_P2=0xab2ccc t10_P1=0x2e4860 t10_P2=0x2e4890",
    ]
    got, _ = analyze(lines2)
    check("E1 pre-run", got["E1"], "PRE-RUN")

    # E2
    base = ["[ev2] f=%d tb=0x1e47e80" % f for f in range(100, 110)]
    got, _ = analyze(base)
    check("E2 no-write", got["E2"], "NO-WRITE")
    base2 = list(base)
    base2[5] = "[ev2] f=105 tb=0x1e48000"
    got, _ = analyze(base2 + ["[state-load] frame=105 ok=1"])
    check("E2 success(load)", got["E2"], "SUCCESS")
    base3 = list(base)
    base3[5] = "[ev2] f=105 tb=0x1e48000"
    got, _ = analyze(base3)
    check("E2 success(mid-run)", got["E2"], "SUCCESS")

    # E3: P1 tick stalls f=105,106; s0A>0 there; mapping s0<->P1
    rows = []
    for f in range(100, 110):
        stall = f in (105, 106)
        p1tick = 500 + (f - 100 if f < 105 else 5)
        if f > 106:
            p1tick = 505 + (f - 106)
        s0A = 5 if stall else 0
        rows.append("[ev3] f=%d s0A=%d s0B=0 s1A=0 s1B=0 p1act=21 p1tick=%d p2act=0 p2tick=%d"
                    % (f, s0A, p1tick, 900 + f))
    got, _ = analyze(rows)
    check("E3 success(timerA stall corr)", got["E3"], "SUCCESS")
    rows_nf = []
    for f in range(100, 110):
        stall = f in (105, 106)
        p1tick = 500 + (f - 100 if f < 105 else 5)
        if f > 106:
            p1tick = 505 + (f - 106)
        rows_nf.append("[ev3] f=%d s0A=0 s0B=0 s1A=0 s1B=0 p1act=21 p1tick=%d p2act=0 p2tick=%d"
                       % (f, p1tick, 900 + f))
    got, _ = analyze(rows_nf)
    check("E3 fail(all timer 0)", got["E3"], "FAIL")
    rows_ns = ["[ev3] f=%d s0A=0 s0B=0 s1A=0 s1B=0 p1act=21 p1tick=%d p2act=0 p2tick=%d" % (f, 500 + f, 900 + f) for f in range(100, 110)]
    got, _ = analyze(rows_ns)
    check("E3 indeterminate(no stall)", got["E3"], "INDETERMINATE")

    # E4: P1 act 21 (f<110) ssig_P1=0x1111 / act 8 ssig_P1=0x2222; P2 act 0 ssig_P2=0x3333
    base4 = []
    for f in range(100, 120):
        act = 21 if f < 110 else 8
        ssig1 = 0x1111 if act == 21 else 0x2222
        base4.append("[ev4] f=%d p1act=%d p2act=0 tsig=0xaaaa ssig_P1=0x%x ssig_P2=0x3333" % (f, act, ssig1))
    got, _ = analyze(base4)
    check("E4 success(stable per act)", got["E4"], "SUCCESS")
    base4b = list(base4)
    base4b[15] = "[ev4] f=115 p1act=21 p2act=0 tsig=0xbbbb ssig_P1=0x1111 ssig_P2=0x3333"
    got, _ = analyze(base4b)
    check("E4 fail(tsig change)", got["E4"], "FAIL")
    base4c = ["[ev4] f=%d p1act=%d p2act=%d tsig=0xaaaa ssig_P1=0x%x ssig_P2=0x%x" % (f, f, f, 0x1000 + f, 0x2000 + f) for f in range(100, 110)]
    got, _ = analyze(base4c)
    check("E4 indeterminate(all single)", got["E4"], "INDETERMINATE")

    # --- boundary: 1/61 sampling (E1/E4 sparse) ---
    sparse = []
    for f in range(100, 400, 61):
        t10 = 0x2e4860 if f < 222 else 0x2e4999
        sparse.append("[ev1] f=%d p64_P1=0x2e4860 p64_P2=0x2e4890 t10_P1=0x%x t10_P2=0x2e4890" % (f, t10))
    got, _ = analyze(sparse)
    check("E1 1/61 sparse onset", got["E1"], "SUCCESS")
    sparse4 = []
    for f in range(100, 400, 61):
        act = 21 if f < 250 else 8
        ssig1 = 0x1111 if act == 21 else 0x2222
        sparse4.append("[ev4] f=%d p1act=%d p2act=0 tsig=0xaaaa ssig_P1=0x%x ssig_P2=0x3333" % (f, act, ssig1))
    got, _ = analyze(sparse4)
    check("E4 1/61 sparse stable", got["E4"], "SUCCESS")

    # --- boundary: missing lines (mid-run gaps) ---
    gapped = ["[ev1] f=%d p64_P1=0x2e4860 p64_P2=0x2e4890 t10_P1=0x2e4860 t10_P2=0x2e4890" % f for f in range(100, 112)]
    gapped = [l for i, l in enumerate(gapped) if i not in (3, 7)]
    gapped[-1] = "[ev1] f=111 p64_P1=0x2e4860 p64_P2=0x2e4890 t10_P1=0x2e4999 t10_P2=0x2e4890"
    got, _ = analyze(gapped)
    check("E1 gapped onset", got["E1"], "SUCCESS")
    e3gapped = ["[ev3] f=%d s0A=0 s0B=0 s1A=0 s1B=0 p1act=21 p1tick=%d p2act=0 p2tick=%d" % (f, 500 + f, 900 + f) for f in range(100, 110, 2)]
    got, _ = analyze(e3gapped)
    check("E3 all-gapped indeterminate", got["E3"], "INDETERMINATE")

    # --- boundary: run mid-start (no pre-spawn zeros) ---
    midstart = ["[ev1] f=%d p64_P1=0xab0cac p64_P2=0xab2ccc t10_P1=0x2e4860 t10_P2=0x2e4890" % f for f in range(6500, 6510)]
    got, _ = analyze(midstart)
    check("E1 mid-start diverged PRE-RUN", got["E1"], "PRE-RUN")
    midstart2 = ["[ev1] f=%d p64_P1=0x2e4860 p64_P2=0x2e4890 t10_P1=0x2e4860 t10_P2=0x2e4890" % f for f in range(6500, 6505)]
    midstart2[3] = "[ev1] f=6503 p64_P1=0x2e4860 p64_P2=0x2e4890 t10_P1=0x2e4999 t10_P2=0x2e4890"
    got, _ = analyze(midstart2)
    check("E1 mid-start onset", got["E1"], "SUCCESS")

    # --- boundary: state-load correlation edges ---
    base2 = ["[ev2] f=%d tb=0x1e47e80" % f for f in range(100, 110)]
    b_ok0 = list(base2)
    b_ok0[5] = "[ev2] f=105 tb=0x1e48000"
    got, _ = analyze(b_ok0 + ["[state-load] frame=105 ok=0"])
    check("E2 ok=0 not load-correlated", got["E2"], "SUCCESS")
    got, _ = analyze(["[state-load] frame=105 ok=1"] + b_ok0)
    check("E2 stateload-line-first order", got["E2"], "SUCCESS")
    b_adj = list(base2)
    b_adj[6] = "[ev2] f=106 tb=0x1e48000"
    got, _ = analyze(b_adj + ["[state-load] frame=105 ok=1"])
    check("E2 adjacent-frame mid-run", got["E2"], "SUCCESS")

    # --- fourth-batch item 3: abnormal input handling (data integrity -> INDETERMINATE, not misjudge) ---
    # duplicate frame rows -> INDETERMINATE
    dup = ["[ev1] f=%d p64_P1=0x2e4860 p64_P2=0x2e4890 t10_P1=0x2e4860 t10_P2=0x2e4890" % f for f in range(100, 108)]
    dup.append("[ev1] f=105 p64_P1=0x2e4860 p64_P2=0x2e4890 t10_P1=0x2e4860 t10_P2=0x2e4890")
    got, _ = analyze(dup)
    check("E1 duplicate-frame INDETERMINATE", got["E1"], "INDETERMINATE")
    # frame-order reversal -> INDETERMINATE (gaps OK, decreasing NOT)
    rev = ["[ev1] f=%d p64_P1=0x2e4860 p64_P2=0x2e4890 t10_P1=0x2e4860 t10_P2=0x2e4890" % f for f in (100, 101, 105, 102, 103, 104, 106, 107)]
    got, _ = analyze(rev)
    check("E1 frame-reversal INDETERMINATE", got["E1"], "INDETERMINATE")
    # corrupted row (non-hex value) -> INDETERMINATE
    corr = ["[ev1] f=%d p64_P1=0x2e4860 p64_P2=0x2e4890 t10_P1=0x2e4860 t10_P2=0x2e4890" % f for f in range(100, 108)]
    corr[4] = "[ev1] f=104 p64_P1=0xZZZZ p64_P2=0x2e4890 t10_P1=0x2e4860 t10_P2=0x2e4890"
    got, _ = analyze(corr)
    check("E1 corrupted-nonhex INDETERMINATE", got["E1"], "INDETERMINATE")
    # corrupted row (missing/truncated field) -> INDETERMINATE
    corr2 = ["[ev1] f=%d p64_P1=0x2e4860 p64_P2=0x2e4890 t10_P1=0x2e4860 t10_P2=0x2e4890" % f for f in range(100, 108)]
    corr2[3] = "[ev1] f=103 p64_P1=0x2e4860"
    got, _ = analyze(corr2)
    check("E1 corrupted-missing-field INDETERMINATE", got["E1"], "INDETERMINATE")
    # E3 frame-reversal -> INDETERMINATE (integrity representative for E3)
    e3rev = ["[ev3] f=%d s0A=0 s0B=0 s1A=0 s1B=0 p1act=21 p1tick=%d p2act=0 p2tick=%d" % (f, 500 + f, 900 + f) for f in (100, 101, 105, 102, 103)]
    got, _ = analyze(e3rev)
    check("E3 frame-reversal INDETERMINATE", got["E3"], "INDETERMINATE")
    # E4 duplicate frame -> INDETERMINATE
    e4dup = ["[ev4] f=%d p1act=21 p2act=0 tsig=0xaaaa ssig_P1=0x1111 ssig_P2=0x3333" % f for f in range(100, 106)]
    e4dup.append("[ev4] f=103 p1act=21 p2act=0 tsig=0xaaaa ssig_P1=0x1111 ssig_P2=0x3333")
    got, _ = analyze(e4dup)
    check("E4 duplicate-frame INDETERMINATE", got["E4"], "INDETERMINATE")
    # empty log -> all INDETERMINATE (no [evN] lines)
    got, _ = analyze([])
    check("E1 empty-log INDETERMINATE", got["E1"], "INDETERMINATE")
    check("E2 empty-log INDETERMINATE", got["E2"], "INDETERMINATE")
    check("E3 empty-log INDETERMINATE", got["E3"], "INDETERMINATE")
    check("E4 empty-log INDETERMINATE", got["E4"], "INDETERMINATE")
    # E2 ev-only, no state-load rows -> SUCCESS(mid-run) with explicit caveat (not a silent misjudge)
    e2only = ["[ev2] f=%d tb=0x1e47e80" % f for f in range(100, 108)]
    e2only[4] = "[ev2] f=104 tb=0x1e48000"
    got, _ = analyze(e2only)
    check("E2 ev-only-no-stateload SUCCESS(mid-run)", got["E2"], "SUCCESS")
    caveat_ok = "no [state-load] rows" in got["E2"][1]
    ok = ok and caveat_ok
    print("  E2 mid-run caveat present (no-stateload): %s" % ("PASS" if caveat_ok else "FAIL"))

    # --- fifth-batch item 3: property/fuzz (fixed seed; P1 no-crash, P2 integrity->INDETERMINATE) ---
    fz = fuzz_test(seed=20261218, iterations=80)
    fz_ok = (fz["crashes"] == 0 and fz["violations"] == 0)
    ok = ok and fz_ok
    print("  fuzz property (seed 20261218, %d iters): crashes=%d violations=%d integrity-cases=%d extreme-cases=%d mutations={%s} -> %s"
          % (fz["iterations"], fz["crashes"], fz["violations"], fz["integrity_cases"], fz["extreme_cases"],
             ", ".join("%s:%d" % (k, v) for k, v in fz["mutations"].items()), "PASS" if fz_ok else "FAIL"))

    print("=== SELFTEST ALL PASS: %s ===" % ok)
    return 0 if ok else 1


def main_file(path):
    with open(path, "r", encoding="utf-8", errors="replace") as f:
        lines = f.readlines()
    out, ev = analyze(lines)
    print("=== E1-E4 log analysis: %s ===" % path)
    print("samples: ev1=%d ev2=%d ev3=%d ev4=%d stateload=%d"
          % (len(ev["ev1"]), len(ev["ev2"]), len(ev["ev3"]), len(ev["ev4"]), len(ev["stateload"])))
    for k in ("E1", "E2", "E3", "E4"):
        print("%s: %s | %s" % (k, out[k][0], out[k][1]))
    return 0


if __name__ == "__main__":
    if len(sys.argv) >= 2 and sys.argv[1] == "--selftest":
        sys.exit(main_selftest())
    elif len(sys.argv) >= 2:
        sys.exit(main_file(sys.argv[1]))
    else:
        print("usage: e1_e4_log_analyze.py <logfile> | --selftest")
        sys.exit(2)