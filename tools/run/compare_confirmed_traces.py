#!/usr/bin/env python3
"""Compare two seats' confirmed-input traces frame by frame.

Trace format (PS2X_CONFIRMED_INPUT_TRACE): `frame in0 in1 kind`
where kind is `confirmed` (re-simulation, supersedes) or `forward`
(fallback for frames never re-simulated). Last `confirmed` entry per
frame wins; `forward` is used only when no `confirmed` entry exists.

Exit 0 when in0/in1 agree on every common frame >= --start-frame.
Exit 1 on any mismatch (including missing frames on one side).
--shift-seat2 N shifts seat2 frames by N (negative test: must FAIL).
"""
import argparse
import sys


def load(path, shift=0, confirmed_only=False):
    best = {}
    forward = {}
    with open(path, encoding="utf-8", errors="replace") as fh:
        for line in fh:
            parts = line.split()
            if len(parts) != 4:
                continue
            try:
                frame, in0, in1 = int(parts[0]), int(parts[1]), int(parts[2])
            except ValueError:
                continue
            frame += shift
            if parts[3] == "confirmed":
                best[frame] = (in0, in1)
            elif parts[3] == "forward":
                forward.setdefault(frame, (in0, in1))
    if not confirmed_only:
        for frame, vals in forward.items():
            best.setdefault(frame, vals)
    return best


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("seat1_trace")
    ap.add_argument("seat2_trace")
    ap.add_argument("--start-frame", type=int, default=4200)
    ap.add_argument("--shift-seat2", type=int, default=0)
    ap.add_argument("--confirmed-only", action="store_true",
                    help="compare only frames with a confirmed entry on both sides")
    args = ap.parse_args()
    s1 = load(args.seat1_trace, confirmed_only=args.confirmed_only)
    s2 = load(args.seat2_trace, shift=args.shift_seat2, confirmed_only=args.confirmed_only)
    common = sorted(f for f in set(s1) & set(s2) if f >= args.start_frame)
    only1 = sorted(f for f in s1 if f >= args.start_frame and f not in s2)
    only2 = sorted(f for f in s2 if f >= args.start_frame and f not in s1)
    mism = [f for f in common if s1[f] != s2[f]]
    print(f"common frames >= {args.start_frame}: {len(common)}")
    print(f"only seat1: {len(only1)} first={only1[0] if only1 else None}")
    print(f"only seat2: {len(only2)} first={only2[0] if only2 else None}")
    print(f"in0/in1 mismatches: {len(mism)} first={mism[0] if mism else None} last={mism[-1] if mism else None}")
    if mism:
        f = mism[0]
        print(f"  first mismatch frame {f}: seat1 in0/in1={s1[f]} seat2 in0/in1={s2[f]}")
    if mism or only1 or only2 or not common:
        print("RESULT=FAIL")
        return 1
    print("RESULT=PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())
