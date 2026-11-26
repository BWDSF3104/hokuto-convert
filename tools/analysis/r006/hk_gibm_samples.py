import struct
import pycdlib
from pathlib import Path

idx_path = Path("scratch/extracted/data_hk_i.idx")
out_path = Path("scratch/hk_gibm_samples.txt")
data = idx_path.read_bytes()

def u32(off):
    return struct.unpack_from("<I", data, off)[0]

assert data[:4] == b"FARC"
count = u32(8)
entries = []
for i in range(count):
    of = u32(16 + i * 4)
    entry_off = u32(of + 4)
    n = u32(entry_off + 4)
    tag = data[entry_off:entry_off + 4].decode("ascii", "replace")
    table_start = entry_off + 8
    for j in range(n):
        data_off = u32(table_start + j * 8)
        size = u32(table_start + j * 8 + 4)
        if size and tag == "GIBM":
            entries.append((i, j, data_off, size))

iso = pycdlib.PyCdlib()
iso.open("D:\\ISO Files\\PS2\\HOKUTONOKEN.ISO")
lines = [f"gibm_entries={len(entries)}"]
with iso.open_file_from_iso(udf_path="/data/hk_b.bin") as f:
    for i, j, data_off, size in entries[:20]:
        f.seek(data_off)
        buf = f.read(min(256, size))
        lines.append(f"top_index={i} entry={j} off=0x{data_off:08x} size={size}")
        for k in range(0, len(buf), 16):
            lines.append(f"  {k:02x}: " + " ".join(f"{x:02x}" for x in buf[k:k+16]))
iso.close()
out_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
print(out_path)
