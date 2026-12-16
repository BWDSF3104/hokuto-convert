"""GameState フィールドと PS2_GAME_STATE_FIELDS X-macro リストの構網羅チェック。

ggpo-rollback-design §14.3「ハッシュ対象＝保存対象」の構造保証ツール:
struct GameState の全フィールドと、ハッシュ網羅の単一網羅源（X-macro）を照合する。
delta エンコーディング出力フィールド（rdramDeltaEncoded/rdramDirtyPages/
rdramDirtyData）は save  OUTPUT であり状態フィールドではないため意図的に除外
（X-macro にも記載なし・設計書 §14.3 参照）。

usage:
  python tools/analysis/ggpo_hash_coverage_check.py [ps2_runtime.h path]
  (default: scratch/vendor_unified/PS2Recomp/ps2xRuntime/include/ps2_runtime.h)

exit 0 = PASS（一致） / 1 = FAIL（乖離）
"""

import re
import sys
from pathlib import Path

DEFAULT_HEADER = "scratch/vendor_unified/PS2Recomp/ps2xRuntime/include/ps2_runtime.h"

# Save OUTPUT fields (delta encoding), deliberately not runtime state (§14.3).
# remDeltaMask: per-save output flag recording which remainder fields were
# skipped at capture (PS2X_REMAINDER_DELTA); not runtime state, not hashed.
EXCLUDED_FIELDS = {"rdramDeltaEncoded", "rdramDirtyPages", "rdramDirtyData", "remDeltaMask"}


def extract_game_state_fields(text: str) -> set:
    start = text.index("struct GameState")
    brace = text.index("{", start)
    depth = 0
    fields = set()
    for line in text[brace:].splitlines():
        stripped = line.strip()
        # Only the struct's own closing brace (column 0) ends the scan; nested
        # struct closes are indented (e.g. CodeRegionSnapshot inside GameState).
        if line.startswith("};"):
            break
        if not stripped or stripped.startswith("//") or stripped.startswith("/*") or stripped.startswith("*"):
            continue
        if stripped.startswith("struct ") or stripped.startswith("enum "):
            continue
        indent = len(line) - len(line.lstrip())
        if indent != 4:
            continue
        # Field name = last identifier token before the first = { ; or [
        cut = line
        for delim in ("=", "{", ";", "["):
            pos = cut.find(delim)
            if pos != -1:
                cut = cut[:pos]
        tokens = cut.split()
        if not tokens:
            continue
        name = tokens[-1].strip()
        if re.fullmatch(r"[A-Za-z_]\w*", name):
            fields.add(name)
    return fields


def extract_xmacro_fields(text: str) -> set:
    match = re.search(r"#define\s+PS2_GAME_STATE_FIELDS\(X\)(.*?)(?=\n\s*\n|\n#[a-z]|\nclass |\Z)",
                      text, re.DOTALL)
    if not match:
        raise SystemExit("PS2_GAME_STATE_FIELDS macro not found")
    return set(re.findall(r"X\((\w+)\)", match.group(1)))


def main():
    header_path = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(DEFAULT_HEADER)
    if not header_path.exists():
        raise SystemExit(f"header not found: {header_path}")
    text = header_path.read_text(encoding="utf-8", errors="replace")
    struct_fields = extract_game_state_fields(text)
    xmacro_fields = extract_xmacro_fields(text)
    state_fields = struct_fields - EXCLUDED_FIELDS
    missing = sorted(state_fields - xmacro_fields)
    extra = sorted(xmacro_fields - state_fields)
    print(f"header={header_path}")
    print(f"game_state_fields={len(struct_fields)} (excluded_output={len(struct_fields & EXCLUDED_FIELDS)})")
    print(f"xmacro_fields={len(xmacro_fields)}")
    if missing or extra:
        print(f"missing_from_xmacro={missing}")
        print(f"extra_in_xmacro={extra}")
        print("verdict=FAIL")
        raise SystemExit(1)
    print("verdict=PASS (GameState fields == X-macro list, output fields excluded)")


if __name__ == "__main__":
    main()