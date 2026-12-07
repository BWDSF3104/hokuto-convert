import re
from pathlib import Path

gen_dir = Path(r"scratch\vendor_unified\PS2Recomp\ps2xRuntime\src\runner\generated")
header_re = re.compile(r"^void (sub_[0-9A-Fa-f]+_0x[0-9a-fA-F]+)\(")
case_re = re.compile(r"case 0x([0-9a-fA-F]{1,8})u: goto label_([0-9a-fA-F]{1,8});")
label_re = re.compile(r"^\s*label_([0-9a-fA-F]{1,8}):")

problems = 0
for part in sorted(gen_dir.glob("ps2_recompiled_functions_part_*.cpp")):
    lines = part.read_text(encoding="utf-8", errors="replace").splitlines()
    cur = None  # (name, defined_labels set, cases list)
    funcs = []

    def flush():
        if cur is not None:
            funcs.append(cur)

    name = "PRE"
    labels = set()
    cases = []
    for i, line in enumerate(lines):
        m = header_re.match(line)
        if m:
            funcs.append((name, labels, cases))
            name = m.group(1)
            labels = set()
            cases = []
            continue
        m = label_re.match(line)
        if m:
            labels.add(m.group(1))
            continue
        m = case_re.search(line)
        if m:
            cases.append((int(m.group(1), 16), m.group(2)))
    funcs.append((name, labels, cases))

    for fname, labels, cases in funcs:
        for addr, lab in cases:
            if lab not in labels:
                problems += 1
                print(f"SCOPE-ERROR {part.name}: {fname}: case 0x{addr:x} -> undefined label_{lab}")

print(f"scope_problems={problems}")
