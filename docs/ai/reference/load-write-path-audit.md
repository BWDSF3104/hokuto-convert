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

## 残課題

- VU／MMIO 経由の書き込みは guest store マクロ経由で記録されることを
  生成コード側で再確認すること（本監査では runtime 側の経路のみ確認）。
