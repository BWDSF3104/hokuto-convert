"""Analyze rollback regression gate arms (tools/rollback_gate).

Compares per-frame [ggpo:state-checksum] between the no-rollback
reference arm and the forced-rollback arm (same input scripts, same
exe), reports the rollback depth histogram from [ggpo:rollback] lines,
and estimates per-depth burst time (load + depth x (step + save))
from [ggpo:timing] percentiles vs the 16,670 us budget.
Usage:
    python tools/rollback_gate/analyze_rollback_gate.py <root> <prefix> [target_frames]
Exit 1 if checksum mismatch != 0 or the forced arm produced no rollbacks.
"""
import re
import sys
from collections import Counter
from pathlib import Path

CHK = re.compile(r"\[ggpo:state-checksum\] frame=(\d+) seat=\d+ rdram=(0x[0-9a-fA-F]+)")
RB = re.compile(r"\[ggpo:rollback\] seat=(\d+) loaded=\d+ lastSaved=\d+ depth=(-?\d+)")
TIM = re.compile(r"\[ggpo:timing\] (load|step|save) n=\d+ us min/avg/max=\d+/\d+/\d+ p50/p95/p99=(\d+)/(\d+)/(\d+)")


def load(root, prefix, arm, seat):
    text = Path(root, f"scratch\\{prefix}_{arm}_seat{seat}_err.log").read_text(errors="replace")
    checks = {int(m.group(1)): m.group(2).lower() for m in CHK.finditer(text)}
    depths = [int(m.group(2)) for m in RB.finditer(text)]
    timing = {}
    for m in TIM.finditer(text):
        timing[m.group(1)] = tuple(int(x) for x in m.groups()[1:])
    return checks, depths, timing


def main():
    root, prefix = sys.argv[1], sys.argv[2]
    fails = []
    for seat in (1, 2):
        ref, _, _ = load(root, prefix, "ref", seat)
        forced, depths, timing = load(root, prefix, "forced", seat)
        common = sorted(set(ref) & set(forced))
        mismatch = [f for f in common if ref[f] != forced[f]]
        print(f"seat {seat}: ref frames={len(ref)} forced frames={len(forced)} "
              f"common={len(common)} mismatch={len(mismatch)}"
              + (f" first={mismatch[0]}" if mismatch else ""))
        if mismatch:
            fails.append(f"seat {seat} checksum mismatch={len(mismatch)}")
        if seat == 1:
            hist = Counter(depths)
            print(f"seat 1 forced: rollbacks={len(depths)} depth histogram="
                  f"{dict(sorted(hist.items()))} max_depth={max(depths) if depths else '-'}")
            if not depths:
                fails.append("forced arm produced no rollbacks (invalid run)")
            if timing:
                load_p50, load_p95, load_p99 = timing.get("load", (0, 0, 0))
                step_p50, step_p95, step_p99 = timing.get("step", (0, 0, 0))
                save_p50, save_p95, save_p99 = timing.get("save", (0, 0, 0))
                print(f"seat 1 forced timing p50/p95/p99: load={timing.get('load')} "
                      f"step={timing.get('step')} save={timing.get('save')}")
                print("burst estimate load_p95 + depth x (step_p50 + save_p50):")
                for d in sorted(set(hist)):
                    if d >= 0:
                        print(f"  depth {d}: {load_p95 + d * (step_p50 + save_p50)} us "
                              f"(budget 16670: {'OK' if load_p95 + d * (step_p50 + save_p50) <= 16670 else 'OVER'})")
    print("VERDICT:", "FAIL" if fails else "PASS")
    for f in fails:
        print("  FAIL:", f)
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
