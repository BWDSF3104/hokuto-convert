from pathlib import Path
import re

gen_path = Path(r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\ps2recomp_out_analyzer_jump_tables\ps2_recompiled_functions.cpp")
out_path = Path(r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\hk_sub_00104548_syscall_constants.txt")
start = 14496
end = 22205
out = []
last_addiu = None
with gen_path.open("r", encoding="utf-8", errors="ignore") as f:
    for line_no, line in enumerate(f, 1):
        if line_no < start:
            continue
        if line_no >= end:
            break
        m = re.search(r"// (0x[0-9a-f]+): .*addiu\s+\$a2, \$zero, (0x[0-9a-f]+)", line)
        if m:
            last_addiu = (line_no, m.group(1), int(m.group(2), 16))
        m = re.search(r"// (0x[0-9a-f]+): .*jalr\s+\$v1", line)
        if m and last_addiu:
            out.append(f"jalr={m.group(1)} line={line_no} a2={last_addiu[2]:#x} a2_line={last_addiu[0]} a2_pc={last_addiu[1]}")
out_path.write_text("\n".join(out) + "\n", encoding="utf-8")
print(out_path)
