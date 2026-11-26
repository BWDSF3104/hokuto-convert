import struct

ELF = r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\extracted\SLPM_666.60"

with open(ELF, "rb") as fh:
    data = fh.read()

e_phoff = struct.unpack_from("<I", data, 28)[0]
e_phentsize = struct.unpack_from("<H", data, 42)[0]
e_phnum = struct.unpack_from("<H", data, 44)[0]
segs = []
for i in range(e_phnum):
    off = e_phoff + i * e_phentsize
    p_type, p_offset, p_vaddr, _p_paddr, p_filesz, p_memsz, p_flags, _p_align = struct.unpack_from("<8I", data, off)
    segs.append((p_type, p_offset, p_vaddr, p_filesz, p_memsz))


def read_u32(addr):
    for _t, off, vaddr, filesz, memsz in segs:
        if vaddr <= addr < vaddr + memsz:
            delta = addr - vaddr
            if delta < filesz:
                return struct.unpack_from("<I", data, off + delta)[0]
            return 0  # .bss
    return None


STATE = 0x2C7ED8
print(f"dlmalloc state @0x{STATE:08X} (ELF initialized words)")
for base in range(STATE, STATE + 0x320, 0x10):
    words = [read_u32(base + k) for k in range(0, 0x10, 4)]
    print(f"0x{base:08X}: " + " ".join(f"{w:08X}" if w is not None else "--------" for w in words))

print()
for name, addr in [("0x2C81C8", 0x2C81C8), ("0x2C81CC", 0x2C81CC), ("0x2C81D0", 0x2C81D0),
                   ("0x2C81D4", 0x2C81D4), ("0x2C81D8", 0x2C81D8), ("0x2C81DC", 0x2C81DC),
                   ("sbrk cursor 0x2C4B0C", 0x2C4B0C), ("0x2C4B10", 0x2C4B10)]:
    print(f"{name} = 0x{read_u32(addr):08X}")
