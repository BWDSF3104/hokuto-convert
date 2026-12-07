import re
import sys
from pathlib import Path

SKIP_PATH = Path(r"scratch\ps2recomp_out_skip\ps2_recompiled_functions.cpp")
TARGET_PATH = Path(r"scratch\vendor_unified\PS2Recomp\ps2xRuntime\src\runner\ps2_recompiled_functions.cpp")
REG_PATH = Path(r"scratch\vendor_unified\PS2Recomp\ps2xRuntime\src\runner\register_functions.cpp")
BACKUP_GEN = Path(r"scratch\r004_generated_before_request_cluster.cpp")
BACKUP_REG = Path(r"scratch\r004_register_before_request_cluster.cpp")

START_NAME = "sub_0029A1C0_0x29a1c0"
END_NAME = "sub_0029A6B0_0x29a6b0"
FUNC_RE = re.compile(r"^void (?P<name>[A-Za-z0-9_]+)\(uint8_t\* rdram, R5900Context\* ctx, PS2Runtime \*runtime\) \{\n")

def find_func_line(lines, name):
    for i, line in enumerate(lines):
        m = FUNC_RE.match(line)
        if m and m.group("name") == name:
            return i
    raise SystemExit(f"function not found: {name}")

def extract_block(lines, start_name, end_name):
    start = find_func_line(lines, start_name)
    for j in range(start + 1, len(lines)):
        m = FUNC_RE.match(lines[j])
        if m and m.group("name") == end_name:
            return start, j, lines[start:j]
    raise SystemExit(f"end function not found after {start_name}: {end_name}")

def main():
    apply = "--apply" in sys.argv
    gen = TARGET_PATH.read_text(encoding="utf-8", errors="replace").splitlines(keepends=True)
    skip = SKIP_PATH.read_text(encoding="utf-8", errors="replace").splitlines(keepends=True)

    gen_start, gen_end, gen_block = extract_block(gen, START_NAME, END_NAME)
    skip_start, skip_end, skip_block = extract_block(skip, START_NAME, END_NAME)

    reg = REG_PATH.read_text(encoding="utf-8", errors="replace")

    old_reg_entry = "g_ps2RecompiledFunctionTable[419966] = scePad2End_0x29a200; // 0x29a200"
    new_reg_entry = "g_ps2RecompiledFunctionTable[419966] = sub_0029A1C0_0x29a1c0; // 0x29a200"
    if old_reg_entry not in reg and new_reg_entry not in reg:
        raise SystemExit("register 0x29a200 entry not found; abort to avoid bad patch")

    print(f"generated block lines: {gen_start + 1}-{gen_end}")
    print(f"generated block count: {len(gen_block)}")
    print(f"skip block count: {len(skip_block)}")
    if apply:
        new_gen = gen[:gen_start] + skip_block + gen[gen_end:]
        BACKUP_GEN.write_text("".join(gen), encoding="utf-8")
        TARGET_PATH.write_text("".join(new_gen), encoding="utf-8")
        if old_reg_entry in reg:
            BACKUP_REG.write_text(reg, encoding="utf-8")
            REG_PATH.write_text(reg.replace(old_reg_entry, new_reg_entry, 1), encoding="utf-8")
        print("applied request cluster replacement")
    else:
        print("dry-run")

if __name__ == "__main__":
    main()
