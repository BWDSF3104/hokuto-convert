# 0x1e1a70 単点 jump-in 適用が退行

**Date**: 2026-12-04
**Status**: 退行確定・単点適用は取り消し済み

## 症状

- `apply_2165f0_fullenv_run` で new missing-target となった `0x1e1a70` を単点適用した。
- 増分ビルドは成功したが、検証 run は terminal `vblank=12430 pc=0x28a1b4 ra=0x28a1b4 dma/gif=6324` で止まった。
- 前回の wall 終端 `vblank=166348 pc=0x1e1a70 dma/gif=53310` に対し、wall・dma/gif・tick が大幅に減った。

## 判断基準

- `apply_2165f0_fullenv_run` との state compare: vblank `100..12400` `DETERMINISTIC`。
- `main_hostfps_unset_2_run` との state compare: vblank `100..12400` `DETERMINISTIC`。
- `[guest-branch:missing-target]` は出ず、scheduler terminal は thread2/4 が semaphore wait (`sema4/sema10`)。
- wall 前進と dma/gif 前進がないため jump-in forward としない。

## 処置

- `scratch/vendor/PS2Recomp/ps2xRuntime/src/runner/generated/ps2_recompiled_functions_part_007.cpp` から `case 0x1e1a70u` と `label_1e1a70` を削除。
- `scratch/vendor/PS2Recomp/ps2xRuntime/src/runner/register_functions.cpp` から `g_ps2RecompiledFunctionTable[231066] ... // 0x1e1a70` を削除。
- `revert_1e1a70_build` で revert 後の増分ビルドを開始。

## 原因候補（追加分類）

- `0x28a1b4` 停止は jump-in 候補ではなく semaphore wait 系統。正典: `docs/ai/decisions/2026-12-04-main-1e1a70-revert-stoppoint-28a1b4-classification.md`。
- 0x28a1b4 の jump-in 候補化を保留。
- 原因候補: `0x1e1a70` を `jr $ra` として登録したことで、以前は scheduler 側で `Dormant` 化していた main thread が走り続け、thread3 / thread4 が後続の pump / signal を完了できないまま semaphore wait に留まった可能性がある。
- 証拠候補: terminal scheduler で main thread1 は `prio=0/1 status=0`、thread3 は `prio=4/4 status=1` (Ready)、thread2/4 は `prio=8/8` / `prio=4/4` で semaphore wait。`EeScheduler::hasReadyAtOrAbovePriority()` は `m_readyQueues[0..currentPriority]` を見るため、currentPriority=1 の main thread は priority 4 の Ready thread によって自動的に preempt されない。
- これは scheduler 実装の優先度反転候補であり、jump-in table 候補ではない。次アクションでは wait / pump signal 診断前に scheduler 優先度反転の有無を先に確認する。

## 残課題

- `0x1e1a70` は `jr $ra` として登録可能だが、その適用は main thread の wait 解除側へ副作用した可能性があるため再投入禁止。
- 次の main jump-in 投入は、`0x28a1b4` 停止点の分類が終わるまで保留する。
