import pathlib
import re
import sys

GEN = pathlib.Path("scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated")
TABLE = pathlib.Path("scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/register_functions.cpp")
FUNC = sys.argv[1] if len(sys.argv) > 1 else "sub_001FAFF0"
OUT = pathlib.Path("scratch/jumpin_gaps_%s.txt" % FUNC.lower())

part = GEN / "ps2_recompiled_functions_part_008.cpp"
lines = part.read_text(encoding="utf-8", errors="replace").splitlines()
start = None
for i, ln in enumerate(lines):
    if ln.startswith("// Function: ") and ln[len("// Function: "):] == FUNC:
        start = i
        break
if start is None:
    sys.exit("function not found in part_008")
end = start
for i in range(start + 1, len(lines)):
    if lines[i].startswith("// Function: "):
        end = i
        break
body = lines[start:end]
func_addrs = []
addr_re = re.compile(r"// (0x[0-9a-f]{6}): (0x[0-9a-f]+)\s+(\S+)")
for ln in body:
    m = addr_re.search(ln)
    if m:
        func_addrs.append((int(m.group(1), 16), m.group(2), m.group(3)))
print("func=%s body_lines=%d instr=%d range=0x%06x-0x%06x" % (
    FUNC, len(body), len(func_addrs), func_addrs[0][0], func_addrs[-1][0]))

covered = set()
tline_re = re.compile(r"g_ps2RecompiledFunctionTable\[(\d+)\] = (\w+); // (0x[0-9a-f]+)")
for ln in TABLE.read_text(encoding="utf-8", errors="replace").splitlines():
    m = tline_re.search(ln)
    if m:
        covered.add(int(m.group(3), 16))
print("table_rows=%d" % len(covered))

gaps = [a for (a, _w, _op) in func_addrs if a not in covered]
print("gaps_in_func=%d" % len(gaps))

tok_re = re.compile(r"(?:case|ctx->pc|branch_pc|0x|U)(0x[0-9A-Fa-f]{6})")
refcount = {}
jump_src = {}
imm_re = re.compile(r"(?:case |goto |li |lui |daddiu |addiu |ori |0x)(0x[0-9a-fA-F]{6})")
gapset = set(gaps)
for f in GEN.glob("ps2_recompiled_functions_part_*.cpp"):
    text = f.read_text(encoding="utf-8", errors="replace")
    for m in re.finditer(r"0x([0-9a-fA-F]{6})", text):
        v = int(m.group(1), 16)
        if v in gapset:
            refcount[v] = refcount.get(v, 0) + 1

runtime_evidence = {
    0x1FE6C0: "runtime capture A/B (main_capture_run_a/b.log)",
    0x1FB510: "diag128 candidate (confirmed_by_runtime_target=True)",
}
out = OUT.open("w", encoding="utf-8")
out.write("func=%s range=0x%06x-0x%06x gaps=%d\n" % (FUNC, func_addrs[0][0], func_addrs[-1][0], len(gaps)))
ranked = sorted(gaps, key=lambda a: (-(1 if a in runtime_evidence else 0), -refcount.get(a, 0), a))
for a in ranked:
    out.write("0x%06X refs=%d %s\n" % (a, refcount.get(a, 0), runtime_evidence.get(a, "")))
out.close()
top = ranked[:30]
print("top30:")
for a in top:
    print("0x%06X refs=%d %s" % (a, refcount.get(a, 0), runtime_evidence.get(a, "")))
