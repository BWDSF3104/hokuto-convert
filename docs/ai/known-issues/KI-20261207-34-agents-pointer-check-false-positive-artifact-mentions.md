# KI-20261207-34: agents_pointer_check が AGENTS.md「非同梱」言及を偽陽性 MISSING として報告

**Status**: 未解決・非 blocker
**Date**: 2026-12-07

## Symptom

`python tools/analysis/agents_pointer_check.py` が FAIL を返す:

```
checked=31
MISSING line 11: generated/
MISSING line 11: register_functions.cpp
MISSING line 11: third_party/
archive_bound_refs=0
result=FAIL
```

## Cause

AGENTS.md line 11（「現行ソースツリー（宣言）」・commit 6420fbf の着地後宣言）が、repo に**同梱しない**成果物への言及として `generated/`・`register_functions.cpp`・`third_party/` を backtick で記載している。検査ツールは backtick 内パスを repo ルート基準で存在検査する（`tools/analysis/agents_pointer_check.py:81`）ため、意図的に存在しないこれらの言及が MISSING になる。

- 存在しないことは**仕様どおり**（AGENTS.md line 11 自身が「repo 非同梱（`.gitignore` 除外）」と宣言）。導線ポインタの欠落ではない。
- 6420fbf（2026-12-07 着地後宣言更新）以降で顕在化。§1〜§3（正典ランナー方針）の作業では AGENTS.md を変更しておらず、本 FAIL との因果はない。
- `ps2_recompiled_functions.*` は wildcard 因此し検査対象外（line 76）。

## 対応候補（未実施・ユーザー判断待ち）

1. 検査ツールの `SKIP_EXACT` に 3 span（`generated/`・`register_functions.cpp`・`third_party/`）を追加する — 宣言言及は導線ポインタではない（SKIP_EXACT は `imgui.ini`・`.gitignore` 等の非ポインタ言及向け既存メカニズム）。
2. AGENTS.md line 11 を「非同梱」言及が bare backtick span にならないよう書き換える — AGENTS.md は write-protected のため明示承認が必要。

## 備考

- 本 KI 記録時点の §1〜§3 作業（正典ランナー・rule 新設・トリガー修正）は本 FAIL とは無関係に検証済み（DryRun 検証・棚卸し対応表・コード変更は別項目で記録）。
- 検査ツール変更は検証ツール自体の変更になるため、判断はユーザーが行う。