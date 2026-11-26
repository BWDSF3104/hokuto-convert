import re
from pathlib import Path

src = Path(r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\ps2recomp_analyzer_jump_tables.toml")
dst = Path(r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\ps2recomp_analyzer_jump_tables2.toml")
table = Path(r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\hk_jump_table_2ee510.txt")

text = src.read_text(encoding="utf-8")
text = text.replace('output = "scratch/ps2recomp_out_analyzer_jump_tables"', 'output = "scratch/ps2recomp_out_analyzer_jump_tables2"')

entries = []
for line in table.read_text(encoding="utf-8").splitlines():
    match = re.match(r"index=\s*(\d+)\s+addr=0x[0-9A-Fa-f]+\s+target=(0x[0-9A-Fa-f]+)", line)
    if match:
        idx = int(match.group(1))
        target = match.group(2)
        entries.append(f'  {{ index = {idx}, target = "{target}" }},')

text += "\n[[jump_tables.table]]\naddress = \"0x2EE510\"\nbase_register = 2\nentries = [\n" + "\n".join(entries) + "\n]\n"
dst.write_text(text, encoding="utf-8")
print(dst)
