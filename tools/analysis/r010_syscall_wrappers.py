import re
from collections import defaultdict
from pathlib import Path

src = Path(r"scratch\ps2recomp_out_skip\ps2_recompiled_functions.cpp")
out = Path(r"scratch\r010_syscall_wrappers.txt")

func_re = re.compile(r"^// Function: (\S+)")
addr_re = re.compile(r"^// Address: (\S+) - (\S+)")
comment_re = re.compile(r"^\s*// (0x[0-9a-fA-F]+): 0x[0-9a-fA-F]+\s+(.*)$")

text = src.read_text(encoding="utf-8", errors="replace")

name = None
addr = None
pending = None
syscall_addr = None
sites = []

for line in text.splitlines():
    m = func_re.match(line)
    if m:
        name = m.group(1)
        addr = None
        pending = None
        continue
    m = addr_re.match(line)
    if m and name is not None:
        addr = m.group(1)
        continue
    m = comment_re.match(line)
    if not m or name is None:
        continue
    a, ins = m.group(1), m.group(2)
    m2 = re.match(r"addiu\s+\$v1,\s+\$zero,\s+(-?0x[0-9a-fA-F]+|\d+)", ins)
    if m2:
        pending = (a, m2.group(1))
        continue
    if ins.startswith("syscall") and pending:
        sites.append((name, addr, pending[0], pending[1], a))
        pending = None

by_num = defaultdict(list)
for name, faddr, ia, num, sa in sites:
    by_num[num].append("%s %s @%s (addiu@%s)" % (name, faddr, sa, ia))

lines = []
lines.append("TOTAL syscall wrapper sites=%d" % len(sites))
def sortkey(x):
    neg = x.startswith("-")
    body = x[1:] if neg else x
    v = int(body, 16) if body.startswith("0x") else int(body, 10)
    if neg:
        v = -v
    if v > 0x7FFFFFFF:
        v -= 0x100000000
    return v


for num in sorted(by_num, key=sortkey):
    lines.append("SYSCALL %s sites=%d" % (num, len(by_num[num])))
    for s in by_num[num]:
        lines.append("  " + s)

out.write_text("\n".join(lines) + "\n", encoding="utf-8")
print("sites=%d" % len(sites))
print("output=%s" % out)
