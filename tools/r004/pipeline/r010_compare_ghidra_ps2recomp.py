import csv
import re

PS2_SRC = r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\ps2recomp_out_analyzer_jump_tables\ps2_recompiled_functions.cpp"
GHIDRA_CSV = r"S:\AppS\Ghidra_PS2\work\ghidra_functions.csv"
OUT = r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\r010_ghidra_vs_ps2recomp.txt"

SUSPECTS = [0x2C7D80, 0x2EF348, 0x2EEC88, 0x2EE290, 0x2C4BE0, 0x2C5A18, 0x2C49F0, 0x2EF308]
TARGETS = [
    0x100008, 0x1024D0, 0x102530, 0x102780, 0x102B00, 0x102B20, 0x102B40, 0x10C640,
    0x11F210, 0x11F530, 0x122F10, 0x123020, 0x1234D0, 0x1CE1B0, 0x1CE6D0, 0x1CE770,
    0x1CEBF0, 0x1CEC50, 0x1CDD40, 0x1CFE30, 0x27F5A0, 0x27F5B0, 0x27F5D0, 0x27F780,
    0x27F8E0, 0x27F960, 0x27F9B0, 0x28A190, 0x28FAA0, 0x29B640, 0x29C340, 0x29D7B0,
    0x29D7D0,
]

pat = re.compile(r"^// Function: (\S+)\r?\n// Address: (0x[0-9a-fA-F]+) - (0x[0-9a-fA-F]+)",
                 re.MULTILINE)

ps2 = {}
with open(PS2_SRC, "r", encoding="utf-8", errors="replace") as f:
    for m in pat.finditer(f.read()):
        ps2[int(m.group(2), 16)] = (m.group(1), int(m.group(3), 16))

gh = {}
with open(GHIDRA_CSV, "r", encoding="utf-8") as f:
    for row in csv.DictReader(f):
        gh[int(row["start"], 16)] = (row["name"], int(row["end"], 16))

L = []
L.append("ps2recomp_functions: %d" % len(ps2))
L.append("ghidra_functions: %d" % len(gh))

common = sorted(set(ps2) & set(gh))
only_ps2 = sorted(set(ps2) - set(gh))
only_gh = sorted(set(gh) - set(ps2))
L.append("common_starts: %d" % len(common))
L.append("ps2recomp_only_starts: %d" % len(only_ps2))
L.append("ghidra_only_starts: %d" % len(only_gh))

# PS2Recomp prints an exclusive end (== next function start); Ghidra prints the last byte.
exact_norm = [a for a in common if ps2[a][1] == gh[a][1] + 1]
same_end = [a for a in common if ps2[a][1] == gh[a][1]]
diff = [a for a in common if ps2[a][1] != gh[a][1] + 1]
L.append("boundary_equal_after_exclusive_end_normalization: %d" % len(exact_norm))
L.append("boundary_equal_raw: %d" % len(same_end))
L.append("boundary_truly_different: %d" % len(diff))

L.append("")
L.append("--- truly different boundaries (first 50) ---")
for a in diff[:50]:
    pn, pe = ps2[a]
    gn, ge = gh[a]
    L.append("0x%06X ps2=%s(%06X..%06X) ghidra=%s(%06X..%06X) delta=%d"
             % (a, pn, a, pe, gn, a, ge, (pe - 1) - ge))

L.append("")
L.append("--- ghidra-only starts: inside a ps2recomp function? ---")
gh_inside = [a for a in only_gh if any(s <= a <= e for s, (n, e) in ps2.items())]
gh_outside = [a for a in only_gh if not any(s <= a <= e for s, (n, e) in ps2.items())]
L.append("ghidra_only_inside_ps2_function: %d" % len(gh_inside))
L.append("ghidra_only_outside_ps2_function: %d" % len(gh_outside))
for a in gh_outside[:40]:
    gn, ge = gh[a]
    L.append("0x%06X ghidra=%s(%06X..%06X)" % (a, gn, a, ge))

L.append("")
L.append("--- ps2recomp-only starts: inside a ghidra function? ---")
ps_inside = [a for a in only_ps2 if any(s <= a <= e for s, (n, e) in gh.items())]
ps_outside = [a for a in only_ps2 if not any(s <= a <= e for s, (n, e) in gh.items())]
L.append("ps2_only_inside_ghidra_function: %d" % len(ps_inside))
L.append("ps2_only_outside_ghidra_function: %d" % len(ps_outside))
for a in ps_outside[:40]:
    pn, pe = ps2[a]
    L.append("0x%06X ps2=%s(%06X..%06X)" % (a, pn, a, pe))

named = sorted((s, n) for s, (n, e) in gh.items()
               if not n.startswith("FUN_") and not n.startswith("thunk_"))
L.append("")
L.append("--- ghidra named functions (not FUN_/thunk_): %d ---" % len(named))
for s, n in named[:120]:
    L.append("0x%06X %s" % (s, n))

L.append("")
L.append("--- R010 target comparison ---")
for a in TARGETS:
    L.append("0x%06X ps2=%s ghidra=%s" % (a, ps2.get(a), gh.get(a)))

L.append("")
L.append("--- PS2Recomp excluded suspect functions ---")
for a in SUSPECTS:
    L.append("0x%06X ps2=%s ghidra=%s" % (a, ps2.get(a), gh.get(a)))

with open(OUT, "w", encoding="utf-8") as f:
    f.write("\n".join(L) + "\n")

print("\n".join(L[:60]))
print("written: %s" % OUT)
