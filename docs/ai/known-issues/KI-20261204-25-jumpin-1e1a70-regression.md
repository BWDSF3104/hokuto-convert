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

## 残課題

- `0x1e1a70` は `jr $ra` として登録可能だが、その後の `0x28a1b4` 停止は jump-in 候補ではなく semaphore wait / manager 系統として分類する必要がある。
- 次の main jump-in 投入は、`0x28a1b4` 停止点の分類が終わるまで保留する。
