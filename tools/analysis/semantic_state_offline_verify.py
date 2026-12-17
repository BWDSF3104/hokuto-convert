# tools/analysis/semantic_state_offline_verify.py
# Offline verification of the semantic-state confirmed field list (mapping 補足 14u)
# against existing rdram dumps, plus a semantic-hash vs full-checksum leak-detection
# trial (same-dump reproducibility + field-change sensitivity).
# Read-only: runner code NOT modified; dumps are existing artifacts.
import hashlib
import struct
import sys
import zlib
from pathlib import Path

DUMP_DIR = Path(r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\runs\sstate_localplay_v5_dump")
P1 = 0x1E51440
P2 = 0x1E5152C
TIMER = 0x0030B2BC
HP1 = 0x00AAED58
HP2 = 0x00AB0D78
# entity field offsets (record-relative)
OFF = {"X": 0x2C, "prevX": 0x34, "velX": 0x7C, "Y": 0x30, "prevY": 0x38,
       "velY": 0x80, "grounded": 0x78, "action": 0x10}
# known confirmed values from prior analysis (frame -> {player: (Y, grounded_bit0)})
KNOWN = {
    8190: {"P1": (984.0, 1), "P2": (984.0, 1), "timer": 48},
    8225: {"P1": (794.0, 0), "P2": (984.0, 1), "timer": 47},
    8345: {"P1": (984.0, 1), "P2": (984.0, 1), "timer": 45},
}


def f32(buf, off):
    return struct.unpack_from("<f", buf, off)[0]


def u32(buf, off):
    return struct.unpack_from("<I", buf, off)[0]


def u8(buf, off):
    return buf[off]


def extract(data, base):
    return {
        "X": f32(data, base + OFF["X"]),
        "prevX": f32(data, base + OFF["prevX"]),
        "velX": f32(data, base + OFF["velX"]),
        "Y": f32(data, base + OFF["Y"]),
        "prevY": f32(data, base + OFF["prevY"]),
        "velY": f32(data, base + OFF["velY"]),
        "grounded": u32(data, base + OFF["grounded"]) & 1,
        "action": u32(data, base + OFF["action"]),
    }


def semantic_hash(data):
    h = hashlib.sha256()
    for base in (P1, P2):
        for name in ("X", "prevX", "velX", "Y", "prevY", "velY", "grounded", "action"):
            h.update(struct.pack("<I", u32(data, base + OFF[name])))
    h.update(struct.pack("<B", u8(data, TIMER)))
    h.update(struct.pack("<B", u8(data, HP1)))
    h.update(struct.pack("<B", u8(data, HP2)))
    return h.hexdigest()


def full_checksum(data):
    return zlib.crc32(data) & 0xFFFFFFFF


def main():
    frames = sorted(KNOWN.keys())
    all_ok = True
    for f in frames:
        p = DUMP_DIR / f"rdram_{f}.bin"
        if not p.exists():
            print(f"frame {f}: MISSING")
            all_ok = False
            continue
        data = p.read_bytes()
        e1 = extract(data, P1)
        e2 = extract(data, P2)
        timer = u8(data, TIMER)
        hp1 = u8(data, HP1)
        hp2 = u8(data, HP2)
        kn = KNOWN[f]
        ok1 = abs(e1["Y"] - kn["P1"][0]) < 0.01 and e1["grounded"] == kn["P1"][1]
        ok2 = abs(e2["Y"] - kn["P2"][0]) < 0.01 and e2["grounded"] == kn["P2"][1]
        okt = timer == kn["timer"]
        print(f"frame {f}: P1 Y={e1['Y']:.1f} gnd={e1['grounded']} (exp {kn['P1']}) {'OK' if ok1 else 'MISMATCH'}")
        print(f"          P2 Y={e2['Y']:.1f} gnd={e2['grounded']} (exp {kn['P2']}) {'OK' if ok2 else 'MISMATCH'}")
        print(f"          timer={timer} (exp {kn['timer']}) {'OK' if okt else 'MISMATCH'}  hp1={hp1} hp2={hp2}")
        if not (ok1 and ok2 and okt):
            all_ok = False
        # leak-detection trial: same-dump reproducibility + field-change sensitivity
        sh = semantic_hash(data)
        sh2 = semantic_hash(data)
        fc = full_checksum(data)
        repro = (sh == sh2)
        # field-change sensitivity: flip one byte of P1 Y
        mod = bytearray(data)
        mod[P1 + OFF["Y"]] ^= 0x01
        sh_mod = semantic_hash(bytes(mod))
        fc_mod = full_checksum(bytes(mod))
        sens_sem = (sh_mod != sh)
        sens_full = (fc_mod != fc)
        print(f"          semhash repro={repro} fieldchange->semhash_diff={sens_sem} ->fullcrc_diff={sens_full}")
        if not (repro and sens_sem and sens_full):
            all_ok = False
    print(f"\nRESULT: {'ALL OK' if all_ok else 'SOME MISMATCH/FAIL'}")
    return 0 if all_ok else 1


if __name__ == "__main__":
    sys.exit(main())