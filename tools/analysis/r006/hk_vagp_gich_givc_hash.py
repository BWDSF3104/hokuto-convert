import re
import struct
import hashlib
import pycdlib
from collections import defaultdict
from pathlib import Path

idx_path = Path("scratch/extracted/data_hk_i.idx")
scan_path = Path("scratch/hk_scan_vagp_all.txt")
out_path = Path("scratch/hk_vagp_gich_givc_hash.txt")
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
identical = 0
different = 0
examples = []
with iso.open_file_from_iso(udf_path="/data/hk_b.bin") as binf:
    for (name, data_size), by_tag in groups.items():
        if "GICH" not in by_tag or "GIVC" not in by_tag:
            continue
        hashes = {}
        for tag in ("GICH", "GIVC"):
            hs = set()
            for off in by_tag[tag]:
                binf.seek(off + 0x40)
                blob = binf.read(min(data_size, 0x100000))
                hs.add(hashlib.sha256(blob).hexdigest())
            hashes[tag] = hs
        if hashes["GICH"] & hashes["GIVC"]:
            identical += 1
        else:
            different += 1
            if len(examples) < 20:
                examples.append(f"DIFF name={name} data_size=0x{data_size:08x} GICH={sorted(hashes['GICH'])[:1]} GIVC={sorted(hashes['GIVC'])[:1]}")
iso.close()

lines = [f"common_groups={identical + different} identical={identical} different={different}"]
lines.extend(examples)
out_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
print(out_path)
