import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
SCRIPT = ROOT / "tools" / "analysis" / "check_investigation_todo.py"
TEMPLATE = ROOT / "docs" / "ai" / "templates" / "investigation-todo.md"


def run(text: str) -> int:
    tmp = Path(__file__).parent / "_tmp_todo.md"
    tmp.write_text(text, encoding="utf-8")
    result = subprocess.run(
        [sys.executable, str(SCRIPT), str(tmp)],
        capture_output=True, text=True,
    )
    tmp.unlink(missing_ok=True)
    return result.returncode


def test_template_passes() -> None:
    assert run(TEMPLATE.read_text(encoding="utf-8")) == 0


def test_bisect_first_fails() -> None:
    text = (
        "1. [ ] bisect を先に行う\n"
        "2. [ ] 症状→直接経路のトレースを先に行う\n"
    )
    assert run(text) != 0


def test_missing_reason_fails() -> None:
    text = (
        "1. [ ] 症状→直接経路のトレースを先に行う\n"
        "2. [ ] bisect を実施する\n"
    )
    assert run(text) != 0


def test_missing_direct_trace_fails() -> None:
    text = (
        "1. [ ] ログを確認する\n"
        "2. [ ] bisect は直接調査で絞れない理由を記録した場合のみ実施する\n"
    )
    assert run(text) != 0


if __name__ == "__main__":
    test_template_passes()
    test_bisect_first_fails()
    test_missing_reason_fails()
    test_missing_direct_trace_fails()
    print("RESULT=ALL PASS")
