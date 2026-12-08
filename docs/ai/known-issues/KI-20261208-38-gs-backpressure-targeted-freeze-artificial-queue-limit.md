# KI-20261208-38: GS backpressure targeted 発火実験での guest 凍結（人工 queue limit・原因未診断）

**Status**: 既知ギャップとして保留（2026-12-08 ユーザー決定・非 blocker・解析タスクは立てない）
**Date**: 2026-12-08

## Symptom

ローカル修正 exe（gsfix_build 系の ninja dev ビルド）で `PS2X_PCSX2GS_QUEUE_BYTES=16384`（16KB・本番 64MB の約 1/4000）を設定した targeted run `gsfix_bp_target_2`（target 5000・`scratch/runs/gsfix_bp_target_2/`）:
- backpressure は発火（queue > 16KB が早期に到達）。
- **EDEADLK ゼロ**（fix B 有効・double-lock は発生しない）。
- 一方 guest が **vblank 143 で凍結** → stall 検出（reason=stall）＋ watchdog host-loop-stale → hard exit 93。
- `[pcsx2gs-summary]` が 0 行（1024 vblank 未到着）のため queue 状態のsamples 不明。

## 条件と位置づけ

- 人工 limit（16KB）は本番条件の約 1/4000。本番条件（64MB default）の run 5 本（gsfix_run1..5）は全てクリーン完走。
- 8MB limit の targeted run（`gsfix_bp_target_1`）は発火せずクリーン（attract の queue サンプル peak 52,160 B）。
- 原因未診断: 想定スロットリング（limit が持続 drain 率未満 → guest が正当に block）か、backpressure 待ち経路の残存欠陥（guest 駆動 presentation との循環待ち等）か未切り分け。

## 判断（2026-12-08 ユーザー決定）

- 記録済みギャップとして保留。**dump 解析の別タスクは立てない**（極端条件での凍結に本格的な解析タスクを割く価値が低い）。
- **再訪トリガー**: 本番条件の run で同じ凍結が出た場合に、そのとき dump（`scratch/runs/gsfix_bp_target_2/`）と見比べる。

## Notes

- dump: `scratch/runs/gsfix_bp_target_2/`（run.log・meta.txt reason=stall・dump 一式）。
- 関連: `KI-20261208-37`（クローズ済み・EDEADLK 本体）。本 KI は EDEADLK ゼロの別機構であり、37 のクローズを妨げない。
- 記録元: `docs/ai/decisions/2026-12-08-gs-queue-backpressure-fix-verification.md`・ストール task の step 3 評価結果セクション。