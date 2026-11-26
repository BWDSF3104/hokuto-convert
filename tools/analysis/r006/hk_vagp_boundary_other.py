import re
from pathlib import Path

scan_path = Path("scratch/hk_scan_vagp_all.txt")
out_path = Path("scratch/hk_vagp_boundary_other.txt")
headers = []
for line in scan_path.read_text(encoding="utf-8").splitlines()[1:]:
    m = re.match(r"off=0x([0-9a-f]+) data_size=0x([0-9a-f]+) sample_rate=(\d+) name=(.*)", line)
    if m:
        headers.append((int(m.group(1), 16), int(m.group(2), 16), m.group(4)))

def round_up(x, align):
    return (x + align - 1) & ~(align - 1)

out = []
for i in range(len(headers) - 1):
    off, data_size, name = headers[i]
    next_off = headers[i + 1][0]
    if next_off in (round_up(off + 0x40 + data_size, 0x200), round_up(off + 0x30 + data_size, 0x200), round_up(off + 0x40 + data_size, 0x800), round_up(off + 0x30 + data_size, 0x800), off + 0x40 + data_size, off + 0x30 + data_size):
        continue
    out.append(f"off=0x{off:08x} name={name} data_size=0x{data_size:08x} next=0x{next_off:08x} gap=0x{next_off-off:08x} diff_from_40=0x{next_off-(off+0x40+data_size):08x}")
out_path.write_text(f"other={len(out)}\n" + "\n".join(out) + "\n", encoding="utf-8")
print(out_path)
