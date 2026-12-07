"""return stub 型 jump-in 候補の一括列挙（2026-12-03 ユーザー決定の形状条件）。

形状条件:
  - 対象 stub 関数の範囲内（--range で指定）
  - 命令語が 0x3e00008 = `jr $ra`
  - その直前が nop 語 (0x0) の列（1 件以上）→ 「nop 列の末尾の jr $ra」
  - register_functions.cpp にエントリが無い（未登録）
  - 生成 part 内に命令コメントがある（apply が label を挿入できる）

出力: audit/apply が読む candidate 形式（1 行 1 候補）と内訳一覧。
"""
import argparse, pathlib, re

GEN_DEFAULT = "scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated"
REG_DEFAULT = "scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/register_functions.cpp"
JR_RA = "0x3e00008"
NOP = "0x0"

instr_re = re.compile(r"^\s*// 0x([0-9a-fA-F]{1,8}): (\S+)\s+(.*)$")
func_re = re.compile(r"^void ((?:sub_|FUN_)[0-9A-Za-z_]+_0x([0-9A-Fa-f]+))\(uint8_t\* rdram")
reg_re = re.compile(r"// (0x[0-9a-fA-F]+)\s*$")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--gen", default=GEN_DEFAULT)
    ap.add_argument("--register", default=REG_DEFAULT)
    ap.add_argument("--lo", default="0x1faff0")
    ap.add_argument("--hi", default="0x200220")
    ap.add_argument("--out", required=True)
    ap.add_argument("--list-out")
    args = ap.parse_args()

    lo, hi = int(args.lo, 16), int(args.hi, 16)
    reg_path = pathlib.Path(args.register)
    registered = set()
    for line in reg_path.read_text(encoding="utf-8", errors="replace").splitlines():
        m = reg_re.search(line)
        if m:
            registered.add(int(m.group(1), 16))

    gen = pathlib.Path(args.gen)
    candidates = []
    jr_total = 0
    unreg_total = 0
    for part in sorted(gen.glob("ps2_recompiled_functions_part_*.cpp")):
        lines = part.read_text(encoding="utf-8", errors="replace").splitlines()
        cur_func = None
        cur_start = None
        parsed = []  # (idx, addr, word, rest)
        for i, line in enumerate(lines):
            fm = func_re.match(line)
            if fm:
                cur_func = fm.group(1)
                cur_start = int(fm.group(2), 16)
            im = instr_re.match(line)
            if im:
                parsed.append((i, int(im.group(1), 16), im.group(2).lower(), im.group(3).strip()))
        for k, (i, addr, word, rest) in enumerate(parsed):
            if not (lo <= addr < hi):
                continue
            if word != JR_RA:
                continue
            jr_total += 1
            if addr in registered:
                continue
            unreg_total += 1
            # nop 列チェック: 直前から語 0x0 が連続
            nops = 0
            j = k - 1
            while j >= 0 and parsed[j][2] == NOP and lo <= parsed[j][1] < hi:
                nops += 1
                j -= 1
            if nops == 0:
                continue
            candidates.append((addr, part.name, cur_func, cur_start, nops))

    candidates.sort()
    out = pathlib.Path(args.out)
    header = (
        f"gen={args.gen}\n"
        f"run=static_return_stub_shape\n"
        f"candidate_count={len(candidates)}\n"
        f"verdict_counts={{'REGISTER_BLOCK_ENTRY': {len(candidates)}}}\n"
        "\n"
    )
    body = []
    for addr, partname, func, fstart, nops in candidates:
        body.append(
            f"0x{addr:08X} registered=False range=0x{lo:08x}-0x{hi:08x} code_loc=True "
            f"func_start=False case=False label=False verdict=REGISTER_BLOCK_ENTRY "
            f"source=static_return_stub_shape confirmed_by_runtime_target=False "
            f"preceding_nops={nops} hits=0 part={partname} func={func} func_start=0x{fstart:x}"
        )
    out.write_text(header + "\n".join(body) + "\n", encoding="utf-8")

    if args.list_out:
        lst = [
            f"range=0x{lo:x}-0x{hi:x}",
            f"jr_ra_in_range={jr_total}",
            f"unregistered_jr_ra={unreg_total}",
            f"batch_shape_ok_nop_run={len(candidates)}",
            f"excluded_no_preceding_nop={unreg_total - len(candidates)}",
        ]
        for addr, partname, func, fstart, nops in candidates:
            lst.append(f"CAND 0x{addr:06x} nops={nops} func={func} part={partname}")
        pathlib.Path(args.list_out).write_text("\n".join(lst) + "\n", encoding="utf-8")

    print(f"jr_ra_in_range={jr_total}")
    print(f"unregistered_jr_ra={unreg_total}")
    print(f"batch_shape_ok_nop_run={len(candidates)}")
    print(f"excluded_no_preceding_nop={unreg_total - len(candidates)}")
    print(f"out={out}")


if __name__ == "__main__":
    main()
