# qwc / SPU2 計装比較（2026-12-29）

**Date**: 2026-12-29
**シナリオ**: local play・deterministic・target 5000・capture 500-5000 step 250（`PS2X_DMA_TAG_PROF` + `PS2X_SPU2_VSYNC_PROF` + `PS2X_GS_SNAPSHOT_DIAG`）。

## 結果

| 計装 | dev（ninja） | Release（prof） |
|---|---|---|
| `[dma-tag-prof]` 行数 | 60 | 1626 |
| bucket 1（qwc 1-15）最大 bucketCount | 61,440 | 1,217,536 |
| bucket 2（16-255） | 出力なし | 267,264 |
| bucket 3（256-4095） | 出力なし | 1024+ |
| gif_bytes（vsyncs=1024） | 168,784 | 158,462,656 |
| `[spu2-vsync-prof]` | frame N → vsyncTick N+1（ずれなし） | 同様に lockstep |

## 判定

- qwc 分布: dev では chain walk が処理するタグが約 20 分の 1 で、全て bucket 1（小 qwc）。Release では bucket 2/3 も処理される。**chain walk の早期終了**（guest が chain 終了タグを書くか、タグ読み取りが崩れる）が gif_bytes 崩れの直接原因と整合する。候補 1（guest DMA タグ生成の崩れ）が支持される。
- SPU2/vsync: dev でも frame と vsyncTick は lockstep で進み、ずれはない。候補 3（SPU2/vsync のずれ）は**却下**。
- 残る候補は guest DMA タグ生成（chain 終了）とスタック破壊（対戦入り spin）。いずれも未最適化 guest コードの挙動で、/O2 で正常化する。mainline 統合は判断待ち。
