import pycdlib
from pathlib import Path

out_path = Path("scratch/hk_check_chunk.txt")
iso = pycdlib.PyCdlib()
iso.open("D:\\ISO Files\\PS2\\HOKUTONOKEN.ISO")
lines = []
with iso.open_file_from_iso(udf_path="/data/hk_b.bin") as f:
    f.seek(0, 2)
    size = f.tell()
    f.seek(0)
    buf = f.read((1 << 20) + 64)
    lines.append(f"len={len(buf)} first=" + " ".join(f"{x:02x}" for x in buf[:16]))
    lines.append("idx363f40=" + " ".join(f"{x:02x}" for x in buf[0x363f40:0x363f44]))
    lines.append("idx364000=" + " ".join(f"{x:02x}" for x in buf[0x364000:0x364004]))
    idx = buf.find(b"VAGp")
    lines.append(f"first_find_idx=0x{idx:08x}")
iso.close()
out_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
print(out_path)
