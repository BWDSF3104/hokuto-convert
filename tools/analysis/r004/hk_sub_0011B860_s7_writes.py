from pathlib import Path

gen_path = Path(r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\ps2recomp_out_analyzer_jump_tables\ps2_recompiled_functions.cpp")
out_path = Path(r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\hk_sub_0011B860_s7_writes.txt")
func_name = "void sub_0011B860_0x11b860"
out = []
in_func = False
prev = []
with gen_path.open("r", encoding="utf-8", errors="ignore") as f:
    for line_no, line in enumerate(f, 1):
        stripped = line.strip()
        if stripped.startswith(func_name):
            in_func = True
        elif in_func and stripped.startswith("void sub_"):
            break
        if in_func:
            prev.append(line.rstrip())
            if len(prev) > 4:
                prev.pop(0)
            if "SET_GPR" in line and "ctx, 23" in line:
                out.append(f"line={line_no}")
                for context in prev:
                    out.append(f"  {context}")
                out.append("")
out_path.write_text("\n".join(out) + "\n", encoding="utf-8")
print(out_path)
