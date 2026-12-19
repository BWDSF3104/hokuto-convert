# tools/analysis/candb_arm_metrics_summary.py
# Reference-only metric aggregation for candb-style A/B arm logs
# (task 2026-12-18-dispatch-optimization-investigation, candidate B A/B
# campaign; judge-exec probe runs with probe-env=ON).
#
# What this script does:
#   - Parses the shutdown summary lines that the probe runs DO emit:
#     [ggpo:timing] (min/avg/max aggregates), [save-prof] saveFull/saveDelta,
#     [step-prof] dispatch totals, [step-deep] pc_time / perf_phase /
#     frame_prof_battle / rpc, [ggpo:event] code=1005 timesync, [online]
#     window lines, [ggpo:state-checksum] line counts.
#   - Converts to ms/frame with the FIXED unit convention of the task file
#     (2026-12-19 unit cleanup):
#       ms/frame = (avg x n / W) / 1000        for per-save/per-sample us
#       ms/frame = (avg_ns x n / W) / 1e6      for per-branch ns
#     where W = expect-frames (default 16496, the fixed battle window
#     0..W-1 shared with state_checksum_compare.py). save/frame is NOT 1:
#     saveDelta n/W ~ 0.90 and saveFull n/W ~ 0.10, so the blended
#     save cost is (full_n*full_avg + delta_n*delta_avg) / W / 1000.
#   - Reports budget position against 16667 us/frame (60 fps nominal) using
#     the aggregates only: avg-vs-budget headroom, and the bounded statement
#     "max > budget => exceed rate >= 1/n". The exact exceed RATE is not
#     computable from min/avg/max aggregates (see UNAVAILABLE section).
#   - If a future run enables PS2X_GGPO_PHASE_TIMING=1 (per-frame
#     [ggpo:phase:adv] lines; gate already present in the binary,
#     ggpo_session.cpp advanceFrame path) or PS2X_ONLINE_INPUT_LOG=1 (per-
#     rollback [ggpo:rollback] depth lines; gate already present), this
#     script automatically aggregates them: p50/p95/p99/max, budget exceed
#     rate, and rollback depth histogram with estimated ms.
#   - Gate-impact verification inputs (user directive 2026-12-19): per-seat
#     log volume (err log bytes; phase:adv / rollback / peer-stats line counts)
#     is reported next to the step ms/frame aggregates, so the per-frame
#     logging effect on the measurement itself can be checked run over run.
#
# What this script does NOT do:
#   - It does NOT judge arms. All numbers are REFERENCE ONLY; the A/B verdict
#     comes from the new-exe interleaved campaign + determinism gate
#     (state_checksum_compare.py), never from this summary.
#   - It does not modify runner/vendor sources; parsing only.
#
# Usage:
#   python tools/analysis/candb_arm_metrics_summary.py --logs ARM=PATH [ARM=PATH ...]
#       [--expect-frames 16496] [--budget-us 16667] [--json OUT.json]
# Example:
#   python tools/analysis/candb_arm_metrics_summary.py ^
#     --logs ON1=scratch/candb_candb_on1_seat1_err.log ON1=scratch/candb_candb_on1_seat2_err.log ^
#            OFF1=scratch/candb_candb_off1_seat1_err.log OFF1=scratch/candb_candb_off1_seat2_err.log ^
#            ON2=scratch/candb_candb_on2_seat1_err.log ON2=scratch/candb_candb_on2_seat2_err.log
#
# Exit 0 = parsed at least one log; 1 = no logs parsed / bad arguments.
import argparse
import json
import os
import re
import sys

K_DEFAULT_EXPECT_FRAMES = 16496   # fixed battle window (task-file convention)
K_DEFAULT_BUDGET_US = 16667       # 60 fps nominal frame wall budget (us)

RX_SEAT = re.compile(r"\[online\] local-input=\S+ seat=(\d+)")
RX_LOOPSTART = re.compile(r"\[online\] loop start target_frames=(\d+) frame_delay=(\d+) seat=(\d+)")
RX_BATTLE = re.compile(r"\[online\] battle entry frame=(\d+) session established")
RX_CAUGHTUP = re.compile(r"\[online\] peer caught up at frame (\d+)")
RX_LOOPEND = re.compile(r"\[online\] loop end frames=(\d+) inBattle=(\d+)")
RX_STATELOAD = re.compile(r"\[state-load\] frame=(\d+) ok=(\d+) read_ms=(\d+) load_ms=(\d+)")
RX_TIMING = re.compile(r"\[ggpo:timing\] (\w+) n=(\d+) us min/avg/max=(\d+)/(\d+)/(\d+)")
RX_SAVEPROF = re.compile(
    r"\[save-prof\] saveFull n=(\d+) avg_us=(\d+) \| saveDelta n=(\d+) avg_us=(\d+) "
    r"dirty_avg_us=(\d+) remainder_avg_us=(\d+) dirtyPages_avg=(\d+) dirtyPages_max=(\d+)")
RX_STEPPROF = re.compile(
    r"\[step-prof\] dispatch total n=(\d+) iopFlush total n=(\d+) avg_us=(\d+) avg_ns=(\d+) "
    r"samples=(\d+) \| battle dispatch n=(\d+) iopFlush n=(\d+) avg_us=(\d+) avg_ns=(\d+)")
RX_DEEPDISPATCH = re.compile(
    r"\[step-deep\] dispatch total=(\d+) battle=(\d+) oor_total=(\d+) oor_battle=(\d+) window=(\w+)")
RX_PCTIME = re.compile(
    r"\[step-deep\] pc_time total_ns=(\d+) battle_ns=(\d+) window=(\w+) samples_total=(\d+) "
    r"samples_battle=(\d+) branch_pre_ns=(\d+) branch_pre_samples=(\d+) "
    r"branch_fn_ns=(\d+) branch_fn_samples=(\d+)")
RX_PHASE = re.compile(
    r"\[step-deep\] perf_phase dispatch_ns=(\d+) dispatch_samples=(\d+) dispatch_call_idx=(\d+) "
    r"idle_ns=(\d+) idle_samples=(\d+) idle_call_idx=(\d+)")
RX_FRAMEPROF = re.compile(
    r"\[step-deep\] frame_prof_battle vifgif_ns=(\d+) gscaller_ns=(\d+) total_ns=(\d+)")
RX_RPC = re.compile(r"\[step-deep\] rpc total_calls=(\d+) total_ns=(\d+) battle_calls=(\d+) battle_ns=(\d+)")
RX_TIMESYNC = re.compile(r"\[ggpo:event\] code=1005 frames_ahead=(\d+)")
RX_ROLLBACK = re.compile(r"\[ggpo:rollback\] seat=(\d+) loaded=(\d+) lastSaved=(\d+) depth=(-?\d+)")
RX_CHECKSUM = re.compile(r"\[ggpo:state-checksum\] frame=(\d+)")
RX_PHASEADV = re.compile(
    r"\[ggpo:phase:adv\] frame=(\d+) addInput=(\d+) syncInput=(\d+) seatLog=(\d+) "
    r"step=(\d+) advFrame=(\d+)")
RX_PEERSTATS = re.compile(r"\[ggpo:peer-stats\] frame=(\d+)")


def parse_log(path):
    m = {
        "path": path,
        "seat": None,
        "target_frames": None,
        "frame_delay": None,
        "battle_entry": None,
        "loop_end": None,
        "in_battle": None,
        "caught_up": [],
        "state_load": None,
        "timing": {},          # cat -> (n, min, avg, max) us
        "saveprof": None,
        "stepprof": None,
        "deep_dispatch": None,
        "pctime": None,
        "perf_phase": None,
        "frameprof_battle": None,
        "rpc": None,
        "timesync_ahead": [],
        "rollback": [],        # list of (loaded, lastSaved, depth)
        "checksum_frames": [],
        "phase_adv": [],       # list of (frame, addInput, syncInput, seatLog, step, advFrame) us
        "peer_stats": 0,       # [ggpo:peer-stats] line count (log-volume impact check)
    }
    with open(path, "r", encoding="utf-8", errors="replace") as f:
        for line in f:
            if "[online]" in line:
                mm = RX_SEAT.search(line)
                if mm and m["seat"] is None:
                    m["seat"] = int(mm.group(1))
                mm = RX_LOOPSTART.search(line)
                if mm:
                    m["target_frames"] = int(mm.group(1))
                    m["frame_delay"] = int(mm.group(2))
                mm = RX_BATTLE.search(line)
                if mm:
                    m["battle_entry"] = int(mm.group(1))
                mm = RX_CAUGHTUP.search(line)
                if mm:
                    m["caught_up"].append(int(mm.group(1)))
                mm = RX_LOOPEND.search(line)
                if mm:
                    m["loop_end"] = int(mm.group(1))
                    m["in_battle"] = int(mm.group(2))
            elif "[state-load]" in line:
                mm = RX_STATELOAD.search(line)
                if mm:
                    m["state_load"] = {"frame": int(mm.group(1)), "ok": int(mm.group(2)),
                                       "read_ms": int(mm.group(3)), "load_ms": int(mm.group(4))}
            elif "[ggpo:timing]" in line:
                mm = RX_TIMING.search(line)
                if mm:
                    m["timing"][mm.group(1)] = (int(mm.group(2)), int(mm.group(3)),
                                                int(mm.group(4)), int(mm.group(5)))
            elif "[save-prof] saveFull" in line:
                mm = RX_SAVEPROF.search(line)
                if mm:
                    m["saveprof"] = {"full_n": int(mm.group(1)), "full_avg": int(mm.group(2)),
                                     "delta_n": int(mm.group(3)), "delta_avg": int(mm.group(4)),
                                     "dirty_avg": int(mm.group(5)), "remainder_avg": int(mm.group(6)),
                                     "pages_avg": int(mm.group(7)), "pages_max": int(mm.group(8))}
            elif "[step-prof]" in line:
                mm = RX_STEPPROF.search(line)
                if mm:
                    m["stepprof"] = {"disp_total_n": int(mm.group(1)),
                                     "iopflush_total_n": int(mm.group(2)),
                                     "disp_total_avg_us": int(mm.group(3)),
                                     "disp_total_avg_ns": int(mm.group(4)),
                                     "disp_total_samples": int(mm.group(5)),
                                     "battle_n": int(mm.group(6)),
                                     "battle_iopflush_n": int(mm.group(7)),
                                     "battle_avg_us": int(mm.group(8)),
                                     "battle_avg_ns": int(mm.group(9))}
            elif "[step-deep] dispatch total=" in line:
                mm = RX_DEEPDISPATCH.search(line)
                if mm:
                    m["deep_dispatch"] = {"total": int(mm.group(1)), "battle": int(mm.group(2)),
                                          "oor_total": int(mm.group(3)), "oor_battle": int(mm.group(4)),
                                          "window": mm.group(5)}
            elif "[step-deep] pc_time " in line:
                mm = RX_PCTIME.search(line)
                if mm:
                    m["pctime"] = {"total_ns": int(mm.group(1)), "battle_ns": int(mm.group(2)),
                                   "window": mm.group(3), "samples_total": int(mm.group(4)),
                                   "samples_battle": int(mm.group(5)),
                                   "pre_ns": int(mm.group(6)), "pre_samples": int(mm.group(7)),
                                   "fn_ns": int(mm.group(8)), "fn_samples": int(mm.group(9))}
            elif "[step-deep] perf_phase " in line:
                mm = RX_PHASE.search(line)
                if mm:
                    m["perf_phase"] = {"dispatch_ns": int(mm.group(1)), "dispatch_samples": int(mm.group(2)),
                                       "dispatch_call_idx": int(mm.group(3)), "idle_ns": int(mm.group(4)),
                                       "idle_samples": int(mm.group(5)), "idle_call_idx": int(mm.group(6))}
            elif "[step-deep] frame_prof_battle " in line:
                mm = RX_FRAMEPROF.search(line)
                if mm:
                    m["frameprof_battle"] = {"vifgif_ns": int(mm.group(1)), "gscaller_ns": int(mm.group(2)),
                                             "total_ns": int(mm.group(3))}
            elif "[step-deep] rpc total_calls=" in line:
                mm = RX_RPC.search(line)
                if mm:
                    m["rpc"] = {"total_calls": int(mm.group(1)), "total_ns": int(mm.group(2)),
                                "battle_calls": int(mm.group(3)), "battle_ns": int(mm.group(4))}
            elif "[ggpo:event] code=1005" in line:
                mm = RX_TIMESYNC.search(line)
                if mm:
                    m["timesync_ahead"].append(int(mm.group(1)))
            elif "[ggpo:rollback]" in line:
                mm = RX_ROLLBACK.search(line)
                if mm:
                    m["rollback"].append((int(mm.group(2)), int(mm.group(3)), int(mm.group(4))))
            elif "[ggpo:peer-stats]" in line:
                if RX_PEERSTATS.search(line):
                    m["peer_stats"] += 1
            elif "[ggpo:state-checksum]" in line:
                mm = RX_CHECKSUM.search(line)
                if mm:
                    m["checksum_frames"].append(int(mm.group(1)))
            elif "[ggpo:phase:adv]" in line:
                mm = RX_PHASEADV.search(line)
                if mm:
                    m["phase_adv"].append((int(mm.group(1)), int(mm.group(2)), int(mm.group(3)),
                                           int(mm.group(4)), int(mm.group(5)), int(mm.group(6))))
    return m


def percentile(sorted_vals, p):
    """Nearest-rank percentile (p in [0,100]); sorted_vals non-empty."""
    if not sorted_vals:
        return None
    k = max(0, min(len(sorted_vals) - 1, int(round(p / 100.0 * (len(sorted_vals) - 1)))))
    return sorted_vals[k]


def fmt(v, nd=3):
    return "n/a" if v is None else f"{v:.{nd}f}"


def summarize_seat(m, W, budget_us):
    """Compute reference conversions for one seat log. Returns dict of results."""
    r = {"path": m["path"], "seat": m["seat"]}
    conv = {}

    # Window info
    r["target_frames"] = m["target_frames"]
    r["frame_delay"] = m["frame_delay"]
    r["battle_entry"] = m["battle_entry"]
    r["loop_end"] = m["loop_end"]
    if m["battle_entry"] is not None and m["loop_end"] is not None:
        r["session_span_frames"] = m["loop_end"] - m["battle_entry"]
    r["W"] = W
    r["budget_us"] = budget_us

    # ggpo:timing categories -> us aggregates + ms/frame conversion
    timing = {}
    for cat, (n, mn, avg, mx) in m["timing"].items():
        msf = (avg * n / W / 1000.0) if n else None
        timing[cat] = {"n": n, "min_us": mn, "avg_us": avg, "max_us": mx,
                       "ms_per_frame": msf,
                       "avg_vs_budget_us": (budget_us - avg) if avg else None,
                       "max_exceeds_budget": (mx > budget_us) if n else None}
    r["timing"] = timing

    # save-prof blend (delta-save gate ON): total save us per frame
    if m["saveprof"]:
        sp = m["saveprof"]
        tot_n = sp["full_n"] + sp["delta_n"]
        tot_us = sp["full_n"] * sp["full_avg"] + sp["delta_n"] * sp["delta_avg"]
        conv["save_blend_ms_per_frame"] = tot_us / W / 1000.0
        conv["saveDelta_only_ms_per_frame"] = sp["delta_avg"] * sp["delta_n"] / W / 1000.0
        conv["saveFull_only_ms_per_frame"] = sp["full_avg"] * sp["full_n"] / W / 1000.0
        conv["save_per_frame_ratio"] = tot_n / W
        conv["delta_ratio"] = sp["delta_n"] / tot_n if tot_n else None
        r["saveprof"] = sp
        r["save_conv"] = conv
    else:
        r["saveprof"] = None
        r["save_conv"] = None

    # step-prof + pc_time: dispatch ns/branch, branches/frame, mech (branch_pre) ms/frame
    if m["stepprof"]:
        spf = m["stepprof"]
        branches_per_frame = spf["battle_n"] / W
        conv["battle_dispatch_ns_per_branch"] = spf["battle_avg_ns"]
        conv["branches_per_frame"] = branches_per_frame
        conv["battle_dispatch_ms_per_frame"] = spf["battle_avg_ns"] * spf["battle_n"] / W / 1e6
        r["stepprof"] = spf
    if m["pctime"]:
        pc = m["pctime"]
        if pc["pre_samples"]:
            pre_ns_per_branch = pc["pre_ns"] / pc["pre_samples"]
            conv["mech_pre_ns_per_branch"] = pre_ns_per_branch
            if conv.get("branches_per_frame") is not None:
                # mech ms/frame = (pre_ns/pre_samples) x (battle branches/frame) / 1e6
                # (task-file unit convention; sampling factor K = battle_n/pre_samples
                #  cancels: pre_ns x K / W == (pre_ns/pre_samples) x (battle_n/W))
                conv["mech_pre_ms_per_frame"] = pre_ns_per_branch * conv["branches_per_frame"] / 1e6
            conv["pctime_battle_ns_per_frame_raw"] = pc["battle_ns"] / W / 1e6
        r["pctime"] = pc
    r["conv"] = conv

    # frame_prof_battle (vifgif+gscaller, battle-delta) -> ms/frame
    if m["frameprof_battle"]:
        r["frameprof_battle_ms_per_frame"] = m["frameprof_battle"]["total_ns"] / W / 1e6
    else:
        r["frameprof_battle_ms_per_frame"] = None

    # rpc battle raw sampled sum -> ms/frame (sampling semantics unconfirmed)
    if m["rpc"]:
        r["rpc_battle_ms_per_frame_raw"] = m["rpc"]["battle_ns"] / W / 1e6
    else:
        r["rpc_battle_ms_per_frame_raw"] = None

    # timesync proxy events
    r["timesync_events"] = len(m["timesync_ahead"])
    r["timesync_frames_ahead"] = m["timesync_ahead"]
    r["peer_caught_up"] = len(m["caught_up"])

    # checksum line census (window integrity / boot duplicates)
    cf = m["checksum_frames"]
    uniq = len(set(cf))
    r["checksum_lines"] = len(cf)
    r["checksum_unique_frames"] = uniq
    r["checksum_duplicate_lines"] = len(cf) - uniq
    r["checksum_window_ok"] = (uniq == W and (not cf or (min(cf) == 0 and max(cf) == W - 1)))

    # rollback depth data (present only with PS2X_ONLINE_INPUT_LOG=1)
    r["rollback_count"] = len(m["rollback"])
    if m["rollback"]:
        depths = [d for (_, _, d) in m["rollback"]]
        hist = {}
        for d in depths:
            hist[d] = hist.get(d, 0) + 1
        r["rollback_depth_hist"] = dict(sorted(hist.items()))
        r["rollback_total_resim_frames"] = sum(d for d in depths if d > 0)
        # estimated ms via load+step avg proxy (load timing n is small; proxy caveat)
        load_avg = m["timing"].get("load", (0, 0, 0, 0))[2]
        step_avg = m["timing"].get("step", (0, 0, 0, 0))[2]
        r["rollback_est_ms"] = r["rollback_total_resim_frames"] * (load_avg + step_avg) / 1000.0

    # per-frame phase samples (present only with PS2X_GGPO_PHASE_TIMING=1, AGG off)
    if m["phase_adv"]:
        tot = sorted(a + b + c + d + e for (_, a, b, c, d, e) in m["phase_adv"])
        stp = sorted(e for (_, _, _, _, e, _) in m["phase_adv"])
        n = len(tot)
        r["phase_adv_n"] = n
        r["phase_adv_total_p50"] = percentile(tot, 50)
        r["phase_adv_total_p95"] = percentile(tot, 95)
        r["phase_adv_total_p99"] = percentile(tot, 99)
        r["phase_adv_total_max"] = tot[-1]
        r["phase_adv_step_p50"] = percentile(stp, 50)
        r["phase_adv_step_p95"] = percentile(stp, 95)
        r["phase_adv_step_p99"] = percentile(stp, 99)
        r["phase_adv_step_max"] = stp[-1]
        r["phase_adv_budget_exceed_rate"] = sum(1 for t in tot if t > budget_us) / n
        r["phase_adv_step_exceed_rate"] = sum(1 for s in stp if s > budget_us) / n
    else:
        r["phase_adv_n"] = 0

    # log-volume impact inputs (gate effect check: volume vs step ms/frame)
    r["peer_stats"] = m["peer_stats"]
    try:
        r["err_log_bytes"] = os.path.getsize(m["path"])
    except OSError:
        r["err_log_bytes"] = None

    return r


def print_seat(r):
    seat = r["seat"] if r["seat"] is not None else "?"
    print(f"--- seat {seat}  ({r['path']}) ---")
    print(f"window: battle_entry={r['battle_entry']} loop_end={r['loop_end']} "
          f"target={r['target_frames']} frame_delay={r['frame_delay']} "
          f"session_span={r.get('session_span_frames')} W={r['W']} budget={r['budget_us']}us")
    sl = r.get("state_load")
    if sl:
        print(f"state-load: frame={sl['frame']} ok={sl['ok']} read_ms={sl['read_ms']} load_ms={sl['load_ms']}")
    print("ggpo:timing (us; ms/frame = avg x n / W / 1000):")
    for cat in ("step", "save", "saveState", "checksum", "load"):
        t = r["timing"].get(cat)
        if t is None:
            continue
        exc = ""
        if t["max_exceeds_budget"]:
            exc = f" [max {t['max_us']}us > budget => exceed rate >= 1/{t['n']}]"
        print(f"  {cat:10s} n={t['n']:6d} min/avg/max={t['min_us']}/{t['avg_us']}/{t['max_us']} "
              f"ms/frame={fmt(t['ms_per_frame'])} avg_vs_budget={fmt(t['avg_vs_budget_us'], 1)}us{exc}")
    if r["saveprof"]:
        sp = r["saveprof"]
        cv = r["save_conv"]
        print(f"save-prof: saveFull n={sp['full_n']} avg={sp['full_avg']}us | saveDelta n={sp['delta_n']} "
              f"avg={sp['delta_avg']}us dirty={sp['dirty_avg']}us remainder={sp['remainder_avg']}us "
              f"pages avg/max={sp['pages_avg']}/{sp['pages_max']}")
        print(f"  save blend = {fmt(cv['save_blend_ms_per_frame'])} ms/frame "
              f"(= (full_n*full_avg + delta_n*delta_avg)/W/1000; save/frame={fmt(cv['save_per_frame_ratio'], 4)}, "
              f"delta ratio={fmt(cv['delta_ratio'], 4)})")
        print(f"  saveDelta only = {fmt(cv['saveDelta_only_ms_per_frame'])} ms/frame | "
              f"saveFull only = {fmt(cv['saveFull_only_ms_per_frame'])} ms/frame")
    if r.get("stepprof"):
        spf = r["stepprof"]
        cv = r["conv"]
        print(f"step-prof: battle dispatch n={spf['battle_n']} avg_ns={spf['battle_avg_ns']} "
              f"(dispatch total n={spf['disp_total_n']} avg_ns={spf['disp_total_avg_ns']})")
        print(f"  branches/frame = {fmt(cv.get('branches_per_frame'), 1)} | "
              f"battle dispatch = {fmt(cv.get('battle_dispatch_ms_per_frame'))} ms/frame "
              f"(= avg_ns x n / W / 1e6; inclusive, NOT the mech component)")
    if r.get("pctime"):
        cv = r["conv"]
        pc = r["pctime"]
        print(f"pc_time: pre_ns/pre_samples = {fmt(cv.get('mech_pre_ns_per_branch'), 2)} ns/branch | "
              f"MECH (branch_pre) = {fmt(cv.get('mech_pre_ms_per_frame'))} ms/frame "
              f"(= ns/branch x branches/frame / 1e6)")
        print(f"  pc_time battle_ns/W = {fmt(cv.get('pctime_battle_ns_per_frame_raw'))} ms/frame "
              f"(fn inclusive, sampled-window raw; sampling semantics unconfirmed - do not use for verdicts)")
    if r.get("frameprof_battle_ms_per_frame") is not None:
        print(f"frame_prof_battle (vifgif+gscaller) = {fmt(r['frameprof_battle_ms_per_frame'])} ms/frame "
              f"(= total_ns/W/1e6)")
    if r.get("rpc_battle_ms_per_frame_raw") is not None:
        print(f"rpc battle raw = {fmt(r['rpc_battle_ms_per_frame_raw'])} ms/frame "
              f"(= battle_ns/W/1e6; sampled sum, semantics unconfirmed)")
    print(f"timesync (code=1005) events={r['timesync_events']} frames_ahead={r['timesync_frames_ahead']} "
          f"| peer caught up={r['peer_caught_up']}")
    print(f"checksum lines={r['checksum_lines']} unique={r['checksum_unique_frames']} "
          f"dups={r['checksum_duplicate_lines']} window_ok={r['checksum_window_ok']} "
          f"(dups are boot-phase artifact, not battle rollbacks)")
    if r["rollback_count"]:
        print(f"rollback events={r['rollback_count']} depth_hist={r['rollback_depth_hist']} "
              f"total_resim={r['rollback_total_resim_frames']} est_ms(proxy load+step avg)="
              f"{fmt(r['rollback_est_ms'], 1)}")
    else:
        print("rollback events=0  [ggpo:rollback] lines absent (PS2X_ONLINE_INPUT_LOG not set in this run)")
    if r.get("phase_adv_n"):
        print(f"phase:adv frames={r['phase_adv_n']} total p50/p95/p99/max="
              f"{r['phase_adv_total_p50']}/{r['phase_adv_total_p95']}/{r['phase_adv_total_p99']}/{r['phase_adv_total_max']}us"
              f" step p50/p95/p99/max={r['phase_adv_step_p50']}/{r['phase_adv_step_p95']}/"
              f"{r['phase_adv_step_p99']}/{r['phase_adv_step_max']}us")
        print(f"  budget exceed rate: total={fmt(r['phase_adv_budget_exceed_rate'] * 100, 2)}% "
              f"step={fmt(r['phase_adv_step_exceed_rate'] * 100, 2)}%")
    else:
        print("phase:adv frames=0  [ggpo:phase:adv] lines absent (PS2X_GGPO_PHASE_TIMING not set in this run)")
    print(f"log volume: err_log={r.get('err_log_bytes')} B phase_adv_lines={r.get('phase_adv_n', 0)} "
          f"rollback_lines={r['rollback_count']} peer_stats_lines={r.get('peer_stats', 0)} "
          f"(gate impact check inputs: volume vs step ms/frame)")


def print_unavailable():
    print()
    print("=== UNAVAILABLE from current arm logs (reason + required instrumentation) ===")
    print("[1] p50/p95/p99 for step/save/saveState/checksum/dispatch:")
    print("    reason: current logs keep only min/avg/max shutdown aggregates ([ggpo:timing],")
    print("    [save-prof], [step-prof]); no per-sample or per-frame rows are emitted, so no")
    print("    distribution can be reconstructed post-hoc.")
    print("    instrumentation (no code change needed; gates already exist in the binary):")
    print("    PS2X_GGPO_PHASE_TIMING=1 with PS2X_PHASE_TIMING_AGG_MS unset/0 emits per-frame")
    print("    [ggpo:phase:adv] frame=.. addInput=.. syncInput=.. seatLog=.. step=.. advFrame=..")
    print("    (us). This script aggregates percentiles + budget exceed rate from those lines")
    print("    automatically when present. Caveat: phase:adv covers the GGPO session path phases;")
    print("    FULL loop-wall per-frame timing (incl. render/GS outside the session callback) is")
    print("    not covered - that would need a runner-loop wall timestamp line (code change;")
    print("    design only, not implemented).")
    print("[2] Budget exceed rate (exact) vs 16667us/frame:")
    print("    reason: same as [1] - exceed rate is a fraction of per-frame samples over budget;")
    print("    min/avg/max cannot yield it. Only bounded statements are available from current")
    print("    logs: avg-vs-budget headroom, and max>budget => exceed rate >= 1/n.")
    print("    instrumentation: same as [1] (per-frame samples).")
    print("[3] Rollback burst stats (re-simulated frames per depth, estimated ms):")
    print("    reason: [ggpo:rollback] seat=.. loaded=.. lastSaved=.. depth=.. lines are gated")
    print("    behind PS2X_ONLINE_INPUT_LOG=1 and were not enabled in the candb arms, so no")
    print("    depth data exists in these logs. timesync code=1005 frames_ahead events are peer-")
    print("    stall notices, NOT rollbacks, and cannot substitute.")
    print("    instrumentation (no code change needed): PS2X_ONLINE_INPUT_LOG=1 enables the")
    print("    [ggpo:rollback] depth lines (ggpo_session.cpp loadState path); this script builds")
    print("    the depth histogram and estimated ms automatically when present. Estimated ms uses")
    print("    depth x (load_avg + step_avg) as a PROXY: current [ggpo:timing] load n=0..2 shows")
    print("    rollback loads are not individually timed; per-load samples would need a code")
    print("    change (design only, not implemented).")
    print("[4] Per-save / per-step distributions (save timing histogram):")
    print("    reason: save-prof keeps averages only; per-save us values are not logged.")
    print("    instrumentation: histogram buckets (e.g. log2 us) dumped at shutdown would give")
    print("    compact distributions; per-frame phase:adv covers the session step only, not the")
    print("    save call distribution. Code change required (design only, not implemented).")


def main():
    ap = argparse.ArgumentParser(description="Reference-only metric aggregation for candb A/B arm logs.")
    ap.add_argument("--logs", nargs="+", required=True, metavar="ARM=PATH",
                    help="arm log specs, e.g. ON1=scratch/candb_candb_on1_seat1_err.log")
    ap.add_argument("--expect-frames", type=int, default=K_DEFAULT_EXPECT_FRAMES,
                    help=f"fixed battle window W (default {K_DEFAULT_EXPECT_FRAMES})")
    ap.add_argument("--budget-us", type=int, default=K_DEFAULT_BUDGET_US,
                    help=f"per-frame budget in us (default {K_DEFAULT_BUDGET_US} = 60fps nominal)")
    ap.add_argument("--json", metavar="OUT", help="optional JSON dump of parsed+computed values")
    args = ap.parse_args()

    arms = {}
    for spec in args.logs:
        if "=" not in spec:
            print(f"ERROR: bad log spec '{spec}' (expected ARM=PATH)", file=sys.stderr)
            return 1
        arm, path = spec.split("=", 1)
        arms.setdefault(arm, []).append(path)

    print("=== candb arm metrics summary (REFERENCE ONLY - not for arm verdicts) ===")
    print(f"W (battle window) = {args.expect_frames} frames (0..{args.expect_frames - 1}); "
          f"budget = {args.budget_us} us/frame (60fps nominal; GGPO frame_delay is input delay, "
          f"not pacing)")
    print("unit convention (task-file 2026-12-19 cleanup): ms/frame = (avg x n / W) / 1000 [us], "
          "= (avg_ns x n / W) / 1e6 [ns]; save/frame != 1 (delta ~0.90, full ~0.10)")

    results = {}
    parsed_any = False
    for arm, paths in arms.items():
        print()
        print(f"##### ARM {arm} #####")
        for p in paths:
            try:
                m = parse_log(p)
            except OSError as e:
                print(f"ERROR: cannot read {p}: {e}", file=sys.stderr)
                continue
            parsed_any = True
            r = summarize_seat(m, args.expect_frames, args.budget_us)
            print_seat(r)
            results.setdefault(arm, []).append(r)

    if not parsed_any:
        print("ERROR: no logs parsed", file=sys.stderr)
        return 1

    # Cross-arm reference table
    print()
    print("=== cross-arm reference table (ms/frame; REFERENCE ONLY) ===")
    header = (f"{'arm':6s} {'seat':4s} {'step':>8s} {'saveBlend':>9s} {'delta':>7s} {'full':>7s} "
              f"{'mechPre':>8s} {'dispAll':>8s} {'tSync':>5s} {'rbEv':>4s} {'phAdv':>7s}")
    print(header)
    for arm, seats in results.items():
        for r in seats:
            cv = r["conv"]
            sc = r["save_conv"] or {}
            print(f"{arm:6s} {str(r['seat']):4s} "
                  f"{fmt((r['timing'].get('step') or {}).get('ms_per_frame')):>8s} "
                  f"{fmt(sc.get('save_blend_ms_per_frame')):>9s} "
                  f"{fmt(sc.get('saveDelta_only_ms_per_frame')):>7s} "
                  f"{fmt(sc.get('saveFull_only_ms_per_frame')):>7s} "
                  f"{fmt(cv.get('mech_pre_ms_per_frame')):>8s} "
                  f"{fmt(cv.get('battle_dispatch_ms_per_frame')):>8s} "
                  f"{r['timesync_events']:>5d} {r['rollback_count']:>4d} "
                  f"{r.get('phase_adv_n', 0):>7d}")

    print_unavailable()

    if args.json:
        with open(args.json, "w", encoding="utf-8") as f:
            json.dump(results, f, indent=1, ensure_ascii=False)
        print(f"\nJSON dump: {args.json}")

    return 0


if __name__ == "__main__":
    sys.exit(main())