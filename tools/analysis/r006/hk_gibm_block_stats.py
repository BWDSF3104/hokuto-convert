import struct
import pycdlib
from pathlib import Path

out_path = Path(r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\hk_gibm_block_stats.txt")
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
iso.open(r"D:\ISO Files\PS2\HOKUTONOKEN.ISO")
with iso.open_file_from_iso(udf_path="/data/hk_b.bin") as f:
    for entry, off, size in entries:
        read_size = min(size, 4 * 1024 * 1024)
        f.seek(off)
        data = f.read(read_size)
        n16 = len(data) // 2
        vals = struct.unpack(f"<{n16}h", data[:n16*2])
        out.append(f"entry={entry} off=0x{off:08x} size={size} sample={read_size}")
        for stride in (64, 128, 256, 512):
            blocks = n16 // stride
            first_zero = sum(1 for b in range(blocks) if vals[b*stride] == 0)
            sign_changes = 0
            prev = 0
            for b in range(blocks):
                v = vals[b*stride]
                s = 1 if v > 0 else -1 if v < 0 else 0
                if prev != 0 and s != 0 and s != prev:
                    sign_changes += 1
                if s != 0:
                    prev = s
            out.append(f"  stride={stride} blocks={blocks} first_zero={first_zero} sign_changes={sign_changes}")
iso.close()
out_path.write_text("\n".join(out) + "\n", encoding="utf-8")
print(out_path)
