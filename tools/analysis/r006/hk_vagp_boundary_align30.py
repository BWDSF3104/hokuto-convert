import re
from pathlib import Path
from collections import Counter

scan_path = Path("scratch/hk_scan_vagp_all.txt")
out_path = Path("scratch/hk_vagp_boundary_align30.txt")
headers = []
for line in scan_path.read_text(encoding="utf-8").splitlines()[1:]:
    m = re.match(r"off=0x([0-9a-f]+) data_size=0x([0-9a-f]+) sample_rate=(\d+) name=(.*)", line)
    if m:
        headers.append((int(m.group(1), 16), int(m.group(2), 16), m.group(4)))

def round_up(x, align):
    return (x + align - 1) & ~(align - 1)

counts = Counter()
diffs = Counter()
for i in range(len(headers) - 1):
    off, data_size, name = headers[i]
    next_off = headers[i + 1][0]
    data_end = off + 0x30 + data_size
    diff = next_off - data_end
    diffs[diff] += 1
    if next_off == data_end:
        counts["exact30"] += 1
    elif next_off == round_up(data_end, 0x200):
        counts["align200_30"] += 1
    elif next_off == round_up(data_end, 0x800):
        counts["align800_30"] += 1
    elif next_off == round_up(data_end, 0x100):
        counts["align100_30"] += 1
    elif next_off == round_up(data_end, 0x400):
        counts["align400_30"] += 1
    else:
        counts["other"] += 1

out = [f"headers={len(headers)}"]
out.append("COUNTS")
for k, v in counts.most_common():
    out.append(f"{k}={v}")
out.append("DIFF_TOP")
for d, c in diffs.most_common(30):
    out.append(f"diff=0x{d:08x} count={c}")
out_path.write_text("\n".join(out) + "\n", encoding="utf-8")
print(out_path)
