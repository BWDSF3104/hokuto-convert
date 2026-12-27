import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
SCRIPT = ROOT / "tools" / "analysis" / "check_generated_origin.py"
LIVE = ROOT / "vendor" / "new-ggpo" / "PS2Recomp" / "ps2xRuntime" / "src" / "runner" / "generated"
REGEN = ROOT / "scratch" / "regen_d09ce14_split"


def run(*args):
    return subprocess.run([sys.executable, str(SCRIPT), *args], capture_output=True, text=True)


def test_live_matches_itself():
    result = run(str(LIVE), "--require-live")
    assert result.returncode == 0, result.stdout + result.stderr


def test_regen_reported_as_diff_without_require():
    if not REGEN.exists():
        return
    result = run(str(REGEN))
    assert result.returncode == 0
    assert "DIFF" in result.stdout or "MISSING" in result.stdout


def test_missing_dir_rejected_with_require_live(tmp_path):
    result = run(str(tmp_path / "nope"), "--require-live")
    assert result.returncode == 1
