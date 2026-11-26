import pathlib
import struct

ROOT = pathlib.Path(r"S:\Documents\Kilo_Commons\HokutoConvert")
ELF = ROOT / "scratch" / "extracted" / "SLPM_666.60"
OUT = ROOT / "scratch" / "hk_elf_gibm_pair_mapping.txt"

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
table_start = 0x002e3e90
table_end = 0x002e4020
for row in range((table_end - table_start) // 16):
    vaddr = table_start + row * 16
    file_off = vaddr_to_file(vaddr)
    if file_off is None:
        continue
    entry_index, asset_id, tag, subtype, zero, count = struct.unpack_from("<HH4sHHI", data, file_off)
    low = asset_id & 0xFF
    pair_off = table_end + low * 8
    pair_file_off = vaddr_to_file(pair_off)
    if pair_file_off is None:
        pair = None
    else:
        pair = struct.unpack_from("<II", data, pair_file_off)
    lines.append(
        f"row={row:02d} entry_index={entry_index:04x} asset_id={asset_id:04x} low={low:02x} "
        f"tag={tag.decode('latin1')} subtype={subtype:04x} count={count} "
        f"pair_idx={low:02x} pair={pair[0]:08x},{pair[1]:08x} if pair else None"
    )

OUT.write_text("\n".join(lines) + "\n", encoding="utf-8")
print(OUT)
