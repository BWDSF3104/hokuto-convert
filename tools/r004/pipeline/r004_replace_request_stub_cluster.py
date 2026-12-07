import re
import sys

SKIP_PATH = r"scratch\ps2recomp_out_skip\ps2_recompiled_functions.cpp"
TARGET_PATH = r"scratch\vendor_unified\PS2Recomp\ps2xRuntime\src\runner\ps2_recompiled_functions.cpp"
OUT_PATH = r"scratch\r004_request_stub_cluster_dry_run.txt"

START_NAME = "sub_0029A1C0_0x29a1c0"
END_NAME = "sub_0029A6B0_0x29a6b0"
FUNC_RE = re.compile(r"^void (?P<name>[A-Za-z0-9_]+)\(uint8_t\* rdram, R5900Context\* ctx, PS2Runtime \*runtime\) \{\n")

def find_func_line(path, name):
    with open(path, "r", encoding="utf-8", errors="replace") as f:
        for i, line in enumerate(f):
            m = FUNC_RE.match(line)
            if m and m.group("name") == name:
                return i
    raise SystemExit(f"function not found in {path}: {name}")

def extract_block(path, start_name, end_name):
    start = find_func_line(path, start_name)
    with open(path, "r", encoding="utf-8", errors="replace") as f:
        lines = f.readlines()
    end = None
    for j in range(start + 1, len(lines)):
        m = FUNC_RE.match(lines[j])
        if m and m.group("name") == end_name:
            end = j
            break
    if end is None:
        raise SystemExit(f"end function not found after {start_name} in {path}: {end_name}")
    return lines[start:end]

def function_names(block):
    names = []
    for line in block:
        m = FUNC_RE.match(line)
        if m:
            names.append(m.group("name"))
    return names

def main():
    dry_run = "--apply" not in sys.argv
    if not dry_run:
        raise SystemExit("This helper is intentionally dry-run only. Apply cluster replacement after dynamic entry baseline is preserved.")

    current_block = extract_block(TARGET_PATH, START_NAME, END_NAME)
    skip_block = extract_block(SKIP_PATH, START_NAME, END_NAME)

    current_funcs = function_names(current_block)
    skip_funcs = function_names(skip_block)

    current_stub_count = sum(1 for line in current_block if "ps2_stubs::scePad2" in line or "ps2_stubs::scePad" in line)

    with open(OUT_PATH, "w", encoding="utf-8") as out:
        out.write(f"start_function={START_NAME}\n")
        out.write(f"end_function={END_NAME}\n")
        out.write(f"current_block_lines={len(current_block)}\n")
        out.write(f"skip_block_lines={len(skip_block)}\n")
        out.write(f"current_function_count={len(current_funcs)}\n")
        out.write(f"skip_function_count={len(skip_funcs)}\n")
        out.write(f"current_stub_lines={current_stub_count}\n")
        out.write("current_functions:\n")
        for name in current_funcs:
            out.write(f"  {name}\n")
        out.write("skip_functions:\n")
        for name in skip_funcs:
            out.write(f"  {name}\n")
        out.write("sample_current_first_lines:\n")
        for line in current_block[:25]:
            out.write(f"  {line}")
        out.write("sample_skip_first_lines:\n")
        for line in skip_block[:25]:
            out.write(f"  {line}")

    print(OUT_PATH)

if __name__ == "__main__":
    main()
