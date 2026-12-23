# load 書き込み経路網羅性監査（2026-12-23・並行作業・実装しない）

`load-dirty-completeness-contract.md` の先行条件として、rdram への書き込み経路を
列挙し、各経路が dirty リスト（`ps2MarkRdramDirty`）に記録されることを確認する。

## 書き込み経路と dirty 記録

| 経路 | 場所 | dirty 記録 |
|---|---|---|
| guest store（`Store*` マクロ） | `ps2_runtime_macros.h:509/528/552/576` 等 | `ps2MarkRdramDirty(offset, size)`（全 Store 系マクロで実施） |
| DMA 転送 | `ps2_runtime.cpp:3788`（`ps2MarkRdramDirty(physAddr, totalSize)`） | 実施 |
| メモリコピー（`ps2_runtime.cpp:3936`） | `ps2MarkRdramDirty(dstPhys, copyBytes)` | 実施 |
| host 側ハンドラ書き込み | `ps2_runtime.cpp:4449/4485/4500` | 実施 |
| ゼロ初期化 | `ps2_runtime.cpp:4478` | 実施 |

## save 側 dirty リストの生成

- `saveStateDelta`（`ps2_runtime.cpp:7344-7365`）は `g_ps2RdramDirtyBitmap` の
  セットページを `rdramDirtyPages`／`rdramDirtyData` として記録する。
- `loadStateDelta`（`ps2_runtime.cpp:7393-7432`）は `rdramDirtyData` を
  `rdramDirtyPages` のページへコピーする。
- `ps2MarkRdramDirty` は全書き込み経路で呼ばれることが確認できたため、
  dirty リストは anchor からの変更ページ集合として完全とみなす。

## anchor 寿命／所有権

- anchor は `saveState`（full save）が生成する `GameState` であり、delta チェーンの
  基点。anchor が破棄されたら delta リストは無効になるため、anchor が無い場合は
  全量コピーへフォールバックする（`load-reduction-design.md` §2）。
- anchor の寿命は rollback ring（`kRing = 64`・`main.cpp:526`）の範囲に限定される。

## 生成コード側の再確認（2026-12-23・Step5）

- live 生成物（`ps2_recompiled_functions_part_*.cpp` 17 本）で計数:
  `WRITE8/16/32/64/128` マクロ発行は 3,266/2,981/33,972/6,863/10,362 件。
  `runtime->Store*` 直接発行は `Store32` のみ 9 件、`// MMIO` コメントは 2 件、
  生成ボディ内の直接 `rdram[...]` 書込みは 0 件。
- `WRITE*` マクロ（`ps2_runtime_macros.h:651-717`）は通常アドレスで
  `Ps2FastWrite*`（`:506-607`、全サイズで `ps2MarkRdramDirty` 実施）、
  特殊アドレスで `runtime->Store*` を呼ぶ。`PS2Memory::write*`
  （`ps2_memory.cpp:1103/1144/1188/1250/1308`）も rdram 範囲でのみ
  `ps2MarkRdramDirty` を実施する（GS プライベートレジスタ・スクラッチパッドは対象外）。
- VU アクセスは生成コードでは `ctx->vu*` フィールド操作が中心で、rdram 直接書込みは
  発見されなかった。VU への rdram 転送は DMA 経路（上表 `ps2_runtime.cpp:3788`）に限る。
- 結論: VU／MMIO 経由の rdram 書込みも、発行経路のいずれも `ps2MarkRdramDirty` に
  到達する。残課題は解消。
