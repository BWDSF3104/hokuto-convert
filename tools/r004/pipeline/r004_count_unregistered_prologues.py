import re
from pathlib import Path

GEN_DIR = Path(r"scratch\vendor_unified\PS2Recomp\ps2xRuntime\src\runner\generated")
REG_PATH = Path(r"scratch\vendor_unified\PS2Recomp\ps2xRuntime\src\runner\register_functions.cpp")
OUT_PATH = Path(r"scratch\r004_unregistered_prologue_candidates.txt")

PROLOGUE_RE = re.compile(r"// 0x([0-9A-Fa-f]+): 0x[0-9A-Fa-f]+ +addiu +\$sp, \$sp, -")
REG_COMMENT_RE = re.compile(r"// 0x([0-9A-Fa-f]+)")
CASE_RE = re.compile(r"case 0x([0-9A-Fa-f]+)u:")

def main():
    reg_addrs = set()
    for line in REG_PATH.read_text(encoding="utf-8", errors="replace").splitlines():
        m = REG_COMMENT_RE.search(line)
        if m:
            reg_addrs.add(int(m.group(1), 16))

    case_addrs = set()
    prologue_addrs = []
    for part in sorted(GEN_DIR.glob("*.cpp")):
        text = part.read_text(encoding="utf-8", errors="replace")
        for m in CASE_RE.finditer(text):
            case_addrs.add(int(m.group(1), 16))
        for m in PROLOGUE_RE.finditer(text):
            prologue_addrs.append(int(m.group(1), 16))

    uniq = sorted(set(prologue_addrs))
    registered = [addr for addr in uniq if addr in reg_addrs]
    with_case = [addr for addr in uniq if addr in case_addrs]
    missing = [addr for addr in uniq if addr not in reg_addrs]

    out = []
    out.append(f"generated_parts={len(list(GEN_DIR.glob('*.cpp')))}")
    out.append(f"prologue_candidate_count={len(uniq)}")
    out.append(f"prologue_registered_count={len(registered)}")
    out.append(f"prologue_case_count={len(with_case)}")
    out.append(f"prologue_unregistered_count={len(missing)}")
    out.append("first_100_unregistered:")
    for addr in missing[:100]:
        out.append(f"  0x{addr:08X}")
    OUT_PATH.write_text("\n".join(out) + "\n", encoding="utf-8")
    print(OUT_PATH)

if __name__ == "__main__":
    main()
