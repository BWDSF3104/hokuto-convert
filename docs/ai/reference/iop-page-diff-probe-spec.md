# IOP page-diff 適用率診断 probe 仕様（2026-12-24・未実装）

対象: `IopMemory::captureState`／`restoreState`（`ps2xIOP/src/emulator/core/iop_memory.cpp`）。
m_ram と owned の各 2MB について、anchor 差分で何ページが変わるかを測る診断のみ。

## 計装点

- `captureState`（`iop_memory.cpp:108`）: page-diff ON のとき
  `out.ramDirtyPages.size()`（512 ページ中 dirty 件数）と
  `m_pageDirtyCount` を計数し、owned については `skipOwned` の発火有無と
  `m_ownedDirty` を計数する。
- `restoreState`（`iop_memory.cpp:195`）: `in.ramDirtyPages.empty()` の場合と
  それ以外で分岐し、適用ページ数（`in.ramDirtyPages.size()`）と
  full コピー（`std::copy` 全量）発火を計数する。owned は
  `skipOwned` の有無とコピー発火を計数する。
- 出力は既存の `[iop-ram-page-probe]` 形式に合わせ、run 終了時に 1 行集計する
  （`[iop-ram-page-probe]` は既に存在・`PS2X_IOP_RAM_PAGE_PROBE` 既定 OFF）。
  新 env は使わず既存 `PS2X_IOP_RAM_PAGE_PROBE` の集計拡張とする。

## 既定 OFF・オフ時性能影響なしの確認方法

- env は関数内 `static const bool` でプロセス初回のみ解決し、hot path は
  bool 読み 1 回のみ（既存 `iopRamPageProbeEnabled()` と同型）。
- 確認: probe ON/OFF で `load-decomp-verify-114` の `[ggpo:timing] load` avg が
  ±5% 以内・checksum mismatch=0／3,002 frames の場合にオフ時影響なしと判定する。
  計装は `captureState`／`restoreState` のみで、guest 実行の hot path
  （`writeRam`／`zeroRam` の probe 計数）は既存のまま変更しない。

## 事前固定閾値（実測前に固定・動かさない）

| 項目 | 閾値 | 分岐 |
|---|---|---|
| delta キャプチャの平均 dirty ページ率（512 ページ中） | < 20% | page-diff の利得が大きい。full キャプチャ頻度の削減（anchor 調整）を次候補に |
| 同上 | 20% 以上 | page-diff の利得は限定的。IOP restore の削減は `owned` スキップ率に絞る |
| full キャプチャ割合（delta 適用でない復元） | < 10% | full コピー 2MB の寄与は小さい。owned スキップ率を優先 |
| owned スキップ率（`skipOwned` 発火） | > 50% | owned 2MB コピーは既に半数削減済み。残りは `m_ram` の page-diff 率に絞る |

## 実装条件

- `writeRam`／`zeroRam` 網羅監査（`iop-write-path-audit.md`）で
  `m_pageDirty` の取りこぼし（write8/16/32Slow）が解消されていない場合、
  dirty 率の実測は「記録された dirty 率」であり anchor 差分の真値ではない。
  実測はあくまで診断として記録し、削減主張には使わない。
