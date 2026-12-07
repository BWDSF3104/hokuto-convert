import struct
import sys

if len(sys.argv) < 4:
    raise SystemExit("usage: r004_dump_jump_table.py <vaddr_hex> <count> <output_path>")

vaddr = int(sys.argv[1], 16)
count = int(sys.argv[2])
out_path = sys.argv[3]
elf_path = r"scratch\extracted\SLPM_666.60"
reg_path = r"scratch\vendor_unified\PS2Recomp\ps2xRuntime\src\runner\register_functions.cpp"

with open(elf_path, "rb") as f:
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
    if p_vaddr <= vaddr < p_vaddr + max(p_filesz, p_memsz):
        file_off = p_offset + (vaddr - p_vaddr)
        break

if file_off is None:
    raise SystemExit("vaddr not found in PT_LOAD")

reg_addrs = set()
with open(reg_path, "r", encoding="utf-8", errors="replace") as f:
    for line in f:
        m = __import__("re").search(r"// 0x([0-9a-fA-F]+)", line)
        if m:
            reg_addrs.add(int(m.group(1), 16))

with open(out_path, "w", encoding="utf-8") as out:
    out.write(f"elf={elf_path}\n")
    out.write(f"vaddr=0x{vaddr:08X}\n")
    out.write(f"file_off=0x{file_off:08X}\n")
    out.write("entries:\n")
    for i in range(count):
        addr = vaddr + i * 4
        off = file_off + i * 4
        if off + 4 > len(data):
            out.write(f"  idx={i} addr=0x{addr:08X} out_of_file\n")
            continue
        value = struct.unpack_from("<I", data, off)[0]
        registered = "yes" if value in reg_addrs else "no"
        out.write(f"  idx={i} addr=0x{addr:08X} value=0x{value:08X} registered={registered}\n")

print(out_path)
