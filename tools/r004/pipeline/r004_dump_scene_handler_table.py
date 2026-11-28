import struct
import sys

ELF_PATH = r"scratch\extracted\SLPM_666.60"
OUT_PATH = r"scratch\r004_scene_handler_table_2f9140.txt"
VADDR = 0x2F9140
COUNT = 64

def main():
    with open(ELF_PATH, "rb") as f:
        data = f.read()
    if data[:4] != b"\x7fELF":
        raise SystemExit("not ELF")
    e_phoff = struct.unpack_from("<I", data, 0x1C)[0]
    e_phentsize = struct.unpack_from("<H", data, 0x2A)[0]
    e_phnum = struct.unpack_from("<H", data, 0x2C)[0]
    segments = []
    for i in range(e_phnum):
        off = e_phoff + i * e_phentsize
        p_type, p_offset, p_vaddr, p_paddr, p_filesz, p_memsz, p_flags, p_align = struct.unpack_from("<IIIIIIII", data, off)
        if p_type == 1:
            segments.append((p_offset, p_vaddr, p_filesz, p_memsz))
    file_off = None
    for p_offset, p_vaddr, p_filesz, p_memsz in segments:
        if p_vaddr <= VADDR < p_vaddr + max(p_filesz, p_memsz):
            file_off = p_offset + (VADDR - p_vaddr)
            break
    if file_off is None:
        raise SystemExit("vaddr not found in PT_LOAD")
    with open(OUT_PATH, "w", encoding="utf-8") as out:
        out.write(f"elf={ELF_PATH}\n")
        out.write(f"vaddr=0x{VADDR:08X}\n")
        out.write(f"file_off=0x{file_off:08X}\n")
        out.write("entries:\n")
        for i in range(COUNT):
            addr = VADDR + i * 4
            off = file_off + i * 4
            if off + 4 > len(data):
                out.write(f"  idx={i} addr=0x{addr:08X} out_of_file\n")
                continue
            value = struct.unpack_from("<I", data, off)[0]
            out.write(f"  idx={i} addr=0x{addr:08X} value=0x{value:08X}\n")
    print(OUT_PATH)

if __name__ == "__main__":
    main()
