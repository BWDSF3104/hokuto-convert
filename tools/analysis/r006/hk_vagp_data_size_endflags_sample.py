import re
import pycdlib
from pathlib import Path

scan_path = Path("scratch/hk_scan_vagp_all.txt")
out_path = Path("scratch/hk_vagp_data_size_endflags_sample.txt")
headers = []
for line in scan_path.read_text(encoding="utf-8").splitlines()[1:]:
    m = re.match(r"off=0x([0-9a-f]+) data_size=0x([0-9a-f]+) sample_rate=(\d+) name=(.*)", line)
    if m:
        headers.append((int(m.group(1), 16), int(m.group(2), 16), m.group(4)))

iso = pycdlib.PyCdlib()
iso.open("D:\\ISO Files\\PS2\\HOKUTONOKEN.ISO")
lines = [f"sample={min(80, len(headers))}"]
with iso.open_file_from_iso(udf_path="/data/hk_b.bin") as f:
    for idx, (off, data_size, name) in enumerate(headers[:80]):
        data_end = off + 0x30 + data_size
        f.seek(max(off + 0x40, data_end - 64))
        tail = f.read(64)
        flags = []
        for i in range(0, len(tail) - 15, 16):
            b1 = tail[i+1]
            if b1:
                flags.append(f"0x{off+max(off+0x40, data_end-64)-off+i:08x}:{b1:02x}")
        lines.append(f"off=0x{off:08x} name={name} data_size=0x{data_size:08x} data_end30=0x{data_end:08x} tail_flags={','.join(flags[:6])}")
iso.close()
out_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
print(out_path)
