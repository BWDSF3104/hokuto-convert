#!/usr/bin/env python3
"""Tests for compare_seat_logs.py."""
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
COMPARE = ROOT / "tools" / "run" / "compare_seat_logs.py"


def run(args):
    return subprocess.run([sys.executable] + args, capture_output=True, text=True)


def write(tmp, name, text):
    p = tmp / name
    p.write_text(text, encoding="utf-8")
    return str(p)


def line(frame, seat, sent, in0, in1):
    return f"[ggpo:seat] frame={frame} seat={seat} sent=0x{sent:x} in0=0x{in0:x} in1=0x{in1:x}"


def test_equal_logs_pass(tmp_path):
    a = write(tmp_path, "s1.log", "\n".join(line(f, 1, 0xffff, 0xffff, 0xffff) for f in range(4200, 4205)))
    b = write(tmp_path, "s2.log", "\n".join(line(f, 2, 0xffff, 0xffff, 0xffff) for f in range(4200, 4205)))
    r = run([str(COMPARE), a, b])
    assert r.returncode == 0, r.stdout + r.stderr
    assert "RESULT=PASS" in r.stdout


def test_remote_divergence_fails(tmp_path):
    a = write(tmp_path, "s1.log", "\n".join(line(f, 1, 0xffff, 0xffff, 0xffdf if f >= 4202 else 0xffff) for f in range(4200, 4205)))
    b = write(tmp_path, "s2.log", "\n".join(line(f, 2, 0xffff, 0xffff, 0xffff) for f in range(4200, 4205)))
    r = run([str(COMPARE), a, b])
    assert r.returncode == 1
    assert "RESULT=FAIL" in r.stdout


def test_frame_number_drift_still_passes(tmp_path):
    # Same step order, but seat2 frame numbers drift by +160 (resim).
    a = write(tmp_path, "s1.log", "\n".join(line(f, 1, 0xffff, 0xffff, 0xffff) for f in range(4200, 4205)))
    b = write(tmp_path, "s2.log", "\n".join(line(f + 160, 2, 0xffff, 0xffff, 0xffff) for f in range(4200, 4205)))
    r = run([str(COMPARE), a, b])
    assert r.returncode == 0, r.stdout + r.stderr
