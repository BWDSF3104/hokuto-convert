# GPU candidate F stage1 合格と main dispatch tree 統合ゲート

**Date**: 2026-12-04
**Status**: 採用（remote overlay として合格。main 統合はまだ実施しない）

## 合格証拠

- remote job: `fps_gpu_candidate_worker_unlock_diag_1`
- profile: `fps-gpu-authoritative-candidate-stage1-13700`
- terminal: `buildExit=0 runExit=0 exit=0`
- PCSX2GS open/shutdown logs:
  - `parent_style_done`
  - `child_window_start` / `child_window_done`
  - `cache_prepare_done`
  - `api_open_done`
  - `[pcsx2gs-open]`
  - `worker_open_ready_active`
  - `worker_loop_exit`
  - `worker_close_api_start` / `worker_close_api_done`
  - `adapter_shutdown_join_done`
  - `close_caller_done`
- target dump: `vblank=13700`、`host_tick=2190`、`elapsed_s=36.4867`、host_tick/sec 約 60。
- state compare:
  - control `fps_gpu_authoritative_control_stage1_1` と candidate: common vblank `100..13700` で `DETERMINISTIC`、first diff 0。
  - main `main_sema_diag_run` と candidate: common 137 hashes で `DETERMINISTIC`、first diff 0。
- visual: `scratch/r020_gpu_authoritative_candidate_stage1_unlock1/frame.png` に RADH vs THOUTHER の実写画面。

## 修正判断

- PCSX2GS adapter worker thread は loop 終了時点で `std::unique_lock<std::mutex> lock(m_mutex)` を保持したまま tail cleanup へ入っていた。
- tail の `std::lock_guard<std::mutex> clearLock(m_mutex)` へ進むと同一 mutex を再取得しようとし、adapter shutdown join 側で詰まっていた。
- worker loop 終了後、`if (lock.owns_lock()) lock.unlock();` を行ってから pending reset / API close を実行する形を正典とする。

## main dispatch tree 統合方針

- candidate F の remote overlay 合格をもって、即 main dispatch tree へ統合しない。
- main 線 jump-in / dispatch candidate 変更と PCSX2GS backend 統合を同一ステップで混ぜない。
- main 統合は backend/runtime hook のみを単位として導入し、scheduler semantics や jump-in 適用は同時に変更しない。
- 統合判定ゲート:
  1. 同一 main dispatch tree、同一候補状態で `PS2X_GS_BACKEND` と `PS2X_GS_AUTHORITATIVE` だけを変えた A/B を取る。
  2. 共通 vblank 範囲の state hash が `DETERMINISTIC`。
  3. exit code clean。
  4. host_avg / host_tick が candidate F 相当で 60 を維持。
  5. frame visual が CPU 線と同等または PCSX2GS adapter 線として正しい。
  6. 失敗時は backend hook 単位で revert し、main jump-in 側の前進・退行判定へ混入させない。
- 次の実働順: main 側 `main_diag_rpc_run` で `0x28a1b4` / pump produce-consume / RPC 処理の因果を追加観測する。その main wall の安定状態または次 jump-in 候補が確定した時点で、PCSX2GS backend 統合用の小変更 cherry-pick 単位を決める。
