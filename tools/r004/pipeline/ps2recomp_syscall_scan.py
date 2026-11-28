import re
from collections import Counter
from pathlib import Path

src = Path("scratch/ps2recomp_out_skip2/ps2_recompiled_functions.cpp")
out = Path("scratch/ps2recomp_syscall_scan_report.txt")

syscall_total = 0
codes = Counter()
prev_addiu = None
line_re = re.compile(r"//\s*0x([0-9a-fA-F]+):\s*(?:0x)?([0-9a-fA-F]+)\s+(\S+)\s*(.*)")

with src.open("r", encoding="utf-8", errors="replace") as f:
    for line in f:
        m = line_re.search(line)
        if not m:
            continue
        addr = int(m.group(1), 16)
        raw = int(m.group(2), 16)
        mnem = m.group(3)
        rest = m.group(4).strip()
        if mnem == "addiu" and "$v0" in rest and "$zero" in rest:
            imm = re.search(r"0x([0-9a-fA-F]+)|(\d+)", rest)
            if imm:
                prev_addiu = int(imm.group(1) or imm.group(2), 0) & 0xFFFF
        elif mnem == "syscall":
            syscall_total += 1
            codes[prev_addiu if prev_addiu is not None else "unknown"] += 1
        elif mnem not in {"nop", "addiu", "syscall"}:
            prev_addiu = None

lines = [f"SYSCALL_TOTAL={syscall_total}", "SYSCALL_CODES"]
for code, count in codes.most_common(100):
    if isinstance(code, int):
        lines.append(f"0x{code:04x} {count}")
    else:
        lines.append(f"{code} {count}")
out.write_text("\n".join(lines) + "\n", encoding="utf-8")
print(out)
print(f"SYSCALL_TOTAL={syscall_total}")
