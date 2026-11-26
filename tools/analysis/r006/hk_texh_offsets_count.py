import struct
import pycdlib
from pathlib import Path

out_path = Path("scratch/hk_texh_offsets_count.txt")
iso = pycdlib.PyCdlib()
iso.open("D:\\ISO Files\\PS2\\HOKUTONOKEN.ISO")
samples = [
    (0x00d2a800, 2048),
    (0x011e3800, 4096),
]
lines = []
with iso.open_file_from_iso(udf_path="/data/hk_b.bin") as binf:
    for abs_off, size in samples:
        binf.seek(abs_off)
        body = binf.read(0x2200)
        fields = [struct.unpack_from("<I", body, i)[0] for i in range(0, 36, 4)]
        offsets = []
        for i in range(0x20, len(body) - 3, 4):
            v = struct.unpack_from("<I", body, i)[0]
            if offsets and v < offsets[-1]:
                break
            if fields[5] and v > fields[5] + 0x1000:
                break
            offsets.append(v)
            if len(offsets) >= 1000:
                break
        diffs = [offsets[i + 1] - offsets[i] for i in range(len(offsets) - 1)]
        lines.append(f"=== TEXH abs=0x{abs_off:08x} pair_size={size} ===")
        lines.append("fields=" + " ".join(f"0x{v:08x}" for v in fields))
        lines.append(f"offset_count={len(offsets)} first=0x{offsets[0]:08x} last=0x{offsets[-1]:08x}")
        lines.append(f"field3=0x{fields[3]:08x} field4=0x{fields[4]:08x} field5=0x{fields[5]:08x} field6=0x{fields[6]:08x}")
        lines.append("diff_min=0x" + f"{min(diffs):08x}" + " diff_max=0x" + f"{max(diffs):08x}" + f" diff_sum=0x{sum(diffs):08x}")
        lines.append("last_offsets=" + " ".join(f"0x{o:08x}" for o in offsets[-10:]))
iso.close()
out_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
print(out_path)
