import re
import sys
from pathlib import Path

src = Path(r"scratch\ps2recomp_out_skip\ps2_recompiled_functions.cpp")
out = Path(r"scratch\r010_gp_slot_refs.txt")

func_re = re.compile(r"^// Function: (\S+)")
addr_re = re.compile(r"^// Address: (\S+) - (\S+)")
comment_re = re.compile(r"^\s*// (0x[0-9a-fA-F]+): 0x[0-9a-fA-F]+\s+(.*)$")

patterns = sys.argv[1:] or [r"-0x7BB0\(\$gp\)"]
res = [re.compile(p) for p in patterns]

text = src.read_text(encoding="utf-8", errors="replace")

out_lines = []
current = None
current_addr = None
hits = []

def flush():
    if current is None or not hits:
        return
    out_lines.append("FUNCTION %s %s hits=%d" % (current, current_addr, len(hits)))
    out_lines.extend(hits)

for line in text.splitlines():
    m = func_re.match(line)
    if m:
        flush()
        current = m.group(1)
        current_addr = None
        hits = []
        continue
    m = addr_re.match(line)
    if m and current is not None:
        current_addr = "%s-%s" % (m.group(1), m.group(2))
        continue
    m = comment_re.match(line)
    if not m or current is None:
        continue
    instr = m.group(2)
    if any(r.search(instr) for r in res):
        hits.append("  %s: %s" % (m.group(1), instr))

flush()

out.write_text("\n".join(out_lines) + "\n", encoding="utf-8")
print("functions=%d" % sum(1 for x in out_lines if x.startswith("FUNCTION ")))
print("output=%s" % out)
