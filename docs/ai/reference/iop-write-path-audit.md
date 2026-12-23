# IOP RAM 書き込み経路網羅監査（2026-12-24・コード実査）

対象: `IopMemory::m_ram`（2MB）への書き込みが `m_pageDirty` の記録を通るか。
`m_pageDirty` の記録点は `writeRam`／`zeroRam` のみ（`iop_memory.cpp:530/566`）。

## 経路表

| 経路 | 書き込み箇所 | `m_pageDirty` 記録 | `markOwned` | 判定 |
|---|---|---|---|---|
| CPU スカラー書き込み（8bit） | `write8Slow`（`iop_memory.cpp:382`） | **無し** | 有り | **取りこぼし** |
| CPU スカラー書き込み（16bit） | `write16Slow`（`iop_memory.cpp:456`） | **無し** | 有り | **取りこぼし** |
| CPU スカラー書き込み（32bit） | `write32Slow`（`iop_memory.cpp:474`） | **無し** | 有り | **取りこぼし** |
| 一括コピー | `writeRam`（`iop_memory.cpp:517`） | 有り | 有り | 記録あり |
| ゼロ化 | `zeroRam`（`iop_memory.cpp:553`） | 有り | 有り | 記録あり |
| モジュール読込 argv | `iop_emulator.cpp:865`（`writeRam` 経由） | 有り | 有り | 記録あり |
| host 書き込み | `writeMemory`（`iop_emulator.cpp:1221`・`writeRam` 経由） | 有り | 有り | 記録あり |
| host ゼロ化 | `zeroMemory`（`iop_emulator.cpp:1227`・`zeroRam` 経由） | 有り | 有り | 記録あり |
| scratch／SPU2／ハードウェアレジスタ | `write8Slow` 等の分岐（`iop_memory.cpp:386-448`） | 該当なし（`m_ram` 外） | 該当なし | 対象外 |
| 読み取り | `read8` 等 | 該当なし | 該当なし | 対象外 |

## 結論

- **CPU スカラー書き込み（guest 実行の主経路）が `m_pageDirty` を立てていない。**
  `PS2X_IOP_RAM_PAGE_DIFF`（既定 ON）の dirty 集合は一括コピー／ゼロ化のみを
  記録しており、anchor 差分の真値ではない。delta 復元で取りこぼしたページは
  live RAM を継承する設計（`iop_memory.cpp:198`）のため、実測では
  determinism が維持されてきたが、dirty 率の実測値は下限推定に過ぎない。
- したがって IOP page-diff の削減効果の実測（`iop-page-diff-probe-spec.md`）は
  「記録された dirty 率」の診断であり、削減主張の根拠には使えない。
- 解消案（未実装・判断待ち）: `write8Slow`／`write16Slow`／`write32Slow` の
  `m_ram` 書き込み直後に `markOwned` と同型でページ dirty フラグを立てる。
  hot path への影響はページ index への bool 書き込み 1 回で、`markOwned` と
  同型のコスト。実装は judge／verify 結果を見てから行う。
