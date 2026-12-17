# tools/analysis/entity_candidate_narrow_scan.py
# Offline narrowing of entity-record dynamic candidates +0x18 / +0x5c / +0x68 / +0x70
# (follow-up of f140714 blind-spot scan; recorded in reference/semantic-state-mapping.md
# supplement 14v). Read-only: existing v5 rdram dumps only.
# No runner change, no field definition confirmation, no build/probe.
# Usage: python entity_candidate_narrow_scan.py [dump_dir] [out_txt]
import struct
import sys
from pathlib import Path

DUMP_DIR = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(
    r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\runs\sstate_localplay_v5_dump")
OUT = Path(sys.argv[2]) if len(sys.argv) > 2 else None
FRAMES = [5000, 5500, 5600, 6000, 7000, 7100, 7160, 7200, 7240,
          8190, 8205, 8215, 8225, 8240, 8245, 8260, 8290,
          8305, 8315, 8325, 8340, 8345, 8360]
P1 = 0x1E51440
P2 = 0x1E5152C
SIZE = 236
# v5 rdram dump files are raw 32MB rdram images (no header). The 20-byte
# offset belongs to the state asset file (asset_4400_vs2p_p2.bin), not dumps.
BLOB_OFF = 0
BLOB_LEN = 33554432
TIMER = 0x0030B2BC
HP1 = 0x00AAED58
HP2 = 0x00AB0D78
# confirmed field offsets (record-relative)
CONF = {"X": 0x2C, "prevX": 0x34, "velX": 0x7C, "Y": 0x30, "prevY": 0x38,
        "velY": 0x80, "grounded": 0x78, "action": 0x10}
# candidate offsets (record-relative)
CAND = [0x18, 0x5C, 0x68, 0x70]
# static-context offsets from Ghidra entity_base_trace (FUN_001cd480 / FUN_0013ab40 callers)
CTX16 = [0x0C, 0x0E, 0x5E, 0x60, 0x62]   # short fields / record links
CTX32 = [0x52, 0xBC, 0xC4, 0xCC]         # byte flag / pointers


def u32(d, o):
    return struct.unpack_from("<I", d, o)[0]


def u16(d, o):
    return struct.unpack_from("<H", d, o)[0]


def i16(d, o):
    return struct.unpack_from("<h", d, o)[0]


def f32(d, o):
    return struct.unpack_from("<f", d, o)[0]


def band(a):
    if 0x00000000 <= a < 0x00100000:
        return "low-scratch"
    if 0x00100000 <= a < 0x0039B100:
        return "ELF-static"
    if 0x0039B100 <= a < 0x01C00000:
        return "mid-low"
    if 0x01C00000 <= a < 0x02000000:
        return "guest-heap"
    if 0x02000000 <= a < 0x02C00000:
        return "mid-high"
    if 0x02C00000 <= a < 0x03000000:
        return "dlmalloc/record-pool"
    if 0x03000000 <= a < 0x03100000:
        return "gp/static-data"
    if 0x03100000 <= a < 0x03610000:
        return "iop-reg-region"
    return "other"


def region_of(a):
    return band(a)


def main():
    lines = []

    def p(s=""):
        lines.append(s)
        print(s)

    data = {}
    for f in FRAMES:
        fp = DUMP_DIR / f"rdram_{f}.bin"
        if not fp.exists():
            p(f"frame {f}: MISSING")
            continue
        raw = fp.read_bytes()
        if len(raw) < BLOB_OFF + BLOB_LEN:
            p(f"frame {f}: SHORT ({len(raw)})")
            continue
        data[f] = raw[BLOB_OFF:BLOB_OFF + BLOB_LEN]

    p(f"=== dumps loaded: {len(data)}/{len(FRAMES)} ===")
    p(f"dump dir: {DUMP_DIR}")

    # ---- per-frame table ----
    p("\n=== per-frame candidate table (u32 / relevant views) ===")
    for f in FRAMES:
        if f not in data:
            continue
        d = data[f]
        for tag, base in (("P1", P1), ("P2", P2)):
            row = [f"f{f} {tag}"]
            for name, off in CONF.items():
                if name in ("grounded",):
                    row.append(f"{name}={u32(d, base + off) & 1}")
                elif name == "action":
                    row.append(f"{name}=0x{u32(d, base + off):08X}")
                else:
                    row.append(f"{name}={f32(d, base + off):.2f}")
            for off in CAND:
                row.append(f"+0x{off:02x}=0x{u32(d, base + off):08X}")
            row.append(f"+0x5c_i16={i16(d, base + 0x5C)}")
            p("  ".join(row))
        p(f"      timer={d[TIMER]} hp1={d[HP1]} hp2={d[HP2]}")

    # ---- +0x5c counter hypothesis (static: FUN_001cd480 increments short +0x5C) ----
    p("\n=== +0x5c as i16 tick counter: per-interval delta vs frame gap ===")
    for tag, base in (("P1", P1), ("P2", P2)):
        p(f"-- {tag} --")
        prev = None
        for f in FRAMES:
            if f not in data:
                continue
            v = i16(data[f], base + 0x5C)
            if prev is not None:
                gap = f - prev[0]
                dv = (v - prev[1]) % 65536
                ratio = dv / gap if gap else 0.0
                p(f"  {prev[0]}->{f}: gap={gap:5d} delta_u16={dv:6d} ratio={ratio:6.3f} val={v}")
            prev = (f, v)

    # ---- +0x18 correlation ----
    p("\n=== +0x18 series and event correlation ===")
    for tag, base in (("P1", P1), ("P2", P2)):
        p(f"-- {tag} --")
        series = [(f, u32(data[f], base + 0x18)) for f in FRAMES if f in data]
        p("  u32: " + " ".join(f"f{f}=0x{v:08X}" for f, v in series))
        p("  f32: " + " ".join(f"f{f}={f32(data[f], base + 0x18):.3f}" for f, _ in series))
        # event windows (v5 scenario): walk 6500-6650 (between dumps 6000/7000),
        # attack SQUARE 7100-7130 (health drop), jump UP 8200-8215 (airborne 8215-8245).
        d60, d70 = data.get(6000), data.get(7000)
        if d60 and d70:
            dx = f32(d70, base + CONF["X"]) - f32(d60, base + CONF["X"])
            d18 = (u32(d70, base + 0x18) - u32(d60, base + 0x18)) % 65536
            p(f"  walk window 6000->7000: dX={dx:.2f} d18_u32={d18}")
        for a, b in ((7100, 7160), (7160, 7200), (7200, 7240)):
            if a in data and b in data:
                d = (u32(data[b], base + 0x18) - u32(data[a], base + 0x18)) % 65536
                p(f"  attack window {a}->{b}: d18_u32={d}")
        for a, b in ((8205, 8215), (8215, 8225), (8225, 8240), (8240, 8245), (8245, 8260), (8260, 8290)):
            if a in data and b in data:
                d = (u32(data[b], base + 0x18) - u32(data[a], base + 0x18)) % 65536
                p(f"  jump window {a}->{b}: d18_u32={d}")
        # action change frames (from confirmed field)
        prev_act = None
        chg = []
        for f in FRAMES:
            if f not in data:
                continue
            a = u32(data[f], base + CONF["action"])
            if prev_act is not None and a != prev_act:
                chg.append(f)
            prev_act = a
        p(f"  action change frames: {chg}")
        # +0x18 change frames
        chg18 = [series[i][0] for i in range(1, len(series)) if series[i][1] != series[i - 1][1]]
        p(f"  +0x18 change frames: {chg18}")

    # ---- +0x68 / +0x70 pointer targets ----
    p("\n=== +0x68 / +0x70 pointer values, target band, target content stability ===")
    for tag, base in (("P1", P1), ("P2", P2)):
        p(f"-- {tag} --")
        prev_by_off = {}
        for f in FRAMES:
            if f not in data:
                continue
            d = data[f]
            for off in (0x68, 0x70):
                ptr = u32(d, base + off)
                if ptr == 0 or ptr >= BLOB_LEN:
                    p(f"  f{f} +0x{off:02x}=0x{ptr:08X} band={region_of(ptr)} (out-of-blob)")
                    continue
                head = d[ptr:ptr + 16]
                u0, u1 = struct.unpack_from("<II", head, 0)
                fl0, fl1 = struct.unpack_from("<ff", head, 0)
                same_prev = ""
                prev = prev_by_off.get(off)
                if prev is not None:
                    same_prev = (f" prev=0x{prev[0]:08X} "
                                 f"{'SAME' if prev[1] == head else 'CHANGED'}")
                p(f"  f{f} +0x{off:02x}=0x{ptr:08X} band={region_of(ptr)} head={head.hex()} "
                  f"u32=({u0:08X},{u1:08X}) f32=({fl0:.2f},{fl1:.2f}){same_prev}")
                prev_by_off[off] = (ptr, head)
        # P1 vs P2 equality per frame
        eq = []
        for f in FRAMES:
            if f not in data:
                continue
            d = data[f]
            for off in (0x68, 0x70):
                eq.append((f, off, u32(d, P1 + off) == u32(d, P2 + off)))
        p("  P1==P2 per frame/off: " + " ".join(f"f{f}+0x{o:02x}={ 'Y' if e else 'N'}" for f, o, e in eq))

    # ---- static-context offsets (links / pointers) for cross-reference ----
    p("\n=== static-context fields (links +0x5e/60/62, shorts +0x0c/0x0e, ptrs +0x52/0xbc/0xc4/0xcc) ===")
    for tag, base in (("P1", P1), ("P2", P2)):
        p(f"-- {tag} --")
        for f in FRAMES:
            if f not in data:
                continue
            d = data[f]
            links = [u16(d, base + o) for o in (0x5E, 0x60, 0x62)]
            shorts = [i16(d, base + o) for o in (0x0C, 0x0E)]
            ptrs = [u32(d, base + o) for o in (0xBC, 0xC4, 0xCC)]
            p(f"  f{f}: links(5e,60,62)={links} shorts(0c,0e)={shorts} "
              f"ptrs(bc,c4,cc)={[hex(x) for x in ptrs]} bands={[region_of(x) for x in ptrs]}")

    if OUT is not None:
        OUT.write_text("\n".join(lines) + "\n", encoding="utf-8")
        p(f"\n[saved] {OUT}")
    return 0


if __name__ == "__main__":
    sys.exit(main())