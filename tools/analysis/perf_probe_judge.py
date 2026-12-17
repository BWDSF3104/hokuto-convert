# tools/analysis/perf_probe_judge.py
# Fifth-batch item 4 (task 2026-12-17-semantic-state-extraction-probe, 2026-12-18):
# Parser/verdict PROTOTYPE for the expected P2->P1->P3 perf-probe log format, to
# confirm the runbook S2.5 pre-fixed criteria are MECHANICALLY judgeable (i.e. a
# parser can extract every required quantity and apply every threshold without
# human interpretation). Design/verification tool only: NO probe execution, NO
# build, NO default-on, NO runner change. The actual probes are not implemented
# yet, so the log format below is the PROSPECTIVE design (consistent with the
# existing `[step-prof]` convention, e.g. c1b1 line 34289 and the P2/P1/P3
# insertion points in runbook S2.1-S2.3); the prototype proves S2.5 is judgeable
# from a structured summary in that style.
#
# Expected log format (prospective design; one `[step-prof] probe_summary` line
# per group, key=value pairs):
#   [step-prof] probe_summary phase=P2 point=<ms>F width=<ms>F
#   [step-prof] probe_summary phase=P1 dispatch_point=<ms>F dispatch_width=<ms>F idle_point=<ms>F idle_width=<ms>F
#   [step-prof] probe_summary phase=P3 point=<ms>F width=<ms>F
#   [step-prof] probe_summary overhead_pct=<V> sampling=<ratio>
#   [step-prof] probe_summary normalization sum=<ms>F target=6.249 residual=<ms>F
#   [step-prof] probe_summary gate state_hash_match=<0|1> inBattle=<0|1> battle_frames=<N>
#
# S2.5 criteria judged (mechanical):
#   P2 residual width <= 0.05 ms/F (~84% shrink of 0.303)
#   P1 dispatch_width <= 0.10 AND idle_width <= 0.10 ms/F (~94% shrink of 1.70)
#   P3 residual width <= 0.02 ms/F (~97% shrink of 0.708)
#   sampling overhead <= 3% of step 6.249 (<=0.19 ms/F); target <= 1% (<=0.06)
#   normalization sum(phases)+idle == 6.249 (residual <= 0.05)
#   re-run conditions RC1..RC6 (state hash / overhead>3% / norm violation /
#     sample-insufficient width>threshold / battle window not reached / physical bound)
#   attribution: T(P2)+D+I(P1)+F(P3)+RPC(0.035)+other == 6.249
import re
import sys

STEP_TARGET = 6.249        # ms/F step budget (post-c1:84)
RPC_NS_MS = 0.035          # RPC component (ms/F), attribution constant
THRESH = {"P2": 0.05, "P1": 0.10, "P3": 0.02}   # residual width thresholds (ms/F)
OVERHEAD_MAX_PCT = 3.0     # re-run if > 3% of step
OVERHEAD_TARGET_PCT = 1.0
NORM_RESID_MAX = 0.05
BATTLE_FRAMES_MIN = 16495  # re-run condition 5 (battle window)

RX_SUM = re.compile(r"\[step-prof\] probe_summary (.*)$")
RX_KV = re.compile(r"(\w+)=(-?\d+(?:\.\d+)?)")


def parse(lines):
    """Parse `[step-prof] probe_summary key=value ...` lines into a values dict:
    {"P2": {...}, "P1": {...}, "P3": {...}, "overhead_pct": f, "norm_residual": f,
     "norm_sum": f, "state_hash_match": int, "inBattle": int, "battle_frames": int,
     "sampling": str}."""
    v = {}
    for ln in lines:
        m = RX_SUM.search(ln)
        if not m:
            continue
        rest = m.group(1)
        kvs = dict((k, float(val) if "." in val else int(val)) for k, val in RX_KV.findall(rest))
        pm = re.search(r"phase=(P[123])\b", rest)   # phase value is non-numeric (RX_KV skips it)
        phase = pm.group(1) if pm else None
        if phase in ("P2", "P1", "P3"):
            v[phase] = dict(kvs)
        else:
            # shared (overhead / normalization / gate)
            if "overhead_pct" in kvs:
                v["overhead_pct"] = float(kvs["overhead_pct"])
            if "residual" in kvs:
                v["norm_residual"] = float(kvs["residual"])
            if "sum" in kvs:
                v["norm_sum"] = float(kvs["sum"])
            if "state_hash_match" in kvs:
                v["state_hash_match"] = int(kvs["state_hash_match"])
            if "inBattle" in kvs:
                v["inBattle"] = int(kvs["inBattle"])
            if "battle_frames" in kvs:
                v["battle_frames"] = int(kvs["battle_frames"])
            sm = re.search(r"sampling=(\S+)", rest)
            if sm:
                v["sampling"] = sm.group(1)
    return v


def judge(v):
    """Apply S2.5 criteria mechanically. Returns (checks, rerun, attribution).
    checks: list of (name, passed, detail). rerun: list of triggered RC strings.
    attribution: dict or None."""
    checks = []
    rerun = []
    # --- per-probe residual width thresholds ---
    if "P2" in v:
        w = v["P2"].get("width")
        if w is None:
            checks.append(("P2_width<=0.05", False, "width missing"))
        else:
            checks.append(("P2_width<=0.05", w <= THRESH["P2"], "width=%.3f (thresh 0.05)" % w))
            if w > THRESH["P2"]:
                rerun.append("RC4 P2 sample-insufficient (width %.3f > 0.05)" % w)
    if "P1" in v:
        dw = v["P1"].get("dispatch_width")
        iw = v["P1"].get("idle_width")
        if dw is None or iw is None:
            checks.append(("P1_widths<=0.10", False, "dispatch/idle width missing"))
        else:
            checks.append(("P1_dispatch_width<=0.10", dw <= THRESH["P1"], "dispatch_width=%.3f (thresh 0.10)" % dw))
            checks.append(("P1_idle_width<=0.10", iw <= THRESH["P1"], "idle_width=%.3f (thresh 0.10)" % iw))
            if dw > THRESH["P1"] or iw > THRESH["P1"]:
                rerun.append("RC4 P1 sample-insufficient (dispatch %.3f / idle %.3f > 0.10)" % (dw, iw))
    if "P3" in v:
        w = v["P3"].get("width")
        if w is None:
            checks.append(("P3_width<=0.02", False, "width missing"))
        else:
            checks.append(("P3_width<=0.02", w <= THRESH["P3"], "width=%.3f (thresh 0.02)" % w))
            if w > THRESH["P3"]:
                rerun.append("RC4 P3 sample-insufficient (width %.3f > 0.02)" % w)
    # --- sampling overhead ---
    oh = v.get("overhead_pct")
    if oh is not None:
        checks.append(("overhead<=3%", oh <= OVERHEAD_MAX_PCT, "overhead=%.2f%% (max 3%%)" % oh))
        checks.append(("overhead<=1%%(target)", oh <= OVERHEAD_TARGET_PCT, "overhead=%.2f%% (target 1%%)" % oh))
        if oh > OVERHEAD_MAX_PCT:
            rerun.append("RC2 overhead>3%% (%.2f%%) -> lighter sampling" % oh)
    # --- normalization ---
    resid = v.get("norm_residual")
    if resid is not None:
        checks.append(("norm_resid<=0.05", abs(resid) <= NORM_RESID_MAX, "residual=%.3f (max 0.05)" % resid))
        if abs(resid) > NORM_RESID_MAX:
            rerun.append("RC3 normalization violation (residual %.3f > 0.05)" % resid)
    # --- gate / determinism / battle window ---
    if v.get("state_hash_match") == 0:
        rerun.append("RC1 state hash mismatch (determinism gate FAIL)")
        checks.append(("state_hash_match", False, "state_hash_match=0"))
    elif v.get("state_hash_match") == 1:
        checks.append(("state_hash_match", True, "state_hash_match=1"))
    bf = v.get("battle_frames", 0)
    inb = v.get("inBattle", 0)
    if inb == 0 or bf < BATTLE_FRAMES_MIN:
        rerun.append("RC5 battle window not reached (inBattle=%d battle_frames=%d < %d)" % (inb, bf, BATTLE_FRAMES_MIN))
        checks.append(("battle_window", False, "inBattle=%d battle_frames=%d" % (inb, bf)))
    elif bf >= BATTLE_FRAMES_MIN:
        checks.append(("battle_window", True, "inBattle=1 battle_frames=%d>=%d" % (bf, BATTLE_FRAMES_MIN)))
    # --- physical bound (RC6): point non-negative, attribution sum <= step ---
    points = {}
    for ph in ("P2", "P1", "P3"):
        if ph in v:
            for k, val in v[ph].items():
                if k.endswith("_point") or k == "point":
                    points[ph + ":" + k] = val
    neg = [k for k, val in points.items() if val < 0]
    if neg:
        rerun.append("RC6 physical bound violated (negative point: %s)" % ",".join(neg))
        checks.append(("physical_bound", False, "negative point: %s" % ",".join(neg)))
    else:
        checks.append(("physical_bound", True, "all points >= 0"))
    # --- attribution (T+D+I+F+RPC+other == step) ---
    attribution = None
    T = v.get("P2", {}).get("point")
    D = v.get("P1", {}).get("dispatch_point")
    I = v.get("P1", {}).get("idle_point")
    F = v.get("P3", {}).get("point")
    if T is not None and D is not None and I is not None and F is not None:
        s = T + D + I + F + RPC_NS_MS
        attribution = {"T": T, "D": D, "I": I, "F": F, "RPC": RPC_NS_MS,
                       "sum_with_rpc": s, "target": STEP_TARGET, "residual": s - STEP_TARGET}
        ok = abs(s - STEP_TARGET) <= NORM_RESID_MAX
        checks.append(("attribution_T+D+I+F+RPC==6.249", ok,
                       "T=%.3f D=%.3f I=%.3f F=%.3f RPC=%.3f sum=%.3f (target 6.249)" % (T, D, I, F, RPC_NS_MS, s)))
        if s > STEP_TARGET + NORM_RESID_MAX:
            rerun.append("RC6 attribution sum exceeds step (%.3f > 6.249)" % s)
    return checks, rerun, attribution


def _fmt_checks(checks):
    return "\n".join("  [%-32s] %s | %s" % (n, "PASS" if p else "FAIL", d) for n, p, d in checks)


def selftest():
    print("=== perf-probe judge prototype self-test (synthetic fixtures) ===")
    ok = True

    def check(name, cond):
        nonlocal ok
        ok = ok and cond
        print("  %s: %s" % (name, "PASS" if cond else "FAIL"))

    # PASS fixture: all criteria met (points sum to step 6.249 incl RPC 0.035)
    pass_log = [
        "[step-prof] probe_summary phase=P2 point=0.909 width=0.040",
        "[step-prof] probe_summary phase=P1 dispatch_point=3.700 dispatch_width=0.080 idle_point=1.155 idle_width=0.090",
        "[step-prof] probe_summary phase=P3 point=0.450 width=0.015",
        "[step-prof] probe_summary overhead_pct=0.80 sampling=1/61",
        "[step-prof] probe_summary normalization sum=6.249 target=6.249 residual=0.000",
        "[step-prof] probe_summary gate state_hash_match=1 inBattle=1 battle_frames=16495",
    ]
    v = parse(pass_log)
    checks, rerun, attr = judge(v)
    check("PASS fixture: no re-run", not rerun)
    check("PASS fixture: all hard checks pass", all(p for n, p, _ in checks if "target" not in n))
    check("PASS fixture: attribution present", attr is not None)

    # P2 width fail (RC4)
    v2 = parse(["[step-prof] probe_summary phase=P2 point=0.909 width=0.060"])
    c2, r2, _ = judge(v2)
    check("P2 width 0.060 -> FAIL + RC4", (not dict((n, p) for n, p, _ in c2)["P2_width<=0.05"]) and any("RC4" in x and "P2" in x for x in r2))

    # P1 dispatch width fail (RC4)
    v3 = parse(["[step-prof] probe_summary phase=P1 dispatch_point=4.100 dispatch_width=0.120 idle_point=1.200 idle_width=0.090"])
    c3, r3, _ = judge(v3)
    check("P1 dispatch_width 0.120 -> FAIL + RC4", (not dict((n, p) for n, p, _ in c3)["P1_dispatch_width<=0.10"]) and any("RC4" in x and "P1" in x for x in r3))

    # P3 width fail (RC4)
    v4 = parse(["[step-prof] probe_summary phase=P3 point=0.450 width=0.030"])
    c4, r4, _ = judge(v4)
    check("P3 width 0.030 -> FAIL + RC4", (not dict((n, p) for n, p, _ in c4)["P3_width<=0.02"]) and any("RC4" in x and "P3" in x for x in r4))

    # overhead fail (RC2)
    v5 = parse(["[step-prof] probe_summary overhead_pct=4.50 sampling=1/61"])
    c5, r5, _ = judge(v5)
    check("overhead 4.5% -> FAIL + RC2", (not dict((n, p) for n, p, _ in c5)["overhead<=3%"]) and any("RC2" in x for x in r5))

    # normalization fail (RC3)
    v6 = parse(["[step-prof] probe_summary normalization sum=6.320 target=6.249 residual=0.071"])
    c6, r6, _ = judge(v6)
    check("norm residual 0.071 -> FAIL + RC3", (not dict((n, p) for n, p, _ in c6)["norm_resid<=0.05"]) and any("RC3" in x for x in r6))

    # state hash mismatch (RC1)
    v7 = parse(["[step-prof] probe_summary gate state_hash_match=0 inBattle=1 battle_frames=16495"])
    c7, r7, _ = judge(v7)
    check("state_hash_match=0 -> RC1", any("RC1" in x for x in r7))

    # battle window not reached (RC5)
    v8 = parse(["[step-prof] probe_summary gate state_hash_match=1 inBattle=0 battle_frames=0"])
    c8, r8, _ = judge(v8)
    check("inBattle=0 -> RC5", any("RC5" in x for x in r8))
    v8b = parse(["[step-prof] probe_summary gate state_hash_match=1 inBattle=1 battle_frames=8000"])
    c8b, r8b, _ = judge(v8b)
    check("battle_frames 8000 < 16495 -> RC5", any("RC5" in x for x in r8b))

    # physical bound (RC6): negative point
    v9 = parse(["[step-prof] probe_summary phase=P3 point=-0.100 width=0.010"])
    c9, r9, _ = judge(v9)
    check("negative point -> RC6", any("RC6" in x for x in r9))

    # attribution sum exceeds step (RC6)
    v10 = parse([
        "[step-prof] probe_summary phase=P2 point=2.909 width=0.040",
        "[step-prof] probe_summary phase=P1 dispatch_point=4.100 dispatch_width=0.080 idle_point=1.200 idle_width=0.090",
        "[step-prof] probe_summary phase=P3 point=0.450 width=0.015",
    ])
    c10, r10, a10 = judge(v10)
    check("attribution sum>step -> RC6", any("RC6" in x for x in r10))

    # empty log -> no crash, attribution None (RC5 battle-window fires: no data, acceptable)
    v11 = parse([])
    c11, r11, a11 = judge(v11)
    check("empty log -> no crash, attribution None (RC5 battle-window acceptable: no data)",
          v11 == {} and a11 is None)

    # unparseable junk -> no crash
    v12 = parse(["garbage line", "[step-prof] probe_summary", "[step-prof] probe_summary phase=P2 width=NaN"])
    c12, r12, a12 = judge(v12)
    check("junk/NaN log -> no crash", True)

    print("=== SELF-TEST ALL PASS: %s ===" % ok)
    return 0 if ok else 1


def main_file(path):
    with open(path, "r", encoding="utf-8", errors="replace") as f:
        lines = f.readlines()
    v = parse(lines)
    print("=== perf-probe verdict: %s ===" % path)
    print("parsed phases: %s | overhead_pct=%s | norm_residual=%s | gate=%s"
          % (sorted(k for k in v if k in ("P2", "P1", "P3")), v.get("overhead_pct"),
             v.get("norm_residual"), {k: v.get(k) for k in ("state_hash_match", "inBattle", "battle_frames") if k in v}))
    checks, rerun, attr = judge(v)
    print(_fmt_checks(checks))
    if attr:
        print("  attribution: T=%.3f D=%.3f I=%.3f F=%.3f RPC=%.3f -> sum=%.3f (target 6.249, residual %.3f)"
              % (attr["T"], attr["D"], attr["I"], attr["F"], attr["RPC"], attr["sum_with_rpc"], attr["residual"]))
    print("  re-run conditions: %s" % (", ".join(rerun) if rerun else "none"))
    hard = [p for n, p, _ in checks if "target" not in n]
    print("=== VERDICT: %s (hard checks %d/%d pass) ===" % ("PASS" if (all(hard) and not rerun) else "FAIL/RE-RUN", sum(hard), len(hard)))
    return 0


if __name__ == "__main__":
    if len(sys.argv) >= 2 and sys.argv[1] == "--selftest":
        sys.exit(selftest())
    elif len(sys.argv) >= 2:
        sys.exit(main_file(sys.argv[1]))
    else:
        print("usage: perf_probe_judge.py <logfile> | --selftest")
        sys.exit(2)