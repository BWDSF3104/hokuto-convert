import re

GEN = r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\vendor_unified\PS2Recomp\ps2xRuntime\src\runner\ps2_recompiled_functions.cpp"
REG = r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\vendor_unified\PS2Recomp\ps2xRuntime\src\runner\register_functions.cpp"
TABLE_BASE = 0x2C8DB0
TABLE_BASE_FUNC = 0x100008
TARGETS = [
    0x145CB0,
    0x145750,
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

header_re = re.compile(r"^// Address: 0x([0-9a-fA-F]{6}) - 0x([0-9a-fA-F]{6})$")
name_re = re.compile(r"^void (sub_[0-9A-Fa-f]{8}_0x[0-9a-fA-F]{6})\(")
reg_re = re.compile(r"g_ps2RecompiledFunctionTable\[(\d+)\]\s*=\s*(sub_[0-9A-Fa-f]{8}_0x[0-9a-fA-F]{6});\s*//\s*0x([0-9a-fA-F]{6})")
case_re = re.compile(r"case\s+0x([0-9a-fA-F]{6})u:\s*goto\s+label_([0-9a-fA-F]{6});")
label_re = re.compile(r"label_([0-9a-fA-F]{6}):")

functions = []
with open(GEN, "r", encoding="utf-8", errors="replace") as f:
    pending_start = None
    pending_end = None
    for line in f:
        line = line.rstrip()
        m = header_re.match(line)
        if m:
            pending_start = int(m.group(1), 16)
            pending_end = int(m.group(2), 16)
            continue
        m = name_re.match(line)
        if m and pending_start is not None:
            functions.append((pending_start, pending_end, m.group(1)))
            pending_start = None
            pending_end = None

registered = {}
with open(REG, "r", encoding="utf-8", errors="replace") as f:
    for line in f:
        m = reg_re.search(line)
        if m:
            registered[int(m.group(3), 16)] = (int(m.group(1)), m.group(2))

cases = {}
labels = set()
with open(GEN, "r", encoding="utf-8", errors="replace") as f:
    for line in f:
        m = case_re.search(line)
        if m:
            cases[int(m.group(1), 16)] = m.group(2)
        m = label_re.search(line)
        if m:
            labels.add(int(m.group(1), 16))

def containing(addr):
    for start, end, name in functions:
        if start <= addr < end:
            return start, end, name
    return None

print(f"parsed_functions={len(functions)}")
print(f"registered_count={len(registered)}")
print("target\tcontaining\ttarget_slot\tentry_slot\tregistered\tcase\tlabel\taction")
for target in TARGETS:
    info = containing(target)
    if info is None:
        print(f"0x{target:08X}\tnot found\t\t\t\t\t\t")
        continue
    start, end, name = info
    target_slot = (target - TABLE_BASE_FUNC) // 4
    entry_slot = (start - TABLE_BASE_FUNC) // 4
    reg = registered.get(target)
    reg_text = f"slot {reg[0]} -> {reg[1]}" if reg else "no"
    case_text = "yes" if target in cases else "no"
    label_text = "yes" if target in labels else "no"
    if reg and target in cases and target in labels:
        action = "ready"
    elif reg:
        action = "add generated case/label"
    elif target in cases and target in labels:
        action = "add register_functions entry"
    else:
        action = "add register_functions entry and generated case/label"
    print(f"0x{target:08X}\t{name}\t{target_slot}\t{entry_slot}\t{reg_text}\t{case_text}\t{label_text}\t{action}")
