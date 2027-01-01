#!/usr/bin/env python3
"""Verify sent vs locally-applied input lag on both seats.

Parses [ggpo:seat] lines (forward path only) in log order and
requires sent[i] == local_slot[i + delay] for every i, where the
local slot is in0 for seat1 and in1 for seat2. GGPO FrameDelay
makes the local application lag the submission by exactly `delay`
frames on both seats; a different lag (e.g. 0 or 1) fails.

Usage: check_seat_lag.py --delay 8 seat1_err.log seat2_err.log
Exit 0 when both seats match exactly; exit 1 otherwise.
"""
import argparse
import re
import sys

SEAT_RE = re.compile(r"\[ggpo:seat\] frame=(\d+) seat=(\d+) sent=0x(\w+) in0=0x(\w+) in1=0x(\w+)")


def parse(path):
    entries = []
    with open(path, encoding="utf-8", errors="replace") as fh:
        for line in fh:
            m = SEAT_RE.search(line)
            if m:
                entries.append((int(m.group(2)), int(m.group(3), 16), int(m.group(4), 16), int(m.group(5), 16)))
    return entries


def check(entries, delay):
    if not entries:
        return 0, "no entries"
    seat = entries[0][0]
    slot = 2 if seat == 1 else 3  # in0 for seat1, in1 for seat2
    bad = [i for i in range(len(entries) - delay) if entries[i][1] != entries[i + delay][slot]]
    same_index = sum(1 for e in entries if e[1] == e[slot])
    return bad, f"seat={seat} entries={len(entries)} same-index={same_index} lag-{delay}-bad={len(bad)} first_bad={bad[0] if bad else None}"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--delay", type=int, required=True)
    ap.add_argument("logs", nargs="+")
    args = ap.parse_args()
    rc = 0
    for path in args.logs:
        bad, info = check(parse(path), args.delay)
        print(f"{path}: {info}")
        if bad:
            rc = 1
    print("RESULT=" + ("FAIL" if rc else "PASS"))
    return rc


if __name__ == "__main__":
    sys.exit(main())
