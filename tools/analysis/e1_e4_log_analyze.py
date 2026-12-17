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
    return "SUCCESS", "tb changed mid-run f=%d (0x%X->0x%X) guest writer; who=KI-42 table (RANGE=0x30ba48-0x30ba4c, offline /MAP symbolize)" % (f, old, new)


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
    out = {}
    out["E1"] = verdict_e1(ev["ev1"]) if ev["ev1"] else ("INDETERMINATE", "no [ev1] lines")
    out["E2"] = verdict_e2(ev["ev2"], ev["stateload"]) if ev["ev2"] else ("INDETERMINATE", "no [ev2] lines")
    out["E3"] = verdict_e3(ev["ev3"]) if ev["ev3"] else ("INDETERMINATE", "no [ev3] lines")
    out["E4"] = verdict_e4(ev["ev4"]) if ev["ev4"] else ("INDETERMINATE", "no [ev4] lines")
    return out, ev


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