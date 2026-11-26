import re
import sys

SRC = r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\ps2recomp_out_analyzer_jump_tables\ps2_recompiled_functions.cpp"
OUT = r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\r010_ps2recomp_function_bounds.txt"

TARGETS = [
    0x100008, 0x1001E8, 0x1024D0, 0x102530, 0x102780, 0x102790, 0x1027A0,
    0x102B00, 0x102B20, 0x102B40, 0x10C640, 0x10C018,
    0x119CB8, 0x11F210, 0x11F530, 0x11F570,
    0x122F10, 0x123020, 0x1234D0,
    0x1CE1B0, 0x1CE6D0, 0x1CE770, 0x1CEBF0, 0x1CEC50, 0x1CDD40, 0x1CFE30,
    0x27F5A0, 0x27F5B0, 0x27F5D0, 0x27F780, 0x27F8E0, 0x27F960, 0x27F9B0,
    0x28A190, 0x28FAA0, 0x29B640, 0x29C340, 0x29D7B0, 0x29D7D0, 0x100C10,
]

pat = re.compile(r"^// Function: (\S+)\r?\n// Address: (0x[0-9a-fA-F]+) - (0x[0-9a-fA-F]+)",
                 re.MULTILINE)

funcs = []
with open(SRC, "r", encoding="utf-8", errors="replace") as f:
    for m in pat.finditer(f.read()):
        funcs.append((m.group(1), int(m.group(2), 16), int(m.group(3), 16)))

by_start = {}
for name, start, end in funcs:
    by_start.setdefault(start, []).append((name, start, end))

lines = []
lines.append("ps2recomp_function_count: %d" % len(funcs))
lines.append("unique_start_addresses: %d" % len(by_start))
lines.append("")
lines.append("--- target functions (PS2Recomp static boundaries) ---")
for t in TARGETS:
    hits = by_start.get(t)
    if not hits:
        covering = [(n, s, e) for (n, s, e) in funcs if s <= t <= e]
        if covering:
            for n, s, e in covering:
                lines.append("0x%06X inside %s (%06X-%06X)" % (t, n, s, e))
        else:
            lines.append("0x%06X NO PS2RECOMP FUNCTION" % t)
        continue
    for n, s, e in hits:
        lines.append("0x%06X entry %s range %06X-%06X size %d" % (t, n, s, e, e - s + 4))

with open(OUT, "w", encoding="utf-8") as f:
    f.write("\n".join(lines) + "\n")

print("\n".join(lines[:80]))
print("written: %s" % OUT)
