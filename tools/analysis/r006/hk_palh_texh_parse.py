import struct
import pycdlib
from pathlib import Path

out_path = Path("scratch/hk_palh_texh_parse.txt")
iso = pycdlib.PyCdlib()
iso.open("D:\\ISO Files\\PS2\\HOKUTONOKEN.ISO")
samples = [
    ("PALH", 0x00d2a000, 4096),
    ("TEXH", 0x00d2a800, 2048),
    ("PALH", 0x011e3000, 2048),
    ("TEXH", 0x011e3800, 4096),
]
lines = []

with iso.open_file_from_iso(udf_path="/data/hk_b.bin") as binf:
    for magic, abs_off, size in samples:
        binf.seek(abs_off)
        body = binf.read(size)
        lines.append(f"=== {magic} abs=0x{abs_off:08x} size={size} ===")
        fields = [struct.unpack_from("<I", body, i)[0] for i in range(0, min(len(body), 36), 4)]
        lines.append("fields=" + " ".join(f"0x{v:08x}" for v in fields))
        if magic == "PALH":
            header_size = fields[1]
            field2 = fields[2]
            count = fields[3]
            offsets = fields[4:4 + count]
            lines.append(f"header_size=0x{header_size:08x} field2={field2} count={count} offsets=" + " ".join(f"0x{o:08x}" for o in offsets))
            for idx, off in enumerate(offsets):
                next_off = offsets[idx + 1] if idx + 1 < len(offsets) else header_size
                entry_size = next_off - off
                entry = body[off:next_off]
                if len(entry) < 12:
                    lines.append(f"palette[{idx}] off=0x{off:08x} entry_size={entry_size} short")
                    continue
                a, b, c = struct.unpack_from("<III", entry, 0)
                colors = []
                for p in range(12, len(entry), 4):
                    colors.append(f"0x{struct.unpack_from('<I', entry, p)[0]:08x}")
                lines.append(f"palette[{idx}] off=0x{off:08x} entry_size={entry_size} header=0x{a:08x} 0x{b:08x} 0x{c:08x} colors={len(colors)}")
                lines.append("  " + " ".join(colors[:32]))
        elif magic == "TEXH":
            offsets = []
            for i in range(0x20, min(len(body), 0x200), 4):
                offsets.append(struct.unpack_from("<I", body, i)[0])
            diffs = [offsets[i + 1] - offsets[i] for i in range(len(offsets) - 1)]
            lines.append("offsets=" + " ".join(f"0x{o:08x}" for o in offsets[:80]))
            lines.append("diffs=" + " ".join(f"0x{d:08x}" for d in diffs[:80]))

iso.close()
out_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
print(out_path)
