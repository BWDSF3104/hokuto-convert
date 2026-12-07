import argparse
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]

ADDR_RE = re.compile(r"^0x([0-9A-Fa-f]{6,8})\b")
RANGE_RE = re.compile(r"range=(0x[0-9A-Fa-f]+)-(0x[0-9A-Fa-f]+)")
FIELD_RE = re.compile(r"([a-z_]+)=([A-Za-z0-9_]+)")
CASE_RE = re.compile(r"case\s+0x0*([0-9A-Fa-f]{6,8})u:")
LABEL_RE = re.compile(r"label_0*([0-9A-Fa-f]{6,8}):")
REGISTER_RE = re.compile(r"//\s*0x0*([0-9A-Fa-f]{6,8})\b")
OVERLAP_ADDR_RE = re.compile(r"^0x([0-9A-Fa-f]{6,8})\b")


def parse_candidates(path: Path):
    out = []
    if not path.exists():
        return out
    for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
        m = ADDR_RE.match(line)
        if not m:
            continue
        addr = int(m.group(1), 16)
        fields = {}
        for k, v in FIELD_RE.findall(line):
            fields[k] = v
        rm = RANGE_RE.search(line)
        rng = None
        if rm:
            rng = (int(rm.group(1), 16), int(rm.group(2), 16))
        out.append((addr, line, fields, rng))
    return out


def parse_runtime_files(paths):
    out = {}
    for path in paths:
        p = ROOT / path
        for addr, _, fields, _ in parse_candidates(p):
            out[addr] = out.get(addr, 0) + int(fields.get("hits", "1"))
    return out


def parse_overlap(path: Path):
    out = set()
    if not path.exists():
        return out
    for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
        m = OVERLAP_ADDR_RE.match(line)
        if m:
            out.add(int(m.group(1), 16))
    return out


def parse_ghidra_csv(path: Path):
    out = set()
    if not path.exists():
        return out
    header = True
    for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
        if header:
            header = False
            continue
        parts = line.split(",")
        if len(parts) < 2:
            continue
        m = re.match(r"0x([0-9A-Fa-f]{1,8})", parts[1].strip())
        if m:
            out.add(int(m.group(1), 16))
    return out


def parse_registered(path: Path):
    out = set()
    if not path.exists():
        return out
    for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
        m = REGISTER_RE.search(line)
        if m:
            out.add(int(m.group(1), 16))
    return out


def parse_generated(generated_dir: Path):
    cases = set()
    labels = set()
    if not generated_dir.exists():
        return cases, labels
    for path in generated_dir.rglob("*.cpp"):
        try:
            for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
                cm = CASE_RE.search(line)
                if cm:
                    cases.add(int(cm.group(1), 16))
                lm = LABEL_RE.search(line)
                if lm:
                    labels.add(int(lm.group(1), 16))
        except Exception:
            continue
    return cases, labels


def parse_range_arg(text: str):
    m = re.match(r"^0x([0-9A-Fa-f]+)-0x([0-9A-Fa-f]+)$", text)
    if not m:
        raise SystemExit("range must be 0xSTART-0xEND")
    start = int(m.group(1), 16)
    end = int(m.group(2), 16)
    if start > end:
        raise SystemExit("range start must be <= end")
    return start, end


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--range", required=True, help="0xSTART-0xEND")
    ap.add_argument("--static-file", default="scratch/r004_candidates_static_pointer_20261130.txt")
    ap.add_argument("--ghidra-file", default="scratch/r004_dispatch_improvement_overlap.txt")
    ap.add_argument("--ghidra-csv", default=r"S:\AppS\Ghidra_PS2\work\ghidra_functions.csv")
    ap.add_argument("--anchor", default="")
    ap.add_argument("--register-file", default="scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/register_functions.cpp")
    ap.add_argument("--generated-dir", default="scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated")
    ap.add_argument("--runtime-file", action="append", default=[])
    ap.add_argument("--out", required=True)
    ap.add_argument("--limit", type=int, default=80)
    ap.add_argument("--include-registered", action="store_true")
    args = ap.parse_args()

    start, end = parse_range_arg(args.range)
    static_file = ROOT / args.static_file
    ghidra_file = ROOT / args.ghidra_file
    ghidra_csv = Path(args.ghidra_csv)
    if not ghidra_csv.is_absolute():
        ghidra_csv = ROOT / ghidra_csv
    register_file = ROOT / args.register_file
    generated_dir = ROOT / args.generated_dir
    out_file = ROOT / args.out
    anchor = int(args.anchor, 16) if args.anchor else None

    static_candidates = parse_candidates(static_file)
    ghidra_set = parse_overlap(ghidra_file) | parse_ghidra_csv(ghidra_csv)
    registered_set = parse_registered(register_file)
    runtime_hits = parse_runtime_files(args.runtime_file)
    generated_cases, generated_labels = parse_generated(generated_dir)

    rows = []
    in_range_total = 0
    unregistered_in_range = 0
    for addr, line, fields, rng in static_candidates:
        in_region = False
        if rng and rng[0] <= addr <= rng[1] and start <= addr <= end:
            in_region = True
        if not in_region:
            continue
        in_range_total += 1
        registered = addr in registered_set
        if registered and not args.include_registered:
            continue
        unregistered_in_range += 1

        score = 0
        reasons = []
        runtime_confirmed = addr in runtime_hits
        if runtime_confirmed:
            score += 100
            reasons.append(f"runtime_confirmed=hits:{runtime_hits[addr]}")
        if registered:
            score -= 10000
            reasons.append("registered_current=True")
        else:
            reasons.append("registered_current=False")
        score += 20
        reasons.append("candidate_range_overlaps_target_region")
        if anchor is not None:
            distance = min(abs(addr - anchor), abs(addr - start), abs(addr - end))
            distance_bonus = max(0, 10 - distance // 0x100)
            score += distance_bonus
            reasons.append(f"anchor_distance={distance:#x};anchor_distance_bonus={distance_bonus}")
        else:
            reasons.append("anchor_distance=none")
        if addr in generated_cases and addr in generated_labels:
            score += 10
            reasons.append("current_generated_case_label=True")
        elif addr in generated_cases or addr in generated_labels:
            score += 5
            reasons.append("current_generated_case_or_label=True")
        else:
            reasons.append("current_generated_case_label=False")
        if addr in ghidra_set:
            score += 4
            reasons.append("ghidra_overlap=True")
        else:
            reasons.append("ghidra_overlap=False")
        if fields.get("case") == "True" and fields.get("label") == "True":
            score += 3
            reasons.append("static_case_label=True")
        elif fields.get("case") == "True" or fields.get("label") == "True":
            score += 1
            reasons.append("static_case_or_label=True")

        rows.append((score, addr, line, ",".join(reasons)))

    if anchor is not None:
        rows.sort(key=lambda x: (x[0], -abs(x[1] - anchor)), reverse=True)
    else:
        rows.sort(key=lambda x: (x[0], x[1]), reverse=True)
    selected = rows[: max(args.limit, 0)]

    lines = [
        f"target_range={args.range}",
        f"static_candidate_file={args.static_file}",
        f"ghidra_file={args.ghidra_file}",
        f"ghidra_csv={args.ghidra_csv}",
        f"anchor={args.anchor}",
        f"register_file={args.register_file}",
        f"generated_dir={args.generated_dir}",
        f"runtime_files={','.join(args.runtime_file)}",
        f"generated_case_count={len(generated_cases)}",
        f"generated_label_count={len(generated_labels)}",
        f"registered_current_count={len(registered_set)}",
        f"ghidra_overlap_count={len(ghidra_set)}",
        f"in_range_total={in_range_total}",
        f"selected_count={len(selected)}",
        "",
    ]
    for score, addr, line, reasons in selected:
        lines.extend(
            [
                f"score={score} addr=0x{addr:08x}",
                f"static_line={line}",
                f"reasons={reasons}",
                "",
            ]
        )

    out_file.write_text("\n".join(lines), encoding="utf-8")
    print(f"WROTE={out_file}")
    print(f"in_range_total={in_range_total} selected_count={len(selected)}")


if __name__ == "__main__":
    main()
