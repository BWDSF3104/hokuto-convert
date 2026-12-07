from pathlib import Path

GEN_DIR = Path(r"scratch\vendor_unified\PS2Recomp\ps2xRuntime\src\runner\generated")
OUT = Path(r"scratch\r004_gen_diag45_combined_generated.cpp")

parts = sorted(GEN_DIR.glob("ps2_recompiled_functions_part_*.cpp"))
if not parts:
    raise SystemExit("no generated parts")

combined = []
for idx, part in enumerate(parts):
    if idx == 0:
        combined.append(part.read_text(encoding="utf-8", errors="replace"))
    else:
        text = part.read_text(encoding="utf-8", errors="replace")
        lines = text.splitlines(keepends=True)
        # Remove duplicated preamble (first 12 lines are identical includes in each part)
        body_start = 0
        for i, line in enumerate(lines[:20]):
            if line.startswith("void ") and line.endswith("runtime) {\n"):
                body_start = i
                break
        combined.extend(lines[body_start:])

OUT.write_text("".join(combined), encoding="utf-8")
print(OUT)
