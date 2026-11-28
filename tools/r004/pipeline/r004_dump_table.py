import struct
import sys

elf_path = sys.argv[1]
out_path = sys.argv[2]
table_vaddr = int(sys.argv[3], 16)
entries = int(sys.argv[4])
stride = int(sys.argv[5])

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
            words = []
            for w in range(stride // 4):
                if file_off + (w + 1) * 4 <= len(data):
                    words.append(struct.unpack_from("<I", data, file_off + w * 4)[0])
                else:
                    words.append(0)
            rendered = " ".join(f"+{w * 4}=0x{word:08x}" for w, word in enumerate(words))
            out_lines.append(f"index={idx} vaddr=0x{vaddr:08x} {rendered}")
            found = True
            break
    if not found:
        out_lines.append(f"index={idx} vaddr=0x{vaddr:08x} out_of_range=true")

with open(out_path, "w", encoding="utf-8") as out:
    out.write("\n".join(out_lines) + "\n")

print(out_path)
