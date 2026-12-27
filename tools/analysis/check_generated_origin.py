"""Compare a generated dir against the live import (vendor/new-ggpo).

Historical-source builds must not mix regen generated code with live
generated code unknowingly. This reports per-file hash equality for the
17 parts plus register_functions.cpp and ps2_recompiled_functions.cpp.
Usage:
  python tools/analysis/check_generated_origin.py <generated_dir> [--require-live]
Exit 0 when all compared files match (or when --require-live is absent and
differences are only reported); exit 1 when --require-live is given and any
compared file differs or is missing.
"""
import hashlib
import pathlib
import sys


def sha256(path: pathlib.Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main(argv):
    if len(argv) < 2 or len(argv) > 3:
        print("usage: check_generated_origin.py <generated_dir> [--require-live]", file=sys.stderr)
        return 2
    gen_dir = pathlib.Path(argv[1])
    require_live = len(argv) == 3 and argv[2] == "--require-live"
    root = pathlib.Path(__file__).resolve().parents[2]
    live_dir = root / "vendor" / "new-ggpo" / "PS2Recomp" / "ps2xRuntime" / "src" / "runner" / "generated"
    live_runner = root / "vendor" / "new-ggpo" / "PS2Recomp" / "ps2xRuntime" / "src" / "runner"
    targets = []
    for name in sorted(p.name for p in live_dir.glob("ps2_recompiled_functions_part_*.cpp")):
        targets.append((name, live_dir / name, gen_dir / name))
    for name in ("register_functions.cpp", "ps2_recompiled_functions.cpp"):
        targets.append((name, live_runner / name, gen_dir.parent / name))
    diffs = []
    for name, live, cand in targets:
        if not cand.exists():
            diffs.append(f"MISSING {name}")
        elif sha256(live) != sha256(cand):
            diffs.append(f"DIFF {name}")
    print(f"generated-origin: checked={len(targets)} diffs={len(diffs)}")
    for d in diffs:
        print(d)
    if require_live and diffs:
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
