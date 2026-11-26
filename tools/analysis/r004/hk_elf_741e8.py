import pathlib
import struct

ROOT = pathlib.Path(r"S:\Documents\Kilo_Commons\HokutoConvert")
ELF = ROOT / "scratch" / "extracted" / "SLPM_666.60"
OUT = ROOT / "scratch" / "hk_elf_741e8.txt"
TARGET = 0x741E8

data = ELF.read_bytes()
lines = []
lines.append(f"ELF={ELF}")
lines.append(f"size={len(data)}")
lines.append(f"target=0x{TARGET:08x}")

if len(data) < 64 or data[:4] != b"\x7fELF":
    lines.append("not ELF")
else:
    ei_class = data[4]
    ei_data = data[5]
    lines.append(f"ei_class={ei_class} ei_data={ei_data}")
    if ei_class != 1:
        lines.append("not ELF32")
    else:
        e_phoff = struct.unpack_from("<I", data, 0x1C)[0]
        e_shoff = struct.unpack_from("<I", data, 0x20)[0]
        e_phentsize = struct.unpack_from("<H", data, 0x2A)[0]
        e_phnum = struct.unpack_from("<H", data, 0x2C)[0]
        e_shentsize = struct.unpack_from("<H", data, 0x2E)[0]
        e_shnum = struct.unpack_from("<H", data, 0x30)[0]
        e_shstrndx = struct.unpack_from("<H", data, 0x32)[0]
        lines.append(f"e_phoff=0x{e_phoff:x} e_phnum={e_phnum} e_shoff=0x{e_shoff:x} e_shnum={e_shnum}")

        segments = []
        for i in range(e_phnum):
            off = e_phoff + i * e_phentsize
            p_type, p_offset, p_vaddr, p_paddr, p_filesz, p_memsz, p_flags, p_align = struct.unpack_from("<IIIIIIII", data, off)
            segments.append((p_type, p_offset, p_vaddr, p_paddr, p_filesz, p_memsz, p_flags, p_align))
            lines.append(f"PH{i}: type=0x{p_type:x} off=0x{p_offset:x} vaddr=0x{p_vaddr:08x} filesz=0x{p_filesz:x} memsz=0x{p_memsz:x} flags=0x{p_flags:x}")

        sections = []
        if e_shoff and e_shnum:
            shstr_off = e_shoff + e_shstrndx * e_shentsize
            sh_offset, sh_size = struct.unpack_from("<II", data, shstr_off + 0x10)
            shstr = data[sh_offset:sh_offset + sh_size]
            for i in range(e_shnum):
                off = e_shoff + i * e_shentsize
                sh_name, sh_type, sh_flags, sh_addr, sh_offset, sh_size, sh_link, sh_info, sh_addralign, sh_entsize = struct.unpack_from("<IIIIIIIIII", data, off)
                name_end = shstr.find(b"\0", sh_name)
                name = shstr[sh_name:name_end if name_end >= 0 else None].decode("ascii", "replace")
                sections.append((name, sh_type, sh_addr, sh_offset, sh_size))
                lines.append(f"SH{i}: name={name} type=0x{sh_type:x} addr=0x{sh_addr:08x} off=0x{sh_offset:x} size=0x{sh_size:x}")

        def dump_at(file_off, label):
            start = max(0, file_off - 32)
            end = min(len(data), file_off + 96)
            chunk = data[start:end]
            lines.append(f"{label}: file_off=0x{file_off:x} dump_start=0x{start:x}")
            for base in range(start, end, 16):
                row = data[base:min(base + 16, end)]
                lines.append(f"  {base:08x}: " + " ".join(f"{b:02x}" for b in row))

        found_segment = False
        for p_type, p_offset, p_vaddr, p_paddr, p_filesz, p_memsz, p_flags, p_align in segments:
            if p_type == 1 and p_vaddr <= TARGET < p_vaddr + p_memsz:
                found_segment = True
                delta = TARGET - p_vaddr
                file_off = p_offset + delta
                lines.append(f"target in PT_LOAD vaddr=0x{p_vaddr:08x} delta=0x{delta:x} file_off=0x{file_off:x}")
                if file_off < len(data):
                    dump_at(file_off, "target bytes")
                else:
                    lines.append("target file_off beyond file size")

        found_section = False
        for name, sh_type, sh_addr, sh_offset, sh_size in sections:
            if sh_addr and sh_addr <= TARGET < sh_addr + sh_size:
                found_section = True
                delta = TARGET - sh_addr
                file_off = sh_offset + delta
                lines.append(f"target in section {name} addr=0x{sh_addr:08x} delta=0x{delta:x} file_off=0x{file_off:x}")
                if file_off < len(data):
                    dump_at(file_off, "target bytes")

        if not found_segment and not found_section:
            lines.append("target not found in PT_LOAD or allocated sections")

        needle = struct.pack("<I", TARGET)
        matches = []
        pos = 0
        while True:
            pos = data.find(needle, pos)
            if pos < 0:
                break
            matches.append(pos)
            pos += 1
            if len(matches) >= 20:
                break
        lines.append(f"raw_le_target_matches={len(matches)}")
        for pos in matches:
            approx = None
            for p_type, p_offset, p_vaddr, p_paddr, p_filesz, p_memsz, p_flags, p_align in segments:
                if p_type == 1 and p_offset <= pos < p_offset + p_filesz:
                    approx = p_vaddr + (pos - p_offset)
                    break
            lines.append(f"  match file_off=0x{pos:x} approx_vaddr={('0x' + format(approx, '08x')) if approx is not None else 'unknown'}")

OUT.write_text("\n".join(lines) + "\n", encoding="utf-8")
print(OUT)
