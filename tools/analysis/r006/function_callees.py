"""生成コード内の関数開始住所から、その関数本体が呼ぶ / 飛ぶ 先を一覧する（R006）。

PS2Recomp 生成コード `ps2_recompiled_functions.cpp` を走査し、指定住所から次の
`// Function:` ヘッダまたは `void sub_..._<addr>(` 定義までを関数本体とみなす。
本体中の `jal func_X` / `j func_X` コメントと `dispatchGuestBranch(... 0xTARGETu, 0xSOURCEu ...)`
から callee を抽出する。

使い方:
  python tools/analysis/r006/function_callees.py --addr 0x143260 --addr 0x1443b0 \
      --out scratch/r006_function_callees.txt
"""

import argparse
import re
from pathlib import Path

DEFAULT_SRC = "scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/ps2_recompiled_functions.cpp"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--src", default=DEFAULT_SRC)
    ap.add_argument("--addr", action="append", required=True, help="function start address (hex)")
    ap.add_argument("--out", default="scratch/r006_function_callees.txt")
    ap.add_argument("--max-lines", type=int, default=4000, help="scan window per function")
    args = ap.parse_args()

    text = Path(args.src).read_text(encoding="utf-8", errors="replace")
    lines = text.splitlines()

    defs = []
    for i, line in enumerate(lines):
        m = re.match(r"void sub_([0-9A-Fa-f]+)_0x([0-9a-fA-F]+)\s*\(", line)
        if m:
            defs.append((i, int(m.group(2), 16)))

    def enclosing(idx):
        best = None
        for i, a in defs:
            if i <= idx:
                best = (i, a)
            else:
                break
        return best

    def label_line(addr):
        pat = re.compile(r"// 0x%06x:" % addr)
        for i, line in enumerate(lines):
            if pat.search(line):
                return i
        return None

    out = []
    for raw in args.addr:
        addr = int(raw, 16)
        start = None
        for i, a in defs:
            if a == addr:
                start = i
                break
        mode = "function"
        if start is None:
            li = label_line(addr)
            if li is None:
                out.append(f"ADDR 0x{addr:08x}: not found in {args.src}")
                continue
            enc = enclosing(li)
            if enc is None:
                out.append(f"ADDR 0x{addr:08x}: label found but no enclosing function")
                continue
            start, enc_addr = enc
            mode = f"label inside 0x{enc_addr:08x} (label line {li - start})"
        ends = [i for i, a in defs if i > start]
        end = min(ends) if ends else min(len(lines), start + args.max_lines)
        body = "\n".join(lines[start:end])
        callees = {}
        for m in re.finditer(r"// 0x([0-9a-f]{6,8}): 0x[0-9a-f]+ +jal\s+func_([0-9A-Fa-f]+)", body):
            callees.setdefault(int(m.group(2), 16), []).append(int(m.group(1), 16))
        for m in re.finditer(r"// 0x([0-9a-f]{6,8}): 0x[0-9a-f]+ +j\s+func_([0-9A-Fa-f]+)", body):
            callees.setdefault(int(m.group(2), 16), []).append(int(m.group(1), 16))
        for m in re.finditer(r"dispatchGuestBranch\(rdram, ctx, 0x([0-9A-Fa-f]+)u, 0x([0-9A-Fa-f]+)u", body):
            callees.setdefault(int(m.group(1), 16), []).append(int(m.group(2), 16))
        out.append(f"ADDR 0x{addr:08x} [{mode}] body_lines={end - start} distinct_callees={len(callees)}")
        for callee in sorted(callees):
            out.append(f"  -> 0x{callee:08x} from " + ", ".join(f"0x{s:08x}" for s in sorted(set(callees[callee]))[:6]))

    Path(args.out).parent.mkdir(parents=True, exist_ok=True)
    Path(args.out).write_text("\n".join(out) + "\n", encoding="utf-8")
    print(args.out)


if __name__ == "__main__":
    main()
