"""Tests for tools/analysis/build_register_from_parts.py.

Run from the repo root: python -m pytest tools/analysis/tests/test_build_register_from_parts.py -v
"""
import subprocess
import sys
from pathlib import Path

REPO = Path(__file__).resolve().parents[3]
SCRIPT = REPO / "tools" / "analysis" / "build_register_from_parts.py"
TEMPLATE = (
    '#include "ps2_runtime.h"\n'
    "extern const uint32_t g_ps2RecompiledFunctionTableBase = 0x100000u;\n"
    "extern const uint32_t g_ps2RecompiledFunctionTableEnd = 0x200000u;\n"
    "extern const uint32_t g_ps2RecompiledFunctionTableSlotCount = 262144u;\n"
)


def _run(*args):
    return subprocess.run(
        [sys.executable, str(SCRIPT), *[str(a) for a in args]],
        capture_output=True, text=True,
    )


def test_entries_and_cases_registered(tmp_path):
    parts = tmp_path / "parts"
    parts.mkdir()
    (parts / "ps2_recompiled_functions_part_000.cpp").write_text(
        "void sub_00100008_0x100008(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {\n"
        "    switch (ctx->pc) {\n"
        "        case 0x100020u: goto label_100020;\n"
        "        default: break;\n"
        "    }\n"
        "}\n",
        encoding="utf-8", newline="\n",
    )
    template = tmp_path / "template.cpp"
    template.write_text(TEMPLATE, encoding="utf-8", newline="\n")
    out = tmp_path / "new" / "register_functions.cpp"
    result = _run(parts, template, out)
    assert result.returncode == 0, result.stderr
    text = out.read_text()
    assert "g_ps2RecompiledFunctionTable[2] = sub_00100008_0x100008; // 0x100008" in text
    assert "g_ps2RecompiledFunctionTable[8] = sub_00100008_0x100008; // 0x100020" in text


def test_misuse_exits_2_with_usage():
    assert _run().returncode == 2
