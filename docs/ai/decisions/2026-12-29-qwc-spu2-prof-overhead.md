# qwc/SPU2 計装の overhead と既定挙動確認（2026-12-29）

**Date**: 2026-12-29
**exe**: 計装入り Release LTCG（`scratch/build/prof_release/ps2EntryRunner.exe`）。同一シナリオ（local play・deterministic・target 5000・capture 500-5000 step 250）。`PS2X_DMA_TAG_PROF` + `PS2X_SPU2_VSYNC_PROF` + `PS2X_GS_SNAPSHOT_DIAG`。

## 結果

- ON / OFF とも `gif_calls=2202 gif_bytes=929,913,392 vsyncs=4096` で完全一致。capture 数 19/19・`capture_f1000.png` 404,459 bytes で一致。
- prof ON では `[dma-tag-prof]` 1626 行・`[spu2-vsync-prof]` 5000 行、OFF では 0 行。

## 判定

- 計装は既定挙動（gif_bytes・描画分布・決定論）を変えない。確認方法: ON/OFF で同一シナリオを実行し、gif_bytes・capture 数・代表フレームのサイズが一致すること。
- qwc 分布（dev: bucket 1 のみ・最大 61,440 対 Release: bucket 1 最大 1,217,536・bucket 2/3 あり）と SPU2/vsync lockstep は前回測定（`2026-12-29-qwc-spu2-prof-compare.md`）で記録済み。
- 100µs 基準は計装 overhead の評価には使わない（計装は既定 OFF）。既定化・性能主張更新は行わない。
