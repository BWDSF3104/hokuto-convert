# /O2 比較実行の準備（2026-12-28）

**Date**: 2026-12-28

## 実行形

- `docs/ai/tmp/run_o2_compare.ps1`: 同一シナリオ（local play・deterministic・target 5000・capture 500-5000 step 250・`vs2p_mash_p1.txt`・StateLoadAt なし）。exe／入力ファイルの欠落時は実行前に停止する。
- `docs/ai/tmp/collect_o2_compare.py`: ログから vsyncs=1024 時点の `gif_bytes` を抽出し、capture の描画／黒分布を集計する。
- `-EnableProf` で `PS2X_DMA_TAG_PROF`・`PS2X_SPU2_VSYNC_PROF`・`PS2X_GS_SNAPSHOT_DIAG` を ON にする。OFF 時は env を除去し、現行と同一挙動（OFF 挙動テストで確認済み）。

## 判定基準

- /O2 で正常（`gif_bytes` が Release 相当・描画 17/19）なら最適化レベルが要因。
- /O2 でも黒なら最適化全般か別の要因か、次に測る単点を記録する。
