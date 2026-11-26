import re
import sys
from collections import Counter
from pathlib import Path

src = Path(sys.argv[1] if len(sys.argv) > 1 else "scratch/ps2recomp_stdout.txt")
out = Path(sys.argv[2] if len(sys.argv) > 2 else "scratch/ps2recomp_report_summary.txt")
text = src.read_text(encoding="utf-8", errors="replace")

lines = text.splitlines()
unhandled = Counter()
unknown_mmi = Counter()
functions = Counter()
raw_opcodes = Counter()
patterns = [
    (r"Unhandled opcode: (0x[0-9a-fA-F]+)", "opcode"),
    (r"Unhandled SPECIAL instruction: (0x[0-9a-fA-F]+)", "SPECIAL"),
    (r"Unhandled REGIMM instruction: (0x[0-9a-fA-F]+)", "REGIMM"),
    (r"Unhandled COP0 instruction format: (0x[0-9a-fA-F]+)", "COP0"),
    (r"Unhandled FPU instruction: format (0x[0-9a-fA-F]+), function (0x[0-9a-fA-F]+)", "FPU"),
    (r"Unhandled FPU\.W instruction: function (0x[0-9a-fA-F]+)", "FPU.W"),
    (r"Unhandled COP2 format: (0x[0-9a-fA-F]+)", "COP2"),
    (r"Unhandled MMI instruction: function (0x[0-9a-fA-F]+)", "MMI"),
]

for line in lines:
    m = re.search(r"Unknown MMI function: ([0-9a-fA-F]+)", line)
    if m:
        unknown_mmi[m.group(1)] += 1
    m = re.search(r"function=(\S+) addr=(0x[0-9a-fA-F]+) - (.*)", line)
    if m:
        functions[m.group(1)] += 1
        detail = m.group(3)
        raw = re.search(r"raw=(0x[0-9a-fA-F]+)", detail)
        if raw:
            raw_opcodes[raw.group(1)] += 1
        for pat, label in patterns:
            mm = re.search(pat, detail)
            if mm:
                unhandled[label + " " + " ".join(mm.groups())] += 1
                break
        else:
            unhandled[detail] += 1

lines_out = []
lines_out.append(f"TOTAL_LINES={len(lines)}")
lines_out.append(f"UNHANDLED_TOTAL={sum(unhandled.values())}")
lines_out.append(f"UNHANDLED_UNIQUE_FUNCTIONS={len(functions)}")
lines_out.append(f"UNKNOWN_MMI_TOTAL={sum(unknown_mmi.values())}")
lines_out.append("FUNCTIONS_WITH_UNHANDLED")
for fn, count in functions.most_common(80):
    lines_out.append(f"{fn} {count}")
lines_out.append("UNHANDLED_CATEGORIES")
for label, count in unhandled.most_common(80):
    lines_out.append(f"{label} {count}")
lines_out.append("UNKNOWN_MMI_FUNCS")
for label, count in unknown_mmi.most_common(80):
    lines_out.append(f"0x{label} {count}")
lines_out.append("RAW_REPEATED")
for label, count in raw_opcodes.most_common(40):
    lines_out.append(f"{label} {count}")

out.write_text("\n".join(lines_out) + "\n", encoding="utf-8")
print(out)
print(f"UNHANDLED_TOTAL={sum(unhandled.values())}")
