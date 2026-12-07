"""R004 静的 dispatch candidate 抽出.

目的:
  実行観測 1 件ずつの dynamic entry 収集ではなく、guest データ領域に存在する
  「code 領域を指す 32bit word」を一括走査し、dispatch table へ登録可能な候補の全体像を出す。

手順:
  1. ELF の non-exec PT_LOAD 領域の全 word を読む（.data / .rodata / リロケート済み初期値）。
  2. 値が code 領域 (`0x100008 .. code_end`) 内で 4 alignment のものを pointer 候補化する。
  3. 候補が generated code の命令境界 comment に存在するか、登録済みか、case/label を持つかを照合する。
  4. applier v2 がそのまま使える candidate 形式で出力する（verdict=REGISTER_BLOCK_ENTRY）。

使い方:
  python tools/r004/r004_static_dispatch_candidates.py [--elf scratch/extracted/SLPM_666.60]
        [--out scratch/r004_candidates_static_pointer.txt]

注意:
  「候補」は命令境界・switch head・register 整合の検証を applier v2 と audit が通した場合だけ登録する。
  prologue 候補の無条件一括登録は行わない。
"""

from __future__ import annotations

import argparse
import re
from pathlib import Path

MAIN = Path(__file__).resolve().parents[2]

GEN_DIR = MAIN / "scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated"
REG_PATH = MAIN / "scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/register_functions.cpp"

ENTRY = 0x100008
HEADER_RE = re.compile(r"^void sub_([0-9A-Fa-f]+)_0x([0-9a-fA-F]+)\(uint8_t\* rdram, R5900Context\* ctx, PS2Runtime \*runtime\) \{")
INSTR_RE = re.compile(r"^\s*// 0x([0-9a-fA-F]{1,8}): ")
CASE_RE = re.compile(r"case 0x([0-9a-fA-F]{1,8})u: goto label_")
LABEL_RE = re.compile(r"^label_([0-9a-fA-F]{1,8}):")
SWITCH_RE = re.compile(r"^\s*switch \(ctx->pc\) \{")
REG_RE = re.compile(r"g_ps2RecompiledFunctionTable\[(\d+)\] = (sub_[0-9A-Fa-f]+_0x[0-9a-fA-F]+); // (0x[0-9a-fA-F]+)")
REG_COMMENT_RE = re.compile(r"// 0x([0-9a-fA-F]+)")


def elf_sections(path: Path) -> list[dict]:
    """ELF32 section table から data 領域 (.data/.rodata/.bss 等) を取り出す。"""
    data = path.read_bytes()
    if data[:4] != b"\x7fELF":
        raise SystemExit(f"not ELF: {path}")
    u16 = lambda o: int.from_bytes(data[o:o + 2], "little")
    u32 = lambda o: int.from_bytes(data[o:o + 4], "little")
    e_shoff, e_shentsize, e_shnum, e_shstrndx = u32(0x20), u16(0x2E), u16(0x30), u16(0x32)
    if e_shoff == 0 or e_shnum == 0:
        return []
    strtab_off = u32(e_shoff + e_shstrndx * e_shentsize + 16)
    strtab_size = u32(e_shoff + e_shstrndx * e_shentsize + 20)
    strtab = data[strtab_off:strtab_off + strtab_size].split(b"\x00")

    out = []
    for i in range(e_shnum):
        off = e_shoff + i * e_shentsize
        name_off = u32(off)
        end = data.find(b"\x00", strtab_off + name_off)
        name = data[strtab_off + name_off:end].decode("ascii", "replace")
        sh_type, sh_addr, sh_offset, sh_size, sh_flags = u32(off + 4), u32(off + 12), u32(off + 16), u32(off + 20), u32(off + 8)
        out.append({
            "name": name,
            "type": sh_type,
            "addr": sh_addr,
            "offset": sh_offset,
            "size": sh_size,
            "alloc": bool(sh_flags & 1),
            "exec": bool(sh_flags & 4),
            "bytes": data[sh_offset:sh_offset + sh_size],
        })
    return out


def elf_segments(path: Path) -> list[dict]:
    data = path.read_bytes()
    if data[:4] != b"\x7fELF":
        raise SystemExit(f"not ELF: {path}")
    u16 = lambda o: int.from_bytes(data[o:o + 2], "little")
    u32 = lambda o: int.from_bytes(data[o:o + 4], "little")
    e_phoff, e_phentsize, e_phnum = u32(0x1C), u16(0x2A), u16(0x2C)
    segs = []
    for i in range(e_phnum):
        off = e_phoff + i * e_phentsize
        p_type, p_offset, p_vaddr, _paddr, p_filesz, p_memsz, p_flags = (
            u32(off), u32(off + 4), u32(off + 8), u32(off + 12), u32(off + 16), u32(off + 20), u32(off + 24)
        )
        if p_type != 1:  # PT_LOAD
            continue
        segs.append({
            "vaddr": p_vaddr,
            "filesz": p_filesz,
            "memsz": p_memsz,
            "exec": bool(p_flags & 1),
            "bytes": data[p_offset:p_offset + p_filesz],
        })
    return segs


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--elf", type=Path, default=MAIN / "scratch/extracted/SLPM_666.60")
    ap.add_argument("--out", type=Path, default=MAIN / "scratch/r004_candidates_static_pointer.txt")
    ap.add_argument("--report", type=Path, default=MAIN / "scratch/r004_static_pointer_report.txt")
    args = ap.parse_args()

    segs = elf_segments(args.elf)
    sections = elf_sections(args.elf)
    code_ranges = [(s["addr"], s["addr"] + s["size"]) for s in sections if s["alloc"] and s["exec"] and s["type"] == 1]
    data_units = [s for s in sections if s["alloc"] and not s["exec"] and s["type"] == 1]
    if not code_ranges:  # セクションフラグが使えない ELF は segment で代替
        code_ranges = [(s["vaddr"], s["vaddr"] + s["memsz"]) for s in segs if s["exec"]]
        data_units = [
            {"name": f"seg0x{s['vaddr']:x}", "addr": s["vaddr"], "size": s["filesz"], "bytes": s["bytes"]}
            for s in segs if not s["exec"]
        ]
    if not code_ranges:
        raise SystemExit("no executable code range found")
    code_start = min(a for a, _ in code_ranges)
    code_end = max(b for _, b in code_ranges)


    print("[1/3] scanning instruction boundaries ...")
    instr_addrs: set[int] = set()
    func_ranges: list[tuple[int, int]] = []
    switch_funcs: set[int] = set()
    cases: set[int] = set()
    labels: set[int] = set()
    parts = sorted(GEN_DIR.glob("ps2_recompiled_functions_part_*.cpp"))
    cur_entry: int | None = None
    cur_max = 0
    cur_has_switch = False
    for part in parts:
        text = part.read_text(encoding="utf-8", errors="replace")
        for line in text.splitlines():
            m = HEADER_RE.match(line)
            if m:
                if cur_entry is not None:
                    func_ranges.append((cur_entry, cur_max + 4))
                    if cur_has_switch:
                        switch_funcs.add(cur_entry)
                cur_entry = int(m.group(2), 16)
                cur_max = cur_entry
                cur_has_switch = False
                continue
            if cur_entry is None:
                continue
            m = SWITCH_RE.match(line)
            if m:
                cur_has_switch = True
                continue
            m = INSTR_RE.match(line)
            if m:
                a = int(m.group(1), 16)
                instr_addrs.add(a)
                cur_max = max(cur_max, a)
                continue
            m = CASE_RE.search(line)
            if m:
                cases.add(int(m.group(1), 16))
                continue
            m = LABEL_RE.match(line)
            if m:
                try:
                    labels.add(int(m.group(1), 16))
                except ValueError:
                    pass
    if cur_entry is not None:
        func_ranges.append((cur_entry, cur_max + 4))
        if cur_has_switch:
            switch_funcs.add(cur_entry)
    print(f"    functions={len(func_ranges)} instruction_boundaries={len(instr_addrs)} switch_heads={len(switch_funcs)}")

    print("[2/3] scanning registered set ...")
    registered: set[int] = set()
    for line in REG_PATH.read_text(encoding="utf-8", errors="replace").splitlines():
        m = REG_RE.search(line)
        if m:
            registered.add(int(m.group(3), 16))
            continue
        m = REG_COMMENT_RE.search(line)
        if m:
            registered.add(int(m.group(1), 16))
    print(f"    registered={len(registered)}")

    print("[3/3] scanning image words outside generated function ranges ...")
    # この ELF は単一 RWX セクションに code と初期化 data が同居するため、「関数範囲外」を data とみなす。
    # .bss（0x2FC380 以降）は load 時に 0 なので静的走査では候補が出ない。実行時 harvest は別途必要。
    exec_segs = [s for s in segs if s["exec"]]
    if not exec_segs:
        raise SystemExit("no executable PT_LOAD")
    func_ranges_sorted = sorted(func_ranges)

    def in_func(v: int) -> bool:
        lo, hi = 0, len(func_ranges_sorted) - 1
        while lo <= hi:
            mid = (lo + hi) // 2
            a, b = func_ranges_sorted[mid]
            if v < a:
                hi = mid - 1
            elif v >= b:
                lo = mid + 1
            else:
                return True
        return False

    pointer_words: dict[int, int] = {}
    scanned_data_words = 0
    for seg in exec_segs:
        b = seg["bytes"]
        n = (len(b) // 4) * 4
        for i in range(0, n, 4):
            where = seg["vaddr"] + i
            if in_func(where):
                continue
            scanned_data_words += 1
            v = int.from_bytes(b[i:i + 4], "little")
            if v >= ENTRY and (v & 3) == 0 and in_func(v):
                pointer_words.setdefault(v, where)

    print(f"    data_words_scanned={scanned_data_words} unique_code_pointers={len(pointer_words)}")

    stats = {
        "data_words_pointing_to_code": len(pointer_words),
        "on_instruction_boundary": 0,
        "already_registered": 0,
        "has_case": 0,
        "has_label": 0,
        "in_switch_function": 0,
        "func_start": 0,
    }
    candidates = []
    func_starts = {fs for fs, _ in func_ranges}
    for addr in sorted(pointer_words):
        if addr not in instr_addrs:
            continue
        stats["on_instruction_boundary"] += 1
        if addr in registered:
            stats["already_registered"] += 1
            continue
        if addr in cases:
            stats["has_case"] += 1
        if addr in labels:
            stats["has_label"] += 1
        rng = next(((fs, fe) for fs, fe in func_ranges if fs <= addr < fe), None)
        if rng is None:
            continue
        if rng[0] in switch_funcs:
            stats["in_switch_function"] += 1
        verdict = "REGISTER_FUNC_START" if addr in func_starts else "REGISTER_BLOCK_ENTRY"
        if verdict == "REGISTER_FUNC_START":
            stats["func_start"] += 1
        candidates.append(
            f"0x{addr:08x} registered=False range=0x{rng[0]:08X}-0x{rng[1]:08X} code_loc=True "
            f"func_start={str(addr in func_starts)} case={str(addr in cases)} label={str(addr in labels)} "
            f"verdict={verdict} source=static_pointer_scan confirmed_by_runtime_target=False"
        )

    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_text("\n".join(candidates) + "\n", encoding="utf-8")

    lines = ["# R004 静的 dispatch candidate 抽出レポート", ""]
    lines.append(f"- ELF: `{args.elf}`")
    lines.append(f"- code 領域: 0x{code_start:08x} .. 0x{code_end:08x}")
    lines.append(f"- data 領域の code 向け word 数（unique addr）: {stats['data_words_pointing_to_code']}")
    for k, v in stats.items():
        lines.append(f"- {k}: {v}")
    lines.append("")
    lines.append(f"- candidate 出力: `{args.out.relative_to(MAIN)}`（applier v2 互換形式）")
    lines.append("")
    lines.append("## 使い方")
    lines.append("")
    lines.append("```text")
    lines.append(f"python tools\\r004\\pipeline\\r004_apply_dispatch_entries_v2.py {args.out.relative_to(MAIN)}")
    lines.append(f"python tools\\r004\\pipeline\\r004_apply_dispatch_entries_v2.py {args.out.relative_to(MAIN)} --apply")
    lines.append(f"python tools\\r004\\audit_register_symbols.py --candidate {args.out.relative_to(MAIN)}")
    lines.append("```")
    lines.append("")
    lines.append("登録は audit PASS 化できる候補に限る。`confirmed_by_runtime_target=False` は実行観測なしの意味。")
    args.report.write_text("\n".join(lines) + "\n", encoding="utf-8")

    print(f"candidate={args.out}")
    print(f"report={args.report}")
    for k, v in stats.items():
        print(f"{k}={v}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

