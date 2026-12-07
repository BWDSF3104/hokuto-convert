import argparse
import re
import sys
from pathlib import Path

MAIN = Path(r"S:\Documents\Kilo_Commons\HokutoConvert")
GEN_DEFAULT = MAIN / r"scratch\vendor_unified\PS2Recomp\ps2xRuntime\src\runner\generated"
REG_DEFAULT = MAIN / r"scratch\vendor_unified\PS2Recomp\ps2xRuntime\src\runner\register_functions.cpp"
BASE = 0x100008

range_re = re.compile(r"// Address:\s*(0x[0-9a-fA-F]+)\s*-\s*(0x[0-9a-fA-F]+)")
function_re = re.compile(r"// Function:\s*([A-Za-z_][A-Za-z0-9_]+)")
header_re = re.compile(r"^void ([A-Za-z_][A-Za-z0-9_]*_0x([0-9a-fA-F]+))\(")
instr_re = re.compile(r"^\s*// 0x([0-9a-fA-F]{1,8}):")
switch_re = re.compile(r"switch\s*\(ctx->pc\)\s*\{")
case_re = re.compile(r"case 0x([0-9a-fA-F]{1,8})u:\s*goto label_([0-9a-fA-F]{1,8});")
label_re = re.compile(r"^\s*label_([0-9a-fA-F]{1,8}):")
reg_re = re.compile(r"g_ps2RecompiledFunctionTable\[(\d+)\] = ([A-Za-z_][A-Za-z0-9_]*_0x[0-9A-Fa-f]+); // (0x[0-9A-Fa-f]+)")
cand_re = re.compile(r"^(0x[0-9a-fA-F]{1,8}).*verdict=(\w+)")

APPLY_VERDICTS = {
    "REGISTER_BLOCK_ENTRY": "BLOCK",
    "REGISTER_FUNC_START": "FUNC_START",
}

def generated_source_files(gen_dir):
    skip_names = {"register_functions.cpp", "ps2_recompiled_functions.cpp"}
    for part in sorted(gen_dir.glob("*.cpp")):
        if part.name in skip_names:
            continue
        yield part


def parse_functions(gen_dir):
    functions = []
    for part in generated_source_files(gen_dir):
        current = None
        pending_range = None
        pending_function_name = None
        with part.open("r", encoding="utf-8", errors="replace") as f:
            for line in f:
                m = function_re.search(line)
                if m:
                    pending_function_name = m.group(1)
                    continue
                m = range_re.search(line)
                if m:
                    pending_range = (int(m.group(1), 16), int(m.group(2), 16))
                    continue
                m = header_re.match(line)
                if m:
                    symbol = m.group(1)
                    header_start = int(m.group(2), 16)
                    declared_start = None
                    declared_end = None
                    if pending_range is not None and (pending_range[0] == header_start or pending_function_name == symbol):
                        declared_start, declared_end = pending_range
                    functions.append({
                        "symbol": symbol,
                        "header_start": header_start,
                        "declared_start": declared_start,
                        "declared_end": declared_end,
                        "body_start": header_start,
                        "body_end": header_start,
                        "labels": set(),
                        "cases": set(),
                        "switch_seen": False,
                        "instr": set(),
                        "part": part.name,
                    })
                    current = functions[-1]
                    pending_range = None
                    pending_function_name = None
                    continue
                if current is None:
                    continue
                m = instr_re.match(line)
                if m:
                    addr = int(m.group(1), 16)
                    current["instr"].add(addr)
                    current["body_start"] = min(current["body_start"], addr)
                    current["body_end"] = max(current["body_end"], addr + 4)
                    continue
                if switch_re.search(line):
                    current["switch_seen"] = True
                    continue
                m = label_re.match(line)
                if m:
                    current["labels"].add(m.group(1).lower())
                    continue
                m = case_re.search(line)
                if m:
                    addr = int(m.group(1), 16)
                    label = m.group(2).lower()
                    current["cases"].add((addr, label))
    return functions

def parse_register(path):
    reg_by_addr = {}
    slot_by_index = {}
    with path.open("r", encoding="utf-8", errors="replace") as f:
        for line_no, line in enumerate(f, 1):
            m = reg_re.search(line)
            if not m:
                continue
            slot = int(m.group(1))
            symbol = m.group(2)
            addr = int(m.group(3), 16)
            reg_by_addr.setdefault(addr, []).append((slot, symbol, line_no))
            slot_by_index.setdefault(slot, []).append(addr)
    return reg_by_addr, slot_by_index

def parse_candidates(paths):
    candidates = {}
    for path in paths:
        if not path.exists():
            alt = MAIN / "runner_config/harvest" / path.name
            if not alt.exists():
                alt = MAIN / "scratch" / path.name
            if alt.exists():
                path = alt
        if not path.exists():
            continue
        for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
            m = cand_re.search(line)
            if not m:
                continue
            verdict = m.group(2)
            if verdict not in APPLY_VERDICTS:
                continue
            addr = int(m.group(1), 16)
            kind = APPLY_VERDICTS[verdict]
            candidates.setdefault(addr, set()).add(kind)
    return candidates

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--generated-dir", type=Path, default=GEN_DEFAULT)
    ap.add_argument("--register", type=Path, default=REG_DEFAULT)
    ap.add_argument("--candidate", type=Path, action="append", default=None)
    args = ap.parse_args()

    candidate_paths = args.candidate or [
        MAIN / "runner_config/harvest/r004_candidates_diag49.txt",
        MAIN / "runner_config/harvest/r004_candidates_diag50.txt",
    ]

    functions = parse_functions(args.generated_dir)
    funcs_by_symbol = {f["symbol"]: f for f in functions}

    def effective_range(f):
        if f["declared_start"] is not None and f["declared_end"] is not None:
            return f["declared_start"], f["declared_end"], "declared"
        return f["body_start"], f["body_end"], "body"

    functions_by_start = sorted(
        ((f[0], f[1], f[2], f[3]) for f in ((
            eff[0], eff[1], eff[2], f,
        ) for f in functions for eff in [effective_range(f)])),
        key=lambda x: (x[0], x[1]),
    )
    reg_by_addr, slot_by_index = parse_register(args.register)
    candidates = parse_candidates(candidate_paths)

    problems = []
    counts = {
        "candidate_count": len(candidates),
        "block_count": sum(1 for kinds in candidates.values() if "BLOCK" in kinds),
        "func_start_count": sum(1 for kinds in candidates.values() if "FUNC_START" in kinds),
        "not_in_register_count": 0,
        "case_missing_count": 0,
        "label_missing_count": 0,
        "range_violation_count": 0,
        "symbol_mismatch_count": 0,
        "other_problem_count": 0,
    }

    def add_problem(kind, msg):
        problems.append((kind, msg))
        if kind == "NOT_REGISTERED":
            counts["not_in_register_count"] += 1
        elif kind == "CASE_MISSING":
            counts["case_missing_count"] += 1
        elif kind == "LABEL_MISSING":
            counts["label_missing_count"] += 1
        elif kind == "RANGE":
            counts["range_violation_count"] += 1
        elif kind == "SYMBOL":
            counts["symbol_mismatch_count"] += 1
        else:
            counts["other_problem_count"] += 1

    for addr, kinds in sorted(candidates.items()):
        addr_hex = f"0x{addr:x}"
        entries = reg_by_addr.get(addr)
        if not entries:
            add_problem("NOT_REGISTERED", f"{addr_hex} kinds={','.join(sorted(kinds))} applied candidate not registered")
            continue
        if "BLOCK" in kinds and "FUNC_START" in kinds:
            add_problem("CANDIDATE_KIND", f"{addr_hex} has conflicting candidate kinds {sorted(kinds)}")

        expected_label = f"{addr:x}"
        for slot, symbol, line_no in entries:
            exp_slot = (addr - BASE) // 4
            if slot != exp_slot:
                add_problem("SLOT", f"{addr_hex} slot={slot} expected={exp_slot} register_line={line_no}")
            if addr % 4:
                add_problem("ALIGN", f"{addr_hex} is not 4-byte aligned")
            if (addr - BASE) % 4:
                add_problem("ALIGN_BASE", f"{addr_hex} is not aligned to dispatch base 0x{BASE:x}+4")
            f = funcs_by_symbol.get(symbol)
            if f is None:
                add_problem("SYMBOL", f"{addr_hex} register symbol {symbol} not found in generated functions")
                continue
            if "FUNC_START" in kinds:
                start = f["declared_start"] if f["declared_start"] is not None else f["header_start"]
                if addr != start:
                    add_problem("FUNC_START_ENTRY", f"{addr_hex} kind=FUNC_START but registered {symbol} start=0x{start:x}")
            rstart, rend, rsource = effective_range(f)
            if not (rstart <= addr < rend):
                add_problem("RANGE", f"{addr_hex} outside {rsource} range for {symbol} 0x{rstart:x}-0x{rend:x}")
            if addr not in f["instr"]:
                add_problem("INSTR", f"{addr_hex} not present as instruction boundary inside {symbol}")
            if "BLOCK" in kinds:
                if not f["switch_seen"]:
                    add_problem("SWITCH_MISSING", f"{addr_hex} kind=BLOCK but {symbol} has no switch(ctx->pc)")
                if (addr, expected_label) not in f["cases"]:
                    add_problem("CASE_MISSING", f"{addr_hex} kind=BLOCK but {symbol} lacks case 0x{addr:x}u: goto label_{expected_label};")
                if expected_label not in f["labels"]:
                    add_problem("LABEL_MISSING", f"{addr_hex} kind=BLOCK but {symbol} lacks label_{expected_label}:")

    # Global duplicate/collision checks.
    for addr, entries in sorted(reg_by_addr.items()):
        if len(entries) > 1:
            add_problem("DUP_REGISTER", f"0x{addr:x} registered {len(entries)} times")
    for slot, addrs in sorted(slot_by_index.items()):
        if len(addrs) > 1:
            uniq = sorted(set(addrs))
            if len(uniq) > 1:
                add_problem("SLOT_COLLISION", f"slot={slot} collides addrs=" + ",".join(f"0x{x:x}" for x in uniq))
            else:
                add_problem("SLOT_DUPLICATE", f"slot={slot} duplicate addr=0x{uniq[0]:x} count={len(addrs)}")

    for addr in sorted(candidates):
        containing = [item[3] for item in functions_by_start if item[0] <= addr < item[1]]
        if len(containing) > 1:
            add_problem("RANGE_OVERLAP", f"0x{addr:x} is contained by {len(containing)} parsed ranges: " +
                        ",".join(f"{f['symbol']}(0x{effective_range(f)[0]:x}-0x{effective_range(f)[1]:x})" for f in containing))
        elif len(containing) == 0:
            add_problem("RANGE_UNKNOWN", f"0x{addr:x} is not contained by any parsed function range")

    passed = len(problems) == 0
    print(
        f"candidate_count={counts['candidate_count']} "
        f"block_count={counts['block_count']} func_start_count={counts['func_start_count']} "
        f"not_in_register_count={counts['not_in_register_count']} case_missing_count={counts['case_missing_count']} "
        f"label_missing_count={counts['label_missing_count']} range_violation_count={counts['range_violation_count']} "
        f"symbol_mismatch_count={counts['symbol_mismatch_count']} other_problem_count={counts['other_problem_count']} "
        f"total_problems={len(problems)}"
    )
    for kind, msg in problems:
        print(f"PROBLEM {kind} {msg}")
    print(f"verdict={'PASS' if passed else 'FAIL'} exit_code={0 if passed else 1}")
    return 0 if passed else 1

if __name__ == "__main__":
    sys.exit(main())
