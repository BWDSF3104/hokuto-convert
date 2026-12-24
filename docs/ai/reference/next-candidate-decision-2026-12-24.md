# 次候補判定（2026-12-24・verify ON r2 実測後）

> **現状注記（2026-12-24 外部レビュー対応）**: 本判定は verify ON r2
> 時点の記録。後段で superseded: 判定 1 の rdram dirty 部分復元は
> 監査完了後 nested `6d76415` で実装（既定 OFF・judge 投入済み・
> `rdram-dirty-audit-report.md` §4.3・タスク §6.191）・判定 3 の
> FINAL_REMAINDER／IOP_FINAL は既定 ON 化（nested `81a52f9`・
> タスク §6.187）。判定 2 の remainder ~76µs は当該 run の内訳値で、
> `load-decomp` 分解の remainder ~548µs（IOP restore 主因）と
> 計測区間が異なるため混同しないこと。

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
3. **delta チェーンの remainder 省略**: 実測完了（`finalremainder_verify`・
   2026-12-24）: load avg -767〜-1,006µs・決定論 mismatch=0／3,002。
   **採用候補**（既定化は別途ユーザー判断・両 env 現状既定 OFF）。
4. **step 予算**: step_window p50 ~200µs で 4,183µs は superseded
   （`depth-budget-table.md` 訂正済み）。depth 予算表の STEP 換算は未検証。

## 既定化判断待ち（朝の報告）

- `PS2X_LOAD_BASE_SKIP`／`PS2X_LOAD_DECOMP`／`PS2X_GS_DIRTY_PROBE`／
  `PS2X_STEP_TIMING_WINDOW` はいずれも既定 OFF のまま。
