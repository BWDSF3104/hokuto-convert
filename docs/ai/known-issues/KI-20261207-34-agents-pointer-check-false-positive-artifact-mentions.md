# KI-20261207-34: agents_pointer_check が AGENTS.md「非同梱」言及を偽陽性 MISSING として報告

**Status**: 解決済み（2026-12-07・SKIP_EXACT 対応）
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

## 対応記録（2026-12-07・ユーザー指示: 判断点ではなく技術的修正として自律的に進行）

- 採用: 対応候補1 — `tools/analysis/agents_pointer_check.py` の `SKIP_EXACT` に 3 span（`generated/`・`register_functions.cpp`・`third_party/`）を追加（コメント明記: AGENTS.md「現行ソースツリー」宣言の言及であり導線ポインタではなく、repo 意図的非同梱）。
- 対応候補2（AGENTS.md line 11 の書き換え）は不実施 — write-protected のため。ユーザー指示により SKIP_EXACT 対応で済ませる。
- 検証: `python tools/analysis/agents_pointer_check.py` → `checked=28`（修正前は 31・3 span が検査対象から除外）・MISSING 0・`archive_bound_refs=0`・**`result=OK`**・exit=0。修正前 FAIL → 修正後 OK。

## 備考

- 本 KI 記録時点の §1〜§3 作業（正典ランナー方針・rule 新設・トリガー修正）は本 FAIL とは無関係に検証済み（DryRun 検証・棚卸し対応表・コード変更は別項目で記録）。