#!/usr/bin/env python3
"""Same-step direct comparison of two seats' forward [ggpo:seat] entries.

[ggpo:seat] is forward-only (advanceOneFrame). Entries are compared
by log order (step index), not by the logged frame number, because
_framesSimulated increments also during re-simulation and the two
seats' frame numbers therefore drift apart. A seat with
RemoteInputHoldFrames>0 (or any input asymmetry) makes its forward
remote slot diverge from the peer's, so this comparison must FAIL
for such runs and PASS for symmetric hold=0 runs.

Exit 0 when in0/in1 agree on every compared step; exit 1 otherwise.
"""
import argparse
import re
import sys

SEAT_RE = re.compile(r"\[ggpo:seat\] frame=(\d+) seat=(\d+) sent=0x(\w+) in0=0x(\w+) in1=0x(\w+)")


def load(path):
    entries = []
    with open(path, encoding="utf-8", errors="replace") as fh:
        for line in fh:
            m = SEAT_RE.search(line)
            if m:
                entries.append((int(m.group(1)), int(m.group(4), 16), int(m.group(5), 16)))
    return entries


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("seat1_log")
    ap.add_argument("seat2_log")
    ap.add_argument("--start-frame", type=int, default=4200)
    args = ap.parse_args()
    s1, s2 = load(args.seat1_log), load(args.seat2_log)
    n = min(len(s1), len(s2))
    pairs = [(i, s1[i], s2[i]) for i in range(n) if s1[i][0] >= args.start_frame]
    mism = [p for p in pairs if p[1][1:] != p[2][1:]]
    print(f"entries: seat1={len(s1)} seat2={len(s2)} compared steps >= {args.start_frame}: {len(pairs)}")
    print(f"forward in0/in1 mismatches: {len(mism)} first_step={mism[0][0] if mism else None}")
    if mism:
        i, a, b = mism[0]
        print(f"  first mismatch step {i}: seat1 frame={a[0]} in0/in1={tuple(hex(v) for v in a[1:])} seat2 frame={b[0]} in0/in1={tuple(hex(v) for v in b[1:])}")
    if mism or not pairs:
        print("RESULT=FAIL")
        return 1
    print("RESULT=PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())
