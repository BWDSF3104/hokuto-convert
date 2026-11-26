import re
from pathlib import Path

src = Path(r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\ps2recomp_analyzer_skip.toml")
dst = Path(r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\ps2recomp_analyzer_jump_tables.toml")
table = Path(r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\hk_elf_jump_table_2f5200.txt")

text = src.read_text(encoding="utf-8")
text = text.replace('output = "scratch/ps2recomp_out_analyzer_skip"', 'output = "scratch/ps2recomp_out_analyzer_jump_tables"')

entries = []
for line in table.read_text(encoding="utf-8").splitlines():
    m = re.match(r"index=\s*(\d+).*target=(0x[0-9a-fA-F]+)", line)
    if m:
        entries.append((int(m.group(1), 10), int(m.group(2), 16)))

lines = [text.rstrip(), "", "[jump_tables]", "[[jump_tables.table]]", 'address = "0x2F5200"', "base_register = 2", "entries = ["]
for i, target in entries:
    lines.append(f'  {{ index = {i}, target = "0x{target:08X}" }},')
lines.append("]")
dst.write_text("\n".join(lines) + "\n", encoding="utf-8")
print(dst)
