import struct
import pycdlib
from pathlib import Path

out_path = Path("scratch/hk_gibm_stride4.txt")
entries = [
    (1, 0x07608800, 8912896),
    (2, 0x07e88800, 34865152),
    (10, 0x0c2a8800, 38404096),
    (20, 0x1dfe8800, 42336256),
]
out = []
iso = pycdlib.PyCdlib()
iso.open("D:\\ISO Files\\PS2\\HOKUTONOKEN.ISO")
with iso.open_file_from_iso(udf_path="/data/hk_b.bin") as f:
    for entry, off, size in entries:
        f.seek(off)
        data = f.read(size)
        n16 = len(data) // 2
        vals = struct.unpack(f"<{n16}h", data[:n16*2])
        out.append(f"entry={entry} off=0x{off:08x} size={size} n16={n16}")
        for stride in (4, 8, 16, 32, 64, 128, 256, 512, 1024):
            if n16 > stride * 4:
                same = sum(1 for i in range(n16 - stride) if vals[i] == vals[i+stride])
                out.append(f"  stride={stride} same={same}")
        # first 16 groups of 4 shorts
        groups = []
        for i in range(0, min(256, n16), 4):
            groups.append(tuple(vals[i:i+4]))
        out.append("  groups4=" + str(groups[:32]))
iso.close()
out_path.write_text("\n".join(out) + "\n", encoding="utf-8")
print(out_path)
