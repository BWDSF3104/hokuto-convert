import re
from collections import Counter
from pathlib import Path

inp = Path("scratch/hk_scan_vagp_all.txt")
out = Path("scratch/hk_scan_vagp_all_summary.txt")
lines = inp.read_text(encoding="utf-8").splitlines()
headers = []
for line in lines[1:]:
    m = re.match(r"off=0x([0-9a-f]+) data_size=0x([0-9a-f]+) sample_rate=(\d+) name=(.*)", line)
    if m:
        headers.append((int(m.group(1), 16), int(m.group(2), 16), int(m.group(3)), m.group(4)))
prefix = Counter()
ext = Counter()
for _, _, _, name in headers:
    stem = name.split(".", 1)[0]
    parts = stem.split("_")
    p = "_".join(parts[:2]) if len(parts) >= 2 else stem
    prefix[p] += 1
    if "." in name:
        ext[name.rsplit(".", 1)[1]] += 1
    else:
        ext["<none>"] += 1
out_lines = [f"headers={len(headers)}", "PREFIX"]
for k, v in prefix.most_common(50):
    out_lines.append(f"{k}={v}")
out_lines.append("EXT")
for k, v in ext.most_common(20):
    out_lines.append(f"{k}={v}")
out.write_text("\n".join(out_lines) + "\n", encoding="utf-8")
print(out)
