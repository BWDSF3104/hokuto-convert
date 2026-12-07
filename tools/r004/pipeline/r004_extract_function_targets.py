import re
import sys

GEN_PATH = r"scratch\vendor_unified\PS2Recomp\ps2xRuntime\src\runner\ps2_recompiled_functions.cpp"
REG_PATH = r"scratch\vendor_unified\PS2Recomp\ps2xRuntime\src\runner\register_functions.cpp"

if len(sys.argv) < 3:
    raise SystemExit("usage: r004_extract_function_targets.py <function_name> <output_path>")

func_name = sys.argv[1]
out_path = sys.argv[2]

with open(GEN_PATH, "r", encoding="utf-8", errors="replace") as f:
    lines = f.readlines()

start = None
for i, line in enumerate(lines):
    if line.startswith(f"void {func_name}("):
        start = i
        break

if start is None:
    raise SystemExit(f"function not found: {func_name}")

end = None
for j in range(start + 1, len(lines)):
    if lines[j].startswith("void ") and lines[j].endswith("(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {\n"):
        end = j
        break

if end is None:
    end = len(lines)

target_re = re.compile(r"dispatchGuestBranch\(rdram, ctx, 0x([0-9a-fA-F]+)u")
targets = []
for line in lines[start:end]:
    m = target_re.search(line)
    if m:
        targets.append(m.group(1).lower())

reg_addrs = set()
with open(REG_PATH, "r", encoding="utf-8", errors="replace") as f:
    for line in f:
        m = re.search(r"// 0x([0-9a-fA-F]+)", line)
        if m:
            reg_addrs.add(m.group(1).lower())

unique = []
seen = set()
for target in targets:
    if target not in seen:
        seen.add(target)
        unique.append(target)

with open(out_path, "w", encoding="utf-8") as out:
    out.write(f"function={func_name}\n")
    out.write(f"line_start={start + 1}\n")
    out.write(f"line_end={end}\n")
    out.write(f"dispatch_targets={len(targets)}\n")
    out.write(f"unique_targets={len(unique)}\n")
    out.write("targets:\n")
    for target in unique:
        out.write(f"  0x{target} registered={'yes' if target in reg_addrs else 'no'}\n")

print(out_path)
