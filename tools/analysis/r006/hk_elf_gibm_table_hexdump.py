from pathlib import Path

elf = Path(r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\extracted\SLPM_666.60").read_bytes()
out = Path(r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\hk_elf_gibm_table_hexdump.txt")
start = 0x001e3f10
end = 0x001e40a0
lines = []
for off in range(start, end, 16):
    chunk = elf[off:off+16]
    hexs = chunk.hex(" ")
    text = "".join(chr(b) if 32 <= b < 127 else "." for b in chunk)
    lines.append(f"0x{off:08x}  {hexs}  | {text}")
out.write_text("\n".join(lines) + "\n", encoding="utf-8")
print(out)
