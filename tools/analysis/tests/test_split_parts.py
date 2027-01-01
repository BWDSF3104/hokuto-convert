"""Tests for tools/analysis/split_parts.py.

Run from the repo root: python -m pytest tools/analysis/tests/test_split_parts.py -v
"""
import subprocess
import sys
from pathlib import Path

REPO = Path(__file__).resolve().parents[3]
SPLIT = REPO / "tools" / "analysis" / "split_parts.py"
SIG = "void {name}(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {{"


def _func(name, body_line):
    return f"{SIG.format(name=name)}\n    {body_line}\n}}\n"


def _write(path, text):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="utf-8", newline="\n")


def _run(*args):
    return subprocess.run(
        [sys.executable, str(SPLIT), *[str(a) for a in args]],
        capture_output=True, text=True,
    )


def _fixture(tmp_path):
    template = tmp_path / "template"
    _write(template / "ps2_recompiled_functions_part_000.cpp",
           _func("sub_00100008_0x100008", "// stub replacement\n    ps2_stubs::doThing();")
           + _func("sub_00100010_0x100010", "// legacy body"))
    _write(template / "ps2_recompiled_functions_part_001.cpp",
           _func("sub_00100020_0x100020", "// legacy body"))
    combined = tmp_path / "combined.cpp"
    _write(combined,
           "#include <ps2_recompiled_functions.h>\n\n"
           + _func("sub_00100008_0x100008", "// combined body")
           + _func("sub_00100010_0x100010", "// combined body")
           + _func("sub_00100020_0x100020", "// combined body"))
    return combined, template


def test_split_distributes_by_template_ranges(tmp_path):
    combined, template = _fixture(tmp_path)
    out = tmp_path / "out"
    result = _run(combined, template, out)
    assert result.returncode == 0, result.stderr
    part0 = (out / "ps2_recompiled_functions_part_000.cpp").read_text()
    part1 = (out / "ps2_recompiled_functions_part_001.cpp").read_text()
    assert "#include <ps2_recompiled_functions.h>" in part0
    assert "sub_00100008_0x100008" in part0 and "sub_00100010_0x100010" in part0
    assert "sub_00100020_0x100020" in part1
    assert "sub_00100020_0x100020" not in part0


def test_stub_overlay_wins_over_combined(tmp_path):
    combined, template = _fixture(tmp_path)
    out = tmp_path / "out"
    assert _run(combined, template, out).returncode == 0
    part0 = (out / "ps2_recompiled_functions_part_000.cpp").read_text()
    assert "ps2_stubs::doThing();" in part0
    assert "// combined body" not in part0.split("sub_00100008_0x100008")[1].split("sub_00100010")[0]


def test_combined_stub_yields_to_template_full(tmp_path):
    template = tmp_path / "template"
    _write(template / "ps2_recompiled_functions_part_000.cpp",
           _func("sub_00100008_0x100008", "// template full body"))
    combined = tmp_path / "combined.cpp"
    _write(combined,
           "#include <ps2_recompiled_functions.h>\n\n"
           + _func("sub_00100008_0x100008", "ps2_stubs::synthesized();"))
    out = tmp_path / "out"
    assert _run(combined, template, out).returncode == 0
    part0 = (out / "ps2_recompiled_functions_part_000.cpp").read_text()
    assert "// template full body" in part0
    assert "ps2_stubs::synthesized();" not in part0


def test_combined_only_function_emitted_in_address_part(tmp_path):
    template = tmp_path / "template"
    _write(template / "ps2_recompiled_functions_part_000.cpp",
           _func("sub_00100008_0x100008", "// legacy body"))
    _write(template / "ps2_recompiled_functions_part_001.cpp",
           _func("sub_00100200_0x100200", "// legacy body"))
    combined = tmp_path / "combined.cpp"
    _write(combined,
           "#include <ps2_recompiled_functions.h>\n\n"
           + _func("sub_00100008_0x100008", "// combined body")
           + _func("scePad2End_0x100120", "// synthesized stub entry")
           + _func("sub_00100200_0x100200", "// combined body"))
    out = tmp_path / "out"
    assert _run(combined, template, out).returncode == 0
    part0 = (out / "ps2_recompiled_functions_part_000.cpp").read_text()
    part1 = (out / "ps2_recompiled_functions_part_001.cpp").read_text()
    assert "scePad2End_0x100120" in part0
    assert "scePad2End_0x100120" not in part1


def test_misuse_exits_2_with_usage():
    result = _run()
    assert result.returncode == 2
    assert "usage:" in result.stderr
