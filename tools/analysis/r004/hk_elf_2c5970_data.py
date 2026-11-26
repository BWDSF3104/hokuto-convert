import pathlib
import struct

ROOT = pathlib.Path(r"S:\Documents\Kilo_Commons\HokutoConvert")
ELF = ROOT / "scratch" / "extracted" / "SLPM_666.60"
OUT = ROOT / "scratch" / "hk_elf_2c5970_data.txt"

data = ELF.read_bytes()
e_phoff = struct.unpack_from("<I", data, 0x1C)[0]
e_phentsize = struct.unpack_from("<H", data, 0x2A)[0]
e_phnum = struct.unpack_from("<H", data, 0x2C)[0]

def vaddr_to_file(vaddr):
    for i in range(e_phnum):
        off = e_phoff + i * e_phentsize
        p_type, p_offset, p_vaddr, p_paddr, p_filesz, p_memsz, p_flags, p_align = struct.unpack_from("<IIIIIIII", data, off)
        if p_type == 1 and p_vaddr <= vaddr < p_vaddr + p_filesz:
            return p_offset + (vaddr - p_vaddr)
    return None

lines = []
start = 0x2c5970
end = 0x2c5a10
for addr in range(start, end, 4):
    file_off = vaddr_to_file(addr)
    if file_off is None:
        lines.append(f"0x{addr:08x}: not mapped")
        continue
    word = struct.unpack_from("<I", data, file_off)[0]
    lines.append(f"0x{addr:08x}: 0x{word:08x}")

OUT.write_text("\n".join(lines) + "\n", encoding="utf-8")
print(OUT)
