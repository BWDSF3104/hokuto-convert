"""R004 dispatch entry 安全な撤回ツール（v2 applier の対案）。

目的:
  `r004_apply_dispatch_entries_v2.py` が挿入した case / label / register 行だけを撤回する。
  既存（生成時からの）case / label / register を絶対に削除しない。

安全性の根拠:
  撤回対象は「pristine baseline に存在しない行」に限定する。baseline は再生成由来の
  `scratch/r010_baseline_runner_generated/`（combined 生成物）を使い、挿入前状態を独立に検証する。
  恒真条件やヒューリスティックで削除範囲を決めない。

運用:
  通常運用では使わない。applier v2 の plan をそのまま撤回する必要がある場合だけ、
  まず dry-run で件数と対象を確認し、--apply 後は audit を必ず実行する。

usage:
  python tools/r004/r004_revert_dispatch_entries.py --candidate <candidates.txt>
        [--baseline scratch/r010_baseline_runner_generated]
        [--apply] [--audit-with <candidates.txt>]
"""

from __future__ import annotations

import argparse
import re
import subprocess
import sys
from pathlib import Path

MAIN = Path(__file__).resolve().parents[2]

GEN_DIR_DEFAULT = MAIN / "scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated"
REG_PATH_DEFAULT = MAIN / "scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/register_functions.cpp"
BASELINE_DEFAULT = MAIN / "scratch/r010_baseline_runner_generated"

BASE = 0x100008
APPLY_VERDICTS = {"REGISTER_BLOCK_ENTRY", "REGISTER_FUNC_START"}

HEADER_RE = re.compile(r"^void (sub_([0-9A-Fa-f]+)_0x([0-9a-fA-F]+))\(uint8_t\* rdram, R5900Context\* ctx, PS2Runtime \*runtime\) \{")
SWITCH_RE = re.compile(r"^\s*switch \(ctx->pc\) \{")
CASE_RE = re.compile(r"case 0x([0-9a-fA-F]{1,8})u: goto label_")
LABEL_RE = re.compile(r"^label_([0-9a-fA-F]{1,8}):")
REG_RE = re.compile(r"g_ps2RecompiledFunctionTable\[(\d+)\] = (sub_[0-9A-Fa-f]+_0x[0-9a-fA-F]+); // (0x[0-9a-fA-F]+)")
INSTR_RE = re.compile(r"^\s*// 0x([0-9a-fa-f]{1,8}): ")


def read_targets(cand_path: Path) -> list[tuple[int, str]]:
    targets: list[tuple[int, str]] = []
    with cand_path.open("r", encoding="utf-8", errors="replace") as f:
        for line in f:
            m = re.search(r"^(0x[0-9a-fA-F]{1,8}).*verdict=(\w+)", line)
            if not m:
                continue
            if m.group(2) not in APPLY_VERDICTS:
                continue
            targets.append((int(m.group(1), 16), m.group(2)))
    targets.sort()
    return targets


def scan_baseline(baseline_dir: Path) -> tuple[set[int], set[int], set[tuple[str, int]]]:
    """pristine baseline から既存 case / label / register を読む。"""
    combined = baseline_dir / "ps2_recompiled_functions.cpp"
    register = baseline_dir / "register_functions.cpp"
    if not combined.exists() or not register.exists():
        raise SystemExit(f"baseline が見つからない: {combined} / {register}")

    cases: set[int] = set()
    labels: set[int] = set()
    for line in combined.read_text(encoding="utf-8", errors="replace").splitlines():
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

    reg: set[tuple[str, int]] = set()
    for line in register.read_text(encoding="utf-8", errors="replace").splitlines():
        m = REG_RE.search(line)
        if m:
            reg.add((m.group(2), int(m.group(3), 16)))
    return cases, labels, reg


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--candidate", required=True, type=Path)
    ap.add_argument("--gen-dir", type=Path, default=GEN_DIR_DEFAULT)
    ap.add_argument("--register", type=Path, default=REG_PATH_DEFAULT)
    ap.add_argument("--baseline", type=Path, default=BASELINE_DEFAULT)
    ap.add_argument("--apply", action="store_true", help="actual write (default: dry-run)")
    ap.add_argument("--audit-with", type=Path, default=None, help="apply 後に audit_register_symbols.py 実行")
    args = ap.parse_args()

    if not args.candidate.exists():
        raise SystemExit(f"candidate file not found: {args.candidate}")

    targets = read_targets(args.candidate)
    if not targets:
        print("targets=0 (nothing to revert)")
        return 0

    base_cases, base_labels, base_reg = scan_baseline(args.baseline)
    cand_addrs = {a for a, _ in targets}

    removals: dict[Path, list[str]] = {}
    reg_removals: list[str] = []
    protected: list[tuple[int, str]] = []

    for part in sorted(args.gen_dir.glob("ps2_recompiled_functions_part_*.cpp")):
        lines = part.read_text(encoding="utf-8", errors="replace").splitlines(keepends=True)
        headers: list[tuple[int, str, int]] = []
        instr_pos: dict[int, int] = {}
        for i, line in enumerate(lines):
            m = HEADER_RE.match(line)
            if m:
                headers.append((i, m.group(1), int(m.group(3), 16)))
                continue
            m = INSTR_RE.match(line)
            if m:
                a = int(m.group(1), 16)
                if a in cand_addrs and a not in instr_pos:
                    instr_pos[a] = i

        hdr_idx_list = [h for h, _s, _e in headers]

        def enclosing(a_idx: int) -> tuple[int, str, int] | None:
            best = None
            for h in hdr_idx_list:
                if h < a_idx:
                    if best is None or h > best:
                        best = h
                else:
                    break
            if best is None:
                return None
            return next((h for h in headers if h[0] == best), None)

        for a, verdict in targets:
            if a not in instr_pos:
                continue
            hex_a = f"{a:x}"
            found = enclosing(instr_pos[a])
            if found is None:
                continue
            _h_idx, sym, entry = found

            label_text = f"label_{hex_a}:\n"
            case_text = f"        case 0x{a:x}u: goto label_{hex_a};\n"
            if a != entry:
                if a not in base_labels:
                    removals.setdefault(part, []).append(label_text)
                else:
                    protected.append((a, f"{part.name}: label 元から存在"))
                if a not in base_cases:
                    removals.setdefault(part, []).append(case_text)
                else:
                    protected.append((a, f"{part.name}: case 元から存在"))
            reg_text = f"        g_ps2RecompiledFunctionTable[{(a - BASE) // 4}] = {sym}; // 0x{a:x}\n"
            if (sym, a) not in base_reg:
                reg_removals.append(reg_text)
            else:
                protected.append((a, f"register 元から存在 ({sym})"))

    planned_gen = sum(len(v) for v in removals.values())
    print(f"candidate={args.candidate}")
    print(f"targets={len(targets)} planned_gen_removals={planned_gen} planned_register_removals={len(reg_removals)}")
    for a, why in protected:
        print(f"  PROTECT 0x{a:x}: {why} -> 削除しない")

    if not args.apply:
        print("\nDRY RUN (no files written). Re-run with --apply.")
        return 0

    changed = 0
    missing = 0
    for part, texts in removals.items():
        lines = part.read_text(encoding="utf-8", errors="replace").splitlines(keepends=True)
        for t in texts:
            for i, ln in enumerate(lines):
                if ln == t:
                    del lines[i]
                    changed += 1
                    break
            else:
                missing += 1
                print(f"  WARN not found in {part.name}: {t!r}")
        part.write_text("".join(lines), encoding="utf-8")

    reg_lines = args.register.read_text(encoding="utf-8", errors="replace").splitlines(keepends=True)
    reg_changed = 0
    for t in reg_removals:
        for i, ln in enumerate(reg_lines):
            if ln == t:
                del reg_lines[i]
                reg_changed += 1
                break
    args.register.write_text("".join(reg_lines), encoding="utf-8")

    print(f"reverted_gen_lines={changed} missing={missing} reverted_register_lines={reg_changed}")

    audit_path = MAIN / "tools/r004/audit_register_symbols.py"
    cand = args.audit_with or args.candidate
    res = subprocess.run([sys.executable, str(audit_path), "--candidate", str(cand)], cwd=MAIN, capture_output=True, text=True)
    print("[post-apply audit]", res.stdout.strip() or res.stderr.strip())
    return 0 if res.returncode == 0 else 1


if __name__ == "__main__":
    raise SystemExit(main())
