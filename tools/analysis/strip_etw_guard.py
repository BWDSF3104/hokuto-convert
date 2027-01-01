"""Remove ps2Etw::FunctionGuard lines from generated parts (ETW phase 2
emission). Guards are inert when PS2X_ETW is off, but they require the
ps2_etw.h include that the live parts' preamble does not carry. Mirrors
strip_label_hit.py. Usage:
    python tools/analysis/strip_etw_guard.py <generated_dir>
"""
import sys
from pathlib import Path

total = 0
for path in sorted(Path(sys.argv[1]).glob("ps2_recompiled_functions_part_*.cpp")):
    lines = path.read_text(errors="replace").split("\n")
    kept = [ln for ln in lines
            if "const ps2Etw::FunctionGuard etwGuard" not in ln
            and ln.strip() != '#include "ps2_etw.h"']
    # Per-PC direct-call timing (084b667) references ps2FrameProf, which the
    # combined preamble does not include; live parts predate that emission.
    # ps2_frame_prof.h lives in ps2xRuntime/src/lib, which is not on the
    # ps2EntryRunner include path; use a path relative to generated/.
    if any("ps2FrameProf::" in ln for ln in kept) and not any(
            'ps2_frame_prof.h"' in ln for ln in kept):
        for i, ln in enumerate(kept):
            if ln.strip() == '#include "ps2_runtime.h"':
                kept.insert(i + 1, '#include "../../lib/ps2_frame_prof.h"')
                break
    total += len(lines) - len(kept)
    path.write_text("\n".join(kept), encoding="utf-8", newline="\n")
print(f"etw guard lines removed={total}")
