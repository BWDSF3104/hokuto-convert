# KI-20261126-09: guest-branch missing-target 報告上限が callback sentinel で消費される

**Status**: Open
**Date**: 2026-11-26
**Related**: `docs/ai/known-issues/archive/KI-20261126-08-ps2entryrunner-return-target-zero.md`, `docs/ai/decisions/2026-11-26-r010-callback-stack-isolation-experiment.md`, `docs/ai/tasks/archive/2026-11-26-r010-architecture-decision.md`

## 症状

`PS2Runtime::reportMissingFunction()` は `kMaxMissingFunctionReports = 16u` で `guest-branch:missing-target` を最大 16 件だけ詳細ログへ出す。run24 では 16 件すべてが `Return target=0x0` の callback sentinel だった。同じログの callback invocation 集計では Interrupt 135 件、GsCallback queue 120 件 / start 119 件、SyscallOverride 3 件が `ra=0x0` で開始しており、sentinel return が報告枠を消費している可能性が高い。

## 影響

- 診断ノイズが報告上限を使い切るため、本当に解決すべき missing target が後続ログへ隠れる。
- `guest-branch:missing-target` の全発生件数と内訳を、既存ログだけでは確定できない。
- G1 の次の blocker 候補を評価する際、sentinel return と dynamic entry / jump table / syscall stub の失敗を分離する必要がある。

## 観測ログ

- `scratch/ps2EntryRunner_run24_callback_isolation_diag.txt`
- `scratch/hk_return_target_zero_classification.txt`
- `scratch/hk_callback_invocation_counts.txt`

## 候補

- `Return target=0x0` かつ active invocation があるケースを `guest-branch:missing-target` の報告枠から除外し、別の sentinel 診断カウンタへ送る最小実験。
- 報告上限を引き上げる実験。ただしログ量が増え、本当に重要な missing target が埋もれる可能性がある。
- sentinel 検出を runtime 変更なしで docs/static 側で近似し、callback invocation 集計と突き合わせる。

## 2026-11-27 追加: run54 集計

- run54 集計では `[EeScheduler:missing-target]` が 1 件、`[r004:dispatch-entry]` が 6 件。sentinel return 自体はこの集計では主要な停止要因にならなかった。
- run54 以降の watch 宣言に `return-target-zero` pattern を追加した。sentinel 大量発生時は watch 側で検知し、summary 側では scheduler missing target と dispatch entry を優先して見る。

## 次の検証

- 最小 diagnostic-only 実験を行う場合は、既存 callback stack 隔離変更を維持したまま、`Return target=0x0` の分類のみを追加する。
- 実験前後で `EeScheduler:missing-target`, `guest-branch:missing-target`, `run:tick`, CD invalid path 関連ログの件数を比較する。
