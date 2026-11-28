import re
import subprocess
import sys
from pathlib import Path

MAIN = Path(r"S:\Documents\Kilo_Commons\HokutoConvert")
AUDIT = MAIN / "tools/r004/audit_register_symbols.py"
SRC_GEN = MAIN / "runner_sources/generated/ps2_recompiled_functions_part_011.cpp"
SRC_REG = MAIN / "runner_sources/runner/register_functions.cpp"
OUT = MAIN / "scratch/r004_audit_selftest"

CAND_ADDR = 0x247270
CAND_LINE = "0x00247270 verdict=REGISTER_BLOCK_ENTRY"
TARGET_CASE = "case 0x247270u: goto label_247270;"
TARGET_LABEL = "label_247270:"
TARGET_REG = "g_ps2RecompiledFunctionTable[335002] = sub_002464A0_0x2464a0; // 0x247270"
WRONG_SYMBOL_REG = "g_ps2RecompiledFunctionTable[335002] = sub_002474B0_0x2474b0; // 0x247270"

def run_case(name, gen_text, reg_text, expect_pass, required):
    case_dir = OUT / name
    gen_dir = case_dir / "generated"
    gen_dir.mkdir(parents=True, exist_ok=True)
    (gen_dir / SRC_GEN.name).write_text(gen_text, encoding="utf-8", newline="")
    reg_path = case_dir / SRC_REG.name
    reg_path.write_text(reg_text, encoding="utf-8", newline="")
    cand_path = case_dir / "candidate.txt"
    cand_path.write_text(CAND_LINE + "\n", encoding="utf-8", newline="")

    proc = subprocess.run(
        [sys.executable, str(AUDIT),
         "--generated-dir", str(gen_dir),
         "--register", str(reg_path),
         "--candidate", str(cand_path)],
        capture_output=True, text=True,
    )
    text = proc.stdout + proc.stderr
    ok = (proc.returncode == 0) == expect_pass
    if not ok:
        print(f"FAIL {name}: expected exit={0 if expect_pass else 1}, got={proc.returncode}")
        print(text)
        return False
    for needle in required:
        if needle not in text:
            print(f"FAIL {name}: required marker {needle!r} not found")
            print(text)
            return False
    first = text.splitlines()[0] if text.splitlines() else ""
    print(f"PASS {name}: exit={proc.returncode} {first}")
    return True

def remove_first_line_containing(text, needle, label_filter=None):
    lines = text.splitlines(keepends=True)
    out = []
    removed = False
    for line in lines:
        if not removed and needle in line:
            if label_filter is not None and not label_filter(line):
                out.append(line)
                continue
            removed = True
            continue
        out.append(line)
    return "".join(out), removed

def insert_after_wrong_function_switch(gen_text):
    lines = gen_text.splitlines(keepends=True)
    out = []
    in_wrong = False
    inserted = False
    for line in lines:
        out.append(line)
        if "void sub_002474B0_0x2474b0(" in line:
            in_wrong = True
        elif in_wrong and not inserted and "switch (ctx->pc) {" in line:
            out.append("        " + TARGET_CASE + "\n")
            inserted = True
    return "".join(out), inserted

def main():
    OUT.mkdir(parents=True, exist_ok=True)
    base_gen = SRC_GEN.read_text(encoding="utf-8", errors="replace")
    base_reg = SRC_REG.read_text(encoding="utf-8", errors="replace")

    results = []
    results.append(run_case("normal_pass", base_gen, base_reg, True, ["verdict=PASS", "candidate_count=1", "block_count=1"]))

    gen2, removed = remove_first_line_containing(base_gen, TARGET_CASE)
    assert removed
    results.append(run_case("case_missing", gen2, base_reg, False, ["PROBLEM CASE_MISSING", "verdict=FAIL"]))

    gen3, removed = remove_first_line_containing(base_gen, TARGET_LABEL, label_filter=lambda line: line.lstrip().startswith(TARGET_LABEL))
    assert removed
    results.append(run_case("label_missing", gen3, base_reg, False, ["PROBLEM LABEL_MISSING", "verdict=FAIL"]))

    gen4, removed = remove_first_line_containing(base_gen, TARGET_CASE)
    assert removed
    gen4, inserted = insert_after_wrong_function_switch(gen4)
    assert inserted
    results.append(run_case("cross_function_case", gen4, base_reg, False, ["PROBLEM CASE_MISSING", "verdict=FAIL"]))

    reg5 = base_reg.replace(TARGET_REG, WRONG_SYMBOL_REG)
    assert reg5 != base_reg
    results.append(run_case("wrong_range", base_gen, reg5, False, ["PROBLEM RANGE", "verdict=FAIL"]))

    if not all(results):
        print("AUDIT_SELFTEST_FAIL")
        return 1
    print("AUDIT_SELFTEST_PASS")
    return 0

if __name__ == "__main__":
    sys.exit(main())
