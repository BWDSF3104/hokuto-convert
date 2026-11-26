import struct
import pycdlib
from pathlib import Path
from collections import Counter

out_path = Path("scratch/hk_gibm_structure.txt")
entries = [
    (1, 0x07608800, 8912896),
    (2, 0x07e88800, 34865152),
    (3, 0x09fc8800, 14417920),
    (4, 0x0ad88800, 4325376),
    (5, 0x0b1a8800, 4718592),
    (6, 0x0b628800, 1572864),
    (7, 0x0b7a8800, 1048576),
    (8, 0x0b8a8800, 1966080),
    (9, 0x0ba88800, 8519680),
    (10, 0x0c2a8800, 38404096),
    (11, 0x0e748800, 38141952),
    (12, 0x10ba8800, 31588352),
    (13, 0x129c8800, 27394048),
    (14, 0x143e8800, 30277632),
    (15, 0x160c8800, 32243712),
    (16, 0x17f88800, 36569088),
    (17, 0x1a268800, 41287680),
    (18, 0x1c9c8800, 5111808),
    (19, 0x1cea8800, 18087936),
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
        c = Counter(vals)
        zeros = c.get(0, 0)
        small = sum(1 for v in vals if -16 <= v <= 16)
        out.append(
            f"entry={entry} off=0x{off:08x} size={size} n16={n16} zeros={zeros} small={small} "
            f"min={min(vals)} max={max(vals)} top={c.most_common(8)}"
        )
        out.append("  first16=" + ",".join(str(v) for v in vals[:64]))
        zero_positions = [i for i, v in enumerate(vals) if v == 0]
        if len(zero_positions) > 1:
            gaps = Counter(zero_positions[i+1] - zero_positions[i] for i in range(min(10000, len(zero_positions)-1)))
            out.append("  zero_gap_top=" + str(gaps.most_common(10)))
        for stride in (16, 32, 64, 128, 256):
            if n16 > stride * 4:
                same = sum(1 for i in range(n16 - stride) if vals[i] == vals[i+stride])
                out.append(f"  stride={stride} same={same}")
iso.close()
out_path.write_text("\n".join(out) + "\n", encoding="utf-8")
print(out_path)
