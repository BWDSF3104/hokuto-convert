import re
from pathlib import Path

src = Path(r"scratch\ps2recomp_out_skip\ps2_recompiled_functions.cpp")
out = Path(r"scratch\r010_callback_invoke_scan.txt")

func_re = re.compile(r"^// Function: (\S+)")
addr_re = re.compile(r"^// Address: (\S+) - (\S+)")
comment_re = re.compile(r"^\s*// (0x[0-9a-fA-F]+): 0x[0-9a-fA-F]+\s+(.*)$")

text = src.read_text(encoding="utf-8", errors="replace")

out_lines = []
name = None
addr = None
instrs = []


def flush():
    if name is None:
        return
    jalrs = [i for i in instrs if "jalr" in i[1]]
    if not jalrs:
        return
    for j, (addr_, ins) in enumerate(instrs):
        m = re.search(r"lw\s+\$([a-zA-Z0-9]+), (0x[0-9a-fA-F]+|-0x[0-9a-fA-F]+)\(\$([a-zA-Z0-9]+)\)", ins)
        if not m:
            continue
        off = m.group(2)
        if off not in ("0x30", "-0x30"):
            continue
        reg = m.group(1)
        for addr2, ins2 in instrs[j + 1 : j + 6]:
            if "jalr" in ins2 and ("$" + reg) in ins2:
                out_lines.append("FUNCTION %s %s" % (name, addr))
                out_lines.append("  %s: %s" % (addr_, ins))
                out_lines.append("  %s: %s" % (addr2, ins2))
                break


for line in text.splitlines():
    m = func_re.match(line)
    if m:
        flush()
        name = m.group(1)
        addr = None
        instrs = []
        continue
    m = addr_re.match(line)
    if m and name is not None:
        addr = "%s-%s" % (m.group(1), m.group(2))
        continue
    m = comment_re.match(line)
    if m and name is not None:
        instrs.append((m.group(1), m.group(2)))

flush()
out.write_text("\n".join(out_lines) + "\n", encoding="utf-8")
print("sites=%d" % (len(out_lines) // 3))
print("output=%s" % out)
