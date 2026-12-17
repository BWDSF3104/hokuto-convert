# tools/analysis/entity_record_change_scan.py
# Scan the P1/P2 entity 236-byte records across ALL v5 rdram dumps for bytes/words that
# CHANGE between frames OUTSIDE the confirmed semantic-state field list, and classify the
# change pattern (steady / phase-linked / single-transient). Read-only; runner NOT modified.
# Confirmed field offsets (record-relative): X 0x2c, prevX 0x34, velX 0x7c, Y 0x30,
# prevY 0x38, velY 0x80, grounded 0x78, action 0x10.
import struct
from pathlib import Path
from collections import Counter

DUMP_DIR = Path(r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\runs\sstate_localplay_v5_dump")
FRAMES = [5000, 5500, 5600, 6000, 7000, 7100, 7160, 7200, 7240,
          8190, 8205, 8215, 8225, 8240, 8245, 8260, 8290,
          8305, 8315, 8325, 8340, 8345, 8360]
P1 = 0x1E51440
P2 = 0x1E5152C
SIZE = 236
CONFIRMED = {0x2C, 0x34, 0x7C, 0x30, 0x38, 0x80, 0x78, 0x10}


def u32(buf, off):
    return struct.unpack_from("<I", buf, off)[0]


def f32(buf, off):
    return struct.unpack_from("<f", buf, off)[0]


def classify(seqs):
    """seqs: list of (frame, value). Return (tag, change_frames)."""
    vals = [v for _, v in seqs]
    change_frames = [seqs[i][0] for i in range(1, len(seqs)) if seqs[i][1] != seqs[i - 1][1]]
    cnt = Counter(vals)
    mode_val, mode_n = cnt.most_common(1)[0]
    n = len(seqs)
    if len(cnt) == 1:
        return "constant", []
    # single transient: one value appears n-1 times, one singleton
    if mode_n == n - 1 and len(cnt) == 2:
        return "single-transient", change_frames
    # steady: changes in most consecutive frames (continuous counter) or monotonic
    if len(change_frames) >= n * 0.6:
        mono = all(seqs[i][1] >= seqs[i - 1][1] for i in range(1, n)) or \
               all(seqs[i][1] <= seqs[i - 1][1] for i in range(1, n))
        return ("steady-monotonic" if mono else "steady-continuous"), change_frames
    # phase-linked: discrete changes at a small set of frames
    if len(change_frames) <= 8:
        return "phase-linked", change_frames
    return "multi-change", change_frames


def scan(name, base):
    print(f"\n========== {name} entity 0x{base:08x} non-confirmed changing words ==========")
    data = {}
    for f in FRAMES:
        p = DUMP_DIR / f"rdram_{f}.bin"
        if p.exists():
            data[f] = p.read_bytes()[base:base + SIZE]
    for off in range(0, SIZE - 3, 4):
        if off in CONFIRMED:
            continue
        seqs = [(f, u32(data[f], off)) for f in FRAMES if f in data]
        tag, chg = classify(seqs)
        if tag == "constant":
            continue
        fv = [f32(data[f], off) for f in FRAMES if f in data]
        print(f"  +0x{off:02x}: {tag} changes@{chg}")
        print(f"        u32={[v for _, v in seqs]}")
        print(f"        f32={[round(v, 3) for v in fv]}")


scan("P1", P1)
scan("P2", P2)