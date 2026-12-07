import re
import sys
from pathlib import Path

# Corrected dispatcher-entry applier (v2).
# Fix vs v1: enclosing function = LAST header before the instruction (not via default anchor),
# and the case is inserted into THAT function's own `switch (ctx->pc) {` head, so case and label
# always share the same function scope. Function-entry candidates (addr == function base) are
# registered only (no case/label). Block candidates whose function has no switch head are skipped.
#
# usage: r004_apply_dispatch_entries_v2.py <candidates.txt> [--apply] [--gen-dir DIR] [--register FILE]

if len(sys.argv) < 2:
    raise SystemExit("usage: r004_apply_dispatch_entries_v2.py <candidates.txt> [--apply] [--gen-dir DIR] [--register FILE]")

argv = sys.argv[1:]
cand_path = Path(argv[0])
apply = "--apply" in argv

def _opt(name, default):
    return Path(argv[argv.index(name) + 1]) if name in argv else Path(default)

gen_dir = _opt("--gen-dir", r"scratch\vendor_unified\PS2Recomp\ps2xRuntime\src\runner\generated")
reg_path = _opt("--register", r"scratch\vendor_unified\PS2Recomp\ps2xRuntime\src\runner\register_functions.cpp")
BASE = 0x100008
APPLY_VERDICTS = {"REGISTER_BLOCK_ENTRY", "REGISTER_FUNC_START"}

targets = []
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
cand_set = {a for a, _ in targets}

header_re = re.compile(r"^void ((?:sub_|FUN_)[0-9A-Za-z_]+_0x([0-9A-Fa-f]+))\(uint8_t\* rdram, R5900Context\* ctx, PS2Runtime \*runtime\) \{")
instr_re = re.compile(r"^\s*// 0x([0-9a-fa-f]{1,8}): ")
switch_re = re.compile(r"^\s*switch \(ctx->pc\) \{")
case_re = re.compile(r"case 0x([0-9a-fA-F]{1,8})u: goto label_")
label_re = re.compile(r"^label_([0-9a-fA-F]{1,8}):")
reg_anchor_re = re.compile(r"g_ps2RecompiledFunctionTable\[(\d+)\] = ((?:sub_|FUN_)[0-9A-Za-z_]+_0x[0-9a-fA-F]+); // (0x[0-9a-fA-F]+)")
addr2hex = lambda a: f"{a:x}"

plan = []            # (addr, verdict, partname, symbol)
file_edits = {}      # part -> list of (line_index, text)  (insert BEFORE line_index)
skipped = []         # (addr, verdict, partname, why)

for part in sorted(gen_dir.glob("ps2_recompiled_functions_part_*.cpp")):
    text = part.read_text(encoding="utf-8", errors="replace")
    lines = text.splitlines(keepends=True)

    headers = []          # (idx, symbol, entry_addr)
    switch_open_idx = {}  # header_idx -> line idx of `switch (ctx->pc) {`
    instr_pos = {}        # addr -> line idx
    cases_present = set()
    labels_present = set()

    for i, line in enumerate(lines):
        m = header_re.match(line)
        if m:
            entry = int(m.group(2), 16)
            headers.append((i, m.group(1), entry))
            continue
        m = switch_re.match(line)
        if m and headers and headers[-1][0] not in switch_open_idx:
            # associate this switch with the most recent header before it
            switch_open_idx[headers[-1][0]] = i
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

    hdr_idx_list = [h for h, _s, _e in headers]

    def enclosing(a_idx):
        best = None
        for h in hdr_idx_list:
            if h < a_idx:
                if best is None or h > best:
                    best = h
            else:
                break
        return best

    sym_of = {h: (s, e) for h, s, e in headers}

    for a, verdict in targets:
        if a not in instr_pos:
            skipped.append((a, verdict, part.name, "no instruction comment"))
            continue
        h = enclosing(instr_pos[a])
        if h is None:
            skipped.append((a, verdict, part.name, "before first function"))
            continue
        symbol, entry = sym_of[h]
        hex_a = addr2hex(a)

        if entry == a:
            # Function entry: register only. No case/label needed.
            plan.append((a, verdict, part.name, symbol))
            continue

        sw = switch_open_idx.get(h)
        if sw is None:
            skipped.append((a, verdict, part.name, f"no switch head for {symbol}"))
            continue

        edits = file_edits.setdefault(part, [])
        if a not in labels_present:
            edits.append((instr_pos[a], f"label_{hex_a}:\n"))
        if a not in cases_present:
            edits.append((sw + 1, f"        case 0x{a:x}u: goto label_{hex_a};\n"))
        plan.append((a, verdict, part.name, symbol))

# register insertions (slot-ordered inside the initializer block)
reg_text = reg_path.read_text(encoding="utf-8", errors="replace")
reg_lines = reg_text.splitlines(keepends=True)
reg_existing = set()
slot_anchor = []
for i, line in enumerate(reg_lines):
    m = reg_anchor_re.search(line)
    if not m:
        continue
    reg_existing.add((m.group(2), int(m.group(3), 16)))
    slot_anchor.append((int(m.group(1)), i))
slot_anchor.sort()

def last_before(pairs, key):
    idx = None
    for k, i in pairs:
        if k < key:
            idx = i
        else:
            break
    return idx if idx is not None else (pairs[0][1] if pairs else 0)

new_reg_lines = {}
for a, verdict, partname, symbol in plan:
    if (symbol, a) in reg_existing:
        continue
    slot = (a - BASE) // 4
    new_reg_lines.setdefault(last_before(slot_anchor, slot), []).append(
        f"        g_ps2RecompiledFunctionTable[{slot}] = {symbol}; // 0x{a:x}\n")

# prototype injection: planned symbols lacking a declaration in the generated-functions header.
decl_path = _opt("--decl-header", r"scratch\vendor_unified\PS2Recomp\ps2xRuntime\include\ps2_recompiled_functions.h")
proto_re = re.compile(r"^void ((?:sub_|FUN_)[0-9A-Za-z_]+_0x([0-9A-Fa-f]+))\(")
new_proto_lines = {}
decl_lines = None
if decl_path.exists():
    decl_lines = decl_path.read_text(encoding="utf-8", errors="replace").splitlines(keepends=True)
    decl_syms = set()
    proto_anchor = []
    for i, line in enumerate(decl_lines):
        m = proto_re.match(line)
        if m:
            decl_syms.add(m.group(1))
            proto_anchor.append((int(m.group(2), 16), i))
    proto_anchor.sort()
    for symbol in {s for *_, s in plan}:
        if symbol in decl_syms:
            continue
        addr = int(symbol.rsplit("_0x", 1)[1], 16)
        new_proto_lines.setdefault(last_before(proto_anchor, addr), []).append(
            f"void {symbol}(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime);\n")

print(f"candidates_applied={len(plan)} candidates_skipped={len(skipped)}")
for a, verdict, partname, why in skipped:
    print(f"  SKIP 0x{a:x} {verdict} in {partname}: {why}")

if not apply:
    print("\nDRY RUN (no files written). Re-run with --apply to write.")
    for part, edits in file_edits.items():
        print(f"[gen] {part.name}: +{len(edits)} edits")
    print(f"[reg] planned new table lines = {sum(len(v) for v in new_reg_lines.values())}")
    print(f"[decl] planned new prototypes = {sum(len(v) for v in new_proto_lines.values())}")
    raise SystemExit(0)

for part, edits in file_edits.items():
    text = part.read_text(encoding="utf-8", errors="replace")
    lines = text.splitlines(keepends=True)
    for idx, ins in sorted(edits, key=lambda x: x[0], reverse=True):
        lines.insert(idx, ins)
    part.write_text("".join(lines), encoding="utf-8")

lines = reg_lines
for idx in sorted(new_reg_lines, reverse=True):
    for ins in reversed(new_reg_lines[idx]):
        lines.insert(idx + 1, ins)
reg_path.write_text("".join(lines), encoding="utf-8")

protos_added = 0
if new_proto_lines and decl_lines is not None:
    for idx in sorted(new_proto_lines, reverse=True):
        for ins in reversed(new_proto_lines[idx]):
            decl_lines.insert(idx + 1, ins)
    decl_path.write_text("".join(decl_lines), encoding="utf-8")
    protos_added = sum(len(v) for v in new_proto_lines.values())

print(f"APPLIED: {sum(len(e) for e in file_edits.values())} generated edits, {sum(len(v) for v in new_reg_lines.values())} register lines, {protos_added} prototypes")
