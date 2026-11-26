"""TEXH block の index data を func_290600 / func_290880 の命令列から再現して検証する（R006）。

使い方:
  python tools/analysis/r006/hk_texh_decoder.py --out scratch/hk_texh_decoder.txt
  対象を絞る: --entry GICH:16 --entry GIOT:3
"""

import argparse
import struct
from collections import Counter
from pathlib import Path

SIGNATURE = b"Hokuto for Atomiswave"
TABLE_A = 0x00066020
TABLE_B = 0x00066822
BLOCK_HEADER = 16
CLUT_BYTES = 1024
INDEX_START = 0x410


def parse_index(data: bytes):
    u32 = lambda o: struct.unpack_from("<I", data, o)[0]
    out = []
    for i in range(u32(8)):
        off = u32(0x10 + i * 4)
        tag = data[off:off + 4].decode("ascii", "replace")
        boff = u32(off + 4)
        declared = u32(boff + 4)
        for r in range(declared):
            base = boff + 16 + r * 8
            out.append((tag, r, u32(base), u32(base + 4)))
    return out


def walk_table(payload: bytes, base: int, tag: int):
    recs = []
    pos = base
    while pos + 32 <= len(payload) and struct.unpack_from("<I", payload, pos)[0] == tag:
        f = struct.unpack_from("<8I", payload, pos)
        recs.append((pos, f))
        pos += 0x20
    return recs


def rect_dims(f):
    x0 = f[6] & 0xFFFF
    y0 = f[6] >> 16
    x1 = f[7] & 0xFFFF
    y1 = f[7] >> 16
    return x1 - x0, y1 - y0


def expected_len(w: int, h: int) -> int:
    return ((w * h + 15) // 16) * 16


class BitReader:
    def __init__(self, data: bytes, start: int):
        self.data = data
        self.pos = start
        self.word = 0
        self.mask = 0

    def bit(self):
        if self.mask == 0:
            if self.pos + 4 > len(self.data):
                return None
            self.word = struct.unpack_from("<I", self.data, self.pos)[0]
            self.pos += 4
            self.mask = 0x80000000
        bit = 1 if (self.word & self.mask) else 0
        self.mask >>= 1
        return bit


class ByteReader:
    def __init__(self, data: bytes, start: int):
        self.data = data
        self.pos = start
        self.word = 0
        self.mask = -1

    def byte(self):
        if self.mask < 0:
            if self.pos + 4 > len(self.data):
                return None
            self.word = struct.unpack_from("<I", self.data, self.pos)[0]
            self.pos += 4
            self.mask = 3
        b = self.word & 0xFF
        self.word >>= 8
        self.mask -= 1
        return b


class NibbleReader:
    def __init__(self, data: bytes, start: int):
        self.data = data
        self.pos = start
        self.word = 0
        self.mask = 0

    def nibble(self):
        if self.mask == 0:
            if self.pos + 4 > len(self.data):
                return None
            self.word = struct.unpack_from("<I", self.data, self.pos)[0]
            self.pos += 4
            self.mask = 0x80
        n = self.word & 0xF
        self.word >>= 4
        self.mask >>= 1
        return n


def copy_back(out: bytearray, dist: int, length: int, prior_zeros: bool) -> bool:
    if dist <= 0:
        return False
    src = len(out) - dist
    for i in range(length):
        if src + i < 0:
            if not prior_zeros:
                return False
            out.append(0)
        else:
            out.append(out[src + i])
    return True


def decode_290600(index: bytes, a_off: int, b_off: int, limit: int, prior_zeros: bool):
    ctrl = BitReader(index, 0)
    lit = NibbleReader(index, b_off)
    tok = ByteReader(index, a_off)
    out = bytearray()
    status = "ok"
    while len(out) <= limit:
        b1 = ctrl.bit()
        if b1 is None:
            status = "stream_end"
            break
        if b1 == 0:
            b2 = ctrl.bit()
            n = lit.nibble()
            if b2 is None or n is None:
                status = "stream_end"
                break
            out.append(n | (0x10 if b2 else 0))
            continue
        b2 = ctrl.bit()
        if b2 is None:
            status = "stream_end"
            break
        if b2 == 1:
            t = tok.byte()
            if t is None:
                status = "stream_end"
                break
            dist = (t >> 6) + 1
            length = (t & 0x3F) + 2
            if not copy_back(out, dist, length, prior_zeros):
                status = "invalid_copy"
                break
            continue
        t1 = tok.byte()
        t2 = tok.byte()
        if t1 is None or t2 is None:
            status = "stream_end"
            break
        dist = t1 + 1
        length = t2 + 3
        if dist == 1 and length == 3:
            status = "end_marker"
            break
        if not copy_back(out, dist, length, prior_zeros):
            status = "invalid_copy"
            break
    if len(out) > limit:
        status = "overrun"
    return out, status, ctrl.pos, lit.pos, tok.pos


def decode_290880(index: bytes, a_off: int, limit: int, prior_zeros: bool):
    ctrl = BitReader(index, 0)
    raw = ByteReader(index, a_off)
    out = bytearray()
    status = "ok"
    while len(out) <= limit:
        b1 = ctrl.bit()
        if b1 is None:
            status = "stream_end"
            break
        if b1 == 0:
            b = raw.byte()
            if b is None:
                status = "stream_end"
                break
            out.append(b)
            continue
        b2 = ctrl.bit()
        if b2 is None:
            status = "stream_end"
            break
        if b2 == 0:
            t1 = raw.byte()
            t2 = raw.byte()
            if t1 is None or t2 is None:
                status = "stream_end"
                break
            dist = t1 + 1
            length = t2 + 3
            if dist == 1 and length == 3:
                status = "end_marker"
                break
            if not copy_back(out, dist, length, prior_zeros):
                status = "invalid_copy"
                break
            continue
        b3 = ctrl.bit()
        if b3 is None:
            status = "stream_end"
            break
        if b3 == 0:
            t = raw.byte()
            if t is None:
                status = "stream_end"
                break
            dist = (t >> 6) + 1
            length = (t & 0x3F) + 2
            if not copy_back(out, dist, length, prior_zeros):
                status = "invalid_copy"
                break
            continue
        t = raw.byte()
        if t is None:
            status = "stream_end"
            break
        if t & 0x80:
            length = ((t & 0x7F) + 0x10) << 3
        else:
            length = t + 2
        while length > 0 and (len(out) & 3) != 0:
            out.append(0)
            length -= 1
        if length >= 4:
            words = length >> 2
            out.extend(b"\x00" * (words * 4))
            length &= 3
        if length > 0:
            out.extend(b"\x00" * length)
    if len(out) > limit:
        status = "overrun"
    return out, status, ctrl.pos, raw.pos


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--bin", default="scratch/extracted/hk_b.bin")
    ap.add_argument("--idx", default="scratch/extracted/data_hk_i.idx")
    ap.add_argument("--out", default="scratch/hk_texh_decoder.txt")
    ap.add_argument("--entry", action="append", default=[])
    ap.add_argument("--show", type=int, default=12)
    ap.add_argument("--prior-zeros", action="store_true")
    args = ap.parse_args()

    wanted = set(args.entry)
    entries = parse_index(Path(args.idx).read_bytes())
    stats = Counter()
    lines: list[str] = []
    binf = open(args.bin, "rb")
    try:
        for tag, r, off, size in entries:
            if wanted and f"{tag}:{r}" not in wanted:
                continue
            binf.seek(off)
            payload = binf.read(size)
            if payload[:4] != b"TEXH":
                continue
            w = struct.unpack_from("<16I", payload, 0)
            count = w[11] >> 16
            table_a = walk_table(payload, 0x44, TABLE_A)
            base_b = 0x44 + 0x20 * count + 0x18
            table_b = walk_table(payload, base_b, TABLE_B)
            extra = []
            for pos in range(base_b + 0x20 * len(table_b), min(w[5], len(payload) - 32), 4):
                t = struct.unpack_from("<I", payload, pos)[0]
                if t not in (TABLE_A, TABLE_B):
                    continue
                f = struct.unpack_from("<8I", payload, pos)
                if f[4] != 0xFFFFFFFF or f[1] + f[3] > size:
                    continue
                extra.append((pos, f))
            records = table_a + table_b + extra
            lines.append(f"== TEXH {tag}[{r}] off=0x{off:08x} size=0x{size:08x} records={len(records)}")
            shown = 0
            for pos, f in records:
                boff = f[1]
                bsize = f[3]
                hdr = struct.unpack_from("<8H", payload, boff)
                a_off = hdr[0]
                b_off = hdr[6]
                selector = hdr[7]
                idx_len = bsize - BLOCK_HEADER - CLUT_BYTES
                wpx, hpx = rect_dims(f)
                exp = expected_len(wpx, hpx)
                index = payload[boff + BLOCK_HEADER + CLUT_BYTES:boff + bsize]
                stats["blocks"] += 1
                stats[f"selector_{selector}"] += 1
                if selector == 3:
                    out, status, ctrl_pos, lit_pos, tok_pos = decode_290600(index, a_off, b_off, exp + 64, args.prior_zeros)
                    stats["decode290600_attempted"] += 1
                    stats["decode290600_ctrl_le_B"] += int(ctrl_pos <= b_off)
                    stats["decode290600_lit_le_A"] += int(lit_pos <= a_off)
                    stats["decode290600_tok_le_idx"] += int(tok_pos <= idx_len)
                    if len(out) == exp and status == "end_marker":
                        stats["decode290600_exact_end"] += 1
                    elif len(out) == exp:
                        stats["decode290600_exact_no_end"] += 1
                    elif status == "overrun":
                        stats["decode290600_overrun"] += 1
                    else:
                        stats["decode290600_other"] += 1
                    if shown < args.show:
                        lines.append(
                            f"  290600 rec+0x{pos:06x} block=0x{boff:08x} size=0x{bsize:08x} "
                            f"idx={idx_len} A={a_off} B={b_off} sel={selector} rect={wpx}x{hpx} "
                            f"exp={exp} out={len(out)} status={status}"
                        )
                        shown += 1
                elif selector != 1:
                    out, status, ctrl_pos, byte_pos = decode_290880(index, a_off, exp + 64, args.prior_zeros)
                    stats["decode290880_attempted"] += 1
                    stats["decode290880_ctrl_le_A"] += int(ctrl_pos <= a_off)
                    stats["decode290880_byte_le_idx"] += int(byte_pos <= idx_len)
                    if len(out) == exp and status == "end_marker":
                        stats["decode290880_exact_end"] += 1
                    elif len(out) == exp:
                        stats["decode290880_exact_no_end"] += 1
                    elif status == "overrun":
                        stats["decode290880_overrun"] += 1
                    else:
                        stats["decode290880_other"] += 1
                    if shown < args.show:
                        lines.append(
                            f"  290880 rec+0x{pos:06x} block=0x{boff:08x} size=0x{bsize:08x} "
                            f"idx={idx_len} A={a_off} B={b_off} sel={selector} rect={wpx}x{hpx} "
                            f"exp={exp} out={len(out)} status={status}"
                        )
                        shown += 1
            lines.append("")
    finally:
        binf.close()

    lines.append("summary: " + ", ".join(f"{k}={v}" for k, v in sorted(stats.items())))
    Path(args.out).parent.mkdir(parents=True, exist_ok=True)
    Path(args.out).write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(args.out)
    print(dict(stats))


if __name__ == "__main__":
    main()
