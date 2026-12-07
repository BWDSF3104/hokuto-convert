import re
import sys
from pathlib import Path

# Apply dispatch-table candidate entries into generated parts + register_functions.cpp.
# Default is DRY RUN: prints planned edits without touching files. Pass --apply to write.
#
# usage: r004_apply_dispatch_entries.py <candidates.txt> [--apply]
#   candidates.txt: lines "0xADDR ... verdict=REGISTER_BLOCK_ENTRY|REGISTER_FUNC_START"
#                   (i.e. the r004_validate_candidates.py output). Only those verdicts apply.

if len(sys.argv) < 2:
    raise SystemExit("usage: r004_apply_dispatch_entries.py <candidates.txt> [--apply]")

cand_path = Path(sys.argv[1])
apply = "--apply" in sys.argv[2:]

gen_dir = Path(r"scratch\vendor_unified\PS2Recomp\ps2xRuntime\src\runner\generated")
reg_path = Path(r"scratch\vendor_unified\PS2Recomp\ps2xRuntime\src\runner\register_functions.cpp")
BASE = 0x100008
APPLY_VERDICTS = {"REGISTER_BLOCK_ENTRY", "REGISTER_FUNC_START"}

targets = []  # (addr, verdict)
with cand_path.open("r", encoding="utf-8", errors="replace") as f:
    for line in f:
        m = re.search(r"^(0x[0-9a-fA-F]{1,8}).*verdict=(\w+)", line)
        if not m:
            continue
        verdict = m.group(2)
        if verdict not in APPLY_VERDICTS:
            continue
        targets.append((int(m.group(1), 16), verdict))

targets.sort()

# Function header + symbol pattern used by PS2Recomp generated code.
header_re = re.compile(r"^void (sub_[0-9A-Fa-f]+_0x[0-9a-fA-F]+)\(uint8_t\* rdram, R5900Context\* ctx, PS2Runtime \*runtime\) \{")
instr_re = re.compile(r"^\s*// 0x([0-9a-fa-f]{1,8}): ")
case_re = re.compile(r"case 0x([0-9a-fA-F]{1,8})u: goto label_")
label_re = re.compile(r"^label_([0-9a-fA-F]{1,8}):")
default_re = re.compile(r"^\s*default: break;")

addr2hex = lambda a: f"{a:x}"

# Map candidate addr -> (part_path, header_index, symbol, instr_index)
plan = []  # per-file edits
file_edits = {}  # path -> list of (line_index, text) to insert AFTER/BEFORE
missing = []

parts = sorted(gen_dir.glob("ps2_recompiled_functions_part_*.cpp"))
cand_set = {a for a, _ in targets}

for part in parts:
    text = part.read_text(encoding="utf-8", errors="replace")
    lines = text.splitlines(keepends=True)
    header_stack = []  # list of (index, symbol) for current function
    cur_symbol = None
    cur_header_idx = None
    default_idx_for_func = {}  # header_idx -> default line index
    instr_pos = {}  # addr -> line index in this file (first instruction comment)
    cases_present = set()
    labels_present = set()
    # single pass to capture headers, their default, first instr comment, existing cases/labels
    last_header_idx = None
    for i, line in enumerate(lines):
        m = header_re.match(line)
        if m:
            cur_symbol = m.group(1)
            cur_header_idx = i
            last_header_idx = i
            continue
        m = default_re.match(line)
        if m and last_header_idx is not None and last_header_idx not in default_idx_for_func:
            default_idx_for_func[last_header_idx] = i
            continue
        m = instr_re.match(line)
        if m:
            a = int(m.group(1), 16)
            if a in cand_set and a not in instr_pos:
                instr_pos[a] = i
            continue
        m = case_re.search(line)
        if m:
            cases_present.add(int(m.group(1), 16))
            continue
        m = label_re.match(line)
        if m:
            try:
                labels_present.add(int(m.group(1), 16))
            except ValueError:
                pass

    for a, verdict in targets:
        if a not in instr_pos:
            continue
        # determine enclosing function header for this instruction: the last header before instr_pos[a]
        encl_idx = None
        for h in default_idx_for_func:  # headers that have a default switch
            if h < instr_pos[a]:
                if encl_idx is None or h > encl_idx:
                    encl_idx = h
        if encl_idx is None:
            missing.append((a, verdict, part.name, "no enclosing switch/default"))
            continue
        symbol = None
        # recover symbol by re-scanning the header line
        hm = header_re.match(lines[encl_idx])
        symbol = hm.group(1) if hm else None
        if not symbol:
            missing.append((a, verdict, part.name, "no symbol"))
            continue
        hex_a = addr2hex(a)
        edits = file_edits.setdefault(part, [])
        if a not in labels_present:
            edits.append((instr_pos[a], f"label_{hex_a}:\n"))
        dft = default_idx_for_func[encl_idx]
        if a not in cases_present:
            edits.append((dft, f"        case 0x{a:x}u: goto label_{hex_a};\n"))
        plan.append((a, verdict, part.name, symbol))

# Build register_functions.cpp insertions. Insert each new dense-table line right after the
# header's existing entry for the same function (the line containing the function's own base addr),
# else after the largest slot line preceding it. We do a simple, safe anchor: after the line
# whose comment is the enclosing function's base (0x<funcbase>); if not found, after slot anchor.
reg_text = reg_path.read_text(encoding="utf-8", errors="replace")
reg_lines = reg_text.splitlines(keepends=True)
reg_anchor_re = re.compile(r"g_ps2RecompiledFunctionTable\[(\d+)\] = (sub_[0-9A-Fa-f]+_0x[0-9a-fA-F]+); // (0x[0-9a-fA-F]+)")

# group plan by symbol
by_symbol = {}
for a, verdict, partname, symbol in plan:
    by_symbol.setdefault(symbol, []).append(a)

# For each symbol, find existing slot lines to pick insertion point and confirm not already present.
reg_existing = {}  # (symbol, addr) -> line idx
reg_insert_after = {}  # line idx -> list of new lines
symbol_anchor_idx = {}  # symbol -> some line idx of an existing entry for that symbol (max slot)
for i, line in enumerate(reg_lines):
    m = reg_anchor_re.search(line)
    if not m:
        continue
    sym = m.group(2)
    addr = int(m.group(3), 16)
    reg_existing[(sym, addr)] = i
    if sym not in symbol_anchor_idx or addr < int(reg_anchor_re.search(reg_lines[symbol_anchor_idx[sym]]).group(3), 16):
        symbol_anchor_idx[sym] = i  # keep the smallest-slot (function base) line as anchor

new_reg_lines = {}
for symbol, addrs in by_symbol.items():
    anchor = symbol_anchor_idx.get(symbol)
    for a in addrs:
        if (symbol, a) in reg_existing:
            continue
        slot = (a - BASE) // 4
        new_text = f"        g_ps2RecompiledFunctionTable[{slot}] = {symbol}; // 0x{a:x}\n"
        if anchor is None:
            # No existing entry for this function; append near end of file (still a valid table write).
            new_reg_lines.setdefault(len(reg_lines) - 1, []).append(new_text)
        else:
            new_reg_lines.setdefault(anchor, []).append(new_text)

# Report
print(f"candidates_applied={len(plan)} candidates_missing_context={len(missing)}")
for a, verdict, partname, why in missing:
    print(f"  SKIP 0x{a:x} {verdict} in {partname}: {why}")

if not apply:
    print("\nDRY RUN (no files written). Re-run with --apply to write.")
    for part, edits in file_edits.items():
        print(f"\n[gen] {part.name}: +{len(edits)} edits")
    for sym, addrs in sorted(by_symbol.items()):
        print(f"[reg] {sym}: {len(addrs)} candidate addrs -> {len(new_reg_lines)} planned new table lines total across file")
    raise SystemExit(0)

# Apply generated file edits (bottom-up per file to keep indices valid).
for part, edits in file_edits.items():
    text = part.read_text(encoding="utf-8", errors="replace")
    lines = text.splitlines(keepends=True)
    # insert before the given line index (label before instruction comment; case before default)
    for idx, ins in sorted(edits, key=lambda x: x[0], reverse=True):
        lines.insert(idx, ins)
    part.write_text("".join(lines), encoding="utf-8")

# Apply register edits (bottom-up).
lines = reg_lines
for idx in sorted(new_reg_lines, reverse=True):
    for ins in reversed(new_reg_lines[idx]):
        lines.insert(idx + 1, ins)
reg_path.write_text("".join(lines), encoding="utf-8")

print(f"APPLIED: {sum(len(e) for e in file_edits.values())} generated edits, {sum(len(v) for v in new_reg_lines.values())} register lines")
