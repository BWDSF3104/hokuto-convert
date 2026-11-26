import struct
import pycdlib
from pathlib import Path

out_path = Path("scratch/hk_gibm_frames.txt")
entries = [
    (1, 0x07608800, 8912896),
    (2, 0x07e88800, 34865152),
    (10, 0x0c2a8800, 38404096),
    (20, 0x1dfe8800, 42336256),
]
out = []
iso = pycdlib.PyCdlib()
iso.open("D:\\ISO Files\\PS2\\HOKUTONOKEN.ISO")
with iso.open_file_from_iso(udf_path="/data/hk_b.bin") as f:
    for entry, off, size in entries:
        f.seek(off)
        data = f.read(size)
        n16 = len(data)//2
        vals = struct.unpack(f"<{n16}h", data[:n16*2])
        out.append(f"entry={entry} off=0x{off:08x} size={size} n16={n16}")
        # zero runs length >= 8
        runs = []
        i = 0
        while i < n16:
            if vals[i] == 0:
                j = i
                while j < n16 and vals[j] == 0:
                    j += 1
                if j - i >= 8:
                    runs.append((i, j-i))
                i = j
            else:
                i += 1
        out.append(f"  zero_runs_ge8={len(runs)} first={runs[:20]}")
        # gaps between run starts
        if len(runs) > 1:
            gaps = [runs[k+1][0]-runs[k][0] for k in range(min(200, len(runs)-1))]
            out.append(f"  run_start_gap_first={gaps[:40]}")
        # sample around first 5 runs
        for idx, (pos, length) in enumerate(runs[:5]):
            s = max(0, pos-8)
            e = min(n16, pos+length+8)
            out.append(f"  run{idx} pos={pos} len={length} vals=" + ",".join(str(v) for v in vals[s:e]))
        # stride 256 zero pattern: count positions where vals[i]==0 and vals[i+256]==0
        if n16 > 256:
            both = sum(1 for i in range(n16-256) if vals[i] == 0 and vals[i+256] == 0)
            out.append(f"  stride256_zero_both={both}")
iso.close()
out_path.write_text("\n".join(out) + "\n", encoding="utf-8")
print(out_path)
