# tools/analysis/state_checksum_compare.py
# Determinism nonimpedance gate for the per-PC instrumentation (task
# 2026-12-18-dispatch-optimization-investigation; decision
# 2026-12-18-probe-verdict-dispatch-mainline item 3). Compares the per-frame
# [ggpo:state-checksum] rdram hash sequences between an instrumentation-ON run
# and an instrumentation-OFF run (same seat). The per-PC probe is observation-
# only, so a MATCH across the battle window is the expected nonimpedance result.
#
# Usage: python tools/analysis/state_checksum_compare.py <on_seat_err.log> <off_seat_err.log> [expect_frames]
# Exit 0 = sequences match over the expected battle window; 1 = mismatch/missing.
#
# Strict mode (2026-12-19, user-directed measurement control): the FULL expected
# frame set (battle window frames 0..expect-1) must be present in BOTH logs and
# contiguous from 0; any missing frame => FAIL (exit 1). Hash mismatch over the
# expected window also FAILs. Overlap-only verdicts (pre-strict mode) could PASS
# while one log was silently missing frames; this mode closes that gap.
#
# Default expect is the FIXED protocol window 16496 frames (user correction
# 2026-12-19): min(max(on),max(off))+1 would shrink the window when BOTH logs miss
# the same frames and could PASS on a truncated pair. A/B judgment calls therefore
# rely on the fixed default (or pass an explicit expect_frames argument); the fixed
# default also FAILs pairs whose window is shorter than protocol.
import re
import sys

K_DEFAULT_EXPECT_FRAMES = 16496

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
        print("usage: python state_checksum_compare.py <on_seat_err.log> <off_seat_err.log> [expect_frames]")
        return 2
    on = parse(argv[1])
    off = parse(argv[2])
    if not on or not off:
        print("MISSING state-checksum evidence: on=%d off=%d lines" % (len(on), len(off)))
        print("(wrapper must set PS2X_ONLINE_OBS_CHECKSUM=1; probe_battle_run.ps1 does)")
        return 1
    if len(argv) >= 4:
        expect = int(argv[3])
    else:
        expect = K_DEFAULT_EXPECT_FRAMES
    expected = set(range(expect))
    miss_on = expected - set(on)
    miss_off = expected - set(off)
    if miss_on or miss_off:
        print("MISSING frames in expected battle window (expect=%d): on_missing=%d off_missing=%d"
              % (expect, len(miss_on), len(miss_off)))
        print("  first on missing: %s" % sorted(miss_on)[:20])
        print("  first off missing: %s" % sorted(miss_off)[:20])
        print("FAIL (expected full frame set absent; overlap-only verdict not accepted)")
        return 1
    mism = [f for f in sorted(expected) if on[f] != off[f]]
    print("on_frames=%d off_frames=%d expect=%d mismatch=%d"
          % (len(on), len(off), expect, len(mism)))
    if mism:
        print("MISMATCH frames (first 20): %s" % mism[:20])
        for f in mism[:20]:
            print("  frame=%d on=0x%s off=0x%s" % (f, on[f], off[f]))
        return 1
    print("state_hash_match=1 (ON/OFF rdram sequences identical over full expected window %d frames)" % expect)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))