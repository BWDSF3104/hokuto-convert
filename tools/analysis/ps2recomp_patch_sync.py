"""scratch/vendor_unified/PS2Recomp の変更を恒久 patch へ同期する。

正典: tools/analysis/patches/ps2recomp-scratch-modifications.patch
入力: scratch/vendor_unified/PS2Recomp（変更済み vendor）
基準: 隔離 probe（base SHA の clean clone）。probe へ vendor の該当ファイルをコピーし、
      probe の git diff を patch として書き出す。生成物（src/runner/generated、
      register_functions.cpp）は patch 対象にしない。

usage:
  python tools\\analysis\\ps2recomp_patch_sync.py --vendor scratch\\vendor\\PS2Recomp \
      --probe scratch\\vendor_probe\\ps2recomp_base \
      --out tools\\analysis\\patches\\ps2recomp-scratch-modifications.patch
  python tools\\analysis\\ps2recomp_patch_sync.py ... --verify-probe scratch\\vendor_probe\\ps2recomp_base2
"""

import argparse
import shutil
import subprocess
import sys
from pathlib import Path

MAIN_DIRS = ("ps2xRuntime", "ps2xIOP")
EXCLUDE_PARTS = ("src/runner/generated", "src/runner/register_functions.cpp")
SUFFIXES = {".cpp", ".h", ".hpp", ".txt", ".cmake", ".toml"}


def norm(b: bytes) -> bytes:
    return b.replace(b"\r\n", b"\n")


def repo_files(probe: Path):
    out = subprocess.run(["git", "-C", str(probe), "ls-files"], capture_output=True, text=True, check=True).stdout
    files = []
    for line in out.splitlines():
        norm = line.replace("\\", "/")
        if not norm.startswith(MAIN_DIRS):
            continue
        if any(part in norm for part in EXCLUDE_PARTS):
            continue
        if Path(norm).suffix not in SUFFIXES:
            continue
        files.append(norm)
    return files


def main():
    ap = argparse.ArgumentParser(description="sync PS2Recomp scratch vendor modifications into the canonical patch")
    ap.add_argument("--vendor", required=True)
    ap.add_argument("--probe", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--verify-probe", default=None, help="apply the produced patch here and require zero diff")
    ap.add_argument("--base-sha", default=None, help="fail if probe HEAD is not this commit")
    args = ap.parse_args()

    vendor = Path(args.vendor)
    probe = Path(args.probe)
    out = Path(args.out)
    for d in (vendor, probe):
        if not d.exists():
            raise SystemExit(f"missing dir: {d}")

    head = subprocess.run(["git", "-C", str(probe), "rev-parse", "HEAD"], capture_output=True, text=True, check=True).stdout.strip()
    if args.base_sha and head != args.base_sha:
        raise SystemExit(f"probe HEAD {head} != expected {args.base_sha}")

    # probe を clean 基準へ戻す（tracked file のみ。git clean は使わない）
    subprocess.run(["git", "-C", str(probe), "checkout", "--", "."], check=True)

    changed = 0
    for rel in repo_files(probe):
        src = vendor / rel
        dst = probe / rel
        if not src.exists():
            continue
        src_bytes = src.read_bytes()
        if dst.exists() and norm(dst.read_bytes()) == norm(src_bytes):
            continue
        dst.parent.mkdir(parents=True, exist_ok=True)
        dst.write_bytes(src_bytes)
        changed += 1

    diff = subprocess.run(["git", "-C", str(probe), "diff", "--", *MAIN_DIRS], capture_output=True, text=True, check=True).stdout
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(diff, encoding="utf-8", newline="\n")

    files = sum(1 for line in diff.splitlines() if line.startswith("diff --git"))
    print(f"base_sha={head} staged_files={changed} patch_files={files} out={out}")

    # probe を clean に戻す（patch 適用前は基準状態。git clean は使わない）
    subprocess.run(["git", "-C", str(probe), "checkout", "--", "."], check=True)

    if args.verify_probe:
        vprobe = Path(args.verify_probe)
        if not vprobe.exists():
            raise SystemExit(f"missing verify probe: {vprobe}")
        subprocess.run(["git", "-C", str(vprobe), "checkout", "--", "."], check=True)
        with out.open("r", encoding="utf-8") as f:
            subprocess.run(["git", "-C", str(vprobe), "apply", "--whitespace=nowarn", "-p1", "-"],
                           stdin=f, check=True)
        staged = subprocess.run(["git", "-C", str(vprobe), "diff", "--name-only"], capture_output=True, text=True, check=True).stdout.splitlines()
        gap = 0
        for rel in repo_files(vprobe):
            a = vprobe / rel
            b = vendor / rel
            if not a.exists() and not b.exists():
                continue
            aa = norm(a.read_bytes()) if a.exists() else b"__missing__"
            bb = norm(b.read_bytes()) if b.exists() else b"__missing__"
            if aa != bb:
                gap += 1
                print(f"GAP {rel}")
        applied_files = len(staged)
        print(f"verify_probe={vprobe} applied_files={applied_files} gap_files={gap}")
        if gap:
            sys.exit(1)


if __name__ == "__main__":
    main()
