# 緊急FPS向上: candidate runner高速化とFPS優先度変更

**Date**: 2026-11-30
**Instruction source**: ユーザー指示「速度比較よりも早急なFPS向上が急務。これが直らないとクラッシュ調査側のランナー実行時間がこの先長すぎてサイクル効率がどんどん低下する」
**Status**: Accepted (partially gated)
**Refines**: `docs/ai/decisions/2026-11-30-remote-114-fps-local-crash-parallel-mapping.md`
**Gated by**: `docs/ai/decisions/2026-11-30-fps-result-crash-analysis-nonimpedance-gate.md`

## Decision
FPS向上は単なる速度比較ではなく、クラッシュcandidate loopの実行時間短縮に直結する優先事項として扱う。次の candidate runner は既定で診断負荷を削る fast env を使う。

## Fast Candidate Runner env
次の local dispatch runner から、candidate harvest / state compare / audit に必要な最小限だけ有効にする:

```powershell
$env:PS2X_R004_DIAG_STOP=1
$env:PS2X_STATE_HASH=100
$env:PS2X_GUEST_HEAP_GUARD=0
$env:PS2X_SCHED_DETERMINISTIC=1
& "scratch/build/PS2Recomp/ps2xRuntime/Release/ps2EntryRunner.exe" "scratch/extracted/SLPM_666.60"
```

- `PS2X_PERF_LOG` と `PS2X_GS_STATS` は candidate loop 高速化目的では unset。
- `PS2X_CALLBACK_STACK_DIAG` は heap regression 再検査が必要なときだけ追加。
- 低 FPS 原因解析用の full diagnostic run は FPS variant側または個別 control runで別途行う。

## Allowed Immediate FPS Work
- local candidate loop: fast env を既定化して runner wall time を短縮する。
- FPS variant側: pure speed control run を行い、diagnosticなしの実行速度を測る。
- Step2 variant側: `flush_transfer` 多発を削る条件 refine を vendor_fpsだけで実験する。
- host presentation/uploadの分離計測は、GS実処理を無効化しない範囲で許可する。

## Not Allowed
- GS raster実処理、DMA/GIF/VIF、frame buffer更新自体を無効化して wall time だけ短縮する方針は禁止。
- FPS Step2の visual/state gate未確認のまま main dispatch treeへ混入させること。
