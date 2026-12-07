import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]

ADDR_RE = re.compile(r"^0x([0-9A-Fa-f]{6,8})\b")
FIELD_RES = {
    "registered": re.compile(r"registered=(True|False)"),
    "code_loc": re.compile(r"code_loc=(True|False)"),
    "func_start": re.compile(r"func_start=(True|False)"),
    "case": re.compile(r"case=(True|False)"),
    "label": re.compile(r"label=(True|False)"),
    "verdict": re.compile(r"verdict=([A-Z_]+)"),
    "source": re.compile(r"source=([A-Za-z0-9_]+)"),
    "confirmed": re.compile(r"confirmed_by_runtime_target=(True|False)"),
    "hits": re.compile(r"hits=(\d+)"),
    "range": re.compile(r"range=(0x[0-9A-Fa-f]+-0x[0-9A-Fa-f]+)"),
}


def parse_candidates(path: Path):
    out = []
    if not path.exists():
        return out
    for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
        m = ADDR_RE.match(line)
        if m:
            addr = int(m.group(1), 16)
            fields = {}
            for name, rx in FIELD_RES.items():
                fm = rx.search(line)
                if fm:
                    fields[name] = fm.group(1)
            out.append((addr, line, fields))
    return out


def generated_flags(addr: int, generated_dir: Path):
    hex_no0 = format(addr, "x")
    case_re = re.compile(r"case\s+0x0*" + hex_no0 + r"u:")
    label_re = re.compile(r"label_0*" + hex_no0 + r":")
    found_case = False
    found_label = False
    case_file = ""
    label_file = ""
    if generated_dir.exists():
        for path in generated_dir.rglob("*.cpp"):
            try:
                for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
                    if not found_case and case_re.search(line):
                        found_case = True
                        case_file = str(path.relative_to(ROOT))
                    if not found_label and label_re.search(line):
                        found_label = True
                        label_file = str(path.relative_to(ROOT))
            except Exception:
                continue
    return found_case, found_label, case_file, label_file


def register_flags(addr: int, register_file: Path):
    if not register_file.exists():
        return False, ""
    hex_no0 = format(addr, "x")
    rx = re.compile(r"//\s*0x0*" + hex_no0 + r"\b")
    for line in register_file.read_text(encoding="utf-8", errors="replace").splitlines():
        if rx.search(line):
            return True, line.strip()
    return False, ""


def search_text_file(addr: int, path: Path):
    if not path.exists():
        return False, ""
    hex_no0 = format(addr, "x")
    rx = re.compile("0x0*" + hex_no0, re.IGNORECASE)
    for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
        if rx.search(line):
            return True, line.strip()
    return False, ""


def classify(fields, static_line, ghidra_found):
    confirmed = fields.get("confirmed") == "True"
    if confirmed:
        return "A"
    if static_line and ghidra_found:
        return "D-static-ghidra"
    if static_line:
        return "D-static"
    if ghidra_found:
        return "D-ghidra"
    return "unknown"


def main():
    candidate_arg = sys.argv[1] if len(sys.argv) > 1 else "scratch/r004_candidates_diag92_run.txt"
    out_arg = sys.argv[2] if len(sys.argv) > 2 else "scratch/r004_candidate_evidence_diag92.txt"
    candidate_file = ROOT / candidate_arg
    out_file = ROOT / out_arg
    static_file = ROOT / "scratch/r004_candidates_static_pointer_20261130.txt"
    ghidra_file = ROOT / "scratch/r010_ghidra_vs_ps2recomp.txt"
    generated_dir = ROOT / "scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated"
    register_file = ROOT / "scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/register_functions.cpp"

    candidates = parse_candidates(candidate_file)
    static_map = {addr: line for addr, line, _ in parse_candidates(static_file)}

    lines = [
        f"candidate_file={candidate_arg}",
        f"candidate_count={len(candidates)}",
        "",
    ]
    for addr, line, fields in candidates:
        static_line = static_map.get(addr, "")
        ghidra_found, ghidra_line = search_text_file(addr, ghidra_file)
        generated_case, generated_label, case_file, label_file = generated_flags(addr, generated_dir)
        register_found, register_line = register_flags(addr, register_file)
        kind = classify(fields, static_line, ghidra_found)
        lines.extend(
            [
                f"candidate_addr=0x{addr:08x}",
                f"candidate_line={line}",
                f"classification={kind}",
                f"runtime_confirmed={fields.get('confirmed', '')}",
                f"static_present={bool(static_line)}",
                f"static_line={static_line}",
                f"ghidra_present={ghidra_found}",
                f"ghidra_line={ghidra_line}",
                f"current_generated_case={generated_case}",
                f"current_generated_case_file={case_file}",
                f"current_generated_label={generated_label}",
                f"current_generated_label_file={label_file}",
                f"current_register_comment={register_found}",
                f"current_register_line={register_line}",
                "",
            ]
        )

    out_file.write_text("\n".join(lines), encoding="utf-8")
    print(f"WROTE={out_file}")
    print(f"CANDIDATES={len(candidates)}")


if __name__ == "__main__":
    main()
