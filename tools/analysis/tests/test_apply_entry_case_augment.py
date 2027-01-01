"""Tests for tools/analysis/apply_entry_case_augment.py.

Run from the repo root: python -m pytest tools/analysis/tests/test_apply_entry_case_augment.py -v
"""
import subprocess
import sys
from pathlib import Path

REPO = Path(__file__).resolve().parents[3]
SCRIPT = REPO / "tools" / "analysis" / "apply_entry_case_augment.py"
HEADER = "void sub_00100008_0x100008(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {"


def _run(*args):
    return subprocess.run(
        [sys.executable, str(SCRIPT), *[str(a) for a in args]],
        capture_output=True, text=True,
    )


def test_missing_case_and_label_added(tmp_path):
    parts, template = tmp_path / "parts", tmp_path / "template"
    parts.mkdir()
    template.mkdir()
    (parts / "ps2_recompiled_functions_part_000.cpp").write_text(
        HEADER + "\n"
        "    switch (ctx->pc) {\n"
        "        default: break;\n"
        "    }\n"
        "    // 0x100020:\n"
        "    nop;\n"
        "}\n",
        encoding="utf-8", newline="\n",
    )
    (template / "ps2_recompiled_functions_part_000.cpp").write_text(
        HEADER + "\n"
        "    switch (ctx->pc) {\n"
        "        case 0x100020u: goto label_100020;\n"
        "        default: break;\n"
        "    }\n"
        "label_100020:\n"
        "    // 0x100020:\n"
        "    nop;\n"
        "}\n",
        encoding="utf-8", newline="\n",
    )
    result = _run(parts, template)
    assert result.returncode == 0, result.stderr
    assert "total cases added: 1" in result.stdout
    text = (parts / "ps2_recompiled_functions_part_000.cpp").read_text()
    assert "case 0x100020u: goto label_100020;" in text
    assert "label_100020:" in text
