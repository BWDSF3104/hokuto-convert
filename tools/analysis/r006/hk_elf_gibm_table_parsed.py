from pathlib import Path
import struct

elf = Path("scratch/extracted/SLPM_666.60").read_bytes()
out = Path("scratch/hk_elf_gibm_table_parsed.txt")
start = 0x1e3f10
end = 0x1e40a0
lines = []
for off in range(start, end, 16):
    a, b = struct.unpack_from("<HH", elf, off)
    tag = elf[off+4:off+8].decode("ascii", "replace")
    sub = elf[off+8:off+10]
    u32 = struct.unpack_from("<I", elf, off+12)[0]
    lines.append(f"off=0x{off:08x} idx={a} id=0x{b:04x} tag={tag} sub={sub.hex()} u32={u32}")
out.write_text("\n".join(lines) + "\n", encoding="utf-8")
print(out)
