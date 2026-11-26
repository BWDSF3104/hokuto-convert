"""ISO から /data/hk_b.bin を scratch へ 1 回だけ抽出する（R006）。

pycdlib の PyCdlibIO は seek / read の状態管理に不具合があるため、大量の payload
解析は抽出ファイルに対して行う。ISO は読み取り専用で開き、抽出物は gitignore 対象の
scratch/ 以下にのみ置く（リポジトリに原作素材を含めない）。

使い方:
  python tools/analysis/r006/hk_extract_bin.py --iso "D:\\ISO Files\\PS2\\HOKUTONOKEN.ISO" \
      --out scratch/extracted/hk_b.bin
"""

import argparse
import os
from pathlib import Path

import pycdlib

EXPECTED_SIZE = 0x24706800  # 611,346,432 bytes（索引の最終領域終端と一致）


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--iso", required=True)
    ap.add_argument("--out", default="scratch/extracted/hk_b.bin")
    ap.add_argument("--iso-path", default="/data/hk_b.bin")
    ap.add_argument("--force", action="store_true")
    args = ap.parse_args()

    out = Path(args.out)
    if not args.force and out.exists() and out.stat().st_size == EXPECTED_SIZE:
        print(f"already extracted: {out} size={out.stat().st_size}")
        return

    out.parent.mkdir(parents=True, exist_ok=True)
    if out.exists():
        out.unlink()
    iso = pycdlib.PyCdlib()
    iso.open(args.iso)
    try:
        iso.get_file_from_iso(local_path=str(out), udf_path=args.iso_path)
    finally:
        iso.close()

    size = out.stat().st_size
    print(f"{out} size={size} expected=0x{EXPECTED_SIZE:08x} match={size == EXPECTED_SIZE}")


if __name__ == "__main__":
    main()
