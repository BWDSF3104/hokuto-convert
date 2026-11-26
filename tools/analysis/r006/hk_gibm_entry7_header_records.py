import pycdlib
import struct
from pathlib import Path

out_path = Path(r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\hk_gibm_entry7_header_records.txt")
iso_path = r"D:\ISO Files\PS2\HOKUTONOKEN.ISO"
entry6_off = 0x0B628800
entry7_off = 0x0B7A8800
out = []


def shorts_from(data):
    return struct.unpack(f"<{len(data) // 2}h", data)


def first_abs_gt(shorts, threshold):
    for i, v in enumerate(shorts):
        if abs(v) > threshold:
            return i
    return None


def record_stats(name, base_off, data, record_index, record_size):
    shorts = shorts_from(data)
    first16 = ", ".join(str(v) for v in shorts[:16])
    zero_count = sum(1 for v in shorts if v == 0)
    small_count = sum(1 for v in shorts if -3 <= v <= 3)
    neg_count = sum(1 for v in shorts if v < 0)
    min_v = min(shorts)
    max_v = max(shorts)
    first_curve = first_abs_gt(shorts, 100)
    out.append(
        f"{name} record={record_index} off=0x{base_off + record_index * record_size:08x} "
        f"size={record_size} zero={zero_count} small={small_count} neg={neg_count} "
        f"min={min_v} max={max_v} first_abs_gt_100_short={first_curve} "
        f"first_abs_gt_100_byte=0x{(first_curve or 0) * 2:04x}"
    )
    out.append(f"  first16: {first16}")


iso = pycdlib.PyCdlib()
iso.open(iso_path)
with iso.open_file_from_iso(udf_path="/data/hk_b.bin") as f:
    out.append("ENTRY7 first 0x400 as 4 x 256-byte records")
    f.seek(entry7_off)
    data = f.read(0x400)
    for i in range(4):
        record_stats("entry7", entry7_off, data[i * 256:(i + 1) * 256], i, 256)

    out.append("")
    out.append("ENTRY7 first 0x400 as 16 x 64-byte records")
    for i in range(16):
        record_stats("entry7", entry7_off, data[i * 64:(i + 1) * 64], i, 64)

    out.append("")
    out.append("ENTRY6 first 0x400 as 4 x 256-byte records")
    f.seek(entry6_off)
    data = f.read(0x400)
    for i in range(4):
        record_stats("entry6", entry6_off, data[i * 256:(i + 1) * 256], i, 256)

iso.close()
out_path.write_text("\n".join(out) + "\n", encoding="utf-8")
print(out_path)
