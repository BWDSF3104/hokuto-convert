import sys
import os
import pycdlib

iso_path = sys.argv[1]
out_path = sys.argv[2] if len(sys.argv) > 2 else "scratch/pycdlib_probe_report.txt"
extract_dir = os.path.join("scratch", "extracted")
os.makedirs(os.path.dirname(out_path) or ".", exist_ok=True)
os.makedirs(extract_dir, exist_ok=True)

iso = pycdlib.PyCdlib()
iso.open(iso_path)
lines = []
extracted = []

def call(obj, name):
    value = getattr(obj, name, None)
    if callable(value):
        try:
            return value()
        except Exception:
            return None
    return value

def sanitize(name):
    chars = []
    for c in name:
        if c.isalnum() or c in ("-", "_", "."):
            chars.append(c)
        else:
            chars.append("_")
    result = "".join(chars).strip("_.")
    return result or "unnamed"

def should_extract(full, size):
    lower = full.lower()
    if lower in ("/slpm_666.60", "/system.cnf", "/modules/module.pak", "/modules/ioprp310.img", "/data/hk_i.idx", "/icon/icon.ico"):
        return True
    if lower.endswith(".elf") or lower.endswith(".cnf") or lower.endswith(".img") or lower.endswith(".idx") or lower.endswith(".ico"):
        return True
    if lower.endswith(".pak") and size is not None and size <= 200 * 1024 * 1024:
        return True
    if lower.endswith(".bin") and size is not None and size <= 200 * 1024 * 1024:
        return True
    return False

def walk(path, depth=0):
    try:
        children = list(iso.list_children(udf_path=path))
    except Exception as exc:
        lines.append(f"ERROR list_children path={path!r} error={exc}")
        return
    for child in children:
        full = iso.full_path_from_dirrecord(child)
        if full in ("/.", "/.."):
            continue
        is_dir = bool(call(child, "is_dir"))
        size = call(child, "get_data_length")
        extent = call(child, "extent_location")
        lines.append(f"{'  ' * depth}{full}\tdir={is_dir}\tsize={size}\textent={extent}")
        if is_dir:
            walk(full, depth + 1)
        else:
            if should_extract(full, size):
                target = os.path.join(extract_dir, sanitize(full.lstrip("/")))
                try:
                    iso.get_file_from_iso(target, udf_path=full)
                    extracted.append(target)
                    lines.append(f"EXTRACTED\t{full}\tout={target}")
                except Exception as exc:
                    lines.append(f"ERROR extract path={full!r} error={exc}")

lines.append(f"has_udf={iso.has_udf()}")
lines.append(f"has_joliet={iso.has_joliet()}")
lines.append(f"has_rock_ridge={iso.has_rock_ridge()}")
walk("/")
lines.append(f"EXTRACTED_COUNT={len(extracted)}")
iso.close()

with open(out_path, "w", encoding="utf-8") as f:
    f.write("\n".join(lines) + "\n")
print(out_path)
print(f"EXTRACTED_COUNT={len(extracted)}")
for item in extracted:
    print(item)
