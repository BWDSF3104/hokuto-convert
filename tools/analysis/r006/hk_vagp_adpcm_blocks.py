import struct
import pycdlib
from pathlib import Path

out_path = Path("scratch/hk_vagp_adpcm_blocks.txt")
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
        lines.append(f"=== {name} abs=0x{abs_off:08x} size={size} data_size=0x{data_size:08x} sample_rate={sample_rate} ===")
        for data_off in (0x30, 0x40):
            binf.seek(abs_off + data_off)
            blocks = binf.read(min(256, size - data_off))
            lines.append(f"data_off=0x{data_off:02x}")
            for i in range(0, min(len(blocks), 128), 16):
                b = blocks[i:i + 16]
                if len(b) < 16:
                    break
                shift = b[0] & 0x0f
                filt = (b[0] >> 4) & 0x07
                flags = b[1]
                lines.append(f"block[{i//16:03d}] off=0x{data_off+i:08x} shift={shift} filter={filt} flags=0x{flags:02x} bytes=" + " ".join(f"{x:02x}" for x in b))
iso.close()
out_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
print(out_path)
