#!/usr/bin/env python3
"""Mechanically insert PS2X_LABEL_HIT counters into the generated
sub_00270A50 function (gitignored build input, part_013). Idempotent;
--undo removes the inserted lines. Hand-editing generated code is
forbidden: this script is the only insertion path, so regeneration
simply requires re-running it.

Usage:
  python tools/analysis/patch_label_hit_270a50.py [--undo] [--check]
"""
import argparse
import re
import sys
from pathlib import Path

FUNC = "void sub_00270A50_0x270a50"
LABEL_RE = re.compile(r"^label_([0-9a-f]+):$")
INCLUDE_MARKER = '#include "../../lib/ps2_frame_prof.h" // label-hit probe (patch_label_hit_270a50.py)'


def find_target() -> Path:
    here = Path(__file__).resolve()
    for root in [here.parents[2], Path.cwd()]:
        p = root / "scratch" / "vendor_unified" / "PS2Recomp" / "ps2xRuntime" / \
            "src" / "runner" / "generated" / "ps2_recompiled_functions_part_013.cpp"
        if p.exists():
            return p
    raise SystemExit("target generated file not found")


def body_bounds(lines):
    start = next((i for i, ln in enumerate(lines) if ln.startswith(FUNC)), None)
    if start is None:
        raise SystemExit(f"{FUNC} not found")
    end = next((j for j in range(start + 1, len(lines)) if lines[j].startswith("void ")), len(lines))
    return start, end


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--undo", action="store_true")
    ap.add_argument("--check", action="store_true")
    args = ap.parse_args()
    target = find_target()
    lines = target.read_text(encoding="utf-8").split("\n")
    start, end = body_bounds(lines)

    if args.check:
        inserted = sum(1 for ln in lines[start:end] if "ps2FrameProf::labelHit(" in ln)
        print(f"labels patched in {FUNC}: {inserted} (include present: {INCLUDE_MARKER in lines})")
        return 0

    if args.undo:
        kept = [ln for ln in lines if "ps2FrameProf::labelHit(" not in ln and ln != INCLUDE_MARKER]
        target.write_text("\n".join(kept), encoding="utf-8")
        print(f"undone: removed labelHit inserts from {target}")
        return 0

    if INCLUDE_MARKER not in lines:
        idx = next((i for i, ln in enumerate(lines) if ln.startswith('#include "ps2_stubs.h"')), None)
        if idx is None:
            raise SystemExit('ps2_stubs.h include not found')
        lines.insert(idx + 1, INCLUDE_MARKER)
        start, end = body_bounds(lines)

    out = []
    inserted = 0
    for i, ln in enumerate(lines):
        out.append(ln)
        if start < i < end:
            m = LABEL_RE.match(ln)
            if m and "ps2FrameProf::labelHit(" not in lines[i + 1]:
                out.append(f"    ps2FrameProf::labelHit(0x{m.group(1)}u);")
                inserted += 1
    target.write_text("\n".join(out), encoding="utf-8")
    print(f"patched {inserted} labels in {FUNC} ({target})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
