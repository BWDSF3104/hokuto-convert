"""Tests for tools/analysis/regen_check.py (argument handling only).

Run from the repo root: python -m pytest tools/analysis/tests/test_regen_check.py -v
"""
import subprocess
import sys
from pathlib import Path

REPO = Path(__file__).resolve().parents[3]
SCRIPT = REPO / "tools" / "analysis" / "regen_check.py"


def _run(*args):
    return subprocess.run(
        [sys.executable, str(SCRIPT), *[str(a) for a in args]],
        capture_output=True, text=True,
    )


def test_misuse_exits_2_with_usage():
    result = _run()
    assert result.returncode == 2
    assert "usage:" in result.stderr
