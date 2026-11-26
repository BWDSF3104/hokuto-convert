from pathlib import Path

src = Path(r"scratch/ps2recomp_out_analyzer_jump_tables/ps2_recompiled_functions.cpp")
out = Path(r"scratch/r006_record_18_consumers.txt")

current = None
start = 0
has52 = False
hits18 = []
results = []

for i, line in enumerate(src.read_text(encoding="utf-8", errors="ignore").splitlines(), 1):
    if line.startswith("// Function: "):
        if current and has52 and hits18:
            results.append((current, start, len(hits18), hits18[:12]))
        current = line[len("// Function: "):].strip()
        start = i
        has52 = False
        hits18 = []
    if current is None:
        continue
    if "0x52B0" in line or "0x52b0" in line:
        has52 = True
    if "0x18($" in line:
        hits18.append((i, line.strip()))

if current and has52 and hits18:
    results.append((current, start, len(hits18), hits18[:12]))

with out.open("w", encoding="utf-8") as f:
    f.write(f"functions_with_52b0_and_18_offset={len(results)}\n")
    for name, start, count, samples in results:
        f.write(f"\n{name} start_line={start} hits18={count}\n")
        for line_no, text in samples:
            f.write(f"  {line_no}: {text}\n")
