#!/usr/bin/env python3
"""Convert a confirmed-input trace to P1/P2 script-range files.

Trace format (one line per stepped frame):
    <ggpo_frame> <in0> <in1> <kind>
kind is "confirmed" (re-simulation, supersedes) or "forward" (fallback
for frames never re-simulated). Last confirmed entry per frame wins;
frames without a confirmed entry use the forward entry.

Output scripts use the LOCAL_PLAY / online script format:
    start:end@NAME[+NAME]|...
Masks are active-low: pressed bits are cleared in the 0xFFFF base.
Ranges are [start, end) in frame numbers.
"""
import argparse
import sys

BUTTON_BITS = [
    ("SELECT", 0x0001), ("L3", 0x0002), ("R3", 0x0004), ("START", 0x0008),
    ("UP", 0x0010), ("RIGHT", 0x0020), ("DOWN", 0x0040), ("LEFT", 0x0080),
    ("L2", 0x0100), ("R2", 0x0200), ("L1", 0x0400), ("R1", 0x0800),
    ("TRIANGLE", 0x1000), ("CIRCLE", 0x2000), ("CROSS", 0x4000),
    ("SQUARE", 0x8000),
]


def pressed_names(mask: int) -> list[str]:
    pressed = (~mask) & 0xFFFF
    return [name for name, bit in BUTTON_BITS if pressed & bit]


def ranges_for(frames: dict[int, int]) -> str:
    """frames: frame -> mask. Build start:end@NAMES ranges."""
    parts = []
    ordered = sorted(frames)
    start = None
    prev_names = None
    prev_frame = None
    for frame in ordered:
        names = pressed_names(frames[frame])
        if not names:
            if start is not None:
                parts.append(f"{start}:{prev_frame + 1}@{'+'.join(prev_names)}")
                start = None
                prev_names = None
            prev_frame = frame
            continue
        if start is None or names != prev_names or frame != prev_frame + 1:
            if start is not None:
                parts.append(f"{start}:{prev_frame + 1}@{'+'.join(prev_names)}")
            start = frame
            prev_names = names
        prev_frame = frame
    if start is not None:
        parts.append(f"{start}:{prev_frame + 1}@{'+'.join(prev_names)}")
    return "|".join(parts)


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("-Trace", required=True, help="confirmed-input trace file")
    ap.add_argument("-P1Out", required=True, help="P1 script output path")
    ap.add_argument("-P2Out", required=True, help="P2 script output path")
    ap.add_argument("-Offset", type=int, default=0,
                    help="frame offset added to trace frames (GGPO frame -> local frame)")
    ap.add_argument("-BaseP1", default=None, help="base script file for frames below Offset")
    ap.add_argument("-BaseP2", default=None, help="base script file for frames below Offset")
    args = ap.parse_args()

    forward: dict[int, tuple[int, int]] = {}
    confirmed: dict[int, tuple[int, int]] = {}
    with open(args.Trace, encoding="utf-8") as fh:
        for line in fh:
            parts = line.split()
            if len(parts) != 4:
                continue
            frame, in0, in1, kind = int(parts[0]), int(parts[1]), int(parts[2]), parts[3]
            if kind == "confirmed":
                confirmed[frame] = (in0, in1)
            elif kind == "forward":
                forward.setdefault(frame, (in0, in1))

    merged = dict(forward)
    merged.update(confirmed)
    p1 = {f + args.Offset: v[0] for f, v in merged.items()}
    p2 = {f + args.Offset: v[1] for f, v in merged.items()}
    # Pre-session frames (< Offset) come from the base mash scripts,
    # clipped to the Offset boundary.
    def clip_base(path: str) -> str:
        if not path:
            return ""
        kept = []
        for item in open(path, encoding="utf-8").read().strip().split("|"):
            if not item:
                continue
            head, _, _ = item.partition("@")
            try:
                st, en = (int(x) for x in head.split(":"))
            except ValueError:
                continue
            if en <= args.Offset:
                kept.append(item)
        return "|".join(kept)
    p1_text = "|".join([t for t in (clip_base(args.BaseP1), ranges_for(p1)) if t])
    p2_text = "|".join([t for t in (clip_base(args.BaseP2), ranges_for(p2)) if t])
    with open(args.P1Out, "w", encoding="utf-8") as fh:
        fh.write(p1_text)
    with open(args.P2Out, "w", encoding="utf-8") as fh:
        fh.write(p2_text)
    print(f"frames={len(merged)} confirmed={len(confirmed)} forward_only={len(merged) - len(confirmed)} offset={args.Offset}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
