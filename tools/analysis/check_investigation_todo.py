#!/usr/bin/env python3
"""Validate an investigation todo file against the investigation-order rule.

Required, in this order:
  1. A step mentioning symptom -> direct-path trace first
     ("症状" and "直接経路" and "トレース" on/near the first numbered item).
  2. A later step gating bisect on a recorded reason
     ("bisect" + "絞れない理由" / "理由を記録").

Exits 0 when the order holds, 1 otherwise. No side effects.
"""
from __future__ import annotations

import re
import sys
from pathlib import Path


def _numbered_items(text: str) -> list[tuple[int, str]]:
    items: list[tuple[int, str]] = []
    for line in text.splitlines():
        m = re.match(r"\s*(\d+)\s*[.\]]\s*(.*)", line)
        if m:
            items.append((int(m.group(1)), line.strip()))
    return items


def check_todo(text: str) -> list[str]:
    errors: list[str] = []
    items = _numbered_items(text)
    if len(items) < 2:
        return ["fewer than 2 numbered items"]
    trace_idx = None
    bisect_idx = None
    for idx, (_, line) in enumerate(items):
        if trace_idx is None and "症状" in line and "直接経路" in line and "トレース" in line:
            trace_idx = idx
        if bisect_idx is None and "bisect" in line.lower():
            bisect_idx = idx
    if trace_idx is None:
        errors.append("missing step 1: symptom -> direct-path trace first")
    if bisect_idx is None:
        errors.append("missing step 2: bisect gated on recorded reason")
    if trace_idx is not None and bisect_idx is not None and bisect_idx <= trace_idx:
        errors.append("bisect step must come after the direct-path trace step")
    if bisect_idx is not None:
        window = "\n".join(line for _, line in items[bisect_idx:])
        if "絞れない理由" not in window and "理由を記録" not in window:
            errors.append("bisect step must record why direct investigation cannot narrow it down")
    return errors


def main(argv: list[str]) -> int:
    if len(argv) != 2:
        print("usage: python tools/analysis/check_investigation_todo.py <todo-file>", file=sys.stderr)
        return 2
    path = Path(argv[1])
    if not path.is_file():
        print(f"todo file not found: {path}", file=sys.stderr)
        return 1
    errors = check_todo(path.read_text(encoding="utf-8"))
    for err in errors:
        print(f"FAIL: {err}")
    if errors:
        return 1
    print(f"PASS: {path} follows investigation-order rule")
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv))
