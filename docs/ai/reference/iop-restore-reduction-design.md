# IOP restore 削減候補 設計具体化（2026-12-24・未実装）

前提: `iop-restore-audit.md`（内訳監査）・`depth-budget-table.md`（remainder 上限）。
寄与は `remainder` の内訳実測（IOP 区間の追加計装）が出るまで主張しない。

## 候補 1: `IopMemory::restoreState` の page-diff 適用率の確認（最優先・診断）

- 現状: `PS2X_IOP_RAM_PAGE_DIFF` 既定 ON（2026-12-20・`iop_memory.cpp:46`）で、
  delta キャプチャは dirty ページだけを保持し、復元は dirty ページだけを適用する。
  full キャプチャは `m_ram` 全量コピー（2MB・~178µs）＋ `owned` 全量コピー
  （2MB・~178µs・`skipOwned` 時はスキップ）。
- 削減余地: full キャプチャの頻度（anchor 間隔）次第。delta キャプチャの比率が
  高いほど page-diff の利得が大きい。実測は `ramDirtyPages` の平均件数と
  full キャプチャの割合を診断計装で取得する（未実装）。
- dirty 完全性契約との整合: `m_pageDirty` は `writeRam`／`zeroRam` の集中点で
  記録される（`iop_memory.cpp` のページ dirty フラグ）。IOP RAM の書き込みが
  このヘルパを通ることの網羅監査が前提（未完了）。

## 候補 2: `deltaSkipMask` の full 適用可否

- 現状: kernel（1）／rpc（2）／intrman（4）／timrman（8）／ioman（16）／imports（32）
  は `deltaSkipMask` のビットで個別スキップ可能。cdvd は無条件に復元される。
- full キャプチャ（anchor）への適用: 中間 delta では「最終 delta が上書きする」
  ため省略できるが、anchor 自体は chain の基点であり、anchor の復元を省略すると
  直前の anchor 以降の状態が残るため**不採用**。省略は中間 delta のみ。
- 余地: §6.13 の記録では非 IOP remainder の中間 delta 省略は ~0µs/delta であった
  ため、IOP 側の省略余地も逐次 RAM 適用そのものに限る。実測で確認するまで
  寄与を主張しない。

## 候補 3: modules／pending ベクタの差分化

- 現状: `impl.modules.clear()`＋全件再構築、`pendingDmaInterrupts`／
  `pendingGuestCallbacks` も clear＋全件再構築。
- 余地: 件数が少ない通常時は数 µs 以下。差分化（変更分のみ更新）でも
  削減上限は数 µs。**depth 2 残差 -361µs への寄与は構造的に不可能**。
  実装しない（列挙のみ）。

## 候補 4: 遅延化

- IOP サブシステムの状態は guest 実行（step）が即参照する。復元を次フレームまで
  遅延しても load から step へのコスト移転に過ぎない。**不採用**。

## 実装条件・検証手順（候補 1 の場合）

1. 書き込み網羅監査（`writeRam`／`zeroRam` 経由の網羅確認）の完了。
2. 区間計装（診断のみ・既定 OFF）で `memory`／サブシステム／ベクタ再構築を切り分ける。
3. env ゲートは既存 `PS2X_IOP_RAM_PAGE_DIFF` を再利用しない。新 env で分離する。
4. 検証: dev precheck → judge → harness delta/full（必須ゲート）→
   `load-decomp-verify-114`（ON）で `remainder avg_us` の改善を実測。
   決定論不一致は即時 OFF 復帰。既定化は別途ユーザー判断。

## 現行結論

候補 1 のみが実効候補で、内訳実測が先行条件。候補 2 は中間 delta のみ・
余地は逐次 RAM 適用に限る。候補 3・4 は不採用。実装はしない。
