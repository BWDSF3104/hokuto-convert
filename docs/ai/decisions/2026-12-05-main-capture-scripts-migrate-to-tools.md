# 主線標準採取スクリプトの tools/ 移転（正典の所在移行）

**Date**: 2026-12-05

## Decision

主線標準採取スクリプト群のうち、正典が `docs/ai/tmp/`（git 管理外・`archive_memory_bank.py` が 7 日以上更新なしを削除）にのみ存在する問題を、git 管理下の `tools/analysis/r004/` へ移転して解消する。`decisions/2026-12-05-main-capture-gpu-switch-tmp-premise-correction.md` に判断待ちとして記録された「正典スクリプトの tools/ への移転の要否」に対する決定（ユーザー決定 2026-12-05）。

## 対象（移転済み・9 スクリプト）

`tools/analysis/r004/` へコピー。tmp/ 原本と hash 一致で byte 同一を確認（中身不変・採取条件/env 設定は変更なし）。

主線 7:
- `main_run_capture.ps1`
- `main_run_baseline.ps1`
- `main_run_lowlog_wall.ps1`
- `main_run_sema_wait_diag.ps1`
- `main_run_fastforward.ps1`
- `main_run_jumpin_discover_fullenv.ps1`
- `r014_run_capture_fullenv_target65000.ps1`

r013 2（inclusion 判断は下§参照）:
- `r013_run_capture.ps1`
- `r013_run_perf.ps1`

`main_run_capture_fullenv.ps1`: `tools/analysis/r004/` コピーが既に正典確定済み（tmp/ 版と hash 一致 `EE850C3F…`）。再移転不要。

## r013 inclusion 判断

`r013_run_capture.ps1` / `r013_run_perf.ps1` は GPU GS 化の対象外だったが（review ツリー）、**移転対象に含める**と判断した。理由: 両者は review ツリー run の薄いラッパー（env 設定後 `tools/analysis/r004/ninja_review_dev_noltcg.ps1 -Mode run` を呼び出し）で、呼び出し先の review ninja は既に `tools/analysis/r004/` に正典あり。r013 ラッパーも「正典が tmp/ のみ」同じ問題を持ち、呼び出し先 ninja と同じ置き場にするのが整合的。

## 配置

`tools/analysis/r004/`（`main_run_capture_fullenv.ps1` の前例に倣う）。`tools/analysis/` 配下に r013/r014 用サブディレクトリは無く、review ninja・r004 pipeline・採取スクリプトは既に r004/ に在るため、採取スクリプトもここへ統一。

## tmp/ 側の扱い: 残置

tmp/ 原本は**残置**する（削除・ラッパー化しない）。理由:
- `AGENTS.md` 101 行の正典コマンドが `docs/ai/tmp/main_run_capture_fullenv.ps1` を参照（AGENTS.md は write-protected・agent が付け替え不可）。
- 歴史的 task 記録（`tasks/2026-12-02-review-closeout-mainline-capture.md` 等）・KI が tmp/ パスを参照。
- 残置により既存参照が短期的に解決可能。正典は `tools/analysis/r004/`。tmp/ コピーは 7 日で `archive_memory_bank.py` が自動削除（自己クリーン・手動削除不要）。
- ラッパー化は tmp/ ファイル内容の変更となる（本件の制約「中身変更しない」に反しうする）ため採らない。

## 参照整合

- 手順書 `reference/r004-jump-in-gap-loop.md`: 既に `tools/analysis/r004/main_run_capture_fullenv.ps1` を参照（正典）→ 変更不要。
- 歴史的 task 記録 / KI: そのまま維持（歴史的記録）。tmp/ コピー残置により参照は解決可能。
- `backlog.md` 実施済み項目 + 本 decision: 移転済み状態へ更新。
- **`AGENTS.md` 101 行の不整合（報告・agent 修正不可）**: 正典コマンドが `docs/ai/tmp/main_run_capture_fullenv.ps1` を参照するが、手順書 `reference/r004-jump-in-gap-loop.md` は `tools/analysis/r004/main_run_capture_fullenv.ps1` を参照。AGENTS.md は write-protected のため agent が変更できない。`tools/analysis/r004/main_run_capture_fullenv.ps1 へ の更新を推奨（ユーザー承認要）。更新までは tmp/ fullenv コピーを残す必要あり（7 日で自動削除されれば AGENTS.md コマンドは壊れる）。

## 制約遵守

- スクリプト内容（採取条件・env 設定）は変更しない（hash 一致で byte 同一を確認）。移転と参照整合のみ。
- 壁診断タスク（`tasks/2026-12-05-main-wall-sema-pump-scheduler-diag.md`）の単点診断案A・案B と scheduler 変更本体1〜3 は引き続き判断待ち・未実施。