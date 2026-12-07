import re

GEN = r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\vendor_unified\PS2Recomp\ps2xRuntime\src\runner\ps2_recompiled_functions.cpp"
TABLE_BASE = 0x2C8DB0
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
TABLE_BASE_FUNC = 0x100008

functions = []
header_re = re.compile(r"^// Address: 0x([0-9a-fA-F]{6}) - 0x([0-9a-fA-F]{6})$")
name_re = re.compile(r"^void (sub_[0-9A-Fa-f]{8}_0x[0-9a-fA-F]{6})\(")

with open(GEN, "r", encoding="utf-8", errors="replace") as f:
    pending_start = None
    pending_end = None
    for line in f:
        line = line.rstrip()
        m = header_re.match(line)
        if m:
            pending_start = int(m.group(1), 16)
            pending_end = int(m.group(2), 16)
            if len(functions) == 0 and pending_start == 0x1456A0:
                print(f"debug_header={line}")
            continue
        if pending_start == 0x1456A0 and "void sub_001456A0" in line:
            print(f"debug_name={line}")
        m = name_re.match(line)
        if m and pending_start is not None:
            functions.append((pending_start, pending_end, m.group(1)))
            pending_start = None
            pending_end = None

def containing(addr):
    for start, end, name in functions:
        if start <= addr < end:
            return start, end, name
    return None

print(f"parsed_functions={len(functions)}")
print("target -> containing generated function")
for target in TARGETS:
    info = containing(target)
    if info is None:
        print(f"0x{target:08X}: not found")
        continue
    start, end, name = info
    slot = (target - TABLE_BASE_FUNC) // 4
    entry_slot = (start - TABLE_BASE_FUNC) // 4
    print(f"0x{target:08X}: {name} range=0x{start:08X}-0x{end:08X} target_slot={slot} entry_slot={entry_slot}")
