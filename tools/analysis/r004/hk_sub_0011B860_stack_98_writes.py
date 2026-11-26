from pathlib import Path
import re

gen_path = Path(r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\ps2recomp_out_analyzer_jump_tables\ps2_recompiled_functions.cpp")
out_path = Path(r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\hk_sub_0011B860_stack_98_writes.txt")
start = 106461
out = []
next_func = None
with gen_path.open("r", encoding="utf-8", errors="ignore") as f:
    for line_no, line in enumerate(f, 1):
        if line_no < start:
            continue
        if line_no > start and line.startswith("void sub_"):
            next_func = (line_no, line.strip())
            break
        if "ADD32(GPR_U32(ctx, 29), 152)" in line:
            out.append(f"line={line_no} {line.strip()}")
out_path.write_text("\n".join(out) + "\n" + f"next_func={next_func}\n", encoding="utf-8")
print(out_path)
