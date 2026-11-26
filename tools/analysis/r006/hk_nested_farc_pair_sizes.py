import struct
import pycdlib
from collections import Counter, defaultdict
from pathlib import Path

idx_path = Path("scratch/extracted/data_hk_i.idx")
out_path = Path("scratch/hk_nested_farc_pair_sizes_report.txt")
data = idx_path.read_bytes()

def u32(off):
    return struct.unpack_from("<I", data, off)[0]

assert data[:4] == b"FARC"
count = u32(8)
ofs = [u32(16 + i * 4) for i in range(count)]

iso = pycdlib.PyCdlib()
iso.open("D:\\ISO Files\\PS2\\HOKUTONOKEN.ISO")

tag_pair_index = Counter()
tag_offset0_relation = Counter()
tag_same_offset_diff_size = Counter()
tag_pair0_parent_eq = Counter()
tag_pair1_parent_eq = Counter()
tag_pair0_child_eq = Counter()
tag_pair1_child_eq = Counter()
tag_pair0_parent_minus_pair1 = Counter()
tag_pair0_minus_pair1 = Counter()
girp_samples = []
girt_samples = []

with iso.open_file_from_iso(udf_path="/data/hk_b.bin") as binf:
    for of in ofs:
        entry_off = u32(of + 4)
        n = u32(entry_off + 4)
        table_start = entry_off + 8
        for i in range(n):
            data_off = u32(table_start + i * 8)
            parent_entry_size = u32(table_start + i * 8 + 4)
            binf.seek(data_off)
            head = binf.read(min(parent_entry_size, 512))
            if len(head) < 16 or head[:4] != b"FARC":
                continue
            version, child_count, skip = struct.unpack_from("<III", head, 4)
            for c in range(child_count):
                coff = 16 + c * 4
                if coff + 4 > len(head):
                    break
                child_off = struct.unpack_from("<I", head, coff)[0]
                if child_off + 16 > len(head):
                    continue
                child_tag = head[child_off:child_off + 4].decode("ascii", "replace")
                child_data_off, child_size, child_flags = struct.unpack_from("<III", head, child_off + 4)
                binf.seek(data_off + child_data_off)
                payload = binf.read(child_size)
                if len(payload) < 8 or payload[:4] != child_tag.encode("ascii"):
                    continue
                sub_count = struct.unpack_from("<I", payload, 4)[0]
                pairs = (len(payload) - 8) // 8
                offsets = []
                sizes = []
                for p in range(pairs):
                    off, sz = struct.unpack_from("<II", payload, 8 + p * 8)
                    offsets.append(off)
                    sizes.append(sz)
                    tag_pair_index[(child_tag, p)] += 1
                    if off == 0:
                        if sz == parent_entry_size:
                            tag_offset0_relation[(child_tag, "parent_entry_size")] += 1
                        elif sz == child_size:
                            tag_offset0_relation[(child_tag, "child_size")] += 1
                        else:
                            tag_offset0_relation[(child_tag, "other")] += 1
                if pairs >= 1 and sizes[0] == parent_entry_size:
                    tag_pair0_parent_eq[child_tag] += 1
                if pairs >= 2 and sizes[1] == parent_entry_size:
                    tag_pair1_parent_eq[child_tag] += 1
                if pairs >= 1 and sizes[0] == child_size:
                    tag_pair0_child_eq[child_tag] += 1
                if pairs >= 2 and sizes[1] == child_size:
                    tag_pair1_child_eq[child_tag] += 1
                if pairs >= 2:
                    tag_pair0_minus_pair1[(child_tag, sizes[0] - sizes[1])] += 1
                    if offsets[0] == 0 and offsets[1] == 0:
                        tag_pair0_parent_minus_pair1[(child_tag, parent_entry_size - sizes[1])] += 1
                if len(set(offsets)) == 1 and len(set(sizes)) > 1:
                    tag_same_offset_diff_size[child_tag] += 1
                if child_tag == "GIRP" and len(girp_samples) < 40:
                    girp_samples.append(
                        f"parent_data_off={data_off} parent_entry_size={parent_entry_size} child_data_off={child_data_off} child_size={child_size} sub_count={sub_count} pairs={[(hex(o), hex(s)) for o, s in zip(offsets, sizes)]}"
                    )
                if child_tag == "GIRT" and len(girt_samples) < 20:
                    girt_samples.append(
                        f"parent_data_off={data_off} parent_entry_size={parent_entry_size} child_data_off={child_data_off} child_size={child_size} sub_count={sub_count} pairs={[(hex(o), hex(s)) for o, s in zip(offsets, sizes)]}"
                    )

iso.close()

lines = []
lines.append("TAG_PAIR_INDEX")
for (tag, p), c in sorted(tag_pair_index.items()):
    lines.append(f"{tag} pair={p} count={c}")
lines.append("TAG_OFFSET0_RELATION")
for (tag, rel), c in sorted(tag_offset0_relation.items()):
    lines.append(f"{tag} {rel} count={c}")
lines.append("TAG_PAIR0_PARENT_EQ")
for tag, c in sorted(tag_pair0_parent_eq.items()):
    lines.append(f"{tag} count={c}")
lines.append("TAG_PAIR1_PARENT_EQ")
for tag, c in sorted(tag_pair1_parent_eq.items()):
    lines.append(f"{tag} count={c}")
lines.append("TAG_PAIR0_CHILD_EQ")
for tag, c in sorted(tag_pair0_child_eq.items()):
    lines.append(f"{tag} count={c}")
lines.append("TAG_PAIR1_CHILD_EQ")
for tag, c in sorted(tag_pair1_child_eq.items()):
    lines.append(f"{tag} count={c}")
lines.append("TAG_SAME_OFFSET_DIFF_SIZE")
for tag, c in sorted(tag_same_offset_diff_size.items()):
    lines.append(f"{tag} count={c}")
lines.append("TAG_PAIR0_MINUS_PAIR1_TOP")
for (tag, diff), c in tag_pair0_minus_pair1.most_common(80):
    lines.append(f"{tag} diff={diff} count={c}")
lines.append("GIRP_SAMPLES")
lines.extend(girp_samples)
lines.append("GIRT_SAMPLES")
lines.extend(girt_samples)

out_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
print(out_path)
