import struct
import pycdlib
from pathlib import Path

out_path = Path("scratch/hk_scan_vagp_all.txt")
iso = pycdlib.PyCdlib()
iso.open("D:\\ISO Files\\PS2\\HOKUTONOKEN.ISO")
results = []
with iso.open_file_from_iso(udf_path="/data/hk_b.bin") as f:
    f.seek(0, 2)
    size = f.tell()
    f.seek(0)
    chunk = 1 << 20
    overlap = 64
    pos = 0
    while pos < size:
        f.seek(pos)
        read_len = min(chunk + overlap, size - pos)
        buf = f.read(read_len)
        limit = min(chunk, len(buf) - 64)
        start = 0
        while start < limit:
            idx = buf.find(b"VAGp", start)
            if idx < 0 or idx >= limit:
                break
            hdr = buf[idx:idx + 64]
            version = struct.unpack_from(">I", hdr, 0x04)[0]
            data_size = struct.unpack_from(">I", hdr, 0x0C)[0]
            sample_rate = struct.unpack_from(">I", hdr, 0x10)[0]
            name = hdr[0x20:0x40].split(b"\0", 1)[0]
            if version == 4 and sample_rate == 11025 and name and all(32 <= c < 127 for c in name):
                results.append((pos + idx, data_size, sample_rate, name.decode("ascii", "replace")))
            start = idx + (16 if idx % 16 == 0 else 1)
        pos += chunk
iso.close()
results.sort()
lines = [f"file_size={size} headers={len(results)}"]
for off, data_size, sample_rate, name in results:
    lines.append(f"off=0x{off:08x} data_size=0x{data_size:08x} sample_rate={sample_rate} name={name}")
out_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
print(out_path)
