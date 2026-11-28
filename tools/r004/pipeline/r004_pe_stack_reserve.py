import struct
import sys

path = sys.argv[1]
with open(path, "rb") as f:
    data = f.read()

if len(data) < 0x100 or data[:2] != b"MZ":
    raise SystemExit("not MZ")

pe_off = struct.unpack_from("<I", data, 0x3C)[0]
if data[pe_off:pe_off + 4] != b"PE\0\0":
    raise SystemExit("not PE")

machine = struct.unpack_from("<H", data, pe_off + 4)[0]
num_sections = struct.unpack_from("<H", data, pe_off + 6)[0]
opt_size = struct.unpack_from("<H", data, pe_off + 20)[0]
opt_off = pe_off + 24
magic = struct.unpack_from("<H", data, opt_off)[0]
if magic != 0x20b:
    raise SystemExit(f"not PE32+ magic={magic:#x}")

size_of_stack_reserve = struct.unpack_from("<Q", data, opt_off + 0x48)[0]
size_of_stack_commit = struct.unpack_from("<Q", data, opt_off + 0x50)[0]
print(f"machine={machine:#x} sections={num_sections} opt_size={opt_size}")
print(f"SizeOfStackReserve={size_of_stack_reserve:#x} ({size_of_stack_reserve})")
print(f"SizeOfStackCommit={size_of_stack_commit:#x} ({size_of_stack_commit})")
