import pathlib
import struct

ROOT = pathlib.Path(r"S:\Documents\Kilo_Commons\HokutoConvert")
ELF = ROOT / "scratch" / "extracted" / "SLPM_666.60"
OUT = ROOT / "scratch" / "hk_elf_2c5268.txt"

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
for addr in (0x2c5264, 0x2c5268, 0x2c526c):
    file_off = vaddr_to_file(addr)
    if file_off is None:
        lines.append(f"vaddr=0x{addr:08x} not mapped")
        continue
    raw = struct.unpack_from("<I", data, file_off)[0]
    opcode = raw >> 26
    target = raw & 0x03FFFFFF
    abs_target = ((addr + 4) & 0xF0000000) | (target << 2)
    lines.append(f"vaddr=0x{addr:08x} file_off=0x{file_off:08x} raw=0x{raw:08x} opcode=0x{opcode:x} target_index=0x{target:06x} abs_target=0x{abs_target:08x}")

OUT.write_text("\n".join(lines) + "\n", encoding="utf-8")
print(OUT)
