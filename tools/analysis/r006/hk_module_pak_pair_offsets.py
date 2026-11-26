import pathlib
import struct

ROOT = pathlib.Path(r"S:\Documents\Kilo_Commons\HokutoConvert")
ELF = ROOT / "scratch" / "extracted" / "SLPM_666.60"
PAK = ROOT / "scratch" / "extracted" / "modules" / "module.pak"
OUT = ROOT / "scratch" / "hk_module_pak_pair_offsets.txt"

data = ELF.read_bytes()
pak = PAK.read_bytes()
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

lines = [f"pak_size={len(pak):08x}"]
table_start = 0x002e3e90
table_end = 0x002e4020
for row in range((table_end - table_start) // 16):
    vaddr = table_start + row * 16
    file_off = vaddr_to_file(vaddr)
    if file_off is None:
        continue
    entry_index, asset_id, tag, subtype, zero, count = struct.unpack_from("<HH4sHHI", data, file_off)
    low = asset_id & 0xFF
    pair_file_off = vaddr_to_file(table_end + low * 8)
    if pair_file_off is None:
        continue
    offset, size = struct.unpack_from("<II", data, pair_file_off)
    for base in (offset, offset + 0x30):
        if base < len(pak):
            sample = pak[base:base+32].hex(" ")
            text = "".join(chr(b) if 32 <= b < 127 else "." for b in pak[base:base+32])
            lines.append(f"row={row:02d} asset={asset_id:04x} low={low:02x} pair=({offset:08x},{size:08x}) base={base:08x} sample={sample} | {text}")
        else:
            lines.append(f"row={row:02d} asset={asset_id:04x} low={low:02x} pair=({offset:08x},{size:08x}) base={base:08x} out_of_pak")

OUT.write_text("\n".join(lines) + "\n", encoding="utf-8")
print(OUT)
