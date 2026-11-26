import re
from pathlib import Path

scan_path = Path("scratch/hk_scan_vagp_all.txt")
map_path = Path("scratch/hk_vagp_top_category_full.txt")
out_path = Path("scratch/hk_vagp_boundary_other_mapped.txt")

headers = []
for line in scan_path.read_text(encoding="utf-8").splitlines()[1:]:
    m = re.match(r"off=0x([0-9a-f]+) data_size=0x([0-9a-f]+) sample_rate=(\d+) name=(.*)", line)
    if m:
        headers.append((int(m.group(1), 16), int(m.group(2), 16), m.group(4)))

mapped = {}
for line in map_path.read_text(encoding="utf-8").splitlines():
    m = re.match(r"off=0x([0-9a-f]+) name=.* top=(\w+) top_index=(\d+) entry=(\d+) entry_off=0x([0-9a-f]+) entry_size=(\d+)", line)
    if m:
        mapped[int(m.group(1), 16)] = (m.group(2), int(m.group(3)), int(m.group(4)), int(m.group(5), 16), int(m.group(6)))

def round_up(x, align):
    return (x + align - 1) & ~(align - 1)

out = []
for i in range(len(headers) - 1):
    off, data_size, name = headers[i]
    next_off = headers[i + 1][0]
    data_end = off + 0x30 + data_size
    if next_off in (data_end, round_up(data_end, 0x200), round_up(data_end, 0x800)):
        continue
    a = mapped.get(off)
    b = mapped.get(next_off)
    out.append(f"off=0x{off:08x} name={name} data_size=0x{data_size:08x} data_end=0x{data_end:08x} next=0x{next_off:08x} gap=0x{next_off-off:08x} a={a} b={b}")
out_path.write_text(f"other={len(out)}\n" + "\n".join(out) + "\n", encoding="utf-8")
print(out_path)
