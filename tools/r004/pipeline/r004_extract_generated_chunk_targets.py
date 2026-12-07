import re
import sys
from pathlib import Path

GEN_DIR = Path(r"scratch\vendor_unified\PS2Recomp\ps2xRuntime\src\runner\generated")
REG_PATH = Path(r"scratch\vendor_unified\PS2Recomp\ps2xRuntime\src\runner\register_functions.cpp")
FUNC_RE = re.compile(r"^void (?P<name>[A-Za-z0-9_]+)\(uint8_t\* rdram, R5900Context\* ctx, PS2Runtime \*runtime\) \{\n")
TARGET_RE = re.compile(r"dispatchGuestBranch\(rdram, ctx, 0x([0-9a-fA-F]+)u")

def main():
    if len(sys.argv) < 3:
        raise SystemExit("usage: r004_extract_generated_chunk_targets.py <output_path> <function_name> ...")
    out_path = Path(sys.argv[1])
    wanted = sys.argv[2:]

    blocks = {}
    for part in sorted(GEN_DIR.glob("*.cpp")):
        text = part.read_text(encoding="utf-8", errors="replace").splitlines(keepends=True)
        starts = []
        for i, line in enumerate(text):
            if FUNC_RE.match(line):
                starts.append(i)
        for idx, start in enumerate(starts):
            m = FUNC_RE.match(text[start])
            name = m.group("name")
            if name not in wanted:
                continue
            end = starts[idx + 1] if idx + 1 < len(starts) else len(text)
            blocks[name] = text[start:end]

    reg_addrs = set()
    for line in REG_PATH.read_text(encoding="utf-8", errors="replace").splitlines():
        m = re.search(r"// 0x([0-9a-fA-F]+)", line)
        if m:
            reg_addrs.add(m.group(1).lower())

    out = []
    for name in wanted:
        block = blocks.get(name)
        if block is None:
            out.append(f"function={name} found=no\n")
            continue
        targets = []
        for line in block:
            m = TARGET_RE.search(line)
            if m:
                targets.append(m.group(1).lower())
        unique = []
        seen = set()
        for target in targets:
            if target not in seen:
                seen.add(target)
                unique.append(target)
        unregistered = [target for target in unique if target not in reg_addrs]
        out.append(f"function={name} found=yes dispatch_targets={len(targets)} unique_targets={len(unique)} unregistered={len(unregistered)}\n")
        for target in unique:
            out.append(f"  0x{target} registered={'yes' if target in reg_addrs else 'no'}\n")
    out_path.write_text("\n".join(out), encoding="utf-8")
    print(out_path)

if __name__ == "__main__":
    main()
