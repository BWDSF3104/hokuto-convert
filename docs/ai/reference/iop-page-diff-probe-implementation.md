# IOP page-diff 診断 probe 実装仕様（2026-12-24・未実装・verify 判定後）

計装は既存 `PS2X_IOP_RAM_PAGE_PROBE`（presence・既定 OFF・`iop_memory.cpp:51`）
の集計拡張。新 env は作らない。

## 計装点（コード位置）

`ps2xIOP/src/emulator/core/iop_memory.cpp` の匿名 namespace にファイル静的
カウンタを追加する（`m_pageProbeCounts` と同型・`std::vector<uint64_t>` は使わず
スカラー集計のみでヒープ確保なし）:

```cpp
struct PageDiffProbeStats {
    uint64_t captureN = 0;        // captureState 呼び出し
    uint64_t captureDeltaN = 0;   // page-diff 分岐（out.ramDirtyPages 使用）
    uint64_t captureFullN = 0;    // full コピー（out.ram = m_ram）
    uint64_t captureDirtyPagesTotal = 0; // delta キャプチャの dirty ページ合計
    uint64_t restoreN = 0;        // restoreState 呼び出し
    uint64_t restoreDeltaN = 0;   // ramDirtyPages 非空で適用
    uint64_t restoreFullN = 0;    // 全量 std::copy（in.ram 非空・ramDirtyPages 空）
    uint64_t restoreAppliedPagesTotal = 0;
    uint64_t ownedSkipN = 0;      // captureState で out.owned.clear() 発火
    uint64_t ownedCopyN = 0;      // captureState で out.owned = m_owned 発火
    uint64_t restoreOwnedSkipN = 0; // restoreState で skipOwned により owned コピー省略
    uint64_t restoreOwnedCopyN = 0;
};
```

挿入箇所:

1. `captureState`（`iop_memory.cpp:108`）: 関数先頭で `if (iopRamPageProbeEnabled()) ++captureN;`
   page-diff 分岐（114 行）で `++captureDeltaN; captureDirtyPagesTotal += out.ramDirtyPages.size();`
   else 分岐（131 行）で `++captureFullN;`。owned 分岐（136 行）で
   `++ownedSkipN`／else（143 行）で `++ownedCopyN`。
2. `restoreState`（`iop_memory.cpp:195`）: 関数先頭で `++restoreN;`
   `!in.ramDirtyPages.empty()` 分岐（205 行）で `++restoreDeltaN; restoreAppliedPagesTotal += in.ramDirtyPages.size();`
   `else if (in.ram.empty())`（223 行）は継承扱いで `restoreDeltaN` には数えない
   （`restoreFullN` でも数えない・注記のみ）。
   全量 `std::copy` 分岐（230 行）で `++restoreFullN;`。
   owned コピー条件（`!skipOwned && !in.owned.empty()`・235 行）で
   `++restoreOwnedCopyN`、それ以外（skipOwned または空）で `++restoreOwnedSkipN`。
3. 出力: 既存 `[iop-ram-page-probe]`（`iop_memory.cpp:186` 付近）の dump 関数に
   1 行を追加する。`captureState` は `const` だがカウンタはファイル静的
   （非 const）として保持するため、既存 `m_pageProbeCounts` の dump と同じ
   場所から出力する。

## 出力形式

```
[iop-ram-pagediff] capture n=____ delta=____ full=____ dirty_pages avg=____ (rate ____%) | restore n=____ delta=____ full=____ applied avg=____ | owned capture skip=____ copy=____ restore skip=____ copy=____
```

- `dirty_pages avg` は `captureDirtyPagesTotal / captureDeltaN`（delta キャプチャのみ）。
- `rate` は avg / 512（`RamSize / 4096`）。
- `applied avg` は `restoreAppliedPagesTotal / restoreDeltaN`。

## オフ時性能影響の確認方法

- env は既存 `iopRamPageProbeEnabled()` の関数内 `static const bool`（プロセス
  初回のみ getenv）。オフ時は各計装点で bool 読み 1 回のみで、カウンタ更新も
  出力も行わない。`captureState` は `const` のまま（カウンタはファイル静的）。
- 確認: probe ON/OFF で `load-decomp-verify-114` の `[ggpo:timing] load` avg が
  ±5% 以内・checksum mismatch=0／3,002 frames の場合にオフ時影響なしと判定する。

## 事前固定閾値

`iop-page-diff-probe-spec.md` の閾値表をそのまま使う（dirty ページ率 20%・
full キャプチャ 10%・owned スキップ率 50%）。実測後に動かさない。
`m_pageDirty` の取りこぼし（`iop-write-path-audit.md`・write8/16/32Slow）が
未解消の場合、dirty 率は「記録された dirty 率」であり anchor 差分の真値ではない。
