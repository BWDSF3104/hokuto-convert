import re
import struct
import pycdlib
from collections import defaultdict
from pathlib import Path

idx_path = Path("scratch/extracted/data_hk_i.idx")
scan_path = Path("scratch/hk_scan_vagp_all.txt")
out_path = Path("scratch/hk_vagp_same_name_header_diff.txt")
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
        if size:
            entries.append((data_off, size, tag, i, j))
entries.sort(key=lambda x: (x[0], x[1]))

headers = []
for line in scan_path.read_text(encoding="utf-8").splitlines()[1:]:
    m = re.match(r"off=0x([0-9a-f]+) data_size=0x([0-9a-f]+) sample_rate=(\d+) name=(.*)", line)
    if m:
        headers.append((int(m.group(1), 16), int(m.group(2), 16), m.group(4)))

groups = defaultdict(lambda: defaultdict(list))
for off, data_size, name in headers:
    candidates = [(e_off, e_size, tag, i, j) for e_off, e_size, tag, i, j in entries if e_off <= off < e_off + e_size]
    if not candidates:
        continue
    e_off, e_size, tag, i, j = min(candidates, key=lambda x: x[1])
    groups[(name, data_size)][tag].append(off)

iso = pycdlib.PyCdlib()
iso.open("D:\\ISO Files\\PS2\\HOKUTONOKEN.ISO")
lines = []
shown = 0
with iso.open_file_from_iso(udf_path="/data/hk_b.bin") as binf:
    for (name, data_size), by_tag in groups.items():
        if "GICH" not in by_tag or "GIVC" not in by_tag:
            continue
        lines.append(f"=== name={name} data_size=0x{data_size:08x} ===")
        for tag in ("GICH", "GIVC"):
            off = by_tag[tag][0]
            binf.seek(off)
            hdr = binf.read(80)
            fields = struct.unpack_from(">IIII", hdr, 0)
            data_size_be = struct.unpack_from(">I", hdr, 0x0C)[0]
            sample_rate = struct.unpack_from(">I", hdr, 0x10)[0]
            name_field = hdr[0x20:0x40].split(b"\0", 1)[0].decode("ascii", "replace")
            lines.append(f"{tag} off=0x{off:08x} hdr0-15=" + " ".join(f"{x:02x}" for x in hdr[:16]))
            lines.append(f"{tag} version={fields[1]} data_size=0x{data_size_be:08x} sample_rate={sample_rate} name={name_field}")
            lines.append(f"{tag} 0x30=" + " ".join(f"{x:02x}" for x in hdr[0x30:0x40]))
            lines.append(f"{tag} 0x40=" + " ".join(f"{x:02x}" for x in hdr[0x40:0x50]))
        shown += 1
        if shown >= 10:
            break
iso.close()
out_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
print(out_path)
