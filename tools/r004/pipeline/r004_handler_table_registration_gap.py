from pathlib import Path

TABLE_PATH = Path(r"scratch\r004_281a50_handler_table.txt")
REG_PATH = Path(r"scratch\vendor_unified\PS2Recomp\ps2xRuntime\src\runner\register_functions.cpp")

def read_registered_addrs():
    reg_addrs = set()
    for line in REG_PATH.read_text(encoding="utf-8", errors="replace").splitlines():
        marker = "// 0x"
        pos = line.find(marker)
        if pos >= 0:
            token = line[pos + 3:].strip()
            if token.startswith("0x"):
                try:
                    reg_addrs.add(int(token, 16))
                except ValueError:
                    pass
    return reg_addrs

def main():
    reg = read_registered_addrs()
    total = 0
    zero = 0
    registered = []
    missing = []
    for line in TABLE_PATH.read_text(encoding="utf-8", errors="replace").splitlines():
        if "index=" not in line:
            continue
        fields = {}
        for part in line.split():
            if "=" in part:
                key, value = part.split("=", 1)
                fields[key] = value
        for key in ["+0", "+4", "+8"]:
            addr = fields.get(key, "0x00000000")
            total += 1
            if addr.lower() == "0x00000000":
                zero += 1
                continue
            value = int(addr, 16)
            if value in reg:
                registered.append((fields["index"], key, addr))
            else:
                missing.append((fields["index"], key, addr))

    out = []
    out.append(f"table_handler_pointers_total={total}")
    out.append(f"zero={zero}")
    out.append(f"nonzero={total-zero}")
    out.append(f"registered={len(registered)}")
    out.append(f"missing={len(missing)}")
    out.append("missing:")
    for idx, key, addr in missing:
        out.append(f"  index={idx} {key}={addr}")
    out.append("registered:")
    for idx, key, addr in registered:
        out.append(f"  index={idx} {key}={addr}")
    Path(r"scratch\r004_handler_table_registration_gap.txt").write_text("\n".join(out) + "\n", encoding="utf-8")
    print(r"scratch\r004_handler_table_registration_gap.txt")

if __name__ == "__main__":
    main()
