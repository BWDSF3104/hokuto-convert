import argparse
import re
from pathlib import Path

FUNC_RE_START = re.compile(r"^void (?P<name>[A-Za-z_][A-Za-z0-9_]*)\(uint8_t\* rdram, R5900Context\* ctx, PS2Runtime \*runtime\) \{$")
EXCLUDED_NAMES = {"register_functions.cpp"}
DEFAULT_INPUT = Path(r"scratch\recomp_ghidra_map_out_review_split")
DEFAULT_OUTPUT = Path(r"scratch\recomp_ghidra_map_out_review_split_grouped")
DEFAULT_REPORT = Path(r"scratch\r004_review_split_group_dry_run.txt")


def collect_blocks(path):
    text = path.read_text(encoding="utf-8", errors="replace")
    lines = text.splitlines(keepends=True)
    starts = []
    for idx, line in enumerate(lines):
        if FUNC_RE_START.match(line):
            start = idx
            prev = idx - 1
            while prev >= 0 and lines[prev].startswith("// "):
                start = prev
                prev -= 1
            starts.append(start)
    if not starts:
        return lines, []

    preamble = [line for line in lines[:starts[0]] if not line.startswith("// Function:") and not line.startswith("// Address:")]
    blocks = []
    for idx, start in enumerate(starts):
        end = starts[idx + 1] if idx + 1 < len(starts) else len(lines)
        blocks.append(lines[start:end])
    return preamble, blocks


def make_chunks(blocks, max_bytes):
    chunks = []
    current = []
    current_bytes = 0
    for block in blocks:
        block_bytes = sum(len(line.encode("utf-8", errors="replace")) for line in block)
        if current and current_bytes + block_bytes > max_bytes:
            chunks.append(current)
            current = []
            current_bytes = 0
        current.append(block)
        current_bytes += block_bytes
    if current:
        chunks.append(current)
    return chunks


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--input", default=str(DEFAULT_INPUT))
    parser.add_argument("--output", default=str(DEFAULT_OUTPUT))
    parser.add_argument("--report", default=str(DEFAULT_REPORT))
    parser.add_argument("--max-bytes", type=int, default=6_000_000)
    parser.add_argument("--apply", action="store_true")
    args = parser.parse_args()

    input_dir = Path(args.input)
    output_dir = Path(args.output)
    report_path = Path(args.report)

    if not input_dir.exists():
        raise SystemExit(f"input dir not found: {input_dir}")

    files = sorted(path for path in input_dir.glob("*.cpp") if path.name not in EXCLUDED_NAMES)
    all_blocks = []
    preamble = []

    for path in files:
        file_preamble, blocks = collect_blocks(path)
        if not blocks:
            continue
        if not preamble:
            preamble = file_preamble
        all_blocks.extend(blocks)

    chunks = make_chunks(all_blocks, args.max_bytes)

    report = []
    report.append(f"input_dir={input_dir}")
    report.append(f"output_dir={output_dir}")
    report.append(f"source_files={len(files)}")
    report.append(f"function_blocks={len(all_blocks)}")
    report.append(f"group_count={len(chunks)}")
    report.append(f"max_bytes={args.max_bytes}")
    for idx, chunk in enumerate(chunks):
        chunk_bytes = sum(sum(len(line.encode('utf-8', errors='replace')) for line in block) for block in chunk)
        report.append(f"group={idx:03d} functions={len(chunk)} bytes={chunk_bytes}")

    if args.apply:
        output_dir.mkdir(parents=True, exist_ok=True)
        for old in output_dir.glob("ps2_recompiled_functions_part_*.cpp"):
            old.unlink()
        for idx, chunk in enumerate(chunks):
            part_path = output_dir / f"ps2_recompiled_functions_part_{idx:03d}.cpp"
            part_path.write_text("".join(preamble) + "".join("".join(block) for block in chunk), encoding="utf-8")
        report.append(f"applied={output_dir}")

    report_path.parent.mkdir(parents=True, exist_ok=True)
    report_path.write_text("\n".join(report) + "\n", encoding="utf-8")
    print(report_path)


if __name__ == "__main__":
    main()
