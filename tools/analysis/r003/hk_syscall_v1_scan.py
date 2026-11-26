import re
from collections import Counter
from pathlib import Path

src = Path(r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\ps2recomp_out_analyzer_jump_tables\ps2_recompiled_functions.cpp")
dst = Path(r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\hk_syscall_v1_candidates.txt")

syscall_re = re.compile(r"// (0x[0-9a-fA-F]+): 0x[0-9a-fA-F]+  syscall")
v1_re = re.compile(r"SET_GPR_S32\(ctx, 3, \(int32_t\)ADD32\(GPR_U32\(ctx, 0\), (\d+)\)\)")
v1_lui_re = re.compile(r"SET_GPR_S32\(ctx, 3, \(int32_t\)\(\(uint32_t\)(\d+) << 16\)\)")
v1_add_re = re.compile(r"SET_GPR_S32\(ctx, 3, \(int32_t\)ADD32\(GPR_U32\(ctx, 3\), (\d+)\)\)")

lines = src.read_text(encoding="utf-8", errors="ignore").splitlines()
rows = []
for i, line in enumerate(lines):
    m = syscall_re.search(line)
    if not m:
        continue
    addr = int(m.group(1), 16)
    v1 = None
    for j in range(i - 1, max(-1, i - 20), -1):
        mm = v1_re.search(lines[j])
        if mm:
            v1 = int(mm.group(1))
            break
        mm = v1_add_re.search(lines[j])
        if mm:
            v1 = int(mm.group(1))
            break
        mm = v1_lui_re.search(lines[j])
        if mm:
            v1 = int(mm.group(1)) << 16
            break
    rows.append((addr, v1))

counts = Counter(v for _, v in rows)
out = [f"TOTAL_SYSCALLS={len(rows)}", "V1_COUNTS"]
for v, c in counts.most_common():
    out.append(f"v1={v if v is not None else 'unknown'} count={c}")
out.append("SYSCALLS")
for addr, v in rows:
    out.append(f"addr=0x{addr:08X} v1={v if v is not None else 'unknown'}")
dst.write_text("\n".join(out) + "\n", encoding="utf-8")
print(dst)
