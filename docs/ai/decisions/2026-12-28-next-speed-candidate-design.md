# 次の高速化候補の設計具体化（2026-12-28・実装しない）

**Date**: 2026-12-28
**前提**: `PS2X_LOAD_DELTA_PAGES` の検証完了後。load p50 の残支配項は remainder（IOP restore 主因・`iop-restore-audit.md`）。

## 候補 1（次手）: IOP restore 区間計装 → page-diff 適用率／owned スキップ率の改善

### 診断先行（実装の前提）

- 新 env `PS2X_IOP_RESTORE_PROF`（既定 OFF・cached bool・診断のみ）で `IopEmulator::restoreState` を区間計測する: `impl.memory.restoreState`（RAM＋owned／scratch／hardware／allocations）／各サブシステム代入／modules・pending ベクタ再構築／スカラー群。
- 既存 `PS2X_LOAD_DECOMP` の `remainder avg_us` と突き合わせ、IOP restore の支配を確認してから改善策を選ぶ。区間計測が無いまま省略・差分化を実装しない。
- 二重コピー削除は不要（`PS2Runtime` 側 `in.iopRam` memcpy は save 側 `clear()` で実効デッド・監査済み）。deltaSkipMask 拡張は §6.13 で ~0µs/delta のため不採用。ベクタ差分化は数 µs 上限のため不採用。

### 改善策（計測結果に応じて 1 件）

- full キャプチャの `m_ram`＋owned 全量コピー（各 2MB）が支配なら: page-diff delta キャプチャ比率の確認（`ramDirtyPages` 平均件数・full キャプチャ割合の診断計装）と owned スキップ率の確認を先行し、full キャプチャ頻度削減（anchor 間隔）とのトレードオフを評価する。
- 書き込み網羅監査（`writeRam`／`zeroRam` 経由の網羅確認）が未完了のため、page-diff 適用率改善は監査完了が前提。

### 検証順序（固定）

1. 診断計装 → dev precheck → judge → harness delta/full（必須ゲート・mismatch=0）。
2. `load-decomp-verify-114`（ON）で `remainder avg_us` の改善を実測。
3. 決定論不一致は即時 OFF 復帰。既定化は別途ユーザー判断。

## 候補 2: full base save 間隔延長（10→60）

- 見積り 0.15〜0.22ms/frame・未実測。rollback チェーン長延長による load コスト増加とのトレードオフ評価が前提。候補 1 の計測後に順序を再評価する。

## 却下・保留

- step 側（生成器ローカル化・適格条件緩和・pc-shadow 展開）: hot-cluster 再測定で top 2 合計約 27µs/frame・ゲート不成立（pilot 停止済み）。再開条件は exclusive share ゲート充足のみ。
- vuInterpreter dirty ゲート: バトル中 dirty 常時 true の見込みで効果限定的。
