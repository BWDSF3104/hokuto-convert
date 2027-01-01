#!/usr/bin/env python3
"""Tests for compare_confirmed_traces.py and check_seat_lag.py."""
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
COMPARE = ROOT / "tools" / "run" / "compare_confirmed_traces.py"
LAG = ROOT / "tools" / "run" / "check_seat_lag.py"


def run(args):
    return subprocess.run([sys.executable] + args, capture_output=True, text=True)


def write(tmp, name, text):
    p = tmp / name
    p.write_text(text, encoding="utf-8")
    return str(p)


def test_equal_traces_pass(tmp_path):
    a = write(tmp_path, "a.txt", "4200 65535 65535 forward\n4201 65535 65535 confirmed\n4202 65535 65535 forward\n")
    b = write(tmp_path, "b.txt", "4200 65535 65535 confirmed\n4201 65535 65535 confirmed\n4202 65535 65535 confirmed\n")
    r = run([str(COMPARE), a, b])
    assert r.returncode == 0, r.stdout + r.stderr
    assert "RESULT=PASS" in r.stdout


def test_confirmed_supersedes_forward(tmp_path):
    a = write(tmp_path, "a.txt", "4200 65535 65535 forward\n4200 65211 65535 confirmed\n")
    b = write(tmp_path, "b.txt", "4200 65211 65535 forward\n")
    r = run([str(COMPARE), a, b])
    assert r.returncode == 0, r.stdout + r.stderr


def test_shift_negative_fails(tmp_path):
    a = write(tmp_path, "a.txt", "4200 65535 65535 confirmed\n4201 65211 65535 confirmed\n4202 65535 65535 confirmed\n")
    b = write(tmp_path, "b.txt", "4200 65535 65535 confirmed\n4201 65211 65535 confirmed\n4202 65535 65535 confirmed\n")
    r = run([str(COMPARE), a, b, "--shift-seat2", "1"])
    assert r.returncode == 1, r.stdout + r.stderr
    assert "RESULT=FAIL" in r.stdout


def test_mismatch_fails(tmp_path):
    a = write(tmp_path, "a.txt", "4200 65535 65535 confirmed\n4201 65211 65535 confirmed\n")
    b = write(tmp_path, "b.txt", "4200 65535 65535 confirmed\n4201 65535 65535 confirmed\n")
    r = run([str(COMPARE), a, b])
    assert r.returncode == 1
    assert "RESULT=FAIL" in r.stdout


def test_lag_exact_delay_passes(tmp_path):
    # seat1: sent delayed by 2 into in0
    log = write(tmp_path, "s1.log", "\n".join(
        f"[ggpo:seat] frame={i} seat=1 sent=0x{0xffff if i < 2 else 0xffdf:x} in0=0x{0xffff if i < 4 else 0xffdf:x} in1=0xffff"
        for i in range(8)))
    r = run([str(LAG), "--delay", "2", log])
    assert r.returncode == 0, r.stdout + r.stderr


def test_lag_wrong_delay_fails(tmp_path):
    log = write(tmp_path, "s1.log", "\n".join(
        f"[ggpo:seat] frame={i} seat=1 sent=0x{0xffff if i < 2 else 0xffdf:x} in0=0x{0xffff if i < 4 else 0xffdf:x} in1=0xffff"
        for i in range(8)))
    r = run([str(LAG), "--delay", "0", log])
    assert r.returncode == 1
    assert "RESULT=FAIL" in r.stdout
