import re
import sys

SKIP_PATH = r"scratch\ps2recomp_out_skip\ps2_recompiled_functions.cpp"
REG_PATH = r"scratch\vendor_unified\PS2Recomp\ps2xRuntime\src\runner\register_functions.cpp"

FUNC_RE = re.compile(r"^void (?P<name>[A-Za-z0-9_]+)\(uint8_t\* rdram, R5900Context\* ctx, PS2Runtime \*runtime\) \{\n")
TARGET_RE = re.compile(r"dispatchGuestBranch\(rdram, ctx, 0x([0-9a-fA-F]+)u")

if len(sys.argv) < 3:
    raise SystemExit("usage: r004_extract_skip_function_targets.py <output_path> <function_name> ...")

out_path = sys.argv[1]
wanted = set(sys.argv[2:])

with open(SKIP_PATH, "r", encoding="utf-8", errors="replace") as f:
    lines = f.readlines()

blocks = {}
i = 0
while i < len(lines):
    m = FUNC_RE.match(lines[i])
    if not m:
        i += 1
        continue
    name = m.group("name")
    start = i
    j = i + 1
    while j < len(lines):
        if FUNC_RE.match(lines[j]):
            break
        j += 1
    if name in wanted:
        blocks[name] = lines[start:j]
    i = j

reg_addrs = set()
with open(REG_PATH, "r", encoding="utf-8", errors="replace") as f:
    for line in f:
        m = re.search(r"// 0x([0-9a-fA-F]+)", line)
        if m:
            reg_addrs.add(m.group(1).lower())

with open(out_path, "w", encoding="utf-8") as out:
    for name in sys.argv[2:]:
        block = blocks.get(name)
        if block is None:
            out.write(f"function={name} found=no\n")
            continue
        targets = []
        for line in block:
            m = TARGET_RE.search(line)
            if m:
                targets.append(m.group(1).lower())
        unique = []
        seen = set()
        for target in targets:
            if target not in seen:
                seen.add(target)
                unique.append(target)
        out.write(f"function={name} found=yes dispatch_targets={len(targets)} unique_targets={len(unique)} unregistered={sum(1 for target in unique if target not in reg_addrs)}\n")
        for target in unique:
            out.write(f"  0x{target} registered={'yes' if target in reg_addrs else 'no'}\n")

print(out_path)
