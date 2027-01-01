#!/usr/bin/env python3
"""Compare both seats' final per-frame state checksums.

[ggpo:state-checksum] is logged in the save callback, which runs on
both forward advance_frame and re-simulation re-save, so the LAST
entry per frame is the final state for that frame. Compares rdram
hashes on common frames >= --start-frame.

Exit 0 when hashes agree on every common frame; exit 1 otherwise.
"""
import argparse
import re
import sys

CS_RE = re.compile(r"\[ggpo:state-checksum\] frame=(\d+) seat=(\d+) rdram=0x(\w+)")


def load(path):
    best = {}
    with open(path, encoding="utf-8", errors="replace") as fh:
        for line in fh:
            m = CS_RE.search(line)
            if m:
                best[int(m.group(1))] = m.group(3).lower()
    return best


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("seat1_log")
    ap.add_argument("seat2_log")
    ap.add_argument("--start-frame", type=int, default=4200)
    args = ap.parse_args()
    s1, s2 = load(args.seat1_log), load(args.seat2_log)
    common = sorted(f for f in set(s1) & set(s2) if f >= args.start_frame)
    only1 = sorted(f for f in s1 if f >= args.start_frame and f not in s2)
    only2 = sorted(f for f in s2 if f >= args.start_frame and f not in s1)
    mism = [f for f in common if s1[f] != s2[f]]
    print(f"common frames >= {args.start_frame}: {len(common)}")
    print(f"only seat1: {len(only1)} first={only1[0] if only1 else None}")
    print(f"only seat2: {len(only2)} first={only2[0] if only2 else None}")
    print(f"state checksum mismatches: {len(mism)} first={mism[0] if mism else None} last={mism[-1] if mism else None}")
    if mism:
        f = mism[0]
        print(f"  first mismatch frame {f}: seat1 rdram=0x{s1[f]} seat2 rdram=0x{s2[f]}")
    if mism or only1 or only2 or not common:
        print("RESULT=FAIL")
        return 1
    print("RESULT=PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())
