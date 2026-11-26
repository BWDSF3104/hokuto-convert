import pycdlib
import struct
from pathlib import Path

out_path = Path(r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\hk_gibm_entry7_6_blocks.txt")
iso_path = r"D:\ISO Files\PS2\HOKUTONOKEN.ISO"
entry6_off = 0x0B628800
entry7_off = 0x0B7A8800
block_size = 512
out = []


def shorts_from(data):
    return struct.unpack(f"<{len(data) // 2}h", data)


def first_abs_gt(shorts, threshold):
    for i, v in enumerate(shorts):
        if abs(v) > threshold:
            return i
    return None


def block_stats(name, off, data, block_index, prev_shorts):
    shorts = shorts_from(data)
    first16 = ", ".join(str(v) for v in shorts[:16])
    last8 = ", ".join(str(v) for v in shorts[-8:])
    zero_count = sum(1 for v in shorts if v == 0)
    small_count = sum(1 for v in shorts if -3 <= v <= 3)
    neg_count = sum(1 for v in shorts if v < 0)
    min_v = min(shorts)
    max_v = max(shorts)
    sign_changes = 0
    prev_sign = 0
    for v in shorts:
        sign = 1 if v > 0 else -1 if v < 0 else 0
        if sign != 0 and prev_sign != 0 and sign != prev_sign:
            sign_changes += 1
        if sign != 0:
            prev_sign = sign
    first_curve = first_abs_gt(shorts, 100)
    out.append(
        f"{name} block={block_index} off=0x{off + block_index * block_size:08x} "
        f"zero={zero_count} small={small_count} neg={neg_count} "
        f"min={min_v} max={max_v} sign_changes={sign_changes} "
        f"first_abs_gt_100_short={first_curve} first_abs_gt_100_byte=0x{(first_curve or 0) * 2:04x}"
    )
    out.append(f"  first16: {first16}")
    out.append(f"  last8: {last8}")
    if prev_shorts is not None:
        diff_count = sum(1 for a, b in zip(prev_shorts, shorts) if a != b)
        abs_diffs = [abs(a - b) for a, b in zip(prev_shorts, shorts)]
        max_diff = max(abs_diffs)
        mean_diff = sum(abs_diffs) / len(abs_diffs)
        out.append(f"  prev_diff_count={diff_count} prev_max_abs_diff={max_diff} prev_mean_abs_diff={mean_diff:.2f}")
    return shorts


iso = pycdlib.PyCdlib()
iso.open(iso_path)
with iso.open_file_from_iso(udf_path="/data/hk_b.bin") as f:
    out.append("ENTRY6 512-byte blocks")
    f.seek(entry6_off)
    data = f.read(block_size * 16)
    prev = None
    for i in range(16):
        prev = block_stats("entry6", entry6_off, data[i * block_size:(i + 1) * block_size], i, prev)

    out.append("")
    out.append("ENTRY7 512-byte blocks")
    f.seek(entry7_off)
    data = f.read(block_size * 16)
    prev = None
    for i in range(16):
        prev = block_stats("entry7", entry7_off, data[i * block_size:(i + 1) * block_size], i, prev)

    out.append("")
    out.append("ENTRY7 first 0x900 shorts")
    f.seek(entry7_off)
    data = f.read(0x900)
    shorts = shorts_from(data)
    for i in range(0, len(shorts), 16):
        row = ", ".join(f"{v:6d}" for v in shorts[i:i + 16])
        out.append(f"  0x{i * 2:04x}: {row}")

iso.close()
out_path.write_text("\n".join(out) + "\n", encoding="utf-8")
print(out_path)
