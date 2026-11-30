# 2026-11-30 ランナー待機中の FPS 調査準備

**Date**: 2026-11-30  
**Origin**: user instruction  
**Status**: 有効だが一部 superseded  
**Superseded in part by**: `docs/ai/decisions/2026-11-30-fps-source-separation-external-review-v3.md` (新規 perf vendor/build treeの作成は分離 source条件付きで許可済み。main dispatch tree混入は引き続き禁止)  
**Scope**: runner 待機時間の使い方、FPS 改善調査準備、クラッシュ candidate loop との並行運用

## 指示

毎ランナー待機中は、クラッシュ candidate loop を止めないまま、FPS 改善調査側の準備を進める。

## 判断

現行クラッシュ調査は `diag83_fast_batch4_run` 以降、ランナー実行が約 12〜18 分かかる。この待機時間を空費せず、低コストな FPS 解析準備を並行して行う。

ただし FPS 調査側の準備は、現行 candidate track を壊す source patch、新規 perf build tree、新規 CMake target、GS backend/hazard/upload/thread 実装変更を含まない。そうした重めの実験は従来どおり実施前に候補とコスト・リスクを提示して許可を求める。

## 待機中に実施可

- 既存 `scratch/diagNN_*.log` の `[perf]`, `[gsstats]`, `[frame:upload]` 集計
- `tools/analysis/ps2_perf_window_report.py` による窓別 FPS / GS 内訳比較
- high FPS 復帰区間と low FPS 区間の時間帯特定
- diagnostic ログ件数と perf/gsstats 件数の分離
- 候補 rank の docs 化
- 既存 exe で env variant 化できる診断 flag の列挙

## 待機中に実施不可

- 実行中 runner / build を停止・アタッチ・profile・affinity 変更
- 現行 scratch vendor の source 変更
- 新規 perf vendor 複製や新規 build tree 作成
- 長尺 full rebuild
- GS raster / hazard / upload / CLUT / scheduler / thread を挙動変更する実験

## 関係

- `docs/ai/reference/ps2-performance-baseline.md` §9〜§11
- `docs/ai/decisions/2026-11-30-performance-investigation-permission-phase.md`
- `docs/ai/reference/r004-dispatch-candidate-loop.md`
