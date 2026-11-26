import re
from collections import Counter, defaultdict
from pathlib import Path

ROOT = Path(r"S:\Documents\Kilo_Commons\HokutoConvert")
STDOUT = ROOT / "scratch" / "ps2recomp_stdout_analyzer_jump_tables.txt"
GEN = ROOT / "scratch" / "ps2recomp_out_analyzer_jump_tables" / "ps2_recompiled_functions.cpp"
OUT = ROOT / "scratch" / "hk_jump_warning_classification.txt"

warning_re = re.compile(
    r"\[warning\] control-flow function=(\S+) addr=(0x[0-9A-Fa-f]+) - unresolved JR/JALR at (0x[0-9A-Fa-f]+(?: 0x[0-9A-Fa-f]+)*); promoted (\d+) fallback entr"
)
comment_re = re.compile(r"// 0x([0-9a-fA-F]+): 0x([0-9a-fA-F]+)\s+(.*)")
dispatch_re = re.compile(r"dispatchGuestBranch\([^)]*GuestBranchKind::(\w+), \"(\w+)\"")
jump_target_re = re.compile(r"const uint32_t jumpTarget = GPR_U32\(ctx, (\d+)\);")

warnings = []
with STDOUT.open("r", encoding="utf-8", errors="replace") as f:
    for line in f:
        m = warning_re.search(line)
        if not m:
            continue
        func = m.group(1)
        first_addr = int(m.group(2), 16)
        addrs = [int(x, 16) for x in re.findall(r"0x[0-9A-Fa-f]+", m.group(3))]
        promoted = int(m.group(4))
        warnings.append((func, first_addr, addrs, promoted))

unique = {}
for func, first_addr, addrs, promoted in warnings:
    for addr in addrs:
        unique.setdefault(addr, {"funcs": set(), "promoted": set()})
        unique[addr]["funcs"].add(func)
        unique[addr]["promoted"].add(promoted)

warning_addrs = set(unique)
records = {}
current_func = "unknown"
with GEN.open("r", encoding="utf-8", errors="replace") as f:
    lines = f.readlines()

for i, line in enumerate(lines):
    m = re.search(r"^// Function: (\S+)", line)
    if m:
        current_func = m.group(1)
    m = comment_re.search(line)
    if not m:
        continue
    addr = int(m.group(1), 16)
    if addr not in warning_addrs:
        continue
    comment = line.strip()
    mnemonic = m.group(3).split()[0] if m.group(3) else ""
    kind = ""
    op = ""
    jump_reg = ""
    return_addr = ""
    for j in range(i, min(len(lines), i + 45)):
        dm = dispatch_re.search(lines[j])
        if dm:
            kind = dm.group(1)
            op = dm.group(2)
        jm = jump_target_re.search(lines[j])
        if jm:
            jump_reg = jm.group(1)
        rm = re.search(r"SET_GPR_U32\(ctx, 31, (0x[0-9A-Fa-f]+)u\)", lines[j])
        if rm:
            return_addr = rm.group(1)
        if kind and jump_reg:
            break
    records[addr] = {
        "addr": addr,
        "comment": comment,
        "mnemonic": mnemonic,
        "kind": kind,
        "op": op,
        "jump_reg": jump_reg,
        "return_addr": return_addr,
        "funcs": sorted(unique[addr]["funcs"]),
        "promoted": sorted(unique[addr]["promoted"]),
    }

by_mnemonic = Counter(r["mnemonic"] for r in records.values())
by_kind = Counter(r["kind"] or "none" for r in records.values())
by_op = Counter(r["op"] or "none" for r in records.values())
by_func = Counter()
for func, first_addr, addrs, promoted in warnings:
    by_func[func] += len(addrs)

with OUT.open("w", encoding="utf-8") as out:
    out.write("R004 jump warning classification\n")
    out.write(f"STDOUT={STDOUT}\nGEN={GEN}\n")
    out.write(
        f"WARNING_ROWS={len(warnings)}\nUNIQUE_FUNCTIONS={len({w[0] for w in warnings})}\n"
        f"UNIQUE_INDIRECT_JUMP_ADDRESSES={len(unique)}\nMATCHED_GENERATED_COMMENTS={len(records)}\n"
    )
    out.write("NOTE=warning lists all indirect JR/JALR instruction addresses in the function, not jump targets.\n")
    out.write("\nBY_MNEMONIC\n")
    for k, v in by_mnemonic.most_common():
        out.write(f"{k or '<none>'}: {v}\n")
    out.write("\nBY_KIND\n")
    for k, v in by_kind.most_common():
        out.write(f"{k}: {v}\n")
    out.write("\nBY_OP\n")
    for k, v in by_op.most_common():
        out.write(f"{k}: {v}\n")
    out.write("\nBY_FUNCTION_INDIRECT_JUMP_COUNT\n")
    for k, v in by_func.most_common(40):
        out.write(f"{k}: {v}\n")
    out.write("\nTOP_RECORDS\n")
    for addr, r in sorted(records.items(), key=lambda kv: (kv[0]))[:80]:
        out.write(
            f"addr=0x{addr:08X} mnemonic={r['mnemonic']} kind={r['kind']} op={r['op']} jump_reg={r['jump_reg']} "
            f"return={r['return_addr']} funcs={','.join(r['funcs'])} promoted={','.join(map(str, r['promoted']))}\n"
        )
    out.write("\nUNMATCHED_WARNING_ADDRESSES\n")
    for addr in sorted(warning_addrs - set(records)):
        out.write(f"addr=0x{addr:08X} funcs={','.join(sorted(unique[addr]['funcs']))}\n")

print(OUT)
