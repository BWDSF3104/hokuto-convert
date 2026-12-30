# 混入 commit の内容レビュー（2026-12-31・除去実行しない）

**Date**: 2026-12-31

## レビュー結果

- `90b36d87`（2026-12-26 21:45:10）: `AGENTS.md` に 1 行追加（「余計な棚卸し作業をしない…」）。
- `424591d2`（2026-12-26 21:45:48）: 上記 1 行の revert。**ペアで net-zero**。
- 両 commit は `9d72c7cf` の ancestry に含まれ、直前 2 commit（`90b36d87` → `424591d2` → `9d72c7cf`）として隣接している。
- 現在ブランチ `experiment/r010-callback-stack-isolation`（HEAD `60f89e47`）は origin に対して ahead 32。`9d72c7cf` 以降 222 commit。

## 除去手順と影響範囲

- 除去には `git rebase --onto <90b36d87 の親> 424591d2` 相当の履歴書き換えが必要で、`9d72c7cf` 以降の 222 commit がすべて新しい hash になる。
- origin に既に公開済みの commit（ahead 32 のうち 190 件）も書き換わるため、反映には **force push が必要**。force push は禁止事項。
- 同ブランチへの push もしない（ユーザー指示）。
- したがって除去は実行しない。ペアは net-zero のため実害はない。レビュー結果の報告までで止める。

## 結論

- 混入は実質なし（追加と revert のペア）。除去は force push 依存のため不可。記録のみ。
