import re
import sys

GEN_PATH = r"scratch\r004_gen_diag41_combined_generated.cpp"
REG_PATH = r"scratch\vendor_unified\PS2Recomp\ps2xRuntime\src\runner\register_functions.cpp"
FUNC_RE = re.compile(r"^void (?P<name>[A-Za-z0-9_]+)\(uint8_t\* rdram, R5900Context\* ctx, PS2Runtime \*runtime\) \{\n")
TARGET_RE = re.compile(r"dispatchGuestBranch\(rdram, ctx, 0x([0-9a-fA-F]+)u")

if len(sys.argv) < 3:
    raise SystemExit("usage: r004_extract_current_function_targets_multi.py <output_path> <function_name> ...")

out_path = sys.argv[1]
wanted = sys.argv[2:]

with open(GEN_PATH, "r", encoding="utf-8", errors="replace") as f:
    lines = f.readlines()

starts = {}
for i, line in enumerate(lines):
    m = FUNC_RE.match(line)
    if m and m.group("name") in wanted:
        starts[m.group("name")] = i

ends = {}
for name, start in starts.items():
    end = len(lines)
    for j in range(start + 1, len(lines)):
        m = FUNC_RE.match(lines[j])
        if m:
            end = j
            break
    ends[name] = end

reg_addrs = set()
with open(REG_PATH, "r", encoding="utf-8", errors="replace") as f:
    for line in f:
        m = re.search(r"// 0x([0-9a-fA-F]+)", line)
        if m:
            reg_addrs.add(m.group(1).lower())

with open(out_path, "w", encoding="utf-8") as out:
    for name in wanted:
        if name not in starts:
            out.write(f"function={name} found=no\n")
            continue
        start = starts[name]
        end = ends[name]
        targets = []
        for line in lines[start:end]:
            m = TARGET_RE.search(line)
            if m:
                targets.append(m.group(1).lower())
        unique = []
        seen = set()
        for target in targets:
            if target not in seen:
                seen.add(target)
                unique.append(target)
        unregistered = [target for target in unique if target not in reg_addrs]
        out.write(f"function={name} found=yes line_start={start + 1} line_end={end} dispatch_targets={len(targets)} unique_targets={len(unique)} unregistered={len(unregistered)}\n")
        for target in unique:
            out.write(f"  0x{target} registered={'yes' if target in reg_addrs else 'no'}\n")

print(out_path)
