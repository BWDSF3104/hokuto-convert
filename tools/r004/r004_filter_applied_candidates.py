import argparse
import re
from pathlib import Path

MAIN = Path(r"S:\Documents\Kilo_Commons\HokutoConvert")
REG_DEFAULT = MAIN / r"scratch\vendor_unified\PS2Recomp\ps2xRuntime\src\runner\register_functions.cpp"
cand_re = re.compile(r"^(0x[0-9a-fA-F]{1,8}).*verdict=(REGISTER_BLOCK_ENTRY|REGISTER_FUNC_START)")
reg_re = re.compile(r"g_ps2RecompiledFunctionTable\[(\d+)\] = (sub_[0-9A-Fa-f]+_0x[0-9a-fA-F]+); // (0x[0-9a-fA-F]+)")

def registered_addrs(register_path):
    out = set()
    with register_path.open("r", encoding="utf-8", errors="replace") as f:
        for line in f:
            m = reg_re.search(line)
            if m:
                out.add(int(m.group(3), 16))
    return out

def resolve_candidate(path):
    p = Path(path)
    if p.exists():
        return p
    alt = MAIN / "runner_config/harvest" / p.name
    return alt if alt.exists() else p

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--candidate", action="append", required=True)
    ap.add_argument("--register", type=Path, default=REG_DEFAULT)
    ap.add_argument("--out", type=Path, required=True)
    args = ap.parse_args()

    reg_addrs = registered_addrs(args.register)
    seen = set()
    lines = []
    skipped = []
    for cand in args.candidate:
        cand = resolve_candidate(cand)
        if not cand.exists():
            raise SystemExit(f"candidate not found: {cand}")
        for line in cand.read_text(encoding="utf-8", errors="replace").splitlines():
            m = cand_re.search(line)
            if not m:
                continue
            addr = int(m.group(1), 16)
            if addr in reg_addrs:
                if addr not in seen:
                    seen.add(addr)
                    lines.append(line)
            else:
                skipped.append(m.group(1))

    if not args.out.parent.exists():
        args.out.parent.mkdir(parents=True)
    with args.out.open("w", encoding="utf-8", newline="") as f:
        f.write(f"applied_candidate_count={len(seen)}\n")
        f.write(f"skipped_not_registered={len(skipped)}\n")
        for line in lines:
            f.write(line + "\n")
    print(f"out={args.out} applied_candidate_count={len(seen)} skipped_not_registered={len(skipped)}")

if __name__ == "__main__":
    main()
