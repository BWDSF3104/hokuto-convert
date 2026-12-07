import re, pathlib

gen = pathlib.Path("scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated")
reg = pathlib.Path("scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/register_functions.cpp")

registered = set()
for line in reg.read_text(encoding="utf-8", errors="replace").splitlines():
    m = re.search(r"// 0x([0-9a-fA-F]{6})\s*$", line)
    if m:
        registered.add(int(m.group(1), 16))

lo, hi = 0x1FAFF0, 0x200220
stubs = []
for part in sorted(gen.glob("ps2_recompiled_functions_part_*.cpp")):
    for line in part.read_text(encoding="utf-8", errors="replace").splitlines():
        m = re.match(r"\s*// 0x([0-9a-fA-F]{6}): 0x3e00008\s+jr\s+\$ra", line)
        if m:
            a = int(m.group(1), 16)
            if lo <= a < hi:
                stubs.append((a, part.name))

unreg = [(a, p) for a, p in stubs if a not in registered]
print(f"range=0x{lo:x}-0x{hi:x}")
print(f"return_stubs_in_range={len(stubs)}")
print(f"registered={len(stubs) - len(unreg)}")
print(f"unregistered={len(unreg)}")
targets = [0x1FB510, 0x1FB290, 0x1FB180, 0x1FD3F0, 0x1FCEE0, 0x1FE7F0, 0x1FD820]
print("applied_chain_in_stubs=" + ",".join(f"0x{t:x}" for t in targets if any(a == t for a, _ in stubs)))
for a, p in unreg[:80]:
    print(f"UNREG 0x{a:06x} {p}")
