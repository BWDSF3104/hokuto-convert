# tools/analysis/pc_time_summary.py
# Parses the [step-deep] pc_time / pc_time_top lines emitted by dumpPerfPcTime
# (PS2X_PERF_PC_TIME probe, task 2026-12-18-dispatch-optimization-investigation).
# Splits the step's dominant dispatch phase into:
#   candidate B = dispatchGuestBranch mechanism overhead (entry -> pre-targetFn),
#                 reported globally as branch_pre_ns / branch_pre_samples.
#   candidate C = guest targetFn execution (per target PC), reported as
#                 branch_fn_ns / branch_fn_samples (global) + pc_time_top rows.
# NOTE: the per-PC (t2-t1) span is INCLUSIVE of any nested dispatchGuestBranch,
# so the sum of per-PC ns double-counts nested time; branch_pre_ns is the clean
# mechanism-only figure. Read-only w.r.t. the logs.
#
# Usage: python tools/analysis/pc_time_summary.py <seat_err_log> [...]
import re
import sys

RX_SUM = re.compile(
    r"\[step-deep\] pc_time total_ns=(\d+) battle_ns=(\d+) window=(\S+) "
    r"samples_total=(\d+) samples_battle=(\d+) branch_pre_ns=(\d+) "
    r"branch_pre_samples=(\d+) branch_fn_ns=(\d+) branch_fn_samples=(\d+)")
RX_TOP = re.compile(
    r"\[step-deep\] pc_time_top pc=0x([0-9a-fA-F]+) ns=(\d+) samples=(\d+) share=([\d.]+)%")


def parse(path):
    summ = None
    tops = []
    with open(path, "r", encoding="utf-8", errors="replace") as f:
        for line in f:
            if summ is None:
                m = RX_SUM.search(line)
                if m:
                    summ = {
                        "total_ns": int(m.group(1)),
                        "battle_ns": int(m.group(2)),
                        "window": m.group(3),
                        "samples_total": int(m.group(4)),
                        "samples_battle": int(m.group(5)),
                        "branch_pre_ns": int(m.group(6)),
                        "branch_pre_samples": int(m.group(7)),
                        "branch_fn_ns": int(m.group(8)),
                        "branch_fn_samples": int(m.group(9)),
                    }
                    continue
            m = RX_TOP.search(line)
            if m:
                tops.append((int(m.group(1), 16), int(m.group(2)),
                             int(m.group(3)), float(m.group(4))))
    return summ, tops


def report(path, summ, tops):
    print("=== %s ===" % path)
    if summ is None:
        print("  no [step-deep] pc_time line found (probe inactive or dump absent)")
        return
    print("  window=%s battle_ns=%d (total_ns=%d) samples_battle=%d"
          % (summ["window"], summ["battle_ns"], summ["total_ns"], summ["samples_battle"]))
    pre_n = summ["branch_pre_samples"]
    fn_n = summ["branch_fn_samples"]
    if pre_n:
        print("  mechanism (candidate B): pre_ns=%d over %d samples -> %.1f ns/branch"
              % (summ["branch_pre_ns"], pre_n, summ["branch_pre_ns"] / pre_n))
    if fn_n:
        print("  targetFn  (candidate C): fn_ns=%d over %d samples -> %.1f ns/branch (inclusive)"
              % (summ["branch_fn_ns"], fn_n, summ["branch_fn_ns"] / fn_n))
    denom = summ["branch_pre_ns"] + summ["branch_fn_ns"]
    if denom:
        print("  mechanism share of (pre+fn) = %.2f%%"
              % (100.0 * summ["branch_pre_ns"] / denom))
    print("  top PCs by inclusive fn ns:")
    for pc, ns, samples, share in tops[:20]:
        print("    pc=0x%08x ns=%d samples=%d share=%.2f%%" % (pc, ns, samples, share))


def main(argv):
    if len(argv) < 2:
        print("usage: python pc_time_summary.py <seat_err_log> [...]")
        return 2
    for path in argv[1:]:
        summ, tops = parse(path)
        report(path, summ, tops)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))