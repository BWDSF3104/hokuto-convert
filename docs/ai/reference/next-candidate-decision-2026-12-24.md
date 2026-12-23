# 次候補判定（2026-12-24・verify ON r2 実測後）

実測（`load_decomp_verify_on_r2`・nested `c8bfb94`・generated `11a334f2…`）:
`rdramMemcpy` avg 3,045／2,896µs（支配項）、`remainder` avg 80／73µs、
`delta pages avg` 3、`baseSkip n=0`、step_window p50 202／203µs。

## 判定

1. **rdram dirty 部分復元**: 支配項（~3,000µs）のみが depth 2 解消を単独で
   埋められる（-361µs = -12.8%）。ただし `PS2X_PAGE_DIFF_BASE` の前例
   （§6.155・load +700µs・決定論崩壊 18,236 件）は取りこぼし未解明。
   `rdram-dirty-partial-restore-design.md` の実装条件 1（書き込み網羅監査:
   VU／GIF／DMA 全経路が `ps2MarkRdramDirty` を通ること）が未完了のため
   **実装不可**。次手は監査の網羅化（VU／GIF パケット経路の列挙）→
   条件 2-4 の確認 → 実装判断。
2. **IOP page-diff probe**: `remainder` は ~76µs と判明したため、
   IOP restore 内訳の削減余地は最大でも数十 µs。優先度を **低** に降格。
   probe 実装（`iop-page-diff-probe-implementation.md`）は保留。
   ただし `m_pageDirty` の取りこぼし（write8/16/32Slow・`iop-write-path-audit.md`）
   は page-diff 既定 ON の正しさに関わるため、監査記録として残す。
3. **delta チェーンの remainder 省略**: `remainder` ~76µs × delta チェーン
   ~17 本 ≒ 1,269µs が `[ggpo:timing] load` avg（4,402／4,070µs）の大半。
   `PS2X_LOAD_CHAIN_FINAL_REMAINDER`／`PS2X_LOAD_CHAIN_IOP_FINAL` は既存だが
   既定 OFF・「測定で無効」との記録がある（要再評価: 当時の測定条件を確認）。
   再評価は次候補として独立に進める（実装はしない・実測で判定）。
4. **step 予算**: step_window p50 ~200µs で 4,183µs は superseded
   （`depth-budget-table.md` 訂正済み）。depth 予算表の STEP 換算は未検証。

## 既定化判断待ち（朝の報告）

- `PS2X_LOAD_BASE_SKIP`／`PS2X_LOAD_DECOMP`／`PS2X_GS_DIRTY_PROBE`／
  `PS2X_STEP_TIMING_WINDOW` はいずれも既定 OFF のまま。
