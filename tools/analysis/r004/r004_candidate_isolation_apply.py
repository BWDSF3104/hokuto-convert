import argparse
import datetime
import shutil
import sys
from pathlib import Path


GEN_FUNC = "void sub_0023F5D0_0x23f5d0"
CASE_LINE = "        case 0x23f6f0u: goto label_23f6f0;"
LABEL_LINE = "label_23f6f0:"
LABEL_COMMENT = "// 0x23f6f0: 0x27bdffd0  addiu       $sp, $sp, -0x30"
SWITCH_LINE = "switch (ctx->pc) {"
FIRST_CASE = "case 0x23f800u: goto label_23f800;"
REG_BEFORE = "g_ps2RecompiledFunctionTable[327026] = sub_0023F5D0_0x23f5d0; // 0x23f5d0"
REG_CANDIDATE = "g_ps2RecompiledFunctionTable[327098] = sub_0023F5D0_0x23f5d0; // 0x23f6f0"
REG_AFTER = "g_ps2RecompiledFunctionTable[327166] = sub_0023F5D0_0x23f5d0; // 0x23f800"


def read_lines(path: Path):
    with path.open("r", encoding="utf-8", newline="") as f:
        return f.read().splitlines(keepends=True)


def write_lines(path: Path, lines):
    with path.open("w", encoding="utf-8", newline="") as f:
        f.write("".join(lines))


def stripped(line: str):
    return line.strip()


def backup_if_exists(path: Path, root: Path):
    if not path.exists():
        return
    stamp = datetime.datetime.now().strftime("%Y%m%d-%H%M%S")
    backup_dir = root / "scratch/r004_candidate_backups"
    backup_dir.mkdir(parents=True, exist_ok=True)
    shutil.copy2(path, backup_dir / f"{path.name}.bak-{stamp}")


def find_line(lines, needle):
    target = stripped(needle)
    for idx, line in enumerate(lines):
        if stripped(line) == target:
            return idx
    return -1


def find_all(lines, needle):
    target = stripped(needle)
    return [idx for idx, line in enumerate(lines) if stripped(line) == target]


def function_start(lines):
    target = stripped(GEN_FUNC)
    for idx, line in enumerate(lines):
        if stripped(line).startswith(target):
            return idx
    raise ValueError("generated function not found")


def ensure_case(lines):
    changed = False
    if find_all(lines, CASE_LINE):
        return changed
    start = function_start(lines)
    switch_idx = -1
    case_idx = -1
    for idx in range(start, min(start + 200, len(lines))):
        if stripped(lines[idx]) == SWITCH_LINE:
            switch_idx = idx
            break
    if switch_idx < 0:
        raise ValueError("switch entry not found")
    for idx in range(switch_idx + 1, min(switch_idx + 120, len(lines))):
        if stripped(lines[idx]) == FIRST_CASE:
            case_idx = idx
            break
    if case_idx < 0:
        raise ValueError("candidate insertion point not found")
    lines.insert(case_idx, "        case 0x23f6f0u: goto label_23f6f0;\n")
    return True


def remove_case(lines):
    removed = False
    while True:
        idx = find_line(lines, CASE_LINE)
        if idx < 0:
            return removed
        del lines[idx]
        removed = True


def ensure_label(lines):
    changed = False
    if find_all(lines, LABEL_LINE):
        return changed
    start = function_start(lines)
    comment_idx = -1
    for idx in range(start, min(start + 20000, len(lines))):
        if stripped(lines[idx]) == stripped(LABEL_COMMENT):
            comment_idx = idx
            break
    if comment_idx < 0:
        raise ValueError("candidate code insertion point not found")
    lines.insert(comment_idx, "label_23f6f0:\n")
    return True


def remove_label(lines):
    removed = False
    while True:
        idx = find_line(lines, LABEL_LINE)
        if idx < 0:
            return removed
        del lines[idx]
        removed = True


def ensure_register(lines):
    changed = False
    if find_all(lines, REG_CANDIDATE):
        return changed
    before_idx = find_line(lines, REG_BEFORE)
    if before_idx < 0:
        raise ValueError("register insertion anchor not found")
    lines.insert(before_idx + 1, "        " + REG_CANDIDATE + "\n")
    return True


def remove_register(lines):
    removed = False
    while True:
        idx = find_line(lines, REG_CANDIDATE)
        if idx < 0:
            return removed
        del lines[idx]
        removed = True


def state(gen_lines, reg_lines):
    case = len(find_all(gen_lines, CASE_LINE)) > 0
    label = len(find_all(gen_lines, LABEL_LINE)) > 0
    reg = len(find_all(reg_lines, REG_CANDIDATE)) > 0
    return {"case": case, "label": label, "register": reg}


def audit_lines(state_dict):
    has_generated = state_dict["case"] and state_dict["label"]
    generated_mismatch = state_dict["case"] != state_dict["label"]
    if generated_mismatch:
        return "MISMATCH case/label"
    if state_dict["register"] and not has_generated:
        return "B2"
    if has_generated and not state_dict["register"]:
        return "B1"
    if has_generated and state_dict["register"]:
        return "B3"
    return "A"


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--root", default=".")
    parser.add_argument("--mode", choices=["none", "generated", "register", "both", "audit"])
    parser.add_argument("--backup", action="store_true")
    parser.add_argument("--gen", default="scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated/ps2_recompiled_functions_part_010.cpp")
    parser.add_argument("--reg", default="scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/register_functions.cpp")
    args = parser.parse_args()

    root = Path(args.root).resolve()
    gen_path = (root / args.gen).resolve()
    reg_path = (root / args.reg).resolve()

    if not gen_path.exists():
        print(f"GEN_MISSING={gen_path}")
        return 2
    if not reg_path.exists():
        print(f"REG_MISSING={reg_path}")
        return 2

    gen_lines = read_lines(gen_path)
    reg_lines = read_lines(reg_path)

    if args.mode == "audit":
        st = state(gen_lines, reg_lines)
        print(
            "audit "
            f"case={st['case']} label={st['label']} register={st['register']} mode={audit_lines(st)}"
        )
        return 0

    changed_gen = False
    changed_reg = False

    if args.mode == "none":
        gen_removed_case = remove_case(gen_lines)
        gen_removed_label = remove_label(gen_lines)
        changed_gen = gen_removed_case or gen_removed_label
        changed_reg = remove_register(reg_lines)
    elif args.mode == "generated":
        gen_added_case = ensure_case(gen_lines)
        gen_added_label = ensure_label(gen_lines)
        changed_gen = gen_added_case or gen_added_label
        changed_reg = remove_register(reg_lines)
    elif args.mode == "register":
        gen_removed_case = remove_case(gen_lines)
        gen_removed_label = remove_label(gen_lines)
        changed_gen = gen_removed_case or gen_removed_label
        changed_reg = ensure_register(reg_lines)
    elif args.mode == "both":
        gen_added_case = ensure_case(gen_lines)
        gen_added_label = ensure_label(gen_lines)
        changed_gen = gen_added_case or gen_added_label
        changed_reg = ensure_register(reg_lines)

    if args.backup:
        if changed_gen:
            backup_if_exists(gen_path, root)
        if changed_reg:
            backup_if_exists(reg_path, root)

    if changed_gen:
        write_lines(gen_path, gen_lines)
    if changed_reg:
        write_lines(reg_path, reg_lines)

    st = state(read_lines(gen_path), read_lines(reg_path))
    print(
        "apply "
        f"mode={args.mode} case={st['case']} label={st['label']} register={st['register']} audit={audit_lines(st)}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
