#!/usr/bin/env python3
"""review dispatch table 再生成: 各 entry を「そのアドレスを実際に含む body」へ付け替える。

根拠は生成物自身の宣言 (`// Address: lo - hi`) の包含関係のみ。推測による付け替えはしない。
- 包含 body が複数 (領域重複) の場合は最小 span の body を選ぶ (同一 span tie は現行 sym 優先)。
- 包含 body が無い行は現行 sym を維持し unresolved として計上・報告する。
- 行の構造 (順序・idx・addr コメント) は変えない。sym トークンだけを差し替える。
- header prototype: 新 table が向く sym で欠落しているものを `#endif` 前へ追記する。

usage:
  python tools/r004/pipeline/r004_regen_dispatch_table_from_bodies.py [--apply]
"""
import argparse
import heapq
import re
import shutil
import sys
from collections import Counter
from pathlib import Path

GEN_DEFAULT = "scratch/vendor_review/PS2Recomp/ps2xRuntime/src/runner/generated"
REG_DEFAULT = "scratch/vendor_review/PS2Recomp/ps2xRuntime/src/runner/register_functions.cpp"
HDR_DEFAULT = "scratch/vendor_review/PS2Recomp/ps2xRuntime/include/ps2_recompiled_functions.h"
BACKUP_DEFAULT = "scratch/old_vendor/register_functions_pre_table_regen.cpp"
REPORT_DEFAULT = "scratch/r004_table_regen_report.txt"

ROW_RE = re.compile(
    r"^(?P<pre>\s*)g_ps2RecompiledFunctionTable\[(?P<idx>\d+)\] = (?P<sym>[A-Za-z0-9_]+); // (?P<addr>0x[0-9a-fA-F]{1,8})\s*$",
    re.MULTILINE,
)
ADDR_RE = re.compile(r"^\s*// Address: 0x(?P<lo>[0-9a-fA-F]+) - 0x(?P<hi>[0-9a-fA-F]+)\s*$")
VOID_RE = re.compile(r"^void (?P<sym>[A-Za-z0-9_]+)\(")
PROTO_RE = re.compile(r"^void (?P<sym>[A-Za-z0-9_]+)\(")
PROTO_LINE = "void {sym}(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime);"


def collect_bodies(gen_dir: Path):
    bodies = {}
    dup = []
    for cpp in sorted(gen_dir.glob("*.cpp")):
        if cpp.name.startswith("unity_"):
            continue
        prev = ""
        with cpp.open(encoding="utf-8", errors="replace") as fh:
            for line in fh:
                m = VOID_RE.match(line)
                if m:
                    am = ADDR_RE.match(prev)
                    if am:
                        sym = m.group("sym")
                        entry = (int(am.group("lo"), 16), int(am.group("hi"), 16), cpp.name)
                        if sym in bodies:
                            if bodies[sym] != entry:
                                dup.append((sym, bodies[sym], entry))
                        else:
                            bodies[sym] = entry
                prev = line
    return bodies, dup


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--gen-dir", default=GEN_DEFAULT)
    ap.add_argument("--register", default=REG_DEFAULT)
    ap.add_argument("--decl-header", default=HDR_DEFAULT)
    ap.add_argument("--backup", default=BACKUP_DEFAULT)
    ap.add_argument("--report", default=REPORT_DEFAULT)
    ap.add_argument("--apply", action="store_true")
    args = ap.parse_args()

    gen_dir = Path(args.gen_dir)
    reg_path = Path(args.register)
    hdr_path = Path(args.decl_header)

    bodies, dup = collect_bodies(gen_dir)
    ranges = sorted((lo, hi, sym) for sym, (lo, hi, _) in bodies.items())

    lines = reg_path.read_text(encoding="utf-8", errors="replace").splitlines(keepends=True)
    row_entries = []
    for ln, line in enumerate(lines):
        m = ROW_RE.match(line.rstrip("\r\n"))
        if m:
            row_entries.append((ln, int(m.group("idx")), m.group("sym"), int(m.group("addr"), 16), m.group("sym")))
    total_rows = len(row_entries)

    active = []
    i = 0
    chosen_by_line = {}
    unresolved = []
    ambiguous_ties = 0
    ordered = sorted(row_entries, key=lambda r: r[3])
    for ln, idx, sym, addr, _ in ordered:
        while i < len(ranges) and ranges[i][0] <= addr:
            lo, hi, s = ranges[i]
            heapq.heappush(active, (hi - lo, lo, hi, s))
            i += 1
        while active and active[0][2] < addr:
            heapq.heappop(active)
        if not active:
            unresolved.append((ln, idx, sym, addr))
            continue
        span, lo, hi, best = active[0]
        chosen = best
        valid = [e for e in active if e[2] >= addr]
        same_span_current = any(e[3] == sym and e[0] == span for e in valid)
        same_span_count = sum(1 for e in valid if e[0] == span)
        if same_span_count > 1:
            ambiguous_ties += 1
        if same_span_current:
            chosen = sym
        chosen_by_line[ln] = chosen

    changes = []
    transition_counts = Counter()
    for ln, idx, sym, addr, _ in row_entries:
        chosen = chosen_by_line.get(ln, sym)
        if chosen != sym:
            changes.append((idx, hex(addr), sym, chosen))
            transition_counts[(sym, chosen)] += 1

    protos = set()
    for line in hdr_path.read_text(encoding="utf-8", errors="replace").splitlines():
        m = PROTO_RE.match(line)
        if m:
            protos.add(m.group("sym"))
    needed_syms = {chosen_by_line.get(ln, sym) for ln, idx, sym, addr, _ in row_entries}
    missing_protos = sorted(s for s in needed_syms if s not in protos and s in bodies)

    head_sym = "FUN_001cc430_0x1cc430"
    head_rows = sum(1 for _, _, sym, _, _ in row_entries if sym == head_sym)
    head_retargets = sum(1 for _, _, sym, chosen in changes if sym == head_sym)

    report_lines = [
        f"bodies_parsed={len(bodies)} body_range_dups={len(dup)}",
        f"table_rows={total_rows} resolved={total_rows - len(unresolved)} unresolved={len(unresolved)}",
        f"changed_rows={len(changes)} unchanged={total_rows - len(changes)}",
        f"head_rows_current={head_rows} head_retargets={head_retargets} head_stays={head_rows - head_retargets}",
        f"ambiguous_same_span_rows={ambiguous_ties}",
        f"new_prototypes={'-' if not args.apply else len(missing_protos)} (dry preview={len(missing_protos)})",
        "top transitions:",
    ]
    for (old, new), n in transition_counts.most_common(12):
        report_lines.append(f"  {n:6d}  {old} -> {new}")
    report_lines.append("unresolved samples:")
    for ln, idx, sym, addr in unresolved[:20]:
        report_lines.append(f"  [{idx}] {hex(addr)} keep {sym}")
    report_lines.append("key slot preview:")
    key_addrs = {0x11F570, 0x2900C0, 0x27E7F8, 0x26D860, 0x29D9B0}
    for ln, idx, sym, addr, _ in row_entries:
        if addr in key_addrs:
            report_lines.append(f"  [{idx}] {hex(addr)} {sym} -> {chosen_by_line.get(ln, sym)}")
    report_text = "\n".join(report_lines) + "\n"
    Path(args.report).write_text(report_text, encoding="utf-8")
    print(report_text)
    if dup:
        print("body_range_dups detail:")
        for sym, a, b in dup[:10]:
            print(f"  {sym}: {a} vs {b}")

    if not args.apply:
        print("\nDRY RUN (no files written). Re-run with --apply.")
        return 0

    backup_path = Path(args.backup)
    backup_path.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(reg_path, backup_path)

    out_lines = list(lines)
    for ln, idx, sym, addr, _ in row_entries:
        chosen = chosen_by_line.get(ln, sym)
        if chosen != sym:
            old_token = f"] = {sym};"
            new_token = f"] = {chosen};"
            new_line = out_lines[ln].replace(old_token, new_token, 1)
            if new_line == out_lines[ln]:
                print(f"apply failed at line {ln + 1}: token not found", file=sys.stderr)
                return 2
            out_lines[ln] = new_line
    reg_path.write_text("".join(out_lines), encoding="utf-8")

    if missing_protos:
        hdr_lines = hdr_path.read_text(encoding="utf-8", errors="replace").splitlines(keepends=True)
        endif_idx = None
        for idx in range(len(hdr_lines) - 1, -1, -1):
            if hdr_lines[idx].strip().startswith("#endif"):
                endif_idx = idx
                break
        insert_at = endif_idx if endif_idx is not None else len(hdr_lines)
        new_protos = [PROTO_LINE.format(sym=s) + "\n" for s in missing_protos]
        hdr_lines[insert_at:insert_at] = new_protos
        hdr_path.write_text("".join(hdr_lines), encoding="utf-8")

    verify = ROW_RE.finditer(reg_path.read_text(encoding="utf-8", errors="replace"))
    n_after = sum(1 for _ in verify)
    print(f"APPLIED: rows_before={total_rows} rows_after={n_after} changed={len(changes)} prototypes_added={len(missing_protos)} backup={backup_path}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
