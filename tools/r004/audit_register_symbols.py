import re
import sys
from pathlib import Path

# Strengthened audit for dispatch registrations (reads LIVE vendor sources).
# usage: audit_register_symbols.py [candName1 [candName2 ...]]
MAIN = Path(r"S:\Documents\Kilo_Commons\HokutoConvert")
GEN = MAIN / r"scratch\vendor\PS2Recomp\ps2xRuntime\src\runner\generated"
REG = MAIN / r"scratch\vendor\PS2Recomp\ps2xRuntime\src\runner\register_functions.cpp"
BASE = 0x100008

header_re = re.compile(r"^void sub_([0-9A-Fa-f]+)_0x([0-9a-fA-F]+)\(")
instr_re = re.compile(r"^\s*// 0x([0-9a-fA-F]{1,8}): 0x")
case_re = re.compile(r"case 0x([0-9a-fA-F]{1,8})u: goto label_([0-9a-fA-F]{1,8});")
label_re = re.compile(r"^\s*label_([0-9a-fA-F]{1,8}):")
reg_re = re.compile(r"g_ps2RecompiledFunctionTable\[(\d+)\] = (sub_[0-9A-Fa-f]+_0x[0-9a-fA-F]+); // (0x[0-9a-fA-F]+)")

problems = []

def _scope(cur):
    if cur is None:
        return
    for addr, lab in cur["cases"]:
        if lab not in cur["labels"]:
            problems.append(f"CASE-SCOPE {cur['symbol']}: case 0x{addr:x} -> undefined label_{lab}")

instr_locs = set()
headers = []  # (base, symbol)
for part in GEN.glob("ps2_recompiled_functions_part_*.cpp"):
    text = part.read_text(encoding="utf-8", errors="replace")
    cur = None
    for line in text.splitlines():
        m = header_re.match(line)
        if m:
            _scope(cur)
            cur = {"base": int(m.group(2), 16),
                   "symbol": f"sub_{m.group(1)}_0x{m.group(2)}",
                   "labels": set(), "cases": []}
            headers.append((cur["base"], cur["symbol"]))
            continue
        m = instr_re.match(line)
        if m:
            instr_locs.add(int(m.group(1), 16))
            continue
        m = label_re.match(line)
        if m and cur is not None:
            try:
                cur["labels"].add(m.group(1))
            except ValueError:
                pass
            continue
        m = case_re.search(line)
        if m and cur is not None:
            cur["cases"].append((int(m.group(1), 16), m.group(2)))
    _scope(cur)

headers = sorted(set(headers))
hbases = [h[0] for h in headers]
symbol_bases = {sym: base for base, sym in headers}

def containing_base(addr):
    best = None
    for b in hbases:
        if b <= addr:
            best = b
        else:
            break
    return best

reg_by_addr = {}
slot_by_index = {}
addr_count = {}
with REG.open("r", encoding="utf-8", errors="replace") as f:
    for line in f:
        m = reg_re.search(line)
        if not m:
            continue
        slot = int(m.group(1)); sym = m.group(2); addr = int(m.group(3), 16)
        reg_by_addr.setdefault(addr, []).append((slot, sym))
        slot_by_index.setdefault(slot, []).append(addr)
        addr_count[addr] = addr_count.get(addr, 0) + 1

cand_names = sys.argv[1:] or ["r004_candidates_diag49.txt", "r004_candidates_diag50.txt"]
APPLY = {"REGISTER_BLOCK_ENTRY", "REGISTER_FUNC_START"}
applied = set()
for name in cand_names:
    p = MAIN / "runner_config/harvest" / name
    if not p.exists():
        p = MAIN / "scratch" / name
    if not p.exists():
        continue
    for line in p.read_text(encoding="utf-8", errors="replace").splitlines():
        m = re.search(r"^(0x[0-9a-fA-F]{1,8}).*verdict=(\w+)", line)
        if m and m.group(2) in APPLY:
            applied.add(int(m.group(1), 16))

missing = sorted(a for a in applied if a not in reg_by_addr)
for a in applied:
    if a % 4:
        problems.append(f"ALIGN addr=0x{a:x} not 4-byte")
    if a not in instr_locs:
        problems.append(f"NO-INSTR addr=0x{a:x} not a generated instruction boundary")
    cb = containing_base(a)
    nxt = next((b for b in hbases if b > a), None)
    if cb is None:
        problems.append(f"RANGE addr=0x{a:x} before first function")
    elif nxt is not None and not (cb <= a < nxt):
        problems.append(f"RANGE addr=0x{a:x} not in [0x{cb:x},0x{nxt:x})")
    for slot, sym in reg_by_addr.get(a, []):
        exp_slot = (a - BASE) // 4
        if slot != exp_slot:
            problems.append(f"SLOT addr=0x{a:x} slot={slot} expected={exp_slot}")
        sym_base = symbol_bases.get(sym)
        if sym_base is None:
            problems.append(f"NO-SYMBOL addr=0x{a:x} symbol={sym} not generated")
        elif cb is not None and sym_base != cb:
            problems.append(f"SYMBOL addr=0x{a:x} reg={sym}(0x{sym_base:x}) expected 0x{cb:x}")

for a, n in addr_count.items():
    if n > 1:
        problems.append(f"DUP-ADDR addr=0x{a:x} x{n}")
for slot, addrs in slot_by_index.items():
    if len(addrs) > 1:
        problems.append(f"SLOT-COLLISION slot={slot} " + ",".join(f"0x{x:x}" for x in sorted(set(addrs))) + f" x{len(addrs)}")

print(f"applied_candidates={len(applied)} not_in_register={len(missing)} "
      + ("(" + ",".join(f"0x{a:x}" for a in missing) + ")" if missing else ""))
for p in problems:
    print("PROBLEM " + p)
print(f"total_problems={len(problems)}")
