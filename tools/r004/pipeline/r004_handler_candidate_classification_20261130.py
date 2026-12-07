import re
from pathlib import Path
import glob

ROOT = Path(r"S:\Documents\Kilo_Commons\HokutoConvert")
SCR = ROOT / "scratch"
CAND = SCR / "r004_candidates_static_pointer_20261130.txt"
GH = Path(r"S:\AppS\Ghidra_PS2\work\ghidra_functions.csv")
GEN = ROOT / "scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated"
REG = ROOT / "scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/register_functions.cpp"
OUT = SCR / "r004_handler_candidate_classification_20261130.txt"

logs = sorted(SCR.glob("diag8[8-9]_fast_*_run.log")) + sorted(SCR.glob("diag9[0-2]_fast_*_run.log"))
handler_re = re.compile(r"s4(?:primary|probe)_hnd\[(0x[0-9A-Fa-f]+)\+0x([0-9A-Fa-f]+)\]=READ_OK:0x([0-9A-Fa-f]+)")
candidate_re = re.compile(r"^0x([0-9A-Fa-f]+)\s+registered=(\w+).*case=(\w+) label=(\w+)")

registered = set()
reg_re = re.compile(r"g_ps2RecompiledFunctionTable\[(\d+)\] = \S+; // (0x[0-9A-Fa-f]+)")
for line in REG.read_text(encoding="utf-8", errors="replace").splitlines():
    m = reg_re.search(line)
    if m:
        registered.add(int(m.group(2), 16))

cases = set()
labels = set()
for part in GEN.glob("ps2_recompiled_functions_part_*.cpp"):
    text = part.read_text(encoding="utf-8", errors="replace")
    for m in re.finditer(r"case 0x([0-9a-fA-F]{1,8})u: goto label_", text):
        cases.add(int(m.group(1), 16))
    for m in re.finditer(r"^label_([0-9a-fA-F]{1,8}):", text, re.M):
        labels.add(int(m.group(1), 16))

static_candidates = {}
for line in CAND.read_text(encoding="utf-8", errors="replace").splitlines():
    m = candidate_re.match(line)
    if m:
        addr = int(m.group(1), 16)
        static_candidates[addr] = (m.group(2) == "True", m.group(3) == "True", m.group(4) == "True")

gh_starts = set()
for line in GH.read_text(encoding="utf-8", errors="replace").splitlines()[1:]:
    try:
        gh_starts.add(int(line.split(",")[1], 16))
    except Exception:
        pass

runtime_handlers = {}
for log in logs:
    if not log.exists():
        continue
    for line in log.read_text(encoding="utf-8", errors="replace").splitlines():
        for m in handler_re.finditer(line):
            field = int(m.group(1), 16) + int(m.group(2), 16)
            addr = int(m.group(3), 16)
            runtime_handlers.setdefault(addr, set()).add((log.name, field))

def classify(addr):
    reg, case, label = static_candidates.get(addr, (None, None, None))
    return {
        "registered": addr in registered,
        "case": addr in cases,
        "label": addr in labels,
        "static_candidate": addr in static_candidates,
        "static_case": case,
        "static_label": label,
        "ghidra": addr in gh_starts,
        "runtime_handler": addr in runtime_handlers,
    }

L = []
L.append("logs: %s" % ", ".join(p.name for p in logs if p.exists()))
L.append("runtime_handler_addrs=%d" % len(runtime_handlers))
L.append("static_candidate_count=%d" % len(static_candidates))
L.append("ghidra_starts=%d" % len(gh_starts))
L.append("registered=%d" % len(registered))
L.append("cases=%d" % len(cases))
L.append("labels=%d" % len(labels))
L.append("")

unregistered_runtime = sorted(addr for addr in runtime_handlers if addr not in registered)
L.append("--- runtime handler observed but not registered ---")
for addr in unregistered_runtime:
    c = classify(addr)
    L.append("0x%06X case=%s label=%s static=%s ghidra=%s logs=%s" % (
        addr, c["case"], c["label"], c["static_candidate"], c["ghidra"],
        ";".join(sorted({log for log, field in runtime_handlers[addr]}))
    ))
L.append("")

runtime_static_overlap = sorted(addr for addr in runtime_handlers if addr in static_candidates and addr not in registered)
L.append("--- runtime handler overlap static candidates unregistered ---")
for addr in runtime_static_overlap:
    c = classify(addr)
    L.append("0x%06X case=%s label=%s ghidra=%s" % (addr, c["static_case"], c["static_label"], c["ghidra"]))
L.append("")

L.append("--- static candidates with case/label but not registered ---")
static_case_label = sorted(addr for addr, (reg, case, label) in static_candidates.items() if case and label and not reg)
for addr in static_case_label:
    c = classify(addr)
    L.append("0x%06X runtime_handler=%s ghidra=%s" % (addr, c["runtime_handler"], c["ghidra"]))
L.append("")

L.append("--- static candidates inside 0x1e0000..0x1f2000 with Ghidra only ---")
for addr in sorted(static_candidates):
    c = classify(addr)
    if 0x1e0000 <= addr <= 0x1f2000 and c["ghidra"] and not c["case"] and not c["label"]:
        L.append("0x%06X ghidra=%s" % (addr, c["ghidra"]))

OUT.write_text("\n".join(L) + "\n", encoding="utf-8")
print("\n".join(L[:60]))
print("written: %s" % OUT)
