GEN = r"scratch\r010_baseline_runner_generated\ps2_recompiled_functions.cpp"
REG = r"scratch\vendor_unified\PS2Recomp\ps2xRuntime\src\runner\register_functions.cpp"
TABLE_BASE_FUNC = 0x100008
TARGETS = [
    0x145550,
    0x1451B0,
    0x1450B0,
    0x144F50,
    0x144E40,
    0x144D30,
    0x144C20,
    0x144B10,
    0x144A00,
    0x144930,
    0x144840,
]

import re

header_re = re.compile(r"^// Address: 0x([0-9a-fA-F]{6}) - 0x([0-9a-fA-F]{6})$")
name_re = re.compile(r"^void (sub_[0-9A-Fa-f]{8}_0x[0-9a-fA-F]{6})\(")
reg_re = re.compile(r"g_ps2RecompiledFunctionTable\[(\d+)\]\s*=\s*(sub_[0-9A-Fa-f]{8}_0x[0-9a-fA-F]{6});\s*//\s*0x([0-9a-fA-F]{6})")
case_re = re.compile(r"case\s+0x([0-9a-fA-F]{6})u:\s*goto\s+label_([0-9a-fA-F]{6});")

functions = []
cur_start = None
cur_end = None
cur_name = None
cur_cases = []

with open(GEN, "r", encoding="utf-8", errors="replace") as f:
    for line in f:
        line = line.rstrip()
        m = header_re.match(line)
        if m:
            if cur_name is not None:
                functions.append((cur_start, cur_end, cur_name, cur_cases))
            cur_start = int(m.group(1), 16)
            cur_end = int(m.group(2), 16)
            cur_name = None
            cur_cases = []
            continue
        m = name_re.match(line)
        if m and cur_start is not None:
            cur_name = m.group(1)
            continue
        m = case_re.search(line)
        if m and cur_name is not None:
            cur_cases.append(int(m.group(1), 16))

if cur_name is not None:
    functions.append((cur_start, cur_end, cur_name, cur_cases))

registered = {}
with open(REG, "r", encoding="utf-8", errors="replace") as f:
    for line in f:
        m = reg_re.search(line)
        if m:
            registered[int(m.group(3), 16)] = (int(m.group(1)), m.group(2))

def containing(addr):
    for start, end, name, cases in functions:
        if start <= addr < end:
            return start, end, name, cases
    return None

print(f"parsed_functions={len(functions)}")
print(f"registered_count={len(registered)}")
for target in TARGETS:
    info = containing(target)
    if info is None:
        print(f"\n0x{target:06X}: not found")
        continue
    start, end, name, cases = info
    target_slot = (target - TABLE_BASE_FUNC) // 4
    reg = registered.get(target)
    lower_cases = sorted(c for c in cases if c < target)
    upper_cases = sorted(c for c in cases if c > target)
    nearest_lower = lower_cases[-1] if lower_cases else None
    nearest_upper = upper_cases[0] if upper_cases else None
    print(f"\n0x{target:06X}: {name} range=0x{start:06X}-0x{end:06X} target_slot={target_slot}")
    print(f"  registered: {'slot ' + str(reg[0]) + ' -> ' + reg[1] if reg else 'no'}")
    if nearest_lower is not None:
        print(f"  insert case after: case 0x{nearest_lower:06x}u: goto label_{nearest_lower:06x};")
    if nearest_upper is not None:
        print(f"  insert case before: case 0x{nearest_upper:06x}u: goto label_{nearest_upper:06x};")
    print(f"  register line: g_ps2RecompiledFunctionTable[{target_slot}] = {name}; // 0x{target:06x}")
    print(f"  generated case: case 0x{target:06x}u: goto label_{target:06x};")
    print(f"  generated label: label_{target:06x}:")
    print(f"  label insertion hint: before generated comment // 0x{target:06x}:")
