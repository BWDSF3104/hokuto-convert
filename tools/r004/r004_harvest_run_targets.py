"""run ログから dispatch 未登録 target を harvest し、apply 用 candidate file を作る。

入力様式（正典）:
  - `[EeScheduler:missing-target] ... pc=0xADDR ...`
  - `[guest-branch:missing-target] ... target=0xADDR ...`（target=0x0 は sentinel として既定で除外）

出力は `r004_apply_dispatch_entries_v2.py` と `audit_register_symbols.py` が読む candidate 形式。
パスは既定で tracked snapshot（runner_sources/）を指す。vendor 側へ適用する際は applier 側の既定パスを使う。

usage:
  python tools\\r004\\r004_harvest_run_targets.py --log <run.log> [--log ...] --out <candidate.txt>
         [--generated-dir runner_sources\\generated] [--register runner_sources\\runner\\register_functions.cpp]
         [--include-sentinel] [--limit N]
"""

import argparse
import re
from pathlib import Path

SCHED_RE = re.compile(r"\[EeScheduler:missing-target\][^\n]*?\bpc=0x([0-9a-fA-F]{1,8})")
BRANCH_RE = re.compile(r"\[guest-branch:missing-target\][^\n]*?\btarget=0x([0-9a-fA-F]{1,8})")
RANGE_RE = re.compile(r"// Address: 0x([0-9a-fA-F]{1,8}) - 0x([0-9a-fA-F]{1,8})")
INSTR_RE = re.compile(r"^\s*// 0x([0-9a-fA-F]{1,8}): ")
CASE_RE = re.compile(r"case 0x([0-9a-fA-F]{1,8})u: goto label_")
LABEL_RE = re.compile(r"^label_([0-9a-fA-F]{1,8}):")
REG_RE = re.compile(r"g_ps2RecompiledFunctionTable\[\d+\] = ([A-Za-z_][A-Za-z0-9_]*_0x[0-9A-Fa-f]+); // (0x[0-9A-Fa-f]{1,8})")


def parse_args():
    p = argparse.ArgumentParser(description="harvest dispatch candidates from runner logs")
    p.add_argument("--log", action="append", required=True, help="runner log path (repeatable)")
    p.add_argument("--out", required=True, help="candidate output path")
    p.add_argument("--generated-dir", default=r"runner_sources\generated")
    p.add_argument("--register", default=r"runner_sources\runner\register_functions.cpp")
    p.add_argument("--include-sentinel", action="store_true", help="keep target=0x0 sentinel reports")
    p.add_argument("--limit", type=int, default=0, help="max candidates to emit (0 = all)")
    return p.parse_args()


def collect_targets(log_paths, include_sentinel):
    found = {}
    for lp in log_paths:
        text = Path(lp).read_text(encoding="utf-8", errors="replace")
        for m in SCHED_RE.finditer(text):
            addr = int(m.group(1), 16)
            if addr == 0 and not include_sentinel:
                continue
            rec = found.setdefault(addr, {"sources": set(), "count": 0})
            rec["sources"].add("scheduler_missing_target")
            rec["count"] += 1
        for m in BRANCH_RE.finditer(text):
            addr = int(m.group(1), 16)
            if addr == 0 and not include_sentinel:
                continue
            rec = found.setdefault(addr, {"sources": set(), "count": 0})
            rec["sources"].add("guest_branch_missing_target")
            rec["count"] += 1
    return found


def generated_source_files(gen_dir):
    skip_names = {"register_functions.cpp", "ps2_recompiled_functions.cpp"}
    for part in sorted(Path(gen_dir).glob("*.cpp")):
        if part.name in skip_names:
            continue
        yield part


def scan_generated(gen_dir):
    func_starts = set()
    ranges = []
    code_locs = set()
    case_addrs = set()
    label_addrs = set()
    for part in generated_source_files(gen_dir):
        with part.open("r", encoding="utf-8", errors="replace") as f:
            for line in f:
                m = RANGE_RE.search(line)
                if m:
                    lo = int(m.group(1), 16)
                    hi = int(m.group(2), 16)
                    ranges.append((lo, hi))
                    func_starts.add(lo)
                    continue
                m = INSTR_RE.match(line)
                if m:
                    code_locs.add(int(m.group(1), 16))
                    continue
                m = CASE_RE.search(line)
                if m:
                    case_addrs.add(int(m.group(1), 16))
                    continue
                m = LABEL_RE.match(line)
                if m:
                    try:
                        label_addrs.add(int(m.group(1), 16))
                    except ValueError:
                        pass
    return ranges, func_starts, code_locs, case_addrs, label_addrs


def scan_registered(reg_path):
    registered = set()
    with Path(reg_path).open("r", encoding="utf-8", errors="replace") as f:
        for line in f:
            m = REG_RE.search(line)
            if m:
                registered.add(int(m.group(2), 16))
    return registered


def main():
    args = parse_args()
    targets = collect_targets(args.log, args.include_sentinel)
    if not targets:
        raise SystemExit("no missing-target reports found in logs")

    ranges, func_starts, code_locs, case_addrs, label_addrs = scan_generated(args.generated_dir)
    registered = scan_registered(args.register)

    rows = []
    for addr in sorted(targets):
        rng = next(((lo, hi) for lo, hi in ranges if lo <= addr < hi), None)
        in_range = rng is not None
        in_code = addr in code_locs
        is_start = addr in func_starts
        has_case = addr in case_addrs
        has_label = addr in label_addrs
        reg = addr in registered
        if not in_range:
            verdict = "NOT_IN_FUNCTION"
        elif not in_code:
            verdict = "NOT_INSTRUCTION_BOUNDARY"
        elif reg and has_case and has_label:
            verdict = "ALREADY_REGISTERED"
        elif is_start:
            verdict = "REGISTER_FUNC_START"
        else:
            verdict = "REGISTER_BLOCK_ENTRY"
        rows.append((addr, reg, rng, in_code, is_start, has_case, has_label, verdict, targets[addr]))

    rows.sort(key=lambda r: (0 if r[7] in ("REGISTER_BLOCK_ENTRY", "REGISTER_FUNC_START") else 1, r[0]))
    if args.limit:
        rows = [r for r in rows if r[7] in ("REGISTER_BLOCK_ENTRY", "REGISTER_FUNC_START")][: args.limit]

    counts = {}
    for r in rows:
        counts[r[7]] = counts.get(r[7], 0) + 1

    out = Path(args.out)
    out.parent.mkdir(parents=True, exist_ok=True)
    with out.open("w", encoding="utf-8", newline="\n") as f:
        f.write(f"gen={args.generated_dir}\n")
        f.write(f"run={';'.join(Path(lp).name for lp in args.log)}\n")
        f.write(f"candidate_count={len(rows)}\n")
        f.write("verdict_counts=" + str(counts) + "\n\n")
        for addr, reg, rng, in_code, is_start, has_case, has_label, verdict, info in rows:
            rng_s = f"0x{rng[0]:08X}-0x{rng[1]:08X}" if rng else "none"
            src = "+".join(sorted(info["sources"]))
            f.write(
                f"0x{addr:08X} registered={reg} range={rng_s} code_loc={in_code} func_start={is_start} "
                f"case={has_case} label={has_label} verdict={verdict} source={src} "
                f"confirmed_by_runtime_target=True hits={info['count']}\n"
            )

    print(out)
    print(f"candidate_count={len(rows)} verdict_counts={counts}")


if __name__ == "__main__":
    main()
