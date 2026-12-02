import argparse
import re
from pathlib import Path

HEX_RE = re.compile(r"^0x[0-9A-Fa-f]{1,8}$")


def parse_csv(path):
    rows = []
    with path.open("r", encoding="utf-8", errors="replace") as f:
        for line in f:
            parts = line.rstrip("\n").split(",")
            if len(parts) < 4:
                continue
            name = parts[0]
            try:
                start = int(parts[1], 16)
                end = int(parts[2], 16)
                size = int(parts[3])
            except ValueError:
                continue
            if start <= end:
                instruction_count = size if size > 0 else (end - start) // 4 + 1
                end_exclusive = start + max(1, instruction_count) * 4
                if end_exclusive <= start:
                    end_exclusive = end + 1
                rows.append((name, start, end_exclusive))
    return rows


def merge_coverage(intervals, coverage):
    if not intervals:
        return coverage
    merged = sorted(list(coverage) + intervals)
    out = []
    cur_start, cur_end = merged[0]
    for start, end in merged[1:]:
        if start > cur_end:
            out.append((cur_start, cur_end))
            cur_start, cur_end = start, end
        elif end > cur_end:
            cur_end = end
    out.append((cur_start, cur_end))
    return out


def subtract_covered(row_start, row_end, coverage):
    intervals = []
    cur = row_start
    for cov_start, cov_end in coverage:
        if cov_end <= cur:
            continue
        if cov_start >= row_end:
            break
        if cov_start > cur:
            intervals.append((cur, min(cov_start, row_end)))
        cur = max(cur, cov_end)
        if cur >= row_end:
            break
    if cur < row_end:
        intervals.append((cur, row_end))
    return intervals


def main():
    parser = argparse.ArgumentParser(description="split overlapping Ghidra function boundaries into non-overlapping CSV rows")
    parser.add_argument("--csv", default=r"S:\AppS\Ghidra_PS2\work\ghidra_functions.csv")
    parser.add_argument("--out", required=True, help="non-overlapping full CSV output")
    parser.add_argument("--giant-out", default="", help="optional giant-gap CSV output")
    parser.add_argument("--min-instructions", type=int, default=10000)
    args = parser.parse_args()

    rows = parse_csv(Path(args.csv))
    rows.sort(key=lambda row: (row[2] - row[1], row[1]))

    coverage = []
    out_rows = []
    giant_rows = []
    skipped_count = 0
    split_count = 0

    for name, start, end_exclusive in rows:
        original_instructions = (end_exclusive - start) // 4
        intervals = subtract_covered(start, end_exclusive, coverage)
        if not intervals:
            skipped_count += 1
            continue
        if len(intervals) > 1:
            split_count += 1

        coverage = merge_coverage(intervals, coverage)
        for idx, (interval_start, interval_end) in enumerate(intervals):
            if idx == 0 and interval_start == start and original_instructions >= args.min_instructions:
                out_name = name
            elif idx == 0 and len(intervals) == 1:
                out_name = name
            else:
                out_name = f"{name}_gap_0x{interval_start:x}"
            out_rows.append((out_name, interval_start, interval_end))
            if original_instructions >= args.min_instructions:
                giant_rows.append((out_name, interval_start, interval_end))

    out_path = Path(args.out)
    out_path.parent.mkdir(parents=True, exist_ok=True)
    with out_path.open("w", encoding="utf-8", newline="\n") as f:
        for name, start, end_exclusive in out_rows:
            f.write(f"{name},0x{start:08X},0x{end_exclusive - 1:08X},{(end_exclusive - start) // 4}\n")

    if args.giant_out:
        giant_path = Path(args.giant_out)
        giant_path.parent.mkdir(parents=True, exist_ok=True)
        with giant_path.open("w", encoding="utf-8", newline="\n") as f:
            for name, start, end_exclusive in giant_rows:
                f.write(f"{name},0x{start:08X},0x{end_exclusive - 1:08X},{(end_exclusive - start) // 4}\n")

    print(
        f"csv={args.csv}\n"
        f"out={out_path}\n"
        f"input_rows={len(rows)}\n"
        f"output_rows={len(out_rows)}\n"
        f"split_rows={split_count}\n"
        f"skipped_fully_covered={skipped_count}\n"
        f"giant_out={args.giant_out or 'none'}\n"
        f"giant_rows={len(giant_rows)}\n"
    )


if __name__ == "__main__":
    main()
