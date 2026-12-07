import re

TABLE_PATH = r"scratch\r004_scene_handler_table_2f9140.txt"
REG_PATH = r"scratch\vendor_unified\PS2Recomp\ps2xRuntime\src\runner\register_functions.cpp"
OUT_PATH = r"scratch\r004_scene_handler_table_registration.txt"

addr_re = re.compile(r"value=0x([0-9a-fA-F]{8})")
reg_re = re.compile(r"// 0x([0-9a-fA-F]+)")

with open(REG_PATH, "r", encoding="utf-8", errors="replace") as f:
    registered = {int(m.group(1), 16) for m in reg_re.finditer(f.read())}

with open(TABLE_PATH, "r", encoding="utf-8", errors="replace") as f:
    table_text = f.read()

with open(OUT_PATH, "w", encoding="utf-8") as out:
    out.write("scene handler table 0x2F9140 registration check\n")
    for m in addr_re.finditer(table_text):
        value = int(m.group(1), 16)
        if value == 0:
            continue
        out.write(f"0x{value:08X} registered={'yes' if value in registered else 'no'}\n")

print(OUT_PATH)
