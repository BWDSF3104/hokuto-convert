import re
from collections import defaultdict
from pathlib import Path

src = Path(r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\ps2recomp_stdout_analyzer_jump_tables.txt")
dst = Path(r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\hk_jump_warnings_summary.txt")

text = src.read_text(encoding="utf-8", errors="ignore")
text = re.sub(r"\x1b\[[0-9;]*m", "", text)
rows = []
for m in re.finditer(r"\[warning\] control-flow function=(\S+) addr=(0x[0-9a-fA-F]+) - unresolved JR/JALR at ([^;]+); promoted (\d+) fallback entries", text):
    func = m.group(1)
    addr = int(m.group(2), 16)
    targets = [int(x, 16) for x in re.findall(r"0x[0-9a-fA-F]+", m.group(3))]
    promoted = int(m.group(4))
    rows.append((func, addr, targets, promoted))

by_func = defaultdict(lambda: [0, 0, []])
for func, addr, targets, promoted in rows:
    by_func[func][0] += 1
    by_func[func][1] += promoted
    by_func[func][2].append((addr, targets))

lines = [f"TOTAL_WARNING_ROWS={len(rows)}", "BY_FUNC"]
for func, (count, promoted, items) in sorted(by_func.items(), key=lambda kv: (-kv[1][1], -kv[1][0], kv[0])):
    lines.append(f"{func} warnings={count} promoted={promoted}")
    for addr, targets in sorted(items):
        target_text = " ".join(f"0x{t:08X}" for t in targets)
        lines.append(f"  addr=0x{addr:08X} targets={target_text}")

dst.write_text("\n".join(lines) + "\n", encoding="utf-8")
print(dst)
