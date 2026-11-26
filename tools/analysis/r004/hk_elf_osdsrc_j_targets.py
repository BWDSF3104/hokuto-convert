import pathlib
import struct

ROOT = pathlib.Path(r"S:\Documents\Kilo_Commons\HokutoConvert")
ELF = ROOT / "scratch" / "extracted" / "SLPM_666.60"
OUT = ROOT / "scratch" / "hk_elf_osdsrc_j_targets.txt"

PAYLOAD_BASE = 0x2C5250
COPY_BASE = 0x80074000
COPY_SIZE = 0x7A8
PAYLOAD_END = PAYLOAD_BASE + COPY_SIZE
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

lines = []
lines.append(f"payload_base=0x{PAYLOAD_BASE:08x} payload_end=0x{PAYLOAD_END:08x} copy_base=0x{COPY_BASE:08x} copy_end=0x{COPY_END:08x}")

count = 0
for addr in range(PAYLOAD_BASE, PAYLOAD_END, 4):
    file_off = vaddr_to_file(addr)
    if file_off is None:
        lines.append(f"vaddr=0x{addr:08x} not mapped")
        continue
    raw = struct.unpack_from("<I", data, file_off)[0]
    opcode = raw >> 26
    if opcode not in (2, 3):
        continue
    target_index = raw & 0x03FFFFFF
    original_target = ((addr + 4) & 0xF0000000) | (target_index << 2)
    runtime_pc = COPY_BASE + (addr - PAYLOAD_BASE)
    runtime_target = ((runtime_pc + 4) & 0xF0000000) | (target_index << 2)
    original_in_payload = PAYLOAD_BASE <= original_target < PAYLOAD_END
    runtime_in_copy = COPY_BASE <= runtime_target < COPY_END
    local_addr = None
    if runtime_in_copy:
        local_addr = PAYLOAD_BASE + (runtime_target - COPY_BASE)
    kind = "J" if opcode == 2 else "JAL"
    count += 1
    lines.append(
        f"addr=0x{addr:08x} raw=0x{raw:08x} kind={kind} target_index=0x{target_index:06x} "
        f"original_target=0x{original_target:08x} original_in_payload={int(original_in_payload)} "
        f"runtime_target=0x{runtime_target:08x} runtime_in_copy={int(runtime_in_copy)} "
        f"local_addr={'0x%08x' % local_addr if local_addr is not None else 'None'}"
    )

lines.insert(1, f"direct_j_jal_count={count}")
OUT.write_text("\n".join(lines) + "\n", encoding="utf-8")
print(OUT)
