from pathlib import Path
import struct

ELF = Path(r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\extracted\SLPM_666.60")
OUT = Path(r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\r004_elf_phdrs.txt")

def main() -> None:
    data = ELF.read_bytes()
    e_phoff = struct.unpack_from("<I", data, 0x1C)[0]
    e_phentsize = struct.unpack_from("<H", data, 0x2A)[0]
    e_phnum = struct.unpack_from("<H", data, 0x2C)[0]
    lines = [
        f"elf={ELF.name}",
        f"e_phoff=0x{e_phoff:08x}",
        f"e_phentsize={e_phentsize}",
        f"e_phnum={e_phnum}",
    ]
    for i in range(e_phnum):
        off = e_phoff + i * e_phentsize
        p_type, p_offset, p_vaddr, p_paddr, p_filesz, p_memsz, p_flags, p_align = struct.unpack_from("<IIIIIIII", data, off)
        lines.append(
            f"phdr[{i}] type=0x{p_type:08x} offset=0x{p_offset:08x} vaddr=0x{p_vaddr:08x} "
            f"filesz=0x{p_filesz:08x} memsz=0x{p_memsz:08x} flags=0x{p_flags:08x} align=0x{p_align:08x}"
        )
    OUT.write_text("\n".join(lines), encoding="utf-8")
    print(f"output={OUT}")

if __name__ == "__main__":
    main()
