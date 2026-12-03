# AGENTS.md 状態列挙の是正（2026-12-03 その14）

**Date**: 2026-12-03  
**Status**: 実施中  
**Instruction**: その14

## 問題

- `AGENTS.md` §「記録の規約」がタスクファイルを 1 件ずつ列挙し、状態注記や archive 件数を持っていた。その13 で解消した known-issues 台帳化と同じ構造が残っていた。
- `docs/ai/tasks/archive/` は 0 件で、完了済みタスクのアーカイブが実施されていなかった。
- `docs/ai/tasks/2026-11-26-r010-architecture-decision.md` について、AGENTS.md 内「現パスで維持」と「archive 済み」の矛盾があった。
- §「現在の G1 blocker（2026-11-28 更新）」が run91 実測値などの状態スナップショットを AGENTS.md に保持していた。§R004 恒久運用の「状況によって変わる値は本ファイルへ転記しない」と不整合だった。

## 決定

- AGENTS.md から個別タスクファイル列挙を撤去し、`docs/ai/tasks/` と `docs/ai/current-task.tsv` へのポインタへ置き換える。タスクの増減・状態変更で AGENTS.md を編集しない。
- Status 完了のタスクファイルは `docs/ai/tasks/archive/` へ移動する。参照更新は AGENTS.md / backlog.md / reference / 現行 task / known-issues 側だけに行い、不変の `docs/ai/decisions/` と発行済み `reports/` は書き換えない。旧 decision / report 内の historical task 参照は状態台帳として扱わない。
- `docs/ai/known-issues/` のその13 と同じく、task の現在状態は `docs/ai/current-task.tsv` と `task_manager` が保持し、AGENTS.md は恒久手順・住所・正典ポインタだけを持つ。
- G1 heap / callback stack は AGENTS.md には恒久定数と単一算出元へのポインタだけを残す。run 単位の watermark margin・guard 実験 flag・blocker 経緯は `docs/ai/current-task.tsv`、`docs/ai/backlog.md`、`docs/ai/reference/guest-heap-allocator-layout.md` 側へ寄せる。

## 恒久運用

- AGENTS.md の状態台帳化を禁止する。個別 task / KI 列挙・件数・Status 注記は AGENTS.md に書かない。
- 完了 task / 解決済み KI の移動は状態記録の整理であり、AGENTS.md 変更を要求しない。
- AGENTS.md へ残すのは、続行時に必ず要る恒久住所・定数・禁止事項・実行コマンド・正典ポインタに限る。

## 関連

- `docs/ai/decisions/2026-12-03-known-issue-ledger-organization.md`
- `docs/ai/reference/r004-jump-in-gap-loop.md`
- `docs/ai/reference/guest-heap-allocator-layout.md`
- `docs/ai/known-issues/index.md`
