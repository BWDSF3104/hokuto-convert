import re
import sys

SKIP_PATH = r"scratch\ps2recomp_out_skip\ps2_recompiled_functions.cpp"
TARGET_PATH = r"scratch\vendor_unified\PS2Recomp\ps2xRuntime\src\runner\ps2_recompiled_functions.cpp"
OUT_PATH = r"scratch\vendor_unified\PS2Recomp\ps2xRuntime\src\runner\ps2_recompiled_functions.cpp"
BACKUP_PATH = r"scratch\r004_generated_before_asset_wrapper.cpp"

FUNCTIONS = [
    "sub_0029A3C8_0x29a3c8",
    "sub_0029A4A0_0x29a4a0",
    "sub_0029A570_0x29a570",
]

FUNC_RE = re.compile(r"^void (?P<name>[A-Za-z0-9_]+)\(uint8_t\* rdram, R5900Context\* ctx, PS2Runtime \*runtime\) \{\n")

def extract_functions(path, wanted):
    with open(path, "r", encoding="utf-8", errors="replace") as f:
        lines = f.readlines()
    out = {}
    i = 0
    while i < len(lines):
        m = FUNC_RE.match(lines[i])
        if not m:
            i += 1
            continue
        name = m.group("name")
        start = i
        j = i + 1
        while j < len(lines):
            if FUNC_RE.match(lines[j]):
                break
            j += 1
        if name in wanted:
            out[name] = lines[start:j]
        i = j
    return out

def replace_functions(path, replacements, backup_path, out_path):
    with open(path, "r", encoding="utf-8", errors="replace") as f:
        lines = f.readlines()
    with open(backup_path, "w", encoding="utf-8") as out:
        out.writelines(lines)
    result = []
    i = 0
    replaced = []
    while i < len(lines):
        m = FUNC_RE.match(lines[i])
        if not m:
            result.append(lines[i])
            i += 1
            continue
        name = m.group("name")
        start = i
        j = i + 1
        while j < len(lines):
            if FUNC_RE.match(lines[j]):
                break
            j += 1
        if name in replacements:
            result.extend(replacements[name])
            replaced.append(name)
        else:
            result.extend(lines[start:j])
        i = j
    with open(out_path, "w", encoding="utf-8") as out:
        out.writelines(result)
    return replaced

def main():
    dry_run = "--apply" not in sys.argv
    replacements = extract_functions(SKIP_PATH, set(FUNCTIONS))
    missing = [name for name in FUNCTIONS if name not in replacements]
    if missing:
        raise SystemExit(f"missing skip functions: {', '.join(missing)}")
    if dry_run:
        print("dry-run")
        for name in FUNCTIONS:
            print(f"would replace {name} with {len(replacements[name])} lines")
        return
    replaced = replace_functions(TARGET_PATH, replacements, BACKUP_PATH, OUT_PATH)
    print("replaced: " + ", ".join(replaced))
    print(f"backup: {BACKUP_PATH}")

if __name__ == "__main__":
    main()
