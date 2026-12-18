# tools/analysis/perf_probe_summary_build.py
# Glue for the perf probe (runbook docs/ai/reference/semantic-evidence-probe-runbook.md
# section 2, task 2026-12-17-post-c1-step-prof-probe): parses the ON/OFF probe seat
# err logs, computes the P2/P1/P3 points + widths, sampling overhead, normalization
# and gate quantities, and emits the `[step-prof] probe_summary` lines that
# tools/analysis/perf_probe_judge.py consumes. Read-only w.r.t. the logs.
#
# Formulas (grounded in the instrumentation source, see runbook S2.1-S2.3 and the
# recompute prototypes p2_bound_recompute.py / p1_p3_bound_recompute.py):
#   P2 point  = frame_prof_battle total_ns / 1e6 / battle_frames   (battle-window,
#               battle-entry snapshot delta -> boot bias removed)
#   P1 point  = (phase_ns / phase_samples) * phase_call_idx / 1e6 / total_frames
#               (perf_phase counters are WHOLE-RUN cumulative, no battle reset ->
#               whole-run denominator; includes boot contribution, see caveats)
#   P3 point  = (battle iopFlush n / battle_frames) * battle avg_ns / 1e6
#   RPC       = battle_ns / 1e6 / battle_frames   (measured; judge uses 0.035 const)
#   step      = [ggpo:timing] step avg us / 1000   (battle-window guest-frame sim)
#   overhead  = (ON step avg - OFF step avg) / OFF step avg * 100
#   width     = seat-to-seat spread |seat1 - seat2| (only available uncertainty
#               proxy; conflates measurement noise with genuine seat-role differences)
#   norm      = sum(T+D+I+F+RPC_measured) - 6.249
#
# state_hash_match: emitted only when a state-hash evidence line exists in the ON
# logs ([entry-gate] / [ggpo:state-checksum] / [r011:state-hash]). The probe run
# wrapper does not set PS2X_ONLINE_CHARSELECT_SYNC / PS2X_ONLINE_OBS_CHECKSUM /
# PS2X_STATE_HASH, so the determinism gate is NOT covered by this run pair; the key
# is omitted and the judge skips RC1 (reported as a gap, not a pass).
import re
import sys

RX = {
    "entry": re.compile(r"\[online\] battle entry frame=(\d+)"),
    "loopend": re.compile(r"\[online\] loop end frames=(\d+) inBattle=(\d+)"),
    "fp_battle": re.compile(r"frame_prof_battle vifgif_ns=(\d+) gscaller_ns=(\d+) total_ns=(\d+)"),
    "perf_phase": re.compile(
        r"perf_phase dispatch_ns=(\d+) dispatch_samples=(\d+) dispatch_call_idx=(\d+) "
        r"idle_ns=(\d+) idle_samples=(\d+) idle_call_idx=(\d+)"),
    "stepprof": re.compile(
        r"dispatch total n=(\d+) iopFlush total n=(\d+) avg_us=(\d+) avg_ns=(\d+) samples=(\d+) "
        r"\| battle dispatch n=(\d+) iopFlush n=(\d+) avg_us=(\d+) avg_ns=(\d+)"),
    "rpc": re.compile(r"rpc total_calls=(\d+) total_ns=(\d+) battle_calls=(\d+) battle_ns=(\d+)"),
    "step": re.compile(r"\[ggpo:timing\] step n=(\d+) us min/avg/max=(\d+)/(\d+)/(\d+)"),
}
RX_HASH = re.compile(r"\[entry-gate\] checksum (MATCH|MISMATCH)|\[ggpo:state-checksum\]|\[r011:state-hash\]")

STEP_TARGET = 6.249
BATTLE_FRAMES_MIN = 16495


def parse_seat(path):
    v = {}
    hash_evidence = None
    with open(path, "r", encoding="utf-8", errors="replace") as f:
        for line in f:
            for key, rx in RX.items():
                if key not in v:
                    m = rx.search(line)
                    if m:
                        v[key] = [int(g) for g in m.groups()]
            if hash_evidence is None:
                m = RX_HASH.search(line)
                if m:
                    hash_evidence = line.strip()
    return v, hash_evidence


def seat_metrics(v):
    entry = v["entry"][0]
    total_frames = v["loopend"][0]
    in_battle = v["loopend"][1]
    battle_frames = total_frames - entry
    m = {
        "entry": entry,
        "total_frames": total_frames,
        "battle_frames": battle_frames,
        "in_battle": in_battle,
        "step": v["step"][2] / 1000.0,
        "step_min": v["step"][1] / 1000.0,
        "step_max": v["step"][3] / 1000.0,
    }
    # probe-instrumented fields (ON seats only; OFF baseline lacks them)
    if "fp_battle" in v:
        m["p2"] = v["fp_battle"][2] / 1e6 / battle_frames
    if "perf_phase" in v:
        pp = v["perf_phase"]
        m["dispatch"] = (pp[0] / pp[1]) * pp[2] / 1e6 / total_frames
        m["idle"] = (pp[3] / pp[4]) * pp[5] / 1e6 / total_frames
    if "stepprof" in v:
        sp = v["stepprof"]
        # sp[6]=battle iopFlush n, sp[8]=battle avg_ns (sp[7] is the us-truncated
        # avg_us which rounds to 0 for sub-microsecond samples)
        m["p3"] = (sp[6] / battle_frames) * (sp[8] / 1e6)
    if "rpc" in v:
        m["rpc"] = v["rpc"][3] / 1e6 / battle_frames
    return m


def avg2(a, b):
    return (a + b) / 2.0


def spread2(a, b):
    return abs(a - b)


def main(argv):
    scratch = r"S:\Documents\Kilo_Commons\HokutoConvert\scratch"
    on_paths = [scratch + r"\probe_on_seat1_err.log", scratch + r"\probe_on_seat2_err.log"]
    off_paths = [scratch + r"\probe_off_seat1_err.log", scratch + r"\probe_off_seat2_err.log"]
    out_path = argv[1] if len(argv) > 1 else scratch + r"\probe_summary.log"

    # ON seats carry the full probe instrumentation; OFF seats are the inert
    # baseline and only need entry/loopend/step (overhead reference).
    on_required = list(RX.keys())
    off_required = ["entry", "loopend", "step"]
    on_seats, off_seats = [], []
    hash_evidence = []
    for p in on_paths:
        v, h = parse_seat(p)
        missing = [k for k in on_required if k not in v]
        if missing:
            print("MISSING %s in %s" % (missing, p))
            return 1
        on_seats.append(seat_metrics(v))
        if h:
            hash_evidence.append((p, h))
    for p in off_paths:
        v, h = parse_seat(p)
        missing = [k for k in off_required if k not in v]
        if missing:
            print("MISSING %s in %s" % (missing, p))
            return 1
        off_seats.append(seat_metrics(v))
        if h:
            hash_evidence.append((p, h))

    s1, s2 = on_seats
    print("=== probe seat metrics (ON) ===")
    for i, m in enumerate(on_seats, 1):
        print("seat%d: entry=%d total=%d battle=%d inBattle=%d | P2=%.4f D=%.4f I=%.4f "
              "P3=%.4f RPC=%.4f | step avg=%.3f min=%.3f max=%.3f ms/F"
              % (i, m["entry"], m["total_frames"], m["battle_frames"], m["in_battle"],
                 m["p2"], m["dispatch"], m["idle"], m["p3"], m["rpc"],
                 m["step"], m["step_min"], m["step_max"]))
    print("=== probe seat metrics (OFF) ===")
    for i, m in enumerate(off_seats, 1):
        print("seat%d: entry=%d total=%d battle=%d inBattle=%d | step avg=%.3f min=%.3f max=%.3f ms/F"
              % (i, m["entry"], m["total_frames"], m["battle_frames"], m["in_battle"],
                 m["step"], m["step_min"], m["step_max"]))

    # averaged points and seat-spread widths
    P2 = avg2(s1["p2"], s2["p2"]); P2_w = spread2(s1["p2"], s2["p2"])
    D = avg2(s1["dispatch"], s2["dispatch"]); D_w = spread2(s1["dispatch"], s2["dispatch"])
    I = avg2(s1["idle"], s2["idle"]); I_w = spread2(s1["idle"], s2["idle"])
    P3 = avg2(s1["p3"], s2["p3"]); P3_w = spread2(s1["p3"], s2["p3"])
    RPC = avg2(s1["rpc"], s2["rpc"])
    entry = s1["entry"]; total_frames = s1["total_frames"]; battle_frames = s1["battle_frames"]
    in_battle = s1["in_battle"]

    # consistency checks across seats
    seat_consistent = (s1["entry"] == s2["entry"] and s1["total_frames"] == s2["total_frames"]
                       and s1["battle_frames"] == s2["battle_frames"] and s1["in_battle"] == s2["in_battle"])

    # overhead (ON vs OFF step avg, seat-averaged)
    on_step = avg2(s1["step"], s2["step"])
    off_step = avg2(off_seats[0]["step"], off_seats[1]["step"])
    overhead_pct = (on_step - off_step) / off_step * 100.0

    # normalization (measured RPC)
    norm_sum = P2 + D + I + P3 + RPC
    norm_resid = norm_sum - STEP_TARGET

    # emit probe_summary lines
    lines = []
    lines.append("[step-prof] probe_summary phase=P2 point=%.4f width=%.4f" % (P2, P2_w))
    lines.append("[step-prof] probe_summary phase=P1 dispatch_point=%.4f dispatch_width=%.4f "
                 "idle_point=%.4f idle_width=%.4f" % (D, D_w, I, I_w))
    lines.append("[step-prof] probe_summary phase=P3 point=%.4f width=%.4f" % (P3, P3_w))
    lines.append("[step-prof] probe_summary overhead_pct=%.2f sampling=1/61" % overhead_pct)
    lines.append("[step-prof] probe_summary normalization sum=%.4f target=%.3f residual=%.4f"
                 % (norm_sum, STEP_TARGET, norm_resid))
    gate_parts = ["inBattle=%d" % in_battle, "battle_frames=%d" % battle_frames]
    if hash_evidence:
        # MATCH -> 1, MISMATCH -> 0 (any state-checksum/r011 line present counts as evidence)
        mismatch = any("MISMATCH" in h for _, h in hash_evidence)
        gate_parts.insert(0, "state_hash_match=%d" % (0 if mismatch else 1))
    lines.append("[step-prof] probe_summary gate %s" % " ".join(gate_parts))

    with open(out_path, "w", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")

    print("=== probe_summary (written to %s) ===" % out_path)
    for ln in lines:
        print(ln)
    print("=== context ===")
    print("seat_consistent(entry/total/battle/inBattle)=%s" % seat_consistent)
    print("RPC measured=%.4f ms/F (judge attribution constant=0.035)" % RPC)
    print("measured ON step avg=%.3f ms/F vs fixed target %.3f" % (on_step, STEP_TARGET))
    print("phase sum vs MEASURED step: %.4f - %.3f = %+.4f" % (norm_sum, on_step, norm_sum - on_step))
    if hash_evidence:
        print("state-hash evidence: %s" % hash_evidence)
    else:
        print("state-hash evidence: NONE (probe wrapper sets no PS2X_ONLINE_CHARSELECT_SYNC / "
              "PS2X_ONLINE_OBS_CHECKSUM / PS2X_STATE_HASH -> determinism gate NOT covered; "
              "gate line omits state_hash_match, judge skips RC1)")
    print("battle window: inBattle=%d battle_frames=%d (min %d) -> %s"
          % (in_battle, battle_frames, BATTLE_FRAMES_MIN,
             "OK" if (in_battle == 1 and battle_frames >= BATTLE_FRAMES_MIN) else "SHORT"))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))