import argparse
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]


def replace_assignment(text: str, key: str, value: str):
    rx = re.compile(rf"^({re.escape(key)}\s*=\s*)(\".*\"|'.*')?\s*$", re.MULTILINE)
    safe_value = value.replace("\\", "\\\\")

    def replacement(match):
        return match.group(1) + '"' + safe_value + '"'

    new_text, count = rx.subn(replacement, text, count=1)
    if count == 0:
        raise SystemExit(f"config key not found: {key}")
    return new_text


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--base-config", required=True)
    ap.add_argument("--ghidra-csv", required=True)
    ap.add_argument("--out-config", required=True)
    ap.add_argument("--output-dir", required=True)
    args = ap.parse_args()

    base = Path(args.base_config)
    if not base.is_absolute():
        base = ROOT / base
    out = Path(args.out_config)
    if not out.is_absolute():
        out = ROOT / out

    text = base.read_text(encoding="utf-8")
    text = replace_assignment(text, "ghidra_output", args.ghidra_csv)
    text = replace_assignment(text, "output", args.output_dir)

    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(text, encoding="utf-8")

    print(f"WROTE={out}")
    print(f"base_config={base}")
    print(f"ghidra_csv={args.ghidra_csv}")
    print(f"output_dir={args.output_dir}")


if __name__ == "__main__":
    main()
