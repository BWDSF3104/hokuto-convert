import pathlib
import struct

ROOT = pathlib.Path(r"S:\Documents\Kilo_Commons\HokutoConvert")
ELF = ROOT / "scratch" / "extracted" / "SLPM_666.60"
OUT = ROOT / "scratch" / "hk_elf_osdsrc_patch_area_initial_values.txt"

PAYLOAD_BASE = 0x2C5250
COPY_BASE = 0x80074000
COPY_SIZE = 0x7A8
COPY_END = COPY_BASE + COPY_SIZE

data = ELF.read_bytes()
e_phoff = struct.unpack_from("<I", data, 0x1C)[0]
e_phentsize = struct.unpack_from("<H", data, 0x2A)[0]
e_phnum = struct.unpack_from("<H", data, 0x2C)[0]

segments = []
for i in range(e_phnum):
    off = e_phoff + i * e_phentsize
    p_type, p_offset, p_vaddr, p_paddr, p_filesz, p_memsz, p_flags, p_align = struct.unpack_from("<IIIIIIII", data, off)
    segments.append((p_type, p_offset, p_vaddr, p_paddr, p_filesz, p_memsz, p_flags, p_align))

def vaddr_to_file(vaddr):
    for p_type, p_offset, p_vaddr, p_paddr, p_filesz, p_memsz, p_flags, p_align in segments:
        if p_type == 1 and p_vaddr <= vaddr < p_vaddr + p_filesz:
            return p_offset + (vaddr - p_vaddr)
    return None

high_offsets = [
    0x4700, 0x4728, 0x472C, 0x4730, 0x4734, 0x4738, 0x473C, 0x4740, 0x4744, 0x4748,
    0x474C, 0x4750, 0x4754, 0x4758, 0x475C, 0x4760, 0x4764, 0x4768, 0x476C, 0x4770,
    0x4778, 0x4780, 0x4788, 0x4790, 0x4798, 0x47A0, 0x47A8,
]

lines = []
lines.append(f"payload_base=0x{PAYLOAD_BASE:08x} copy_base=0x{COPY_BASE:08x} copy_end=0x{COPY_END:08x}")

for off in high_offsets:
    runtime_addr = COPY_BASE + (off - 0x4000)
    original_addr = PAYLOAD_BASE + (runtime_addr - COPY_BASE)
    file_off = vaddr_to_file(original_addr)
    if file_off is None:
        lines.append(f"runtime=0x{runtime_addr:08x} original=0x{original_addr:08x} not mapped")
        continue
    value = struct.unpack_from("<I", data, file_off)[0]
    lines.append(f"runtime=0x{runtime_addr:08x} original=0x{original_addr:08x} initial_word=0x{value:08x}")

lines.append("syscall_patch_table_runtime=0x80074780 original=0x2c59d0")
for i in range(5):
    runtime_addr = 0x80074780 + i * 8
    original_addr = 0x2c59d0 + i * 8
    syscall = struct.unpack_from("<I", data, vaddr_to_file(original_addr))[0]
    function = struct.unpack_from("<I", data, vaddr_to_file(original_addr + 4))[0]
    lines.append(f"entry{i} runtime=0x{runtime_addr:08x} original=0x{original_addr:08x} syscall=0x{syscall:08x} function=0x{function:08x}")

OUT.write_text("\n".join(lines) + "\n", encoding="utf-8")
print(OUT)
