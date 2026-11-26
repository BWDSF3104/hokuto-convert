import sys
import struct
import os

path = sys.argv[1]
out_path = sys.argv[2] if len(sys.argv) > 2 else "scratch/elf_probe_report.txt"
os.makedirs(os.path.dirname(out_path) or ".", exist_ok=True)

with open(path, "rb") as f:
    data = f.read()

lines = []
lines.append(f"FILE={path}")
lines.append(f"SIZE={len(data)}")
lines.append(f"HEAD={data[:16].hex()}")

if data[:4] != b"\x7fELF":
    lines.append("NOT_ELF")
else:
    ei_class = data[5]
    ei_data = data[6]
    ei_version = data[7]
    ei_osabi = data[8]
    lines.append(f"ei_class={ei_class} ei_data={ei_data} ei_version={ei_version} ei_osabi={ei_osabi}")
    e_type, e_machine, e_version, e_entry, e_phoff, e_shoff, e_flags, e_ehsize, e_phentsize, e_phnum, e_shentsize, e_shnum, e_shstrndx = struct.unpack_from("<HHIIIIIHHHHHH", data, 16)
    lines.append(f"e_type={e_type} e_machine={e_machine} e_version={e_version} e_entry=0x{e_entry:08x} e_phoff={e_phoff} e_shoff={e_shoff} e_flags=0x{e_flags:08x}")
    lines.append(f"e_ehsize={e_ehsize} e_phentsize={e_phentsize} e_phnum={e_phnum} e_shentsize={e_shentsize} e_shnum={e_shnum} e_shstrndx={e_shstrndx}")

    if e_phnum:
        for i in range(e_phnum):
            off = e_phoff + i * e_phentsize
            p_type, p_offset, p_vaddr, p_paddr, p_filesz, p_memsz, p_flags, p_align = struct.unpack_from("<IIIIIIII", data, off)
            lines.append(f"PHDR{i} type=0x{p_type:08x} offset={p_offset} vaddr=0x{p_vaddr:08x} paddr=0x{p_paddr:08x} filesz={p_filesz} memsz={p_memsz} flags=0x{p_flags:08x} align={p_align}")

    shstrtab = b""
    if e_shoff and e_shnum and e_shstrndx < e_shnum:
        sh_off = e_shoff + e_shstrndx * e_shentsize
        sh_type, sh_name, sh_flags, sh_addr, sh_offset, sh_size, sh_link, sh_info, sh_align, sh_entsize = struct.unpack_from("<IIIIIIIIII", data, sh_off)
        shstrtab = data[sh_offset:sh_offset + sh_size]

    def name_at(idx):
        if idx >= len(shstrtab):
            return ""
        end = shstrtab.find(b"\x00", idx)
        if end < 0:
            end = len(shstrtab)
        return shstrtab[idx:end].decode("ascii", "replace")

    if e_shoff and e_shnum:
        for i in range(e_shnum):
            off = e_shoff + i * e_shentsize
            sh_type, sh_name, sh_flags, sh_addr, sh_offset, sh_size, sh_link, sh_info, sh_align, sh_entsize = struct.unpack_from("<IIIIIIIIII", data, off)
            lines.append(f"SHDR{i} name={name_at(sh_name)!r} type=0x{sh_type:08x} flags=0x{sh_flags:08x} addr=0x{sh_addr:08x} offset={sh_offset} size={sh_size} link={sh_link} info={sh_info} align={sh_align} entsize={sh_entsize}")

with open(out_path, "w", encoding="utf-8") as f:
    f.write("\n".join(lines) + "\n")
print(out_path)
print("\n".join(lines[:20]))
