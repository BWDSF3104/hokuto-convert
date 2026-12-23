# gsVram／iopRam dirty ページ部分復元 設計（2026-12-23・監査で BLOCKED・未実装）

前提: `load-dirty-completeness-contract.md` の完全性契約（書き込み経路網羅性監査・
anchor 寿命／所有権・sanity check では取りこぼしを検出できない）。
寄与は dirty 率の実測が出るまで主張しない。

## 書き込み経路監査（2026-12-23・コード実査）

- gsVram（4 MB）: `PS2Memory::m_gsVRAM` は `PS2Runtime` 構築時に生ポインタで
  GS フロントエンドへ渡される（`ps2_runtime.cpp:1061` `m_gs.init(gsVram, ...)`）。
  描画書き込みは GS フロントエンド（pcsx2gs 外部 DLL 含む）側から生ポインタ経由で
  行われ、`PS2Memory` 層の書き込み関数を通らない（`ps2_memory.cpp` 内の直接書き込みは
  初期化の `memset` のみ）。
- iopRam（2 MB）: `PS2Memory::iop_ram` は IOP エミュレータ側から直接参照される。
  `PS2Memory` 層の書き込み chokepoint は無い（直接代入は初期化のみ）。
- したがって rdram の `ps2MarkRdramDirty` 相当の書き込み記録点を gsVram／iopRam に
  置く場所が存在しない。GS フロントエンド／IOP エミュレータ内部の書き込みを
  観測するフックが無い限り、dirty bitmap は完全性を主張できない。

## 結論: BLOCKED（実装しない）

完全性契約の判定基準「書き込み経路網羅性監査に漏れがあれば dirty リスト方式は不採用」
に該当する。以下のいずれかが必要条件:

1. GS フロントエンドの書き込み観測フック（pcsx2gs 側の変更は外部 DLL で範囲外・
   ネイティブ GS パスのみなら `PS2Memory` の GIF 処理に挟めるが、GPU backend が既定の
   ため対象外）。
2. IOP バス書き込みの集中フック（IOP エミュレータ内部の全書き込み経路の網羅）。

世代スタンプ型の no-op スキップ（baseskip と同型）も、変更の検知に書き込み記録が
要るため同理由で BLOCKED。load 時の memcmp による差分判定は §6.179 の
memcmp ≥ memcpy（98.0%）で不採用。

## 寄与見積もり（未確定・主張しない）

- 上限は gsVram ~355µs ＋ iopRam ~178µs ≒ 533µs（`load-next-candidate-design.md` §2・
  実測未確定）。
- dirty 率は描画で毎フレーム書き換わる可能性が高く、rdram の probe 相違率
  （mean 0.05%）を当てはめられない。**実測が出るまでは depth 2 残差 -361µs への
  寄与を主張しない。**

## dirty 率の実測（診断のみ・次ステップ）

`PS2X_GS_DIRTY_PROBE`（既定 OFF・診断のみ）で load 時に gsVram／iopRam の
ページ単位 memcmp による differ 件数を計数する（復元は現行全量 memcpy のまま・
復元経路は変更しない）。これで dirty 率の実測が取れるが、復元高速化には
上記フックが別途要る。probe の実装は `load-decomp-probe.md` と同じ診断範囲。

## 現行方針

gsVram／iopRam は現行どおり全量 memcpy。load 削減の実効候補は
`load-decomp-probe.md` の分解実測で remainder の帰属を確定すること。
