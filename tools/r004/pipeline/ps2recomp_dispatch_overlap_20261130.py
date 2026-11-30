import csv
import re
from pathlib import Path

ROOT = Path(r"S:\Documents\Kilo_Commons\HokutoConvert")
CAND = ROOT / "scratch/r004_candidates_static_pointer_20261130.txt"
PS2 = ROOT / "scratch/ps2recomp_out_analyzer_jump_tables/ps2_recompiled_functions.cpp"
GH = Path(r"S:\AppS\Ghidra_PS2\work\ghidra_functions.csv")
OUT = ROOT / "scratch/r004_dispatch_improvement_overlap.txt"

cand = []
for line in CAND.read_text(encoding="utf-8", errors="replace").splitlines():
    if not line.strip() or line.startswith("#"):
        continue
    addr = int(line.split(maxsplit=1)[0], 16)
    has_case = "case=True" in line
    has_label = "label=True" in line
    source = "unknown"
    m = re.search(r"source=(\S+)", line)
    if m:
        source = m.group(1)
    cand.append((addr, has_case, has_label, source))

ps2_starts = set()
pat = re.compile(r"^// Function: \S+\r?\n// Address: (0x[0-9a-fA-F]+) - (0x[0-9a-fA-F]+)", re.M)
text = PS2.read_text(encoding="utf-8", errors="replace")
for m in pat.finditer(text):
    ps2_starts.add(int(m.group(1), 16))

gh = []
with GH.open(encoding="utf-8") as f:
    for row in csv.DictReader(f):
        gh.append((int(row["start"], 16), int(row["end"], 16), row["name"]))
gh_starts = set(a for a, _, _ in gh)

candidate_addrs = [c[0] for c in cand]
gh_overlap = [a for a in candidate_addrs if a in gh_starts]
case_label_overlap = [a for a, hc, hl, _ in cand if hc and hl and a in gh_starts]
no_case_label_in_gh = [a for a, hc, hl, _ in cand if not hc and not hl and a in gh_starts]
candidate_inside_ps2 = []
# ps2 function starts only; need ranges to test inside. Build starts sorted from generated current? We'll reuse ps2_starts.

L = []
L.append("candidate_count=%d" % len(cand))
L.append("candidate_in_ghidra_functions=%d" % len(gh_overlap))
L.append("candidate_case_label_in_ghidra=%d" % len(case_label_overlap))
L.append("candidate_no_case_label_in_ghidra=%d" % len(no_case_label_in_gh))
L.append("ghidra_functions=%d" % len(gh))
L.append("ps2_base_functions=%d" % len(ps2_starts))
L.append("")
L.append("--- candidate addresses also present as Ghidra starts (first 80) ---")
for a in gh_overlap[:80]:
    row = next((g for g in gh if g[0] == a), None)
    L.append("0x%06X gh=%s(%06X..%06X)" % (a, row[2], a, row[1]) if row else "0x%06X" % a)
L.append("")
L.append("--- candidate addresses with case+label also present as Ghidra starts ---")
for a in case_label_overlap:
    row = next((g for g in gh if g[0] == a), None)
    L.append("0x%06X gh=%s(%06X..%06X)" % (a, row[2], a, row[1]) if row else "0x%06X" % a)
L.append("")
L.append("--- candidate addresses without case/label but present as Ghidra starts (first 80) ---")
for a in no_case_label_in_gh[:80]:
    row = next((g for g in gh if g[0] == a), None)
    L.append("0x%06X gh=%s(%06X..%06X)" % (a, row[2], a, row[1]) if row else "0x%06X" % a)

OUT.write_text("\n".join(L) + "\n", encoding="utf-8")
print("\n".join(L[:30]))
print("written: %s" % OUT)
