import re
import sys
from pathlib import Path

src = Path(r"scratch\ps2recomp_out_skip\ps2_recompiled_functions.cpp")
out = Path(r"scratch\r006_dump_func_disasm.txt")

func_re = re.compile(r"^// Function: (\S+)")
addr_re = re.compile(r"^// Address: (\S+) - (\S+)")
comment_re = re.compile(r"^\s*// (0x[0-9a-fA-F]+): 0x[0-9a-fA-F]+\s+(.*)$")

wanted = set(sys.argv[1:])

text = src.read_text(encoding="utf-8", errors="replace")
lines = text.splitlines()

out_lines = []
current = None
current_addr = None
buf = []

def flush():
    if current is None:
        return
    if not wanted or current in wanted:
        out_lines.append(f"FUNCTION {current} {current_addr}")
        out_lines.extend(buf)

for line in lines:
    m = func_re.match(line)
    if m:
        flush()
        current = m.group(1)
        current_addr = None
        buf = []
        continue
    m = addr_re.match(line)
    if m and current is not None:
        current_addr = f"{m.group(1)}-{m.group(2)}"
        continue
    m = comment_re.match(line)
    if m and current is not None:
        buf.append(f"  {m.group(1)}: {m.group(2)}")

flush()

out.write_text("\n".join(out_lines) + "\n", encoding="utf-8")
print(f"functions={sum(1 for x in out_lines if x.startswith('FUNCTION '))}")
print(f"lines={len(out_lines)}")
print(f"output={out}")
