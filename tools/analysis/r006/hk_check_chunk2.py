import pycdlib
from pathlib import Path

out_path = Path("scratch/hk_check_chunk2.txt")
iso = pycdlib.PyCdlib()
iso.open("D:\\ISO Files\\PS2\\HOKUTONOKEN.ISO")
lines = []
with iso.open_file_from_iso(udf_path="/data/hk_b.bin") as f:
    pos = 0x300000
    f.seek(pos)
    buf = f.read((1 << 20) + 64)
    lines.append(f"pos=0x{pos:08x} len={len(buf)}")
    lines.append("idx63f40=" + " ".join(f"{x:02x}" for x in buf[0x63f40:0x63f44]))
    lines.append("idx64000=" + " ".join(f"{x:02x}" for x in buf[0x64000:0x64004]))
    idx = buf.find(b"VAGp")
    lines.append(f"first_find_idx=0x{idx:08x} abs=0x{pos+idx:08x}")
iso.close()
out_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
print(out_path)
