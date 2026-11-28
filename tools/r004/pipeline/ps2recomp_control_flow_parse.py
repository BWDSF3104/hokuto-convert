import re
import sys
from collections import Counter
from pathlib import Path

src = Path(sys.argv[1] if len(sys.argv) > 1 else "scratch/ps2recomp_stdout_skip2.txt")
out = Path(sys.argv[2] if len(sys.argv) > 2 else "scratch/ps2recomp_control_flow_summary.txt")
pat = re.compile(r"function=(\S+) addr=(0x[0-9a-fA-F]+) - unresolved JR/JALR at ([^;]+); promoted (\d+) fallback entries")
functions = Counter()
addresses = Counter()
promoted = Counter()
total_warnings = 0
total_promoted = 0
with src.open("r", encoding="utf-8", errors="replace") as f:
    for line in f:
        m = pat.search(line)
        if not m:
            continue
        total_warnings += 1
        func = m.group(1)
        functions[func] += 1
        for addr in m.group(3).split():
            addresses[addr] += 1
        p = int(m.group(4))
        promoted[func] += p
        total_promoted += p

lines = [
    f"TOTAL_WARNINGS={total_warnings}",
    f"TOTAL_PROMOTED={total_promoted}",
    f"UNIQUE_FUNCTIONS={len(functions)}",
    f"UNIQUE_ADDRESSES={len(addresses)}",
    "TOP_FUNCTIONS_BY_PROMOTED",
]
for func, p in promoted.most_common(30):
    lines.append(f"{func} promoted={p} warnings={functions[func]}")
lines.append("TOP_FUNCTIONS_BY_WARNINGS")
for func, c in functions.most_common(30):
    lines.append(f"{func} warnings={c} promoted={promoted[func]}")
out.write_text("\n".join(lines) + "\n", encoding="utf-8")
print(out)
print(f"TOTAL_WARNINGS={total_warnings} TOTAL_PROMOTED={total_promoted}")
