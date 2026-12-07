import re
import sys
from pathlib import Path

REG_PATH = Path(r"scratch\vendor_unified\PS2Recomp\ps2xRuntime\src\runner\register_functions.cpp")
ADDR_RE = re.compile(r"addr=0x([0-9A-Fa-f]{4,8})")

def load_reg():
    reg = set()
    for line in REG_PATH.read_text(encoding="utf-8", errors="replace").splitlines():
        m = re.search(r"// 0x([0-9A-Fa-f]+)", line)
        if m:
            reg.add(int(m.group(1), 16))
    return reg

def analyze(path):
    reg = load_reg()
    addrs = []
    for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
        for m in ADDR_RE.finditer(line):
            try:
                addrs.append(int(m.group(1), 16))
            except ValueError:
                pass
    uniq = sorted(set(addrs))
    registered = [addr for addr in uniq if addr in reg]
    missing = [addr for addr in uniq if addr not in reg]
    return len(uniq), len(registered), len(missing), [f"0x{addr:08X}" for addr in missing]

def main():
    if len(sys.argv) < 2:
        raise SystemExit("usage: r004_estimate_candidate_gap.py <candidate_files...>")
    out_path = Path(r"scratch\r004_dynamic_candidate_gap_estimate.txt")
    blocks = []
    totals = [0,0,0]
    for arg in sys.argv[1:]:
        path = Path(arg)
        if not path.exists():
            blocks.append(f"file={arg}\nexists=no\n")
            continue
        total, reg, miss, missing = analyze(path)
        totals[0] += total
        totals[1] += reg
        totals[2] += miss
        blocks.append(f"file={arg}\nunique_candidates={total}\nregistered={reg}\nmissing={miss}\nmissing_addrs=\n" + "\n".join(f"  {addr}" for addr in missing) + "\n")
    blocks.append(f"TOTAL unique candidates={totals[0]}\nregistered={totals[1]}\nmissing={totals[2]}\n")
    out_path.write_text("\n".join(blocks), encoding="utf-8")
    print(out_path)

if __name__ == "__main__":
    main()
