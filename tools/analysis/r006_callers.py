import re
import sys
from pathlib import Path

src = Path(r"scratch\ps2recomp_out_skip\ps2_recompiled_functions.cpp")
out = Path(r"scratch\r006_callers.txt")

func_re = re.compile(r"^// Function: (\S+)")
addr_re = re.compile(r"^// Address: (\S+) - (\S+)")
comment_re = re.compile(r"^\s*// (0x[0-9a-fA-F]+): 0x[0-9a-fA-F]+\s+(.*)$")
call_re = re.compile(r"^(jal|j)\s+func_([0-9A-Fa-f]+)\b")

targets = {t.lower().removeprefix("func_") for t in sys.argv[1:]}

text = src.read_text(encoding="utf-8", errors="replace")

hits = {t: [] for t in targets}
current = None
current_addr = None

for line in text.splitlines():
    m = func_re.match(line)
    if m:
        current = m.group(1)
        current_addr = None
        continue
    m = addr_re.match(line)
    if m and current is not None:
        current_addr = m.group(1)
        continue
    m = comment_re.match(line)
    if not m or current is None:
        continue
    c = call_re.match(m.group(2))
    if not c:
        continue
    callee = c.group(2).lower()
    if callee in hits:
        hits[callee].append(f"  caller {current} {current_addr} at {m.group(1)}: {m.group(2)}")

out_lines = []
for t in sorted(hits):
    out_lines.append(f"TARGET func_{t} callers={len(hits[t])}")
    out_lines.extend(hits[t])

out.write_text("\n".join(out_lines) + "\n", encoding="utf-8")
print(f"targets={len(hits)}")
print(f"output={out}")
