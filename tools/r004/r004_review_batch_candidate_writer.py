from __future__ import annotations

import argparse
import csv
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def parse_addr(text: str) -> int:
    return int(text.replace("0x", ""), 16)


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--csv", default="scratch/r004_external_review_batch_candidates.csv")
    ap.add_argument("--out", default="scratch/r004_candidates_review_batch.txt")
    ap.add_argument("--runtime", action="append", default=[])
    args = ap.parse_args()

    csv_path = ROOT / args.csv
    out_path = ROOT / args.out
    candidates: dict[int, str] = {}

    with csv_path.open("r", encoding="utf-8", newline="") as f:
        for row in csv.DictReader(f):
            if row["confidence"] != "HIGH":
                continue
            addr = parse_addr(row["addr"])
            func_start = row["enclosing_func_start"]
            if ";" in func_start:
                verdict = "REGISTER_BLOCK_ENTRY"
            else:
                entry_addr = parse_addr(func_start)
                verdict = "REGISTER_FUNC_START" if addr == entry_addr else "REGISTER_BLOCK_ENTRY"
            typ = row["candidate_type"]
            if "case" in typ:
                src = "review_batch_case"
            elif "nop_addiu" in typ:
                src = "review_batch_nop_addiu"
            else:
                src = "review_batch_leaf"
            confirmed = "True" if "runtime" in src else "False"
            candidates[addr] = (
                f"0x{addr:08x} registered={row['is_registered']} "
                f"code_loc=True case={row['has_case']} label={row['has_label']} "
                f"verdict={verdict} source={src} confirmed_by_runtime_target={confirmed} hits=1 "
                f"part={row['part_file']} func={row['enclosing_func_name']} func_start={func_start}"
            )

    for runtime_path in args.runtime:
        path = ROOT / runtime_path
        for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
            if not line.startswith("0x"):
                continue
            addr = parse_addr(line.split(maxsplit=1)[0])
            candidates[addr] = line

    out_path.parent.mkdir(parents=True, exist_ok=True)
    ordered = sorted(candidates.items(), key=lambda kv: kv[0])
    out_path.write_text("\n".join(text for _addr, text in ordered) + "\n", encoding="utf-8")
    print(out_path)
    print(f"candidates={len(ordered)}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
