import re
import struct

path = "scratch/extracted/SLPM_666.60"
out_path = "scratch/elf_strings_report.txt"
with open(path, "rb") as f:
    data = f.read()

lines = []
lines.append(f"SIZE={len(data)}")
lines.append("hstrtab_hex=" + data[2081792:2081792+45].hex())
lines.append("hstrtab_text=" + data[2081792:2081792+45].decode("ascii", "replace"))
lines.append("shstrtab_hex=" + data[2081837:2081837+43].hex())
lines.append("shstrtab_text=" + data[2081837:2081837+43].decode("ascii", "replace"))

strings = []
for m in re.finditer(rb"[ -~]{4,}", data):
    strings.append((m.start(), m.group().decode("ascii", "replace")))
lines.append(f"STRING_COUNT={len(strings)}")
keywords = ("sce", "SCE", "lib", "LIB", "hokuto", "Hokuto", "HOKUTO", "arc", "ARC", "game", "GAME", "font", "FONT", "pad", "PAD", "cdrom", "CDROM", "sif", "SIF", "iop", "IOP")
for off, s in strings:
    if any(k in s for k in keywords):
        lines.append(f"0x{off:08x} {s}")
if len(strings) < 200:
    for off, s in strings[:200]:
        lines.append(f"0x{off:08x} {s}")

with open(out_path, "w", encoding="utf-8") as f:
    f.write("\n".join(lines) + "\n")
print(out_path)
print(f"STRING_COUNT={len(strings)}")
