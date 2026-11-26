import pathlib
import struct

ROOT = pathlib.Path(r"S:\Documents\Kilo_Commons\HokutoConvert")
ELF = ROOT / "scratch" / "extracted" / "SLPM_666.60"
OUT = ROOT / "scratch" / "hk_elf_after_gibm_table_wide.txt"

data = ELF.read_bytes()
e_phoff = struct.unpack_from("<I", data, 0x1C)[0]
e_phentsize = struct.unpack_from("<H", data, 0x2A)[0]
e_phnum = struct.unpack_from("<H", data, 0x2C)[0]

segments = []
for i in range(e_phnum):
    off = e_phoff + i * e_phentsize
    p_type, p_offset, p_vaddr, p_paddr, p_filesz, p_memsz, p_flags, p_align = struct.unpack_from("<IIIIIIII", data, off)
    segments.append((p_type, p_offset, p_vaddr, p_paddr, p_filesz, p_memsz, p_flags, p_align))

def vaddr_to_file(vaddr):
    for p_type, p_offset, p_vaddr, p_paddr, p_filesz, p_memsz, p_flags, p_align in segments:
        if p_type == 1 and p_vaddr <= vaddr < p_vaddr + p_filesz:
            return p_offset + (vaddr - p_vaddr)
    return None

lines = []
for vaddr in range(0x002e4020, 0x002e4420, 8):
    file_off = vaddr_to_file(vaddr)
    if file_off is None:
        lines.append(f"vaddr=0x{vaddr:08x} file_off=None")
        continue
    a, b = struct.unpack_from("<II", data, file_off)
    lines.append(f"idx=0x{(vaddr - 0x002e4020) // 8:02x} vaddr=0x{vaddr:08x} file_off=0x{file_off:08x} pair=({a:08x},{b:08x})")

OUT.write_text("\n".join(lines) + "\n", encoding="utf-8")
print(OUT)
