import struct
import sys

ELF = r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\extracted\SLPM_666.60"
TARGETS = [0x2C81C8, 0x3088D0, 0x3088D8, 0x3088DC, 0x3088E8, 0x3088EC, 0x3088F4]

with open(ELF, "rb") as fh:
    data = fh.read()

ident = data[:16]
assert ident[:4] == b"\x7fELF", ident
assert ident[4] == 1, "not 32-bit"
assert ident[5] == 1, "not big-endian" if ident[5] == 2 else "little-endian"

e_type, e_machine, e_version, e_entry, e_phoff, e_shoff, e_flags, e_ehsize, \
e_phentsize, e_phnum, e_shentsize, e_shnum, e_shstrndx = struct.unpack_from("<HHIIIIIHHHHHH", data, 16)
print(f"type={e_type} machine={e_machine} entry=0x{e_entry:08X} phoff=0x{e_phoff:X} phnum={e_phnum}")
print(f"shoff=0x{e_shoff:X} shnum={e_shnum} shstrndx={e_shstrndx}")

segs = []
for i in range(e_phnum):
    off = e_phoff + i * e_phentsize
    (p_type, p_offset, p_vaddr, p_paddr, p_filesz, p_memsz, p_flags, p_align) = struct.unpack_from("<8I", data, off)
    segs.append((p_type, p_offset, p_vaddr, p_paddr, p_filesz, p_memsz, p_flags, p_align))
    print(f"PH{i} type=0x{p_type:X} off=0x{p_offset:X} vaddr=0x{p_vaddr:08X} filesz=0x{p_filesz:X} memsz=0x{p_memsz:X} flags={p_flags}")

sections = []
for i in range(e_shnum):
    off = e_shoff + i * e_shentsize
    (sh_name, sh_type, sh_flags, sh_addr, sh_offset, sh_size, sh_link, sh_info, sh_align, sh_entsize) = struct.unpack_from("<10I", data, off)
    sections.append((sh_name, sh_type, sh_flags, sh_addr, sh_offset, sh_size, sh_link, sh_info, sh_align, sh_entsize))

strtab_off = e_shoff + e_shstrndx * e_shentsize
shstr_addr, shstr_off, shstr_size = struct.unpack_from("<3I", data, strtab_off + 12), None, None
sh_name_i, sh_type_i, sh_flags_i, sh_addr_i, sh_offset_i, sh_size_i = struct.unpack_from("<6I", data, strtab_off)[:6]
shstr_off = struct.unpack_from("<I", data, strtab_off + 16)[0]
shstr_size = struct.unpack_from("<I", data, strtab_off + 20)[0]


def name(n):
    end = data.index(b"\0", shstr_off + n)
    return data[shstr_off + n:end].decode("ascii", "replace")


print()
for s in sections:
    print(f"SH name={name(s[0]):<16} type=0x{s[1]:X} addr=0x{s[3]:08X} off=0x{s[4]:X} size=0x{s[5]:X}")

print()
for t in TARGETS:
    hit = None
    for s in sections:
        if s[3] and s[3] <= t < s[3] + s[5]:
            hit = s
            break
    seg = None
    for g in segs:
        if g[2] <= t < g[2] + g[5]:
            seg = g
            break
    val = None
    if seg and t - seg[2] < seg[4]:
        val = struct.unpack_from("<I", data, seg[1] + (t - seg[2]))[0]
    print(f"0x{t:08X} section={name(hit[0]) if hit else None} seg={None if seg is None else hex(seg[0])} "
          f"in_file={bool(seg and (t - seg[2]) < seg[4])} value={None if val is None else hex(val)}")
