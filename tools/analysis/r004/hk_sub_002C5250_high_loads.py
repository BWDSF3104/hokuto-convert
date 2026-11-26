from pathlib import Path
import re

gen_path = Path(r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\ps2recomp_out_analyzer_jump_tables\ps2_recompiled_functions.cpp")
out_path = Path(r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\hk_sub_002C5250_high_loads.txt")
start = 2281553
end = 2285095
out = []
pat = re.compile(r"// (0x[0-9a-f]+): 0x[0-9a-f]+\s+(lw|sw|ld|sd)\s+(.*)")
with gen_path.open("r", encoding="utf-8", errors="ignore") as f:
    for line_no, line in enumerate(f, 1):
        if line_no < start:
            continue
        if line_no > end:
            break
        m = pat.search(line)
        if m:
            addr, mnem, rest = m.groups()
            if "0x8007" in rest or re.search(r"0x47[0-9A-Fa-f]{2}", rest):
                out.append(f"line={line_no} addr={addr} {mnem} {rest}")
out_path.write_text("\n".join(out) + "\n", encoding="utf-8")
print(out_path, len(out))
