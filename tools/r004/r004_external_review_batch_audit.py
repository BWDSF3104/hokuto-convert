from __future__ import annotations

import argparse
import bisect
import csv
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]

ENTRY = 0x100008

HEADER_RE = re.compile(
    r"^\s*void\s+(?P<name>[A-Za-z0-9_]+)_0x(?P<start>[0-9a-fA-F]{1,8})\(uint8_t\* rdram, R5900Context\* ctx, PS2Runtime \*runtime\) \{$"
)
CASE_RE = re.compile(r"^\s*case\s+0x([0-9a-fA-F]{1,8})u:\s+goto\s+label_")
LABEL_RE = re.compile(r"^\s*label_([0-9a-fA-F]{1,8}):")
SWITCH_RE = re.compile(r"^\s*switch\s*\(ctx->pc\)\s*\{")
REG_RE = re.compile(r"g_ps2RecompiledFunctionTable\[(\d+)\]\s*=\s*([A-Za-z0-9_]+)\s*;\s*//\s*(0x[0-9a-fA-F]+)")
INSTR_RE = re.compile(r"^\s*//\s*0x([0-9a-fA-F]{1,8}):\s+0x[0-9A-Fa-f]+\s+([a-zA-Z_0-9.]+)\s*(.*?)\s*$")
ADDIU_SP_RE = re.compile(r"\$sp,\s+\$sp,\s+-0x[0-9A-Fa-f]+(?:\s+\(Delay Slot\))?")
JAL_FUNC_RE = re.compile(r"\bfunc_([0-9A-Fa-f]+)\b")
BRANCH_OPS = {"jr", "jal", "jalr", "j"}
RETURN_OPS = {"jr", "j"}


def load_registered(path: Path) -> set[int]:
    out: set[int] = set()
    if not path.exists():
        return out
    for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
        m = REG_RE.search(line)
        if m:
            out.add(int(m.group(3), 16))
    return out


def load_ghidra(path: Path) -> dict[int, tuple[str, int]]:
    out: dict[int, tuple[str, int]] = {}
    if not path.exists():
        return out
    with path.open("r", encoding="utf-8", errors="replace") as f:
        first = True
        for line in f:
            if first:
                first = False
                continue
            parts = line.rstrip("\n").split(",")
            if len(parts) < 4:
                continue
            try:
                start = int(parts[1], 16)
                end = int(parts[2], 16)
                out[start] = (parts[0], end)
            except ValueError:
                continue
    return out


def elf_sections(path: Path) -> list[dict]:
    data = path.read_bytes()
    if data[:4] != b"\x7fELF":
        return []
    u16 = lambda o: int.from_bytes(data[o : o + 2], "little")
    u32 = lambda o: int.from_bytes(data[o : o + 4], "little")
    e_shoff, e_shentsize, e_shnum, e_shstrndx = u32(0x20), u16(0x2E), u16(0x30), u16(0x32)
    if e_shoff == 0 or e_shnum == 0:
        return []
    strtab_off = u32(e_shoff + e_shstrndx * e_shentsize + 16)
    strtab_size = u32(e_shoff + e_shstrndx * e_shentsize + 20)
    strtab = data[strtab_off : strtab_off + strtab_size].split(b"\x00")
    out = []
    for i in range(e_shnum):
        off = e_shoff + i * e_shentsize
        name_off = u32(off)
        end = data.find(b"\x00", strtab_off + name_off)
        name = data[strtab_off + name_off : end].decode("ascii", "replace")
        sh_type, sh_addr, sh_offset, sh_size, sh_flags = u32(off + 4), u32(off + 12), u32(off + 16), u32(off + 20), u32(off + 8)
        out.append(
            {
                "name": name,
                "type": sh_type,
                "addr": sh_addr,
                "offset": sh_offset,
                "size": sh_size,
                "filesz": sh_size,
                "alloc": bool(sh_flags & 1),
                "exec": bool(sh_flags & 4),
                "bytes": data[sh_offset : sh_offset + sh_size],
            }
        )
    return out


def elf_segments(path: Path) -> list[dict]:
    data = path.read_bytes()
    if data[:4] != b"\x7fELF":
        return []
    u16 = lambda o: int.from_bytes(data[o : o + 2], "little")
    u32 = lambda o: int.from_bytes(data[o : o + 4], "little")
    e_phoff, e_phentsize, e_phnum = u32(0x1C), u16(0x2A), u16(0x2C)
    segs = []
    for i in range(e_phnum):
        off = e_phoff + i * e_phentsize
        p_type, p_offset, p_vaddr, _paddr, p_filesz, p_memsz, p_flags = (
            u32(off),
            u32(off + 4),
            u32(off + 8),
            u32(off + 12),
            u32(off + 16),
            u32(off + 20),
            u32(off + 24),
        )
        if p_type != 1:
            continue
        segs.append(
            {
                "vaddr": p_vaddr,
                "filesz": p_filesz,
                "memsz": p_memsz,
                "exec": bool(p_flags & 1),
                "bytes": data[p_offset : p_offset + p_filesz],
            }
        )
    return segs


def scan_static_pointers(
    elf_path: Path, instr_addrs: set[int], func_ranges: list[tuple[int, int]]
) -> tuple[set[int], list[str]]:
    if not elf_path.exists():
        return set(), ["elf_missing"]
    segs = elf_segments(elf_path)
    exec_segs = [s for s in segs if s["exec"]]
    notes: list[str] = []
    out: set[int] = set()

    if not exec_segs:
        sections = elf_sections(elf_path)
        data_units = [s for s in sections if s["alloc"] and not s["exec"] and s["type"] == 1]
        if not data_units:
            return set(), ["no_data_sections"]
        scanned = 0
        for sec in data_units:
            buf = sec.get("bytes", b"")
            if len(buf) < 4:
                continue
            for off in range(0, len(buf) - 3, 4):
                scanned += 1
                val = int.from_bytes(buf[off : off + 4], "little")
                if val % 4 != 0 or val < ENTRY:
                    continue
                if val in instr_addrs:
                    out.add(val)
        notes.append("static_scan_mode=data_sections")
        notes.append(f"static_scan_data_words_scanned={scanned}")
        notes.append(f"static_scan_data_sections={len(data_units)}")
        return out, notes

    sorted_ranges = sorted(func_ranges)
    starts = [a for a, _ in sorted_ranges]

    def in_func(v: int) -> bool:
        idx = bisect.bisect_right(starts, v) - 1
        return idx >= 0 and v < sorted_ranges[idx][1]

    scanned = 0
    for seg in exec_segs:
        buf = seg["bytes"]
        n = (len(buf) // 4) * 4
        base = seg["vaddr"]
        for i in range(0, n, 4):
            where = base + i
            if in_func(where):
                continue
            scanned += 1
            val = int.from_bytes(buf[i : i + 4], "little")
            if val < ENTRY or val % 4 != 0:
                continue
            if in_func(val) and val in instr_addrs:
                out.add(val)

    notes.append("static_scan_mode=exec_segment_outside_generated_functions")
    notes.append(f"static_scan_exec_segments={len(exec_segs)}")
    notes.append(f"static_scan_func_ranges={len(sorted_ranges)}")
    notes.append(f"static_scan_data_words_scanned={scanned}")
    return out, notes


def add_candidate(
    candidates: dict[int, dict],
    addr: int,
    typ: str,
    part: str,
    fname: str,
    fstart: int,
    unsafe: bool,
    prev_op: str,
    cur_op: str,
    next_op: str,
    prev_delay: bool,
    cur_delay: bool,
    reason: str,
):
    c = candidates.get(addr)
    if c is None:
        c = {
            "addr": addr,
            "types": set(),
            "parts": set(),
            "funcs": set(),
            "prev_op": "",
            "cur_op": "",
            "next_op": "",
            "prev_was_delay_slot": False,
            "cur_is_delay_slot": False,
            "reasons": set(),
            "unsafe": False,
        }
        candidates[addr] = c
    c["types"].add(typ)
    c["parts"].add(part)
    c["funcs"].add((fname, fstart))
    if unsafe:
        c["unsafe"] = True
    if cur_op:
        c["prev_op"] = prev_op
        c["cur_op"] = cur_op
        c["next_op"] = next_op
        c["prev_was_delay_slot"] = c["prev_was_delay_slot"] or prev_delay
        c["cur_is_delay_slot"] = c["cur_is_delay_slot"] or cur_delay
    if reason:
        c["reasons"].add(reason)


def process_func(
    candidates: dict[int, dict],
    case_addrs: set[int],
    registered: set[int],
    part_name: str,
    fname: str,
    fstart: int,
    has_switch: bool,
    unsafe: bool,
    instrs: list[tuple[int, str, str, bool]],
):
    if not has_switch:
        return
    n = len(instrs)
    for i, (addr, op, operands, delay) in enumerate(instrs):
        prev = instrs[i - 1] if i > 0 else None
        nexti = instrs[i + 1] if i + 1 < n else None
        prev_op = prev[1] if prev else ""
        next_op = nexti[1] if nexti else ""
        prev_delay = bool(prev and prev[3])
        prev_nop = bool(prev and prev[1] == "nop")
        if addr in case_addrs:
            add_candidate(
                candidates,
                addr,
                "case",
                part_name,
                fname,
                fstart,
                unsafe,
                prev_op,
                op,
                next_op,
                prev_delay,
                delay,
                "",
            )
        if prev is not None and (prev_delay or prev_nop) and not delay:
            reason = "delay_slot_after" if prev_delay and prev[1] != "nop" else "nop_after"
            if op == "addiu" and ADDIU_SP_RE.fullmatch(operands):
                add_candidate(
                    candidates,
                    addr,
                    "nop_addiu",
                    part_name,
                    fname,
                    fstart,
                    unsafe,
                    prev_op,
                    op,
                    next_op,
                    prev_delay,
                    delay,
                    reason,
                )
            if op in RETURN_OPS and operands.strip().startswith("$ra"):
                add_candidate(
                    candidates,
                    addr,
                    "leaf_return",
                    part_name,
                    fname,
                    fstart,
                    unsafe,
                    prev_op,
                    op,
                    next_op,
                    prev_delay,
                    delay,
                    reason,
                )


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--generated-dir", default="runner_sources/generated")
    ap.add_argument("--register", default="runner_sources/runner/register_functions.cpp")
    ap.add_argument("--ghidra-csv", default=r"S:\AppS\Ghidra_PS2\work\ghidra_functions.csv")
    ap.add_argument("--elf", default="scratch/extracted/SLPM_666.60")
    ap.add_argument("--out-csv", default="scratch/r004_external_review_batch_candidates.csv")
    ap.add_argument("--out-summary", default="scratch/r004_external_review_batch_audit.txt")
    args = ap.parse_args()

    generated_dir = ROOT / args.generated_dir
    register_path = ROOT / args.register
    ghidra_path = Path(args.ghidra_csv)
    elf_path = ROOT / args.elf
    out_csv = ROOT / args.out_csv
    out_summary = ROOT / args.out_summary

    registered = load_registered(register_path)
    ghidra = load_ghidra(ghidra_path)

    cases: set[int] = set()
    labels: set[int] = set()
    instr_addrs: set[int] = set()
    jal_targets: set[int] = set()
    switch_funcs: set[int] = set()
    unsafe_funcs: set[int] = set()
    candidates: dict[int, dict] = {}
    case_to_funcs: dict[int, list[tuple[str, str, int]]] = {}
    func_ranges: list[tuple[int, int]] = []

    parts = sorted(generated_dir.glob("ps2_recompiled_functions_part_*.cpp"))
    for part in parts:
        text = part.read_text(encoding="utf-8", errors="replace")
        part_name = part.name
        fname = ""
        fstart = -1
        has_switch = False
        code_before_switch = False
        instrs: list[tuple[int, str, str, bool]] = []

        for raw in text.splitlines():
            line = raw.strip()
            hm = HEADER_RE.search(line)
            if hm:
                if fstart >= 0:
                    func_ranges.append((fstart, max([fstart] + [a for a, _, _, _ in instrs]) + 4))
                    if instrs:
                        process_func(candidates, cases, registered, part_name, fname, fstart, has_switch, fstart in unsafe_funcs, instrs)
                fname = hm.group("name")
                fstart = int(hm.group("start"), 16)
                has_switch = False
                code_before_switch = False
                instrs = []
                continue

            if fstart < 0:
                continue

            if line.startswith("//"):
                im = INSTR_RE.search(line)
                if im:
                    addr = int(im.group(1), 16)
                    op = im.group(2)
                    operands = im.group(3)
                    delay = "Delay Slot" in operands
                    instr_addrs.add(addr)
                    instrs.append((addr, op, operands, delay))
                    if op == "jal":
                        jalm = JAL_FUNC_RE.search(operands)
                        if jalm:
                            jal_targets.add(int(jalm.group(1), 16))
                continue

            sm = SWITCH_RE.search(line)
            if sm:
                has_switch = True
                switch_funcs.add(fstart)
                if code_before_switch:
                    unsafe_funcs.add(fstart)
                continue

            cm = CASE_RE.search(line)
            if cm:
                addr = int(cm.group(1), 16)
                cases.add(addr)
                case_to_funcs.setdefault(addr, []).append((part_name, fname, fstart))
                continue

            lm = LABEL_RE.search(line)
            if lm:
                labels.add(int(lm.group(1), 16))
                continue

            if not has_switch and line and not line.startswith("#") and "PS_LOG_ENTRY" not in line:
                code_before_switch = True

        if fstart >= 0:
            func_ranges.append((fstart, max([fstart] + [a for a, _, _, _ in instrs]) + 4))
            if instrs:
                process_func(candidates, cases, registered, part_name, fname, fstart, has_switch, fstart in unsafe_funcs, instrs)

    for addr, funcs in case_to_funcs.items():
        if addr in candidates and "case" in candidates[addr]["types"]:
            candidates[addr]["funcs"].update((fname, start) for _part, fname, start in funcs)
        else:
            part_name, fname, fstart = funcs[0]
            unsafe = any(start in unsafe_funcs for _part, _fname, start in funcs)
            add_candidate(candidates, addr, "case", part_name, fname, fstart, unsafe, "", "", "", False, False, "")
            candidates[addr]["funcs"].update((fn, st) for _part, fn, st in funcs)

    for c in candidates.values():
        c["registered"] = c["addr"] in registered
        c["has_case"] = c["addr"] in cases
        c["has_label"] = c["addr"] in labels
        c["in_ghidra"] = c["addr"] in ghidra
        c["called_by_jal"] = c["addr"] in jal_targets
        c["multiple_funcs"] = len(c["funcs"]) > 1

    static_pointers, static_notes = scan_static_pointers(elf_path, instr_addrs, func_ranges)
    for c in candidates.values():
        c["in_static"] = c["addr"] in static_pointers

    def classify(c: dict) -> str:
        types = c["types"]
        has_case = "case" in types
        has_nop = "nop_addiu" in types
        has_leaf = "leaf_return" in types
        unsafe = c["unsafe"] or c["multiple_funcs"]
        evidence = c["in_ghidra"] or c["in_static"] or c["called_by_jal"]
        if has_case and c["has_case"] and c["has_label"] and not unsafe:
            return "HIGH"
        if has_case and c["has_case"] and c["has_label"] and unsafe:
            return "MEDIUM"
        if has_case and c["has_case"] and not c["has_label"]:
            return "LOW"
        if has_nop and evidence and not unsafe:
            return "HIGH"
        if has_nop and not unsafe:
            return "MEDIUM"
        if has_leaf and evidence and not unsafe:
            return "MEDIUM"
        return "LOW"

    out_candidates = [c for c in candidates.values() if not c["registered"]]
    for c in out_candidates:
        c["confidence"] = classify(c)
        c["has_conflict"] = bool(c["unsafe"] or c["multiple_funcs"])

    out_csv.parent.mkdir(parents=True, exist_ok=True)
    out_summary.parent.mkdir(parents=True, exist_ok=True)

    with out_csv.open("w", encoding="utf-8", newline="") as f:
        writer = csv.writer(f)
        writer.writerow(
            [
                "addr",
                "candidate_type",
                "prev_op",
                "cur_op",
                "next_op",
                "prev_was_delay_slot",
                "part_file",
                "enclosing_func_name",
                "enclosing_func_start",
                "has_case",
                "has_label",
                "is_registered",
                "in_ghidra_csv",
                "in_static_pointer_scan",
                "called_by_jal_or_jalr",
                "confidence",
                "has_conflict",
                "notes",
            ]
        )
        for c in sorted(out_candidates, key=lambda x: x["addr"]):
            funcs = sorted(c["funcs"])
            parts_txt = ";".join(sorted(c["parts"]))
            fname_txt = funcs[0][0] if len(funcs) == 1 else ";".join(fn for fn, _st in funcs)
            fstart_txt = f"0x{funcs[0][1]:x}" if len(funcs) == 1 else ";".join(f"0x{st:x}" for _fn, st in funcs)
            gh = ghidra.get(c["addr"])
            notes_bits = []
            if c["reasons"]:
                notes_bits.append("reasons=" + "|".join(sorted(c["reasons"])))
            if gh:
                notes_bits.append(f"ghidra={gh[0]}(end=0x{gh[1]:x})")
            if c["cur_is_delay_slot"]:
                notes_bits.append("cur_delay_slot")
            if c["unsafe"]:
                notes_bits.append("unsafe_switch_head")
            if c["multiple_funcs"]:
                notes_bits.append("multiple_funcs")
            writer.writerow(
                [
                    f"0x{c['addr']:08x}",
                    "|".join(sorted(c["types"])),
                    c["prev_op"],
                    c["cur_op"],
                    c["next_op"],
                    c["prev_was_delay_slot"],
                    parts_txt,
                    fname_txt,
                    fstart_txt,
                    c["has_case"],
                    c["has_label"],
                    False,
                    c["in_ghidra"],
                    c["in_static"],
                    c["called_by_jal"],
                    c["confidence"],
                    c["has_conflict"],
                    ";".join(notes_bits),
                ]
            )

    case_all = [c for c in candidates.values() if "case" in c["types"]]
    case_unreg = [c for c in case_all if not c["registered"]]
    case_unreg_label = [c for c in case_unreg if c["has_label"]]
    nop_all = [c for c in candidates.values() if "nop_addiu" in c["types"]]
    nop_unreg = [c for c in nop_all if not c["registered"]]
    leaf_unreg = [c for c in candidates.values() if "leaf_return" in c["types"] and not c["registered"]]
    overlap_unreg = [c for c in candidates.values() if not c["registered"] and "case" in c["types"] and "nop_addiu" in c["types"]]
    nop_nop_after = [c for c in nop_unreg if "nop_after" in c["reasons"]]
    nop_delay_after = [c for c in nop_unreg if "delay_slot_after" in c["reasons"]]
    static_set = {addr for addr, c in candidates.items() if not c["registered"] and c["in_static"]}
    conf_counts = {}
    for c in out_candidates:
        conf_counts[c["confidence"]] = conf_counts.get(c["confidence"], 0) + 1

    lines = [
        f"generated_dir={args.generated_dir}",
        f"register={args.register}",
        f"generated_files={len(parts)}",
        f"registered_table_addrs={len(registered)}",
        f"ghidra_start_count={len(ghidra)}",
        f"case_count={len(cases)}",
        f"label_count={len(labels)}",
        f"instr_comment_addrs={len(instr_addrs)}",
        f"switch_func_count={len(switch_funcs)}",
        f"unsafe_switch_preflight={len(unsafe_funcs)}",
        f"unsafe_switch_heads_sample=" + ", ".join(f"0x{a:x}" for a in sorted(unsafe_funcs)[:30]),
        f"case_all_count={len(case_all)}",
        f"case_unregistered_count={len(case_unreg)}",
        f"case_unregistered_with_label_count={len(case_unreg_label)}",
        f"nop_addiu_all_count={len(nop_all)}",
        f"nop_addiu_unregistered_count={len(nop_unreg)}",
        f"nop_addiu_after_nop_count={len(nop_nop_after)}",
        f"nop_addiu_after_delay_slot_count={len(nop_delay_after)}",
        f"leaf_return_unregistered_count={len(leaf_unreg)}",
        f"case_nop_overlap_unregistered_count={len(overlap_unreg)}",
        f"unregistered_candidate_union_count={len(out_candidates)}",
        f"unregistered_static_pointer_count={len(static_set)}",
        f"static_scan_static_ptr_count={len(static_pointers)}",
        *[f"confidence_{k}={v}" for k, v in sorted(conf_counts.items())],
    ]
    if static_notes:
        lines.extend(static_notes)
    lines.append("case_unregistered_sample=" + ", ".join(f"0x{c['addr']:x}" for c in sorted(case_unreg, key=lambda x: x['addr'])[:40]))
    lines.append("nop_addiu_unregistered_sample=" + ", ".join(f"0x{c['addr']:x}" for c in sorted(nop_unreg, key=lambda x: x['addr'])[:40]))
    lines.append("high_unregistered_sample=" + ", ".join(f"0x{c['addr']:x}" for c in sorted([c for c in out_candidates if c['confidence'] == 'HIGH'], key=lambda x: x['addr'])[:40]))

    out_summary.write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(out_csv)
    print(out_summary)
    print("\n".join(lines[:50]))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
