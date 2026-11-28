import re
from pathlib import Path

src = Path(r"scratch\r004_dispatch_candidates.txt")
dst = Path(r"scratch\r004_candidates_diag49.txt")

# Newly confirmed runtime blocker(s) from diag47 run88 harvest.
# 0x2000d0: scheduler missing-target pc, branch_pc=0x281124 (static jump-table dispatcher),
# located in part_008 sub_001FAFF0_0x1faff0 as a fall-through block entry (addiu $sp prologue).
extra = ["0x002000d0 verdict=REGISTER_BLOCK_ENTRY"]

lines = src.read_text(encoding="utf-8", errors="replace").splitlines()
have = set()
for ln in lines:
    m = re.search(r"^(0x[0-9a-fA-F]{1,8})\b", ln)
    if m:
        have.add(int(m.group(1), 16))

added = 0
for e in extra:
    a = int(e.split()[0], 16)
    if a in have:
        continue
    lines.append(e)
    added += 1

dst.write_text("\n".join(lines) + "\n", encoding="utf-8")
print(f"src_lines={len(src.read_text(encoding='utf-8', errors='replace').splitlines())} added={added} dst={dst}")
