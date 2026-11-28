import struct
import sys

elf_path = sys.argv[1] if len(sys.argv) > 1 else r"scratch\extracted\SLPM_666.60"
out_path = sys.argv[2] if len(sys.argv) > 2 else r"scratch\r004_281a50_handler_table.txt"
table_vaddr = 0x002E4B50
entries = 28
stride = 12

with open(elf_path, "rb") as f:
    data = f.read()

phoff = struct.unpack_from("<I", data, 0x1C)[0]
phentsize = struct.unpack_from("<H", data, 0x2A)[0]
phnum = struct.unpack_from("<H", data, 0x2C)[0]

segments = []
for i in range(phnum):
    off = phoff + i * phentsize
    p_type, p_offset, p_vaddr, p_paddr, p_filesz, p_memsz = struct.unpack_from("<IIIIII", data, off)
    if p_type == 1:
        segments.append((p_offset, p_vaddr, p_filesz, p_memsz))

out_lines = [f"elf={elf_path}", f"table_vaddr=0x{table_vaddr:08x}", f"entries={entries}", f"stride={stride}"]
for idx in range(entries):
    vaddr = table_vaddr + idx * stride
    found = False
    for p_offset, p_vaddr, p_filesz, p_memsz in segments:
        if p_vaddr <= vaddr < p_vaddr + p_filesz:
            file_off = p_offset + (vaddr - p_vaddr)
            w0 = struct.unpack_from("<I", data, file_off)[0]
            w1 = struct.unpack_from("<I", data, file_off + 4)[0] if file_off + 8 <= len(data) else 0
            w2 = struct.unpack_from("<I", data, file_off + 8)[0] if file_off + 12 <= len(data) else 0
            out_lines.append(f"index={idx} vaddr=0x{vaddr:08x} +0=0x{w0:08x} +4=0x{w1:08x} +8=0x{w2:08x}")
            found = True
            break
    if not found:
        out_lines.append(f"index={idx} vaddr=0x{vaddr:08x} out_of_range=true")

with open(out_path, "w", encoding="utf-8") as out:
    out.write("\n".join(out_lines) + "\n")

print(out_path)
