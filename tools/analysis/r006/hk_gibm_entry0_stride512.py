import struct
import pycdlib
from pathlib import Path

out_path = Path(r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\hk_gibm_entry0_stride512.txt")
iso = pycdlib.PyCdlib()
iso.open(r"D:\ISO Files\PS2\HOKUTONOKEN.ISO")
out = []
with iso.open_file_from_iso(udf_path="/data/hk_b.bin") as f:
    base = 0x07608800
    f.seek(base)
    data = f.read(4096)
    vals = struct.unpack(f"<{len(data)//2}h", data)
    out.append("entry0 stride 512 bytes (256 shorts) first 8 shorts")
    for block in range(8):
        pos = block * 256
        out.append(f"block={block} off=0x{base+block*512:08x} vals=" + ",".join(str(v) for v in vals[pos:pos+8]))
    out.append("entry0 stride 256 bytes (128 shorts) first 8 shorts")
    for block in range(16):
        pos = block * 128
        out.append(f"block={block} off=0x{base+block*256:08x} vals=" + ",".join(str(v) for v in vals[pos:pos+8]))
iso.close()
out_path.write_text("\n".join(out) + "\n", encoding="utf-8")
print(out_path)
