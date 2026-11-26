import re
from collections import Counter
from pathlib import Path

src = Path("scratch/ps2recomp_out_skip2/ps2_recompiled_functions.cpp")
out = Path("scratch/ps2recomp_handle_syscall_report.txt")
pat = re.compile(r"runtime->handleSyscall\(rdram, ctx, (0x[0-9a-fA-F]+)u?\);")
codes = Counter()
total = 0
with src.open("r", encoding="utf-8", errors="replace") as f:
    for line in f:
        m = pat.search(line)
        if m:
            total += 1
            codes[int(m.group(1), 16)] += 1
lines = [f"HANDLESYSCALL_TOTAL={total}", "HANDLESYSCALL_CODES"]
for code, count in codes.most_common(100):
    lines.append(f"0x{code:04x} {count}")
out.write_text("\n".join(lines) + "\n", encoding="utf-8")
print(out)
print(f"HANDLESYSCALL_TOTAL={total}")
