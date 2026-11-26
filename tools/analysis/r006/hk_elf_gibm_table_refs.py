import pathlib
import struct

ROOT = pathlib.Path(r"S:\Documents\Kilo_Commons\HokutoConvert")
ELF = ROOT / "scratch" / "extracted" / "SLPM_666.60"
OUT = ROOT / "scratch" / "hk_elf_gibm_table_refs.txt"

data = ELF.read_bytes()
e_phoff = struct.unpack_from("<I", data, 0x1C)[0]
e_phentsize = struct.unpack_from("<H", data, 0x2A)[0]
e_phnum = struct.unpack_from("<H", data, 0x2C)[0]

segments = []
for i in range(e_phnum):
    off = e_phoff + i * e_phentsize
    p_type, p_offset, p_vaddr, p_paddr, p_filesz, p_memsz, p_flags, p_align = struct.unpack_from("<IIIIIIII", data, off)
    segments.append((p_type, p_offset, p_vaddr, p_paddr, p_filesz, p_memsz, p_flags, p_align))

targets = [0x002e3e90, 0x002e4020]
lines = []
for p_type, p_offset, p_vaddr, p_paddr, p_filesz, p_memsz, p_flags, p_align in segments:
    if p_type != 1:
        continue
    for off in range(0, p_filesz, 4):
        value = struct.unpack_from("<I", data, p_offset + off)[0]
        if value in targets:
            vaddr = p_vaddr + off
            lines.append(f"word_ref vaddr=0x{vaddr:08x} file_off=0x{p_offset + off:08x} value=0x{value:08x}")

# scan lui/addiu pairs that form target
for p_type, p_offset, p_vaddr, p_paddr, p_filesz, p_memsz, p_flags, p_align in segments:
    if p_type != 1:
        continue
    for off in range(0, p_filesz - 4, 4):
        raw0 = struct.unpack_from("<I", data, p_offset + off)[0]
        raw1 = struct.unpack_from("<I", data, p_offset + off + 4)[0]
        op0 = raw0 >> 26
        op1 = raw1 >> 26
        if op0 != 15:
            continue
        upper = raw0 & 0xFFFF
        base = upper << 16
        if op1 == 9:  # addiu
            imm = raw1 & 0xFFFF
            target = (base + imm) & 0xFFFFFFFF
        elif op1 == 13:  # ori
            imm = raw1 & 0xFFFF
            target = base | imm
        else:
            continue
        if target in targets:
            vaddr = p_vaddr + off
            lines.append(f"lui_pair vaddr=0x{vaddr:08x} file_off=0x{p_offset + off:08x} raw0=0x{raw0:08x} raw1=0x{raw1:08x} target=0x{target:08x}")

OUT.write_text("\n".join(lines) + "\n", encoding="utf-8")
print(OUT)
print(f"matches={len(lines)}")
