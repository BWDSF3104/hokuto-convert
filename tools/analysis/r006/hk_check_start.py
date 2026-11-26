import pycdlib
from pathlib import Path

out_path = Path("scratch/hk_check_start.txt")
iso = pycdlib.PyCdlib()
iso.open("D:\\ISO Files\\PS2\\HOKUTONOKEN.ISO")
lines = []
with iso.open_file_from_iso(udf_path="/data/hk_b.bin") as f:
    f.seek(0)
    b = f.read(64)
    lines.append("seek0 " + " ".join(f"{x:02x}" for x in b))
    f.seek(0, 2)
    size = f.tell()
    lines.append(f"size={size}")
    f.seek(0)
    b = f.read(64)
    lines.append("after_seek0 " + " ".join(f"{x:02x}" for x in b))
    f.seek(0x363f40)
    b = f.read(64)
    lines.append("seek363f40 " + " ".join(f"{x:02x}" for x in b))
    f.seek(0x364000)
    b = f.read(64)
    lines.append("seek364000 " + " ".join(f"{x:02x}" for x in b))
iso.close()
out_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
print(out_path)
