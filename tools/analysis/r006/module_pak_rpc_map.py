"""module.pak 内の IOP RPC server 登録と rpc_number jump table を一覧化する（R006）。

使い方:
  python tools/analysis/r006/module_pak_rpc_map.py --out scratch/module_pak_rpc_map.txt
"""

import argparse
import struct
from pathlib import Path

MODULE_OFF = 0x1470
LOAD_RAW = 0x1510
LOAD_VADDR = 0x0
HANDLER_DISPATCH_VADDR = 0x1c88
JUMP_TABLE_VADDR = 0x2560
RPC_BASE = 0x80001301


def read_u32(data: bytes, off: int) -> int:
    return struct.unpack_from("<I", data, off)[0]


def v2r(vaddr: int) -> int:
    return LOAD_RAW + (vaddr - LOAD_VADDR)


def decode_jump_table(data: bytes):
    out = []
    for i in range(99):
        v = JUMP_TABLE_VADDR + i * 4
        target = read_u32(data, v2r(v))
        out.append((RPC_BASE + i, v, target))
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--pak", default="scratch/extracted/modules_module.pak")
    ap.add_argument("--out", default="scratch/module_pak_rpc_map.txt")
    args = ap.parse_args()

    data = Path(args.pak).read_bytes()
    lines = [f"module.pak module off=0x{MODULE_OFF:08x} load_raw=0x{LOAD_RAW:08x}"]
    lines.append("registered servers:")
    lines.append("  sid=0x80001300 handler=0x1c88 buffer=0x2f08 queue=0x2d80 server_data=0x2de0")
    lines.append("  sid=0x8000131C handler=0x1bcc buffer=0x2f98 queue=0x2d98 server_data=0x2e28")
    lines.append("  sid=0x8000131E+index handler=0x1b70 server_data_table=0x2e70 stride=68 queue_table=0x2db0 stride=24 buffer_table=0x3428 stride=144")
    lines.append("")
    lines.append(f"rpc_number jump table for handler 0x{HANDLER_DISPATCH_VADDR:04x} (base 0x{RPC_BASE:08x}):")
    for rpc, table_v, target in decode_jump_table(data):
        if target == 0x1d80:
            note = "error/unsupported"
        else:
            note = "handler"
        lines.append(f"  rpc=0x{rpc:08x} table=0x{table_v:08x} target=0x{target:08x} {note}")
    lines.append("")
    lines.append("packet field mapping observed in internal handlers:")
    lines.append("  0x80001301 -> target 0x1cd8 -> 0x1940: reads packet+40/+44, writes packet+36")
    lines.append("  0x80001302 -> target 0x1ce8 -> 0x1978: reads packet+0, writes packet+4")
    lines.append("  0x80001303 -> target 0x1cf8 -> 0x19ac: reads packet+0, writes packet+4")
    lines.append("  0x80001304 -> target 0x1cc8 -> 0x1c28: reads packet+4, writes packet+0")
    lines.append("  0x80001315 -> target 0x1d08 -> 0x19e0: reads packet+0, writes packet+4")
    lines.append("  0x80001316 -> target 0x1d18 -> 0x1a14: reads packet+0, writes packet+4")
    lines.append("  0x80001317 -> target 0x1d28 -> 0x1a48: reads packet+0, writes packet+4")
    lines.append("  0x80001318 -> target 0x1d38 -> 0x1aac: reads packet+0/+4, passes packet+8/+12/+16/+144, writes packet+272")
    lines.append("  0x80001319 -> target 0x1d48 -> 0x1af8: reads packet+0/+4, passes packet+8/+12, writes packet+140")
    lines.append("  0x8000131A -> target 0x1d58 -> 0x1b34: reads packet+0/+4, passes packet+8/+12, writes packet+140")
    lines.append("  0x8000131D -> target 0x1d78 -> 0x1a7c: passes packet+8, writes packet+4")
    lines.append("  0x80001363 -> target 0x1d68 -> 0x1c5c: calls 0x8f8, writes packet+0")

    Path(args.out).parent.mkdir(parents=True, exist_ok=True)
    Path(args.out).write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(args.out)


if __name__ == "__main__":
    main()
