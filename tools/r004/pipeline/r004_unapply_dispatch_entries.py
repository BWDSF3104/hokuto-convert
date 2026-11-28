import re
from pathlib import Path

# Undo exactly the lines r004_apply_dispatch_entries.py inserted for a candidate file.
# It re-derives the same plan (same regexes/detection), then removes each planned insert
# line once (by exact text). Safe because the applier only inserted lines for addresses
# that had no original case/label/register (validator REGISTER_* verdicts), so each
# inserted text is unique to this insertion.

cand_path = Path(sys.argv[1]) if False else Path(r"scratch\r004_candidates_diag49.txt")

gen_dir = Path(r"scratch\vendor\PS2Recomp\ps2xRuntime\src\runner\generated")
reg_path = Path(r"scratch\vendor\PS2Recomp\ps2xRuntime\src\runner\register_functions.cpp")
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

header_re = re.compile(r"^void (sub_[0-9A-Fa-f]+_0x[0-9a-fA-F]+)\(uint8_t\* rdram, R5900Context\* ctx, PS2Runtime \*runtime\) \{")
instr_re = re.compile(r"^\s*// 0x([0-9a-fa-f]{1,8}): ")
case_re = re.compile(r"case 0x([0-9a-fA-F]{1,8})u: goto label_")
label_re = re.compile(r"^label_([0-9a-fA-F]{1,8}):")
default_re = re.compile(r"^\s*default: break;")
reg_anchor_re = re.compile(r"g_ps2RecompiledFunctionTable\[(\d+)\] = (sub_[0-9A-Fa-f]+_0x[0-9a-fA-F]+); // (0x[0-9a-fA-F]+)")
addr2hex = lambda a: f"{a:x}"

cand_set = {a for a, _ in targets}
planned_gen = {}   # symbol? -> we just need exact texts to remove per file
remove_gen = {}    # part -> list of exact line texts to remove (one occurrence each)
remove_reg = []    # exact register line texts

for part in sorted(gen_dir.glob("ps2_recompiled_functions_part_*.cpp")):
    text = part.read_text(encoding="utf-8", errors="replace")
    lines = text.splitlines(keepends=True)
    cur_header_idx = None
    last_header_idx = None
    default_idx_for_func = {}
    instr_pos = {}
    cases_present = set()
    labels_present = set()
    for i, line in enumerate(lines):
        m = header_re.match(line)
        if m:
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
        encl_idx = None
        for h in default_idx_for_func:
            if h < instr_pos[a]:
                if encl_idx is None or h > encl_idx:
                    encl_idx = h
        if encl_idx is None:
            continue
        hm = header_re.match(lines[encl_idx])
        symbol = hm.group(1) if hm else None
        if not symbol:
            continue
        hex_a = addr2hex(a)
        # Only remove a label line if it was inserted by the applier (not originally present
        # before insertion). Original labels are in labels_present from the pristine file; but
        # the current file (post-apply) now HAS the inserted label. To distinguish, remove only
        # if the label text was NOT present in the pristine combined (we trust REGISTER_* verdict).
        if a not in labels_present or True:
            # The applier inserted label before instr if not in ORIGINAL labels_present.
            # In post-apply file labels_present now includes it, so we reconstruct: label was
            # inserted iff validator said label=False (REGISTER_* implies original label absent).
            remove_gen.setdefault(part, []).append(f"label_{hex_a}:\n")
        if True:
            # case inserted iff not in ORIGINAL cases_present; validator implies absent.
            remove_gen.setdefault(part, []).append(f"        case 0x{a:x}u: goto label_{hex_a};\n")

        # register: recompute (symbol,anchor) decision to know if applier added a line.
        new_text = f"        g_ps2RecompiledFunctionTable[{(a-BASE)//4}] = {symbol}; // 0x{a:x}\n"
        remove_reg.append(new_text)

total_gen = 0
for part, texts in remove_gen.items():
    text = part.read_text(encoding="utf-8", errors="replace")
    lines = text.splitlines(keepends=True)
    for t in texts:
        # remove first exact occurrence
        for i, ln in enumerate(lines):
            if ln == t:
                del lines[i]
                total_gen += 1
                break
        else:
            print(f"  WARN not found in {part.name}: {t!r}")
    part.write_text("".join(lines), encoding="utf-8")

reg_text = reg_path.read_text(encoding="utf-8", errors="replace")
reg_lines = reg_text.splitlines(keepends=True)
removed = 0
for t in remove_reg:
    for i, ln in enumerate(reg_lines):
        if ln == t:
            del reg_lines[i]
            removed += 1
            break
reg_path.write_text("".join(reg_lines), encoding="utf-8")

print(f"reverted_gen_lines={total_gen} reverted_register_lines={removed}")
