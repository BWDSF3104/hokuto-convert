import struct
from pathlib import Path

elf_path = Path(r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\extracted\SLPM_666.60")
out_path = Path(r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\hk_jump_table_2ee510.txt")
vaddr = 0x2EE510
file_offset = 0x80
load_vaddr = 0x100000
offset = vaddr - load_vaddr + file_offset
data = elf_path.read_bytes()
out = [
    f"table_vaddr=0x{vaddr:08x}",
    f"elf_file_offset=0x{offset:08x}",
    "index limit=0x59 (89 entries)",
]
for i in range(89):
    target = struct.unpack_from("<I", data, offset + i * 4)[0]
    out.append(f"index={i:3d} addr=0x{vaddr + i * 4:08x} target=0x{target:08x}")
out_path.write_text("\n".join(out) + "\n", encoding="utf-8")
print(out_path)
