"""main ツリーと vendor_fps ツリーの register table 差分を出す（rebase 用）。

main 側にあり vendor_fps 側に無い `// 0x<addr>` 登録を列挙し、
vendor_fps の生成 code に命令コメントが存在するものだけ candidate 形式で出す。
"""
import argparse, pathlib, re

reg_re = re.compile(r"g_ps2RecompiledFunctionTable\[\d+\] = ((?:sub_|FUN_)[0-9A-Za-z_]+_0x[0-9A-Fa-f]+); // (0x[0-9a-fA-F]+)")
instr_re = re.compile(r"^\s*// 0x([0-9a-fA-F]{1,8}): ")


def registered(path):
    out = {}
    for line in pathlib.Path(path).read_text(encoding="utf-8", errors="replace").splitlines():
        m = reg_re.search(line)
        if m:
            out[int(m.group(2), 16)] = m.group(1)
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--main-register", default="scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/register_functions.cpp")
    ap.add_argument("--fps-register", default="scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/register_functions.cpp")
    ap.add_argument("--fps-gen", default="scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated")
    ap.add_argument("--out", required=True)
    ap.add_argument("--list-out")
    args = ap.parse_args()

    a = registered(args.main_register)
    b = registered(args.fps_register)
    only_main = sorted(set(a) - set(b))
    only_fps = sorted(set(b) - set(a))

    code_addrs = set()
    parts = {}
    for part in sorted(pathlib.Path(args.fps_gen).glob("ps2_recompiled_functions_part_*.cpp")):
        for line in part.read_text(encoding="utf-8", errors="replace").splitlines():
            m = instr_re.match(line)
            if m:
                addr = int(m.group(1), 16)
                code_addrs.add(addr)
                parts.setdefault(addr, part.name)

    applicable = [x for x in only_main if x in code_addrs]
    not_in_code = [x for x in only_main if x not in code_addrs]

    lines = [
        f"gen={args.fps_gen}",
        "run=register_table_diff_main_to_fps",
        f"candidate_count={len(applicable)}",
        "verdict_counts={'REGISTER_BLOCK_ENTRY': %d}" % len(applicable),
        "",
    ]
    for addr in applicable:
        lines.append(
            f"0x{addr:08X} registered=False code_loc=True func_start=False case=False label=False "
            f"verdict=REGISTER_BLOCK_ENTRY source=register_table_diff_main_to_fps "
            f"confirmed_by_runtime_target=False hits=0 part={parts[addr]} main_symbol={a[addr]}"
        )
    pathlib.Path(args.out).write_text("\n".join(lines) + "\n", encoding="utf-8")

    if args.list_out:
        lst = [
            f"main_registered={len(a)}",
            f"fps_registered={len(b)}",
            f"only_in_main={len(only_main)}",
            f"only_in_fps={len(only_fps)}",
            f"applicable_in_fps_code={len(applicable)}",
            f"not_in_fps_code={len(not_in_code)}",
        ]
        for x in only_main:
            lst.append(f"MISSING 0x{x:06x} main_symbol={a[x]} in_fps_code={'yes' if x in code_addrs else 'no'}")
        for x in only_fps:
            lst.append(f"FPS_ONLY 0x{x:06x} symbol={b[x]}")
        pathlib.Path(args.list_out).write_text("\n".join(lst) + "\n", encoding="utf-8")

    print(f"main_registered={len(a)}")
    print(f"fps_registered={len(b)}")
    print(f"only_in_main={len(only_main)}")
    print(f"only_in_fps={len(only_fps)}")
    print(f"applicable_in_fps_code={len(applicable)}")
    print(f"not_in_fps_code={len(not_in_code)}")


if __name__ == "__main__":
    main()
