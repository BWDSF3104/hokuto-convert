#!/usr/bin/env python3
"""r013 stall report: classify a stall dump directory and cross-reference the run log.

Usage:
  python tools/analysis/r013_stall_report.py <dump_dir> [--log <run.log>] [--compare <dump_dir2>]

Inputs (from PS2X_R013_STALL_DUMP=1 runs):
  <dump_dir>/scheduler.txt  thread/sema/eventflag state (+ wait-age and sema-signal history
                             on 2026-12-07+ builds), ready queue summary
  <dump_dir>/meta.txt       reason / vblank / elapsed / dma-gif-gsw-vif counters
  <dump_dir>/tick_ring.txt  per-sample loop tick, vblank, exposed debug pc/ra/sp, counters
                             (+ running thread id on 2026-12-07+ builds)
  <dump_dir>/gp_watch.txt   watched gp-relative guest variables (passthrough)
  <dump_dir>/watchdog.txt   present only when the host-loop watchdog fired (host loop stuck)

Output: structured text report with a stall-class classification:
  HOST_HANG / DORMANT_WALL / READY_ORPHAN / SEMA_PARKED / SPIN_SUSPECT / UNKNOWN
"""
from __future__ import annotations

import argparse
import os
import re
import sys

STATUS = {0: "Running", 1: "Ready", 2: "Waiting", 3: "WaitingSuspended", 4: "Suspended", 5: "Dormant"}
WAIT_REASON = {0: "None", 1: "Sleep", 2: "Semaphore", 3: "EventFlag", 4: "VSync", 5: "External", 6: "Mpeg"}

THREAD_RE = re.compile(
    r"thread id=(?P<id>\d+) pc=0x(?P<pc>[0-9a-fA-F]+) ra=0x(?P<ra>[0-9a-fA-F]+) sp=0x(?P<sp>[0-9a-fA-F]+)"
    r" gp=0x(?P<gp>[0-9a-fA-F]+) entry=0x(?P<entry>[0-9a-fA-F]+) stack=0x(?P<stack>[0-9a-fA-F]+)"
    r" prio=(?P<p0>\d+)/(?P<p1>\d+) status=(?P<status>\d+) wait=(?P<wait>\d+)\(id=(?P<waitid>-?\d+)\)"
    r" suspend=(?P<susp>\d+) wakeup=(?P<wake>\d+) depth=(?P<depth>\d+)"
    r"(?: waitEnterCycle=(?P<wec>\d+) waitAgeCycles=(?P<waa>\d+) waitEnterVblank=(?P<wev>\d+) waitCount=(?P<wcn>\d+))?"
)
SEMA_RE = re.compile(
    r"semaphore id=(?P<id>\d+) count=(?P<count>-?\d+) max=(?P<max>\d+) waiters=(?P<waiters>\d+)"
    r"(?: lastSignalCycle=(?P<lsc>\d+) lastSignalVblank=(?P<lsv>\d+) lastSignaler=(?P<lsig>-?\d+) signalCount=(?P<sc>\d+))?"
)
RING_RE = re.compile(r"signal vblank=(?P<vb>\d+) eeCycle=(?P<ec>\d+) signaler=(?P<sig>-?\d+) sema=(?P<sema>\d+)")
TICK_RE = re.compile(
    r"loop=(?P<loop>\d+) vblank=(?P<vb>\d+) pc=0x(?P<pc>[0-9a-fA-F]+) ra=0x(?P<ra>[0-9a-fA-F]+)"
    r" sp=0x(?P<sp>[0-9a-fA-F]+) gp=0x(?P<gp>[0-9a-fA-F]+) dma=(?P<dma>\d+) gif=(?P<gif>\d+)"
    r" gsw=(?P<gsw>\d+) vif=(?P<vif>\d+) threads=(?P<th>\d+)(?: running=(?P<run>-?\d+))?"
)
COUNTER_RE = re.compile(r"\[sched-counters\] (.*)")


def read_text(path):
    if not os.path.isfile(path):
        return None
    with open(path, "r", encoding="utf-8", errors="replace") as handle:
        return handle.read()


def parse_scheduler(dump_dir):
    text = read_text(os.path.join(dump_dir, "scheduler.txt"))
    info = {
        "header": {}, "ready": None, "threads": [], "semaphores": [],
        "eventFlags": [], "ring": [], "found": False,
    }
    if text is None:
        return info
    info["found"] = True
    for line in text.splitlines():
        line = line.rstrip()
        if line.startswith("sequence="):
            for part in line.split():
                key, _, value = part.partition("=")
                info["header"][key] = value
        elif line.startswith("ready_queues="):
            info["ready"] = line.partition("=")[2]
        elif line.startswith("thread "):
            match = THREAD_RE.search(line)
            if match:
                info["threads"].append(match.groupdict())
        elif line.startswith("semaphore "):
            match = SEMA_RE.search(line)
            if match:
                info["semaphores"].append(match.groupdict())
        elif line.startswith("eventflag "):
            info["eventFlags"].append(line)
        elif line.startswith("  signal "):
            match = RING_RE.search(line)
            if match:
                info["ring"].append(match.groupdict())
    return info


def parse_meta(dump_dir):
    text = read_text(os.path.join(dump_dir, "meta.txt"))
    meta = {}
    if text is None:
        return meta
    for line in text.splitlines():
        # meta lines are space-separated key=value pairs (e.g.
        # "vblank=46831 host_tick=0 loop_tick=1259640 elapsed_s=154.46").
        for key, value in re.findall(r"(\w+)=([^\s]+)", line):
            meta[key] = value
    return meta


def parse_ring(dump_dir):
    text = read_text(os.path.join(dump_dir, "tick_ring.txt"))
    samples = []
    if text is None:
        return samples
    for line in text.splitlines():
        match = TICK_RE.search(line)
        if match:
            samples.append(match.groupdict())
    return samples


def find_frozen_runs(samples, min_samples=4):
    """Consecutive samples with identical exposed pc and no vblank advance."""
    runs = []
    start = 0
    for i in range(1, len(samples)):
        prev, cur = samples[i - 1], samples[i]
        same_pc = prev["pc"].lower() == cur["pc"].lower()
        same_vb = prev["vb"] == cur["vb"]
        if not (same_pc and same_vb):
            length = i - start
            if length >= min_samples:
                runs.append((start, i - 1, length, samples[start]))
            start = i
    length = len(samples) - start
    if length >= min_samples:
        runs.append((start, len(samples) - 1, length, samples[start]))
    return runs


def parse_log(log_path):
    info = {"counters": None, "missing_total": 0, "missing_first_pc": None,
            "missing_pcs": {}, "game_thread_returned": [], "watchdog": [], "dump_reasons": []}
    text = read_text(log_path)
    if text is None:
        return info
    for line in text.splitlines():
        if "[sched-counters]" in line:
            match = COUNTER_RE.search(line)
            if match:
                info["counters"] = match.group(1)
        elif "missing-target" in line:
            info["missing_total"] += 1
            pc_match = re.search(r"pc=0x([0-9a-fA-F]+)", line)
            if pc_match:
                pc = "0x" + pc_match.group(1).lower()
                info["missing_pcs"][pc] = info["missing_pcs"].get(pc, 0) + 1
                if info["missing_first_pc"] is None:
                    info["missing_first_pc"] = pc
        elif "Game thread returned" in line:
            info["game_thread_returned"].append(line.strip())
        elif "[r013:watchdog]" in line:
            info["watchdog"].append(line.strip())
        elif "[r013:capture]" in line:
            info["dump_reasons"].append(line.strip())
    return info


def classify(sched, meta, ring_samples, log_info, watchdog_exists):
    reasons = []
    threads = sched["threads"]
    status_by_id = {}
    for thread in threads:
        status_by_id[int(thread["id"])] = int(thread["status"])

    if watchdog_exists:
        reasons.append("HOST_HANG: watchdog.txt present (host loop stuck; r013 detector could not run)")

    dormant = [t for t in threads if int(t["status"]) == 5]
    ready = [t for t in threads if int(t["status"]) == 1]
    waiting = [t for t in threads if int(t["status"]) in (2, 3)]
    running = int(sched["header"].get("running_thread", "-1"))

    missing_pcs = {pc.lower() for pc in log_info["missing_pcs"]}
    if dormant:
        dormant_pcs = {t["pc"].lower() for t in dormant}
        hit = dormant_pcs & missing_pcs
        if hit or log_info["missing_total"] > 0:
            reasons.append("DORMANT_WALL: Dormant thread(s) %s at pc %s; missing-target pcs seen: %s"
                           % ([t["id"] for t in dormant], sorted(dormant_pcs), sorted(missing_pcs)[:5]))
    if ready and (sched["ready"] in (None, "none")):
        reasons.append("READY_ORPHAN: Ready thread(s) %s but ready_queues=%s (check sched-counters orphan_passes/remove)"
                       % ([t["id"] for t in ready], sched["ready"]))
    if waiting and len(waiting) == len(threads) and threads:
        semas = [t for t in threads if t.get("wait") == "2"]
        if len(semas) == len(threads):
            ee_cycle = int(sched["header"].get("ee_cycle", "0") or 0)
            starved = []
            for s in sched["semaphores"]:
                if int(s["waiters"]) > 0 and int(s["count"]) == 0:
                    age = ee_cycle - int(s["lastSignalCycle"]) if s.get("lsc") else None
                    starved.append((s["id"], s["waiters"], age, s.get("lsig"), s.get("sc")))
            reasons.append("SEMA_PARKED: all %d threads Waiting on Semaphore; starved semas (id, waiters, lastSignalAgeCycles, lastSignaler, signalCount): %s"
                           % (len(threads), starved))
    if running >= 0:
        frozen = find_frozen_runs(ring_samples)
        for start, end, length, sample in frozen:
            reasons.append("RING_FREEZE: samples %d..%d (%d x120 ticks) vblank=%s pc=0x%s sp=0x%s running=%s"
                           % (start, end, length, sample["vb"], sample["pc"], sample["sp"],
                              sample.get("run", "?")))
        if running != 0 and any(int(t["status"]) == 0 for t in threads):
            reasons.append("SPIN_SUSPECT: running_thread=%d while a thread shows Running status" % running)
    return reasons or ["UNKNOWN: no classification matched; inspect dumps manually"]


def report_section(title):
    print()
    print("=" * 72)
    print(title)
    print("=" * 72)


def print_report(dump_dir, sched, meta, ring_samples, log_info, watchdog_exists):
    report_section("DUMP %s" % dump_dir)
    print("meta: reason=%s vblank=%s elapsed_s=%s dma=%s gif=%s gs_write=%s vif=%s"
          % (meta.get("reason"), meta.get("vblank"), meta.get("elapsed_s"),
             meta.get("dma"), meta.get("gif"), meta.get("gs_write"), meta.get("vif_write")))
    header = sched["header"]
    print("scheduler: sequence=%s ee_cycle=%s slice_end=%s next_event=%s running_thread=%s ready_queues=%s"
          % (header.get("sequence"), header.get("ee_cycle"), header.get("slice_end"),
             header.get("next_event"), header.get("running_thread"), sched["ready"]))

    print()
    print("threads:")
    for t in sched["threads"]:
        status = STATUS.get(int(t["status"]), "?%s" % t["status"])
        reason = WAIT_REASON.get(int(t["wait"]), "?%s" % t["wait"])
        age = t.get("waa")
        age_text = " waitAge=%s cycles (enterCycle=%s enterVblank=%s waitCount=%s)" % (age, t.get("wec"), t.get("wev"), t.get("wcn")) if age else ""
        print("  id=%s %s pc=0x%s ra=0x%s sp=0x%s entry=0x%s prio=%s/%s wait=%s(id=%s) susp=%s wake=%s depth=%s%s"
              % (t["id"], status, t["pc"], t["ra"], t["sp"], t["entry"], t["p0"], t["p1"],
                 reason, t["waitid"], t["susp"], t["wake"], t["depth"], age_text))

    print()
    print("semaphores:")
    for s in sched["semaphores"]:
        extra = ""
        if s.get("lsc"):
            extra = " lastSignalCycle=%s lastSignalVblank=%s lastSignaler=%s signalCount=%s" % (
                s["lsc"], s["lsv"], s["lsig"], s["sc"])
        print("  id=%s count=%s max=%s waiters=%s%s" % (s["id"], s["count"], s["max"], s["waiters"], extra))

    if sched["ring"]:
        print()
        print("sema_signal_ring (oldest->newest, %d events):" % len(sched["ring"]))
        for event in sched["ring"][-16:]:
            print("  vblank=%s eeCycle=%s signaler=%s sema=%s" % (event["vb"], event["ec"], event["sig"], event["sema"]))

    if ring_samples:
        print()
        frozen = find_frozen_runs(ring_samples)
        if frozen:
            print("tick_ring frozen runs (>=4 samples, same pc, vblank not advancing):")
            for start, end, length, sample in frozen:
                run_id = sample.get("run", "?")
                print("  samples %d..%d x%d ticks vblank=%s pc=0x%s sp=0x%s running=%s loop %s..%s"
                      % (start, end, length, sample["vb"], sample["pc"], sample["sp"], run_id,
                         sample["loop"], ring_samples[end]["loop"]))
        else:
            print("tick_ring: no frozen runs (>=4 samples) detected in %d samples" % len(ring_samples))

    gp_watch = read_text(os.path.join(dump_dir, "gp_watch.txt"))
    if gp_watch:
        print()
        print("gp_watch:")
        for line in gp_watch.strip().splitlines():
            print("  " + line)

    if watchdog_exists:
        watchdog = read_text(os.path.join(dump_dir, "watchdog.txt"))
        print()
        print("watchdog.txt:")
        for line in (watchdog or "").strip().splitlines():
            print("  " + line)

    if log_info["counters"]:
        print()
        print("log sched-counters: %s" % log_info["counters"])
    if log_info["missing_total"]:
        top = sorted(log_info["missing_pcs"].items(), key=lambda kv: -kv[1])[:5]
        print("log missing-target: total=%d first=%s top=%s" % (log_info["missing_total"], log_info["missing_first_pc"], top))
    else:
        print("log missing-target: none" if log_info["counters"] else "log: not provided")
    for line in log_info["game_thread_returned"]:
        print("log: %s" % line)
    for line in log_info["watchdog"]:
        print("log: %s" % line)
    for line in log_info["dump_reasons"]:
        print("log: %s" % line)

    report_section("CLASSIFICATION")
    for reason in classify(sched, meta, ring_samples, log_info, watchdog_exists):
        print("  - " + reason)


def print_compare(dir_a, sched_a, dir_b, sched_b):
    report_section("COMPARE %s vs %s" % (os.path.basename(dir_a), os.path.basename(dir_b)))
    threads_b = {int(t["id"]): t for t in sched_b["threads"]}
    for t in sched_a["threads"]:
        tid = int(t["id"])
        other = threads_b.get(tid)
        if other is None:
            print("  thread %s: only in A" % tid)
            continue
        diffs = []
        for key in ("status", "wait", "waitid", "pc", "ra", "sp", "depth"):
            if t.get(key) != other.get(key):
                diffs.append("%s: %s -> %s" % (key, t.get(key), other.get(key)))
        if diffs:
            print("  thread %s: %s" % (tid, "; ".join(diffs)))
    semas_b = {int(s["id"]): s for s in sched_b["semaphores"]}
    for s in sched_a["semaphores"]:
        sid = int(s["id"])
        other = semas_b.get(sid)
        if other is None:
            continue
        diffs = []
        for key in ("count", "waiters"):
            if s.get(key) != other.get(key):
                diffs.append("%s: %s -> %s" % (key, s.get(key), other.get(key)))
        if diffs:
            print("  sema %s: %s" % (sid, "; ".join(diffs)))
    print("  (only differing fields shown; none = identical state)")


def main():
    parser = argparse.ArgumentParser(description="r013 stall dump report")
    parser.add_argument("dump_dir")
    parser.add_argument("--log", default=None, help="run log to cross-reference")
    parser.add_argument("--compare", default=None, help="second dump dir for state diff")
    args = parser.parse_args()

    dump_dir = args.dump_dir
    if not os.path.isdir(dump_dir):
        print("dump dir not found: %s" % dump_dir, file=sys.stderr)
        return 2
    sched = parse_scheduler(dump_dir)
    if not sched["found"]:
        print("scheduler.txt not found in %s" % dump_dir, file=sys.stderr)
        return 2
    meta = parse_meta(dump_dir)
    ring_samples = parse_ring(dump_dir)
    log_info = parse_log(args.log) if args.log else parse_log(None)
    watchdog_exists = os.path.isfile(os.path.join(dump_dir, "watchdog.txt"))
    print_report(dump_dir, sched, meta, ring_samples, log_info, watchdog_exists)

    if args.compare:
        sched_b = parse_scheduler(args.compare)
        if not sched_b["found"]:
            print("compare dir has no scheduler.txt: %s" % args.compare, file=sys.stderr)
            return 2
        print_compare(dump_dir, sched, args.compare, sched_b)
    return 0


if __name__ == "__main__":
    sys.exit(main())