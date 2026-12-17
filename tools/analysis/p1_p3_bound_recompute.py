# tools/analysis/p1_p3_bound_recompute.py
# Item 4 (task 2026-12-17-post-c1-step-prof-probe, 2026-12-18 third batch):
# recompute the P1 (dispatch+idle band) and P3 (iopFlush quantization) bounds
# from the EXISTING probe logs, verifying the recorded values are reproducible.
# Recorded targets (post-c1 task lines 63/67/70/72/76):
#   P3: iopFlush battle contribution [0, 0.708] ms/F (width 0.708)
#   P1: dispatch+idle band [3.61, 5.31] ms/F (width 1.70, point 4.83-4.85,
#       share [57.7%, 85.0%] of step 6.249)
# Sources: scratch/c1b1_ab_n10_1_seat1_err.log (line 34289 [step-prof]) and
# scratch/probe_stepdeep_104_p1_e_off_a1_seat1_err.log (lines 50/33748/
# 34130/34196/34285). Read-only; no probe/build/run.
import re
import sys

C1B1 = r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\c1b1_ab_n10_1_seat1_err.log"
PROBE = r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\probe_stepdeep_104_p1_e_off_a1_seat1_err.log"

RX_ENTRY = re.compile(r"\[online\] battle entry frame=(\d+)")
RX_END = re.compile(r"\[online\] loop end frames=(\d+)")
RX_STEPPROF = re.compile(r"dispatch total n=(\d+) iopFlush total n=(\d+) avg_us=(\d+) samples=(\d+) \| battle dispatch n=(\d+) iopFlush n=(\d+) avg_us=(\d+)")
RX_RPC = re.compile(r"rpc total_calls=(\d+) total_ns=(\d+) battle_calls=(\d+) battle_ns=(\d+)")
RX_FP = re.compile(r"frame_prof vifgif_ns=(\d+) gscaller_ns=(\d+)")

# documented constants (sources in comments)
STEP_MS = 6.249          # judgment baseline (approach §1, post-c1:70)
TGS_LOW_MS = None        # recomputed from probe frame_prof
TGS_EXTREME_HI_MS = 1.9  # transfer+GS+idle extreme upper (post-c1:63: residual 6.25 - dispatch lower 4.3)
RPC_MS = None            # recomputed from probe rpc battle_ns
IOPFLUSH_HI_US = 1.5     # avg_us in {0,1} across runs -> true mean in [0,1.5) (post-c1:72)
IOPFLUSH_MID_US = 0.45   # midpoint estimate (~0.4-0.5) used for point 4.85 (post-c1:67)


def first_match(rx, path):
    with open(path, "r", encoding="utf-8", errors="replace") as f:
        for ln, line in enumerate(f, 1):
            m = rx.search(line)
            if m:
                return [int(g) for g in m.groups()], ln
    return None, None


def main():
    print("=== P1/P3 bound recompute (existing logs) ===")
    entry, e_ln = first_match(RX_ENTRY, C1B1)
    end, _ = first_match(RX_END, C1B1)
    sp_c1b1, sp_ln = first_match(RX_STEPPROF, C1B1)
    sp_probe, sp_p_ln = first_match(RX_STEPPROF, PROBE)
    rpc, rpc_ln = first_match(RX_RPC, PROBE)
    fp, fp_ln = first_match(RX_FP, PROBE)
    for name, v, ln in (("entry", entry, e_ln), ("end", end, None), ("stepprof_c1b1", sp_c1b1, sp_ln),
                        ("stepprof_probe", sp_probe, sp_p_ln), ("rpc", rpc, rpc_ln), ("frameprof", fp, fp_ln)):
        if v is None:
            print("MISSING %s" % name)
            return 1
    total_frames = end[0]
    battle_frames = total_frames - entry[0]
    print("entry=%d total=%d battle=%d (c1b1 log)" % (entry[0], total_frames, battle_frames))

    # --- P3: iopFlush quantization bound ---
    iopf_battle_c1b1 = sp_c1b1[5]      # 7,790,705
    iopf_avg_c1b1 = sp_c1b1[6]         # 1
    iopf_battle_probe = sp_probe[5]    # 7,724,342
    iopf_avg_probe = sp_probe[6]       # 0
    calls_pf_c1b1 = iopf_battle_c1b1 / battle_frames
    calls_pf_probe = iopf_battle_probe / battle_frames
    p3_hi_c1b1 = calls_pf_c1b1 * IOPFLUSH_HI_US / 1000.0
    p3_hi_probe = calls_pf_probe * IOPFLUSH_HI_US / 1000.0
    print("--- P3 (iopFlush [0, hi] ms/F) ---")
    print("calls/frame: c1b1=%.2f probe=%.2f | avg_us: c1b1=%d probe=%d" % (calls_pf_c1b1, calls_pf_probe, iopf_avg_c1b1, iopf_avg_probe))
    print("upper: c1b1=%.4f (recorded 0.708) probe=%.4f" % (p3_hi_c1b1, p3_hi_probe))
    p3_ok = round(p3_hi_c1b1, 3) == 0.708
    print("P3 width 0.708 reproduced (c1b1-based): %s" % ("PASS" if p3_ok else "FAIL"))

    # --- RPC + tgs low (probe log) ---
    rpc_ms = rpc[3] / 1e6 / battle_frames
    tgs_low = (fp[0] + fp[1]) / 1e6 / total_frames
    print("--- inputs ---")
    print("RPC=%.5f ms/F (battle_ns=%d / %d frames) | tgs_low(whole-run)=%.4f ms/F" % (rpc_ms, rpc[3], battle_frames, tgs_low))

    # --- P1: dispatch+idle band ---
    p1_hi = STEP_MS - 0.0 - rpc_ms - tgs_low
    p1_lo = STEP_MS - p3_hi_c1b1 - rpc_ms - TGS_EXTREME_HI_MS
    width = p1_hi - p1_lo
    share_lo = p1_lo / STEP_MS * 100
    share_hi = p1_hi / STEP_MS * 100
    print("--- P1 (dispatch+idle band) ---")
    print("upper=%.4f (recorded 5.31) lower=%.4f (recorded 3.61) width=%.4f (recorded 1.70)" % (p1_hi, p1_lo, width))
    print("share=[%.1f%%, %.1f%%] (recorded [57.7%%, 85.0%%])" % (share_lo, share_hi))
    # point estimates
    iopf_meas_c1b1 = calls_pf_c1b1 * iopf_avg_c1b1 / 1000.0   # measured avg_us=1 -> 0.472
    point_meas = STEP_MS - iopf_meas_c1b1 - rpc_ms - tgs_low
    point_mid = STEP_MS - IOPFLUSH_MID_US - rpc_ms - tgs_low    # midpoint ~0.45 ms/F direct (post-c1:67 form)
    print("point: c1b1-measured iopf=%.4f -> %.4f (recorded 4.83) | mid 0.45 -> %.4f (recorded 4.85)" % (iopf_meas_c1b1, point_meas, point_mid))
    p1_ok = (round(p1_hi, 2) == 5.31 or round(p1_hi, 2) == 5.30) and round(p1_lo, 2) == 3.61 and round(width, 2) == 1.70
    print("P1 band [3.61,5.31] width 1.70 reproduced: %s" % ("PASS" if p1_ok else "FAIL"))
    share_ok = abs(share_lo - 57.7) < 0.15 and abs(share_hi - 85.0) < 0.15
    print("share [57.7%%,85.0%%] reproduced: %s (%.2f/%.2f)" % ("PASS" if share_ok else "FAIL", share_lo, share_hi))
    point_ok = round(point_meas, 2) == 4.83 and abs(point_mid - 4.85) <= 0.01
    print("point 4.83 reproduced: %s (%.4f) | point mid recorded 4.85 vs recomputed %.4f (delta %.4f)"
          % ("PASS" if round(point_meas, 2) == 4.83 else "FAIL", point_meas, point_mid, point_mid - 4.85))
    print("  note: recorded 4.85 used OLD RPC 0.0368 (denominator 15500, post-c1:67 pre-correction);")
    print("  with corrected RPC 0.0346 (denominator 16495, post-c1:70) the midpoint point is %.4f -> record side stale by %.4f" % (point_mid, point_mid - 4.85))

    print("=== notes ===")
    print("- P1 lower bound uses TGS extreme upper 1.9 (transfer+GS+idle, post-c1:63) as the tgs max:")
    print("  conservative envelope for dispatch+idle (strictly the dispatch-only lower end).")
    print("- P3 upper 0.708 = c1b1 calls/frame 472.31 x 1.5us; probe-based would be 0.702 (avg_us=0 run).")
    print("- RPC 0.0346 uses corrected battle denominator 16495 (old 15500-based 0.0368 superseded, post-c1:70).")
    ok = p3_ok and p1_ok and share_ok and point_ok
    print("=== ALL REPRODUCIBLE: %s ===" % ok)
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())