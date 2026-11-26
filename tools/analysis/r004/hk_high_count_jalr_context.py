import re
from pathlib import Path

stdout_path = Path(r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\ps2recomp_stdout_analyzer_jump_tables.txt")
gen_path = Path(r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\ps2recomp_out_analyzer_jump_tables\ps2_recompiled_functions.cpp")
out_path = Path(r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\hk_high_count_jalr_context.txt")

targets = {
    "sub_0011B860": set(),
    "sub_002C5250": set(),
}
for line in stdout_path.read_text(encoding="utf-8").splitlines():
    match = re.search(r"function=(sub_0011B860|sub_002C5250) addr=0x[0-9a-fA-F]+ - unresolved JR/JALR at ((?:0x[0-9a-fA-F]+)(?: 0x[0-9a-fA-F]+)*);", line)
    if match:
        func = match.group(1)
        for token in match.group(2).split():
            targets[func].add(int(token, 16))

out = []
for func, addrs in targets.items():
    out.append(f"FUNCTION {func} warning_addresses={len(addrs)}")

wanted = {addr for addrs in targets.values() for addr in addrs}
prev = []
with gen_path.open("r", encoding="utf-8", errors="ignore") as f:
    for line_no, line in enumerate(f, 1):
        prev.append(line.rstrip())
        if len(prev) > 6:
            prev.pop(0)
        for addr in wanted:
            if f"// 0x{addr:x}:" in line:
                out.append(f"addr=0x{addr:08x} line={line_no}")
                for context in prev:
                    out.append(f"  {context}")
                out.append("")
                break

out_path.write_text("\n".join(out) + "\n", encoding="utf-8")
print(out_path)
