import argparse
import bisect
from pathlib import Path

DEFAULT_CSV = Path(r"S:\AppS\Ghidra_PS2\work\ghidra_functions.csv")
DEFAULT_OUT = Path(r"scratch\ghidra_function_overlap_audit.txt")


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
                count = int(parts[3])
            except ValueError:
                continue
            if start <= end:
                rows.append((name, start, end, count))
    rows.sort(key=lambda row: row[1])
    return rows


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--csv", default=str(DEFAULT_CSV))
    parser.add_argument("--out", default=str(DEFAULT_OUT))
    parser.add_argument("--min-bytes", type=int, default=0x10000)
    parser.add_argument("--min-instructions", type=int, default=10000)
    parser.add_argument("--max-rows", type=int, default=40)
    args = parser.parse_args()

    csv_path = Path(args.csv)
    out_path = Path(args.out)
    rows = parse_csv(csv_path)
    starts = [row[1] for row in rows]

    overlap_count = 0
    giant_count = 0
    report = []
    report.append(f"csv={csv_path}")
    report.append(f"rows={len(rows)}")
    report.append(f"min_bytes={args.min_bytes}")
    report.append(f"min_instructions={args.min_instructions}")

    giant_rows = []
    for idx, (name, start, end, count) in enumerate(rows):
        range_bytes = end - start + 1
        next_count = 0
        if idx + 1 < len(rows):
            next_count = 1 if rows[idx + 1][1] <= end else 0
        inside_count = bisect.bisect_right(starts, end) - idx - 1

        if inside_count > 0:
            overlap_count += 1

        if range_bytes >= args.min_bytes or count >= args.min_instructions:
            giant_count += 1
            giant_rows.append((range_bytes, count, name, start, end, inside_count))

    giant_rows.sort(reverse=True)
    report.append(f"overlap_function_count={overlap_count}")
    report.append(f"giant_function_count={giant_count}")
    report.append("top_giant_functions")
    for range_bytes, count, name, start, end, inside_count in giant_rows[: args.max_rows]:
        report.append(
            f"name={name} start=0x{start:x} end=0x{end:x} range_bytes={range_bytes} instructions={count} starts_inside={inside_count}"
        )

    out_path.parent.mkdir(parents=True, exist_ok=True)
    out_path.write_text("\n".join(report) + "\n", encoding="utf-8")
    print(out_path)


if __name__ == "__main__":
    main()
