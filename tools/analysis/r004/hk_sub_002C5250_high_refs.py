from pathlib import Path
import re

gen_path = Path(r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\ps2recomp_out_analyzer_jump_tables\ps2_recompiled_functions.cpp")
out_path = Path(r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\hk_sub_002C5250_high_refs.txt")
start = 2281553
end = 2285096
out = []
with gen_path.open("r", encoding="utf-8", errors="ignore") as f:
    for line_no, line in enumerate(f, 1):
        if line_no < start:
            continue
        if line_no >= end:
            break
        if "0x8007" in line or "ADD32(GPR_U32(ctx, 8), 18352)" in line or "ADD32(GPR_U32(ctx, 2), 18" in line or "ADD32(GPR_U32(ctx, 3), 18" in line:
            out.append(f"line={line_no} {line.strip()}")
out_path.write_text("\n".join(out) + "\n", encoding="utf-8")
print(out_path)
