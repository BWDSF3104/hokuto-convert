import struct
import pycdlib
from pathlib import Path

out_path = Path("scratch/hk_vagp_concat_headers.txt")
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
        body = binf.read(size)
        lines.append(f"=== asset={name} abs=0x{abs_off:08x} size={size} ===")
        count = 0
        for off in range(0, size - 63, 16):
            if body[off:off + 4] == b"VAGp":
                hdr = body[off:off + 64]
                version = struct.unpack_from(">I", hdr, 0x04)[0]
                data_size = struct.unpack_from(">I", hdr, 0x0C)[0]
                sample_rate = struct.unpack_from(">I", hdr, 0x10)[0]
                name_field = hdr[0x20:0x40].split(b"\0", 1)[0].decode("ascii", "replace")
                lines.append(f"header[{count}] off=0x{off:08x} version={version} data_size=0x{data_size:08x} sample_rate={sample_rate} name={name_field}")
                count += 1
                if count >= 20:
                    break
        lines.append(f"header_count={count}")
iso.close()
out_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
print(out_path)
