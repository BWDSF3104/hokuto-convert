from __future__ import annotations

import re
from pathlib import Path
from collections import Counter

MAIN = Path(__file__).resolve().parents[3]
GEN_DIR = MAIN / "scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated"
REG_PATH = MAIN / "scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/register_functions.cpp"
GHIDRA_CSV = Path(r"S:\AppS\Ghidra_PS2\work\ghidra_functions.csv")
OUT = MAIN / "scratch/r004_external_review_plan_audit.txt"

HEADER_RE = re.compile(r"void sub_[0-9A-Fa-f]+_0x([0-9a-fA-F]+)\(uint8_t\* rdram, R5900Context\* ctx, PS2Runtime \*runtime\) \{")
CASE_RE = re.compile(r"case 0x([0-9a-fA-F]{1,8})u: goto label_")
LABEL_RE = re.compile(r"label_([0-9a-fA-F]+):")
SWITCH_RE = re.compile(r"switch \(ctx->pc\) \{")
REG_RE = re.compile(r"g_ps2RecompiledFunctionTable\[\d+\] = sub_[0-9A-Fa-f]+_0x[0-9a-fA-F]+; // (0x[0-9a-fA-F]+)")
INSTR_RE = re.compile(r"// 0x([0-9a-fA-F]{1,8}): 0x[0-9A-Fa-f]+ (\S+)\s*(.*)")
NOP_ADDIU_RE = re.compile(r"addiu\s+\$sp,\s+\$sp,\s+-0x[0-9A-Fa-f]+")

registered = set()
for line in REG_PATH.read_text(encoding="utf-8", errors="replace").splitlines():
    m = REG_RE.search(line)
    if m:
        registered.add(int(m.group(1), 16))

ghidra_starts = set()
if GHIDRA_CSV.exists():
    first = True
    for line in GHIDRA_CSV.read_text(encoding="utf-8", errors="replace").splitlines():
        if first:
            first = False
            continue
        parts = line.split(",")
        if len(parts) >= 2:
            try:
                ghidra_starts.add(int(parts[1].replace("0x", ""), 16))
            except ValueError:
                pass

cases: dict[int, dict] = {}
labels: set[int] = set()
switch_func_heads: list[int] = []
case_unregistered: list[int] = []
case_unregistered_ghidra: list[int] = []
nop_addiu_all: list[int] = []
nop_addiu_unregistered: list[int] = []
nop_addiu_unregistered_ghidra: list[int] = []
unsafe_switch_preflight = 0
unsafe_switch_heads: list[int] = []
enclosing_counts: dict[str, int] = Counter()

parts = sorted(GEN_DIR.glob("ps2_recompiled_functions_part_*.cpp"))
for part in parts:
    text = part.read_text(encoding="utf-8", errors="replace")
    lines = text.splitlines()
    current_func = None
    current_part = part.name
    current_has_switch = False
    switch_preflight_bad = False
    prev_instr: list[tuple[int, str, str]] = []
    for raw in lines:
        line = raw.strip()
        m = HEADER_RE.search(line)
        if m:
            current_func = int(m.group(1), 16)
            current_has_switch = False
            switch_preflight_bad = False
            prev_instr.clear()
            continue
        if current_func is None:
            continue
        m = SWITCH_RE.search(line)
        if m:
            current_has_switch = True
            switch_func_heads.append(current_func)
            if switch_preflight_bad:
                unsafe_switch_preflight += 1
                unsafe_switch_heads.append(current_func)
            continue
        if line and not line.startswith("//") and not line.startswith("#") and "PS_LOG_ENTRY" not in line:
            if not current_has_switch:
                switch_preflight_bad = True
        m = LABEL_RE.search(line)
        if m:
            labels.add(int(m.group(1), 16))
        m = CASE_RE.search(line)
        if m:
            addr = int(m.group(1), 16)
            cases[addr] = {"part": current_part, "func": current_func}
            if addr not in registered:
                case_unregistered.append(addr)
                enclosing_counts[f"{current_part}/{current_func:x}"] += 1
                if addr in ghidra_starts:
                    case_unregistered_ghidra.append(addr)
        m = INSTR_RE.search(line)
        if m:
            addr = int(m.group(1), 16)
            op = m.group(2)
            operands = m.group(3)
            prev2 = prev_instr[-2] if len(prev_instr) >= 2 else None
            prev1 = prev_instr[-1] if prev_instr else None
            is_nop_prev = prev1 is not None and prev1[1] == "nop"
            is_delay_after_jr = prev2 is not None and prev2[1] in {"jr", "jal", "jalr"} and is_nop_prev
            if is_nop_prev and NOP_ADDIU_RE.fullmatch(operands.strip()):
                nop_addiu_all.append(addr)
                if addr not in registered:
                    nop_addiu_unregistered.append(addr)
                    if addr in ghidra_starts:
                        nop_addiu_unregistered_ghidra.append(addr)
            prev_instr.append((addr, op, operands))
            if len(prev_instr) > 3:
                prev_instr.pop(0)

lines_out = []
lines_out.append(f"generated_files={len(parts)}")
lines_out.append(f"registered_table_lines={len(registered)}")
lines_out.append(f"ghidra_start_count={len(ghidra_starts)}")
lines_out.append(f"case_count={len(cases)}")
lines_out.append(f"label_count={len(labels)}")
lines_out.append(f"switch_function_heads={len(switch_func_heads)}")
lines_out.append(f"case_unregistered_count={len(set(case_unregistered))}")
lines_out.append(f"case_unregistered_with_label_count={len([a for a in set(case_unregistered) if a in labels])}")
lines_out.append(f"case_unregistered_with_ghidra_count={len(set(case_unregistered_ghidra))}")
lines_out.append(f"nop_addiu_all_count={len(set(nop_addiu_all))}")
lines_out.append(f"nop_addiu_unregistered_count={len(set(nop_addiu_unregistered))}")
lines_out.append(f"nop_addiu_unregistered_with_ghidra_count={len(set(nop_addiu_unregistered_ghidra))}")
lines_out.append(f"unsafe_switch_preflight={unsafe_switch_preflight}")
lines_out.append("unsafe_switch_heads_sample=" + ", ".join(f"0x{a:x}" for a in sorted(set(unsafe_switch_heads))[:20]))
lines_out.append("case_unregistered_sample=" + ", ".join(f"0x{a:x}" for a in sorted(set(case_unregistered))[:50]))
lines_out.append("nop_addiu_unregistered_sample=" + ", ".join(f"0x{a:x}" for a in sorted(set(nop_addiu_unregistered))[:50]))

OUT.write_text("\n".join(lines_out) + "\n", encoding="utf-8")
print(OUT)
print("\n".join(lines_out))
