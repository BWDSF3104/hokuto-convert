import re
import sys
from pathlib import Path

MAIN = Path(r"S:\Documents\Kilo_Commons\HokutoConvert")
gen_dir = MAIN / "runner_sources/generated"
reg_path = MAIN / "runner_sources/runner/register_functions.cpp"
cand_name = sys.argv[1] if len(sys.argv) > 1 else "r004_candidates_diag49.txt"
cand = MAIN / "runner_config/harvest" / cand_name
if not cand.exists():
    cand = MAIN / "scratch" / cand_name

header_re = re.compile(r"^void sub_([0-9A-Fa-f]+)_0x([0-9a-fA-F]+)\(")
reg_re = re.compile(r"g_ps2RecompiledFunctionTable\[(\d+)\] = (sub_[0-9A-Fa-f]+_0x[0-9a-fA-F]+); // (0x[0-9a-fA-F]+)")

# Collect all function base addresses (entry) from generated headers across parts.
bases = set()
for part in gen_dir.glob("ps2_recompiled_functions_part_*.cpp"):
    for line in part.read_text(encoding="utf-8", errors="replace").splitlines():
        m = header_re.match(line)
        if m:
            bases.add(int(m.group(2), 16))
bases = sorted(bases)

# Applied candidate addrs.
APPLY = {"REGISTER_BLOCK_ENTRY", "REGISTER_FUNC_START"}
applied = []
for line in cand.read_text(encoding="utf-8", errors="replace").splitlines():
    m = re.search(r"^(0x[0-9a-fA-F]{1,8}).*verdict=(\w+)", line)
    if m and m.group(2) in APPLY:
        applied.append(int(m.group(1), 16))

# Register entries keyed by addr -> symbol.
reg_by_addr = {}
for line in reg_path.read_text(encoding="utf-8", errors="replace").splitlines():
    m = reg_re.search(line)
    if m:
        reg_by_addr[int(m.group(3), 16)] = m.group(2)

def containing(addr):
    best = None
    for b in bases:
        if b <= addr:
            best = b
        else:
            break
    return best

bad = 0
missing = 0
for a in applied:
    sym = reg_by_addr.get(a)
    if sym is None:
        missing += 1
        continue
    base = containing(a)
    # expected symbol name encodes the containing function base
    exp = f"sub_{base:06X}_0x{base:x}"
    # tolerate case/format: compare the base suffix
    mm = re.search(r"_0x([0-9a-fA-F]+)$", sym)
    sym_base = int(mm.group(1), 16) if mm else None
    if sym_base != base:
        bad += 1
        print(f"SYMBOL-MISMATCH addr=0x{a:x} reg={sym} expected_base=0x{base:x}")

print(f"applied_candidates={len(applied)} not_in_register={missing} symbol_mismatch={bad}")
