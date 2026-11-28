from pathlib import Path
import struct

ELF = Path(r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\extracted\SLPM_666.60")
OUT = Path(r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\r004_sub_2a45d0_jump_table.txt")

VADDR = 0x002F9CF0
COUNT = 12

def main() -> None:
    data = ELF.read_bytes()
    e_phoff = struct.unpack_from("<I", data, 0x1C)[0]
    e_phentsize = struct.unpack_from("<H", data, 0x2A)[0]
    e_phnum = struct.unpack_from("<H", data, 0x2C)[0]
    offset = None
    for i in range(e_phnum):
        off = e_phoff + i * e_phentsize
        p_type, p_offset, p_vaddr, _p_paddr, p_filesz, _p_memsz, _p_flags, _p_align = struct.unpack_from("<IIIIIIII", data, off)
        if p_type == 1 and p_vaddr <= VADDR < p_vaddr + p_filesz:
            offset = p_offset + (VADDR - p_vaddr)
            break
    lines = [
        f"elf={ELF.name}",
        f"table_vaddr=0x{VADDR:08x}",
        f"file_offset=0x{offset:08x}" if offset is not None else "file_offset=none",
        f"elf_size={len(data)}",
    ]
    if offset is None or offset + 4 * COUNT > len(data):
        lines.append("out_of_range=true")
    else:
        lines.append("out_of_range=false")
        for i in range(COUNT):
            value = struct.unpack_from("<I", data, offset + i * 4)[0]
            lines.append(f"index={i} value=0x{value:08x}")
    OUT.write_text("\n".join(lines), encoding="utf-8")
    print(f"output={OUT}")

if __name__ == "__main__":
    main()
