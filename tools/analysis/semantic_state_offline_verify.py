# tools/analysis/semantic_state_offline_verify.py
# Offline verification of the semantic-state confirmed field list (mapping 補足 14u)
# across ALL existing v5 rdram dumps, plus semantic-hash vs full-checksum leak-detection
# limits (including a 1-byte change OUTSIDE the confirmed fields).
# Read-only: runner code NOT modified; dumps are existing artifacts.
import hashlib
import struct
import sys
import zlib
from pathlib import Path

DUMP_DIR = Path(r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\runs\sstate_localplay_v5_dump")
FRAMES = [5000, 5500, 5600, 6000, 7000, 7100, 7160, 7200, 7240,
          8190, 8205, 8215, 8225, 8240, 8245, 8260, 8290,
          8305, 8315, 8325, 8340, 8345, 8360]
P1 = 0x1E51440
P2 = 0x1E5152C
TIMER = 0x0030B2BC
HP1 = 0x00AAED58
HP2 = 0x00AB0D78
OFF = {"X": 0x2C, "prevX": 0x34, "velX": 0x7C, "Y": 0x30, "prevY": 0x38,
       "velY": 0x80, "grounded": 0x78, "action": 0x10}
GROUND_Y = 984.0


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
    rows = []
    prev_timer = None
    timer_mono_ok = True
    grounded_y_violations = []
    action_values = {"P1": set(), "P2": set()}
    action_changes = {"P1": [], "P2": []}
    health_changes = {"P1": [], "P2": []}
    prev_hp = {"P1": None, "P2": None}
    prev_action = {"P1": None, "P2": None}

    for f in FRAMES:
        p = DUMP_DIR / f"rdram_{f}.bin"
        if not p.exists():
            print(f"frame {f}: MISSING")
            continue
        data = p.read_bytes()
        e1 = extract(data, P1)
        e2 = extract(data, P2)
        timer = u8(data, TIMER)
        hp1 = u8(data, HP1)
        hp2 = u8(data, HP2)
        rows.append((f, e1, e2, timer, hp1, hp2))

        # timer monotonic non-increasing
        if prev_timer is not None and timer > prev_timer:
            timer_mono_ok = False
            print(f"frame {f}: TIMER INCREASE {prev_timer}->{timer}")
        prev_timer = timer

        # grounded vs Y consistency
        for tag, e in (("P1", e1), ("P2", e2)):
            if e["grounded"] == 1 and abs(e["Y"] - GROUND_Y) > 0.5:
                grounded_y_violations.append((f, tag, e["Y"], "gnd=1 but Y!=984"))
            if e["grounded"] == 0 and e["Y"] > GROUND_Y + 0.5:
                grounded_y_violations.append((f, tag, e["Y"], "gnd=0 but Y>984"))
            # action value range + change points
            action_values[tag].add(e["action"])
            if prev_action[tag] is not None and e["action"] != prev_action[tag]:
                action_changes[tag].append((f, prev_action[tag], e["action"]))
            prev_action[tag] = e["action"]
        # health change points
        for tag, hp in (("P1", hp1), ("P2", hp2)):
            if prev_hp[tag] is not None and hp != prev_hp[tag]:
                health_changes[tag].append((f, prev_hp[tag], hp))
            prev_hp[tag] = hp

    print("=== per-frame field table ===")
    for (f, e1, e2, timer, hp1, hp2) in rows:
        print(f"f{f}: P1 Y={e1['Y']:7.1f} gnd={e1['grounded']} act=0x{e1['action']:08X} X={e1['X']:7.1f} | "
              f"P2 Y={e2['Y']:7.1f} gnd={e2['grounded']} act=0x{e2['action']:08X} X={e2['X']:7.1f} | "
              f"timer={timer} hp1={hp1} hp2={hp2}")

    print("\n=== checks ===")
    print(f"timer monotonic non-increasing: {'OK' if timer_mono_ok else 'VIOLATION'}")
    if grounded_y_violations:
        print(f"grounded/Y violations: {grounded_y_violations}")
    else:
        print("grounded/Y consistency: OK (gnd=1 -> Y=984; gnd=0 -> Y<=984)")
    for tag in ("P1", "P2"):
        vals = sorted(action_values[tag])
        print(f"action {tag}: range={[hex(v) for v in vals]} changes={action_changes[tag]}")
    for tag in ("P1", "P2"):
        print(f"health {tag}: changes={health_changes[tag]}")

    # leak-detection limit: 1-byte change OUTSIDE confirmed fields
    print("\n=== leak-detection limit (1-byte change outside confirmed fields) ===")
    base_data = None
    for f in FRAMES:
        p = DUMP_DIR / f"rdram_{f}.bin"
        if p.exists():
            base_data = p.read_bytes()
            break
    if base_data:
        sh0 = semantic_hash(base_data)
        fc0 = full_checksum(base_data)
        # (a) random rdram byte far from fields
        for off in (0x00200000, 0x01000000, 0x00400000):
            mod = bytearray(base_data)
            mod[off] ^= 0x01
            sh_m = semantic_hash(bytes(mod))
            fc_m = full_checksum(bytes(mod))
            print(f"  rdram 0x{off:08X} bit-flip: semhash_changed={sh_m != sh0} fullcrc_changed={fc_m != fc0}")
        # (b) entity struct byte NOT in confirmed field list (e.g. +0x20)
        for off in (P1 + 0x20, P2 + 0x20):
            mod = bytearray(base_data)
            mod[off] ^= 0x01
            sh_m = semantic_hash(bytes(mod))
            fc_m = full_checksum(bytes(mod))
            print(f"  entity +0x20 (0x{off:08X}) bit-flip: semhash_changed={sh_m != sh0} fullcrc_changed={fc_m != fc0}")
        # (c) a confirmed field byte (control: semantic hash MUST change)
        mod = bytearray(base_data)
        mod[P1 + OFF["Y"]] ^= 0x01
        print(f"  confirmed field P1+Y bit-flip: semhash_changed={semantic_hash(bytes(mod)) != sh0} "
              f"fullcrc_changed={full_checksum(bytes(mod)) != fc0}")
    return 0


if __name__ == "__main__":
    sys.exit(main())