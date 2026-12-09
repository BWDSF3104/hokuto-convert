# KI-20261209-40: GGPO synctest frame 198 乖離 — MC ホスト状態が GameState save/restore 未カバー

**Status**: 未解決・非 blocker（ランチャー GGPO モードタスクの計測 run で発見・save coverage gap = P2-b 類）
**Date**: 2026-12-09

## Symptom

`PS2X_GGPO_MODE=synctest` 300 frame 計測 run（`scratch/runs/launcher_20261209_175849/runner.log`）:
frame 0-197 全 checksum 一致 → frame 198 で不一致 → GGPO synctest `RaiseSyncError` →
`DebugBreak()` でプロセス死（timing summary 未出力・stdout バッファ喪失）。
150 frame run（`launcher_20261209_181755`）: 全 150 frame 一致（gap 未満）→ 汎用の
rollback 欠陥ではなく frame 198 固有の乖離。

## 機構（コード読込で確定）

1. `sceMcSync`（`src/lib/Kernel/Stubs/MemoryCard.cpp:1209-1251`）はホスト大域状態
   `g_mcCommandPending` / `g_mcLastCmd` / `g_mcLastResult`（`g_mcStateMutex` 保護）を
   **消費**して guest RAM へ cmd/result を書き戻す。`[MC] Sync cmd=1` が frame 198 で
   logging（乖離直前・frame 197 では `[MC] GetInfo` ×2 のみ）。
2. `GameState`（`include/ps2_runtime.h:566-673`）は rdram/scratchpad/iopRam/iopState/
   gsVram/gs/vif/dma/eeTimers/tlb/ioRegisters/vu/codeRegions/rng/cpu/heap/gif arbiter 等を
   cover するが **MC フィールドを持たない**。`g_mcCommandPending`・`g_mcLastCmd/LastResult`・
   `g_mcFiles`（open FILE* + カーソル）・`g_mcPorts`（formatted/rootPath/currentDir）は
   ホスト側で **save/restore 対象外**。
3. rollback 経路: `loadState(197)` は guest 状態を復元するが MC ホスト状態は復元しない。
   `g_mcCommandPending` は original の frame 198 で消費済み（=false）→ replay の frame 198
   `sceMcSync` は `hadPending=false` を観測 → 戻り値 -1（cmd=1/result ではない）→
   guest RAM 書き戻しが original と異なる → checksum 不一致。

## Evidence

- runner.log: frame 197 match → `[MC] GetInfo` ×2 → `[MC] Sync cmd=1 result=0` →
  `[ggpo:log] frame=198 (file dump requested)` ×2 → DebugBreak 死（Application ログに
  イベントなし・RaiseSyncError の puts メッセージは DLL 側 stdout バッファで喪失）。
- synclogs: `log-0193..0197-original/replay.log`（各 19 bytes・"Closing log file."）。
- RNG は除外: RNG は save/restore 対象（`ps2_runtime.cpp:5322` out.rng / `:5458` in.rng）。
- D1-D4（単一実行・save/load 往復なしまたは短期間窓）は本 gap を検出しない →
  synctest 300f が初めて露わにした。

## 範囲 / 影響

- MC 操作（MC コード発行 → sync 消費）をまたぐ rollback は全て乖離。MC ホスト状態を
  save coverage に含めるまで **lossless rollback は未完全**。
- オンライン（rollback 対戦）の前提条件: MC coverage 拡張が必要。
- synctest は ~197 frame 以降がブロック（300f 計測 run は本 KI が理由で 150f 代替計測）。

## 候補修正（未実施・P2-b 類の別 major 作業）

- GameState save/restore へ MC ホスト状態を追加: `g_mcCommandPending`/`g_mcLastCmd`/
  `g_mcLastResult` + port 毎 `formatted` + `g_mcFiles` カーソル（FILE* position）。
  MC ファイル内容（ディスク上）はより深い問題（roll-forward または snapshot・別検討）。
- save coverage 拡張 = P2-b 後継 major 作業（AGENTS.md スコープ外・ユーザー判断）。
  本 KI は記録のみ（非必須問題の枝打ち禁止条に従い修復していない）。

## Notes

- タスクファイル: `docs/ai/tasks/2026-12-09-launcher-ggpo-mode.md`（Verification 節）。
- 計測スクリプト: `docs/ai/tmp/ggpo_launcher_measure.ps1`（gitignore 対象）。
