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
            return 0
    return None

base = 0x2C8DB0
print(f"table base=0x{base:08X}")
for idx in range(32):
    addr = base + idx * 4
    value = read_u32(addr)
    if value is None:
        print(f"index={idx} addr=0x{addr:08X} value=--------")
    else:
        print(f"index={idx} addr=0x{addr:08X} value=0x{value:08X}")
