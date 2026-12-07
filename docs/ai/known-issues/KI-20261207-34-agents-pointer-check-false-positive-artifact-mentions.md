# KI-20261207-34: agents_pointer_check が AGENTS.md「非同梱」言及を偽陽性 MISSING として報告

**Status**: 解決済み（2026-12-07・ツールの存在検査修正）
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

AGENTS.md line 11（「現行ソースツリー（宣言）」・commit 6420fbf の着地後宣言）が、repo に**同梱しない**成果物への言及として `generated/`・`register_functions.cpp`・`third_party/` を backtick で記載している。検査ツールは backtick 内パスを repo ルート基準で存在検査する（`tools/analysis/agents_pointer_check.py:81`・修正前の行番号）ため、意図的に存在しないこれらの言及が MISSING になる。

- 存在しないことは**仕様どおり**（AGENTS.md line 11 自身が「repo 非同梱（`.gitignore` 除外）」と宣言）。導線ポインタの欠落ではない。
- 6420fbf（2026-12-07 着地後宣言更新）以降で顕在化。§1〜§3（正典ランナー方針）の作業では AGENTS.md を変更しておらず、本 FAIL との因果はない。
- `ps2_recompiled_functions.*` は wildcard 因此し検査対象外（line 76）。

## 対応記録（2026-12-07・ユーザー指示訂正により: SKIP_EXACT ではなくツール不具合自体を修正）

- 初回対応（commit 2b8d663）は SKIP_EXACT への 3 span 追加だったが、**訂正指示（20261207-104739）により撤廃**: 「SKIP_EXACT への追加は行わない」（回避策であり、ユーザーは SKIP_EXACT を決定していない）。
- 不具合の特定: ツールは backtick span の存在検査をプロジェクトルート基準（`ROOT / s`）で行うのみ。しかし `generated/`・`register_functions.cpp`・`third_party/` は repo に意図的に存在しない（.gitignore 除外・着地の決定どおり）で、実体は作業ツリー `scratch/vendor_unified/PS2Recomp/` のより深い階層にある（実測: `ps2xRuntime/src/runner/generated` True・`ps2xRuntime/src/runner/register_functions.cpp` True・`ps2xRuntime/third_party` True。作業ツリー直下の連結はいずれも False）。検査の基準が実際のファイル配置と合っていないのが不具合。
- 修正: 存在検査を二重基準化 — プロジェクトルートに存在しない場合、作業ツリー（`scratch/vendor_unified/PS2Recomp`）でもパス suffix 一致で検査（境界安全: `rel == needle or rel.endswith("/" + needle)`・ディレクトリ span は末尾 `/` 除去）。どちらかに存在すれば MISSING にしない。作業ツリーの相対パス集合は `os.walk` で遅延構築（root ミス発生時のみ一度だけ。コメントは英語・ソースコード規約）。SKIP_EXACT は変更しない。
- AGENTS.md line 11 の書き換えはしない（write-protected・指示どおり）。
- 検証: `python tools/analysis/agents_pointer_check.py` → `checked=31`（初回修正前と同数・SKIP_EXACT 除外なし）・MISSING 0・`archive_bound_refs=0`・**`result=OK`**・exit=0。

## 備考

- 本 KI 記録時点の §1〜§3 作業（正典ランナー方針・rule 新設・トリガー修正）は本 FAIL とは無関係に検証済み（DryRun 検証・棚卸し対応表・コード変更は別項目で記録）。