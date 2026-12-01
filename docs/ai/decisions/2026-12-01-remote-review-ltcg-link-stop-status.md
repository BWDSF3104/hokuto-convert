# Remote Review LTCG link の停止状態と Stage3 分離

**Date**: 2026-12-01
**Status**: 採用
**Supersedes**: `review_ghidra_rebuild_remote_1` の `run.log missing` を remote build 失敗として扱う旧記録の扱い

## 背景

Review Stage3 の remote LTCG build `review_ghidra_rebuild_remote_1` について、local poller が `run.log missing` を検知して failed と表示した。この表示だけを見ると remote review build が失敗したように読めるが、実機の `.114` 確認では poller 検知時点ではまだ link 工程が継続していた。

## 実測事実

- 2026-12-01 21:55 JST 時点:
  - `review_ghidra_rebuild_remote_1` の link は継続中だった。
  - `link.exe` は 18:44 開始で、CPU 時間は積算継続していた。
  - 状態は `building` だった。
  - `run.log` が無いのは run 工程に未到達だったためであり、ジョブ自体の失敗ではない。
- 2026-12-01 23:47:26 JST 時点:
  - remote job は `state=stopped` へ遷移した。
  - 現在、link プロセスは無い。
  - `ps2EntryRunner.exe` も `run.log` も生成されていない。
- 原因記録:
  - 中継の `dispatch.log` に stop コマンドの記録は無い。
  - `.114` の再起動も無い。最終起動は 2026-11-15。
  - link プロセスが終了した原因は、中継側のログには残っていない。

## 判断

- `review_ghidra_rebuild_remote_1` の remote review LTCG build/link は「失敗した」と扱わない。
- 記録は「リンク途中で停止（2026-12-01 23:47:26 JST、原因は中継ログに記録なし）」として扱う。
- local poller の `run.log missing` による failed 表示は、poller が run 成果物を確認できなかったという局所判定であり、ジョブ全体の失敗根拠ではない。
- 当初のユーザー決定である「リンクは打ち切らず、終わるまでやらせ、将来のリリースビルドの参考値にする」に対して、エージェント側から停止指示は出ていない。
- この remote LTCG build/link は `.114` 側の FPS 参照系統であり、`.104` 側の Drive Review 系統・Review 非 LTCG exclusion・GhidraRebuild Stage3 の継続判断へは紐付けない。
- Stage3 の当面の判断材料は local `.104` 側の Review exclusion 検証と、そこから出た `0x11F570` blocker 側の調査に限定する。
- remote review job は read-only で状態確認のみ行う。勝手に resume / resubmit / cancel / link 操作しない。
