# p2_bound_recompute.py - Item 5: P2 point-snapshot analysis prep.
# Recomputes the transfer+GS bound [0.909, 1.212] ms/F (width 0.303) and the
# companion battle-window quantities from the EXISTING probe seat logs
# (scratch/probe_stepdeep_104_p1_e_off_a1_seat{1,2}_err.log), verifying that
# the recorded values are reproducible from raw log lines. Read-only; no
# probe/build/run. Documents what the P2 battle-entry snapshot would resolve.
import re
import sys

SEAT_LOGS = [
    r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\probe_stepdeep_104_p1_e_off_a1_seat1_err.log",
    r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\probe_stepdeep_104_p1_e_off_a1_seat2_err.log",
]

RE_RE = {
    "entry": re.compile(r"\[online\] battle entry frame=(\d+)"),
    "loopend": re.compile(r"\[online\] loop end frames=(\d+)"),
    "frameprof": re.compile(r"frame_prof vifgif_ns=(\d+) gscaller_ns=(\d+)"),
    "rpc": re.compile(r"rpc total_calls=(\d+) total_ns=(\d+) battle_calls=(\d+) battle_ns=(\d+)"),
    "stepprof": re.compile(
        r"dispatch total n=(\d+) iopFlush total n=(\d+) avg_us=(\d+) samples=(\d+) \| battle dispatch n=(\d+) iopFlush n=(\d+) avg_us=(\d+)"),
}

# recorded values to reproduce (post-c1 task lines 70/81, mapping 14y Task4)
RECORDED = {
    "whole_ms_per_f": 0.909,     # (vifgif+gscaller)/22000
    "upper_ms_per_f": 1.212,     # (vifgif+gscaller)/16495 (boot=0)
    "width": 0.303,              # upper - whole
    "rpc_ms_per_f": 0.0346,      # battle_ns/16495
    "dispatch_per_f": 11812,     # battle dispatch/16495 (~11.8K)
    "iopflush_per_f": 468,       # battle iopFlush/16495
}


def parse(path):
    vals = {}
    with open(path, "r", encoding="utf-8", errors="replace") as f:
        for line in f:
            for key, rx in RE_RE.items():
                if key not in vals:
                    m = rx.search(line)
                    if m:
                        vals[key] = [int(g) for g in m.groups()]
    return vals


def recompute(v):
    entry = v["entry"][0]
    total_frames = v["loopend"][0]
    battle_frames = total_frames - entry
    vifgif, gscaller = v["frameprof"]
    total_ns = vifgif + gscaller
    whole = total_ns / 1e6 / total_frames
    upper = total_ns / 1e6 / battle_frames
    width = upper - whole
    rpc_ms = v["rpc"][3] / 1e6 / battle_frames
    disp_pf = v["stepprof"][4] / battle_frames
    iopf_pf = v["stepprof"][5] / battle_frames
    return {
        "entry": entry, "total_frames": total_frames, "battle_frames": battle_frames,
        "vifgif_ns": vifgif, "gscaller_ns": gscaller, "total_ns": total_ns,
        "whole_ms_per_f": whole, "upper_ms_per_f": upper, "width": width,
        "rpc_ms_per_f": rpc_ms, "dispatch_per_f": disp_pf, "iopflush_per_f": iopf_pf,
    }


def close(a, b, tol):
    return abs(a - b) <= tol


def main():
    print("=== P2 bound recompute (from existing probe seat logs) ===")
    results = []
    parsed = []
    for p in SEAT_LOGS:
        v = parse(p)
        parsed.append(v)
        missing = [k for k in RE_RE if k not in v]
        if missing:
            print("MISSING in %s: %s" % (p, missing))
            return 1
        r = recompute(v)
        results.append(r)
        print("--- %s ---" % p.split("\\")[-1])
        print("entry=%d total_frames=%d battle_frames=%d" % (r["entry"], r["total_frames"], r["battle_frames"]))
        print("vifgif_ns=%d gscaller_ns=%d total_ns=%d" % (r["vifgif_ns"], r["gscaller_ns"], r["total_ns"]))
        print("whole=%.5f upper=%.5f width=%.5f rpc=%.5f disp/f=%.1f iopf/f=%.1f"
              % (r["whole_ms_per_f"], r["upper_ms_per_f"], r["width"], r["rpc_ms_per_f"],
                 r["dispatch_per_f"], r["iopflush_per_f"]))
    # seat1 vs seat2 identity on the derived quantities
    r1, r2 = results
    keys = ["entry", "total_frames", "battle_frames", "vifgif_ns", "gscaller_ns", "total_ns"]
    same = all(r1[k] == r2[k] for k in keys)
    print("seat1==seat2 on derived inputs: %s" % same)
    # reproducibility vs recorded values
    r = r1
    checks = [
        ("whole_ms_per_f 0.909", close(round(r["whole_ms_per_f"], 3), RECORDED["whole_ms_per_f"], 0.0005)),
        ("upper_ms_per_f 1.212", close(round(r["upper_ms_per_f"], 3), RECORDED["upper_ms_per_f"], 0.0005)),
        ("width 0.303", close(round(r["width"], 3), RECORDED["width"], 0.001)),
        ("rpc_ms_per_f 0.0346", close(round(r["rpc_ms_per_f"], 4), RECORDED["rpc_ms_per_f"], 0.00005)),
        ("dispatch_per_f ~11.8K", close(round(r["dispatch_per_f"]), RECORDED["dispatch_per_f"], 5)),
        ("iopflush_per_f 468", close(round(r["iopflush_per_f"]), RECORDED["iopflush_per_f"], 1)),
        ("battle_frames 16495", r["battle_frames"] == 16495),
        ("total_frames 22000", r["total_frames"] == 22000),
        ("entry 5505", r["entry"] == 5505),
    ]
    print("--- reproducibility vs recorded ---")
    all_ok = True
    for name, ok in checks:
        all_ok = all_ok and ok
        print("  %s: %s" % (name, "PASS" if ok else "FAIL"))
    print("=== ALL REPRODUCIBLE: %s ===" % all_ok)
    print()
    print("=== what P2 (battle-entry snapshot) resolves ===")
    print("current: single cumulative dump (boot+battle) -> point NOT resolvable; bound only.")
    print("P2: snapshot gVifGifNs/gGsCallerNs cumulative at battle entry -> battle delta =")
    print("    R_battle * battle_frames -> point ms/F = delta_ns/1e6/battle_frames.")
    print("bound recap: R_battle in [%.3f, %.3f] ms/F (lower=uniform avg, upper=boot contribution 0)."
          % (r["whole_ms_per_f"], r["upper_ms_per_f"]))
    print("assumption: R_battle >= R_boot (vifgif boot loading DMA -> upper may be overestimate).")
    return 0 if (all_ok and same) else 1


if __name__ == "__main__":
    sys.exit(main())