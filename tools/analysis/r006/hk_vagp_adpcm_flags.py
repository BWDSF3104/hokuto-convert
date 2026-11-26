import struct
import pycdlib
from collections import Counter
from pathlib import Path

out_path = Path("scratch/hk_vagp_adpcm_flags.txt")
iso = pycdlib.PyCdlib()
iso.open("D:\\ISO Files\\PS2\\HOKUTONOKEN.ISO")
samples = [
    ("magma.aif", 0x03887800, 1081344),
    ("JG_ATK1_00.wav", 0x23f4d600, 3152),
    ("RI_APP_JG_12_01.", 0x24191e00, 11024),
    ("RI_ATK1_00.wav", 0x24195200, 2768),
    ("MY_ATK1_03.wav", 0x245ac200, 2496),
    ("MY_ATK2_00.wav", 0x245b4a00, 6752),
]
lines = []
with iso.open_file_from_iso(udf_path="/data/hk_b.bin") as binf:
    for name, abs_off, size in samples:
        binf.seek(abs_off)
        hdr = binf.read(64)
        data_size = struct.unpack_from(">I", hdr, 0x0C)[0]
        sample_rate = struct.unpack_from(">I", hdr, 0x10)[0]
        data_off = 0x40
        data_len = size - data_off
        binf.seek(abs_off + data_off)
        data = binf.read(data_len)
        flags = Counter()
        nonzero = []
        for i in range(0, len(data) - 15, 16):
            f = data[i + 1]
            flags[f] += 1
            if f and len(nonzero) < 12:
                nonzero.append((i, f, data[i:i+16]))
        lines.append(f"=== {name} abs=0x{abs_off:08x} size={size} data_size=0x{data_size:08x} sample_rate={sample_rate} data_len={data_len} blocks={data_len//16} ===")
        lines.append("flags=" + " ".join(f"0x{k:02x}:{v}" for k, v in sorted(flags.items())))
        for off, f, b in nonzero:
            lines.append(f"nonzero off=0x{data_off+off:08x} flags=0x{f:02x} bytes=" + " ".join(f"{x:02x}" for x in b))
iso.close()
out_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
print(out_path)
