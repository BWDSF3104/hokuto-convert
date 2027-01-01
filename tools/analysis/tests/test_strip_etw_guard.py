"""Tests for tools/analysis/strip_etw_guard.py.

Run from the repo root: python -m pytest tools/analysis/tests/test_strip_etw_guard.py -v
"""
import subprocess
import sys
from pathlib import Path

REPO = Path(__file__).resolve().parents[3]
SCRIPT = REPO / "tools" / "analysis" / "strip_etw_guard.py"


def _run(*args):
    return subprocess.run(
        [sys.executable, str(SCRIPT), *[str(a) for a in args]],
        capture_output=True, text=True,
    )


def test_strips_guards_include_and_adds_frame_prof(tmp_path):
    part = tmp_path / "ps2_recompiled_functions_part_000.cpp"
    part.write_text(
        '#include "ps2_runtime.h"\n'
        '#include "ps2_etw.h"\n'
        'void sub_00100008_0x100008(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {\n'
        '    const ps2Etw::FunctionGuard etwGuard;\n'
        '    const bool dcSample = ps2FrameProf::perfPcTimeEnabled();\n'
        '}\n',
        encoding="utf-8", newline="\n",
    )
    result = _run(tmp_path)
    assert result.returncode == 0, result.stderr
    text = part.read_text()
    assert "FunctionGuard" not in text
    assert '#include "ps2_etw.h"' not in text
    assert '#include "../../lib/ps2_frame_prof.h"' in text


def test_no_frame_prof_usage_keeps_no_include(tmp_path):
    part = tmp_path / "ps2_recompiled_functions_part_000.cpp"
    part.write_text(
        '#include "ps2_runtime.h"\n'
        'void sub_00100008_0x100008(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {\n'
        '    const ps2Etw::FunctionGuard etwGuard;\n'
        '}\n',
        encoding="utf-8", newline="\n",
    )
    assert _run(tmp_path).returncode == 0
    text = part.read_text()
    assert "FunctionGuard" not in text
    assert "ps2_frame_prof.h" not in text
