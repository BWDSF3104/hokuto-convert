# tools/analysis/state_checksum_compare.py
# Determinism nonimpedance gate for the per-PC instrumentation (task
# 2026-12-18-dispatch-optimization-investigation; decision
# 2026-12-18-probe-verdict-dispatch-mainline item 3). Compares the per-frame
# [ggpo:state-checksum] rdram hash sequences between an instrumentation-ON run
# and an instrumentation-OFF run (same seat). The per-PC probe is observation-
# only, so a MATCH across the battle window is the expected nonimpedance result.
#
# Usage: python tools/analysis/state_checksum_compare.py <on_seat_err.log> <off_seat_err.log>
# Exit 0 = sequences match over the overlapping battle frames; 1 = mismatch/short.
import re
import sys

RX = re.compile(r"\[ggpo:state-checksum\] frame=(\d+) seat=(\d+) rdram=0x([0-9a-fA-F]+)")


def parse(path):
    seq = {}
    with open(path, "r", encoding="utf-8", errors="replace") as f:
        for line in f:
            m = RX.search(line)
            if m:
                seq[int(m.group(1))] = m.group(3).lower()
    return seq


def main(argv):
    if len(argv) < 3:
        print("usage: python state_checksum_compare.py <on_seat_err.log> <off_seat_err.log>")
        return 2
    on = parse(argv[1])
    off = parse(argv[2])
    if not on or not off:
        print("MISSING state-checksum evidence: on=%d off=%d lines" % (len(on), len(off)))
        print("(wrapper must set PS2X_ONLINE_OBS_CHECKSUM=1; probe_battle_run.ps1 does)")
        return 1
    common = sorted(set(on) & set(off))
    mism = [f for f in common if on[f] != off[f]]
    print("on_frames=%d off_frames=%d overlap=%d mismatch=%d"
          % (len(on), len(off), len(common), len(mism)))
    if mism:
        print("MISMATCH frames (first 20): %s" % mism[:20])
        for f in mism[:20]:
            print("  frame=%d on=0x%s off=0x%s" % (f, on[f], off[f]))
        return 1
    print("state_hash_match=1 (ON/OFF rdram sequences identical over %d overlapping frames)" % len(common))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))