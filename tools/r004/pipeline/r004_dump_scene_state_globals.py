import struct

ELF_PATH = r"scratch\extracted\SLPM_666.60"
OUT_PATH = r"scratch\r004_scene_state_globals.txt"
ADDRS = [0x39249C, 0x3924A0, 0x3924A4, 0x3924A8, 0x3924B0]

def main():
    with open(ELF_PATH, "rb") as f:
        data = f.read()
    e_phoff = struct.unpack_from("<I", data, 0x1C)[0]
    e_phentsize = struct.unpack_from("<H", data, 0x2A)[0]
    e_phnum = struct.unpack_from("<H", data, 0x2C)[0]
    segments = []
    for i in range(e_phnum):
        off = e_phoff + i * e_phentsize
        p_type, p_offset, p_vaddr, p_paddr, p_filesz, p_memsz, p_flags, p_align = struct.unpack_from("<IIIIIIII", data, off)
        if p_type == 1:
            segments.append((p_offset, p_vaddr, p_filesz, p_memsz))
    with open(OUT_PATH, "w", encoding="utf-8") as out:
        out.write("scene state globals initial ELF values\n")
        for addr in ADDRS:
            file_off = None
            for p_offset, p_vaddr, p_filesz, p_memsz in segments:
                if p_vaddr <= addr < p_vaddr + max(p_filesz, p_memsz):
                    file_off = p_offset + (addr - p_vaddr)
                    break
            if file_off is None or file_off + 4 > len(data):
                out.write(f"0x{addr:08X} not found\n")
                continue
            value = struct.unpack_from("<I", data, file_off)[0]
            out.write(f"0x{addr:08X} value=0x{value:08X}\n")
    print(OUT_PATH)

if __name__ == "__main__":
    main()
