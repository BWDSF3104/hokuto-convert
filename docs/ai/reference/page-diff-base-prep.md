# page-diff base 準備（表現確定前の共通部品・整合確認・検証レシピ）

正典: `docs/ai/reference/rdram-cow-snapshot-design.md`（COW 案）・task 2026-12-19 §6.100（ゲート PASS・fraction 中央値 0.0355）。形式変更の実装には入らない。表現確定はユーザー判断。

## GGPO バッファ整合の確認（2026-12-22 実査）

- `ggpo_session.cpp` は `GameState` オブジェクトを保持する（`findState`・`baseState`/`bitState` ポインタ・リング）。GGPO ライブラリへの平坦シリアライズは `state_dump.cpp` のカスタム形式（`rdramDeltaEncoded`＋`rdramDirtyPages`）で行う。
- base state は全量 `rdram` ベクタ、delta state は dirty ページのみ保持。`onLoadGameState` は base + delta チェーンを累積再構成する（既存 selfcheck で chain 再構成一致を検証済み）。
- よって「ページ差分 base」は base state を「前回 base に対する dirty ページ集合」に変える形式変更で、再構成は base チェーンを辿る必要が出る。GGPO 側の保持構造（リング内の GameState オブジェクト）はそのまま使える。

## 両案の共通部品（確定前でも進められる）

1. dirty ページ収集: `saveStateDelta` の既存収集を base 間隔でも再利用（`load_diff_probe` が計測した union がそのまま差分集合）。
2. ページ単位復元: `onLoadGameState` の既存 memcpy ループを base チェーンにも適用。
3. 世代管理: anchor 区間の開始／終了境界の判定（既存 `BASE_DELTA` の anchor 計算 `min(interval*2, 32)` と整合）。
4. `setRdram`（COW 案のみ）: `PS2Memory::setRdram`＋`EeScheduler::setRdram`（監査済み・`rdram-cow-snapshot-design.md`）。

## 検証レシピ（準備済み）

- 決定論: 同レシピ（無入力・StateLoadAt 4400・target 8500・両 seat・mash）で seat 間 checksum mismatch=0（基準: §6.103）。
- 性能: load の p50/p95（現行 n=1〜3 のみで未確定・rollback 誘発レシピ要）。`default_verify_114.ps1` の summary に load 行が入るため、rollback 多発レシピ（入力スクリプトで予測ミスを誘発）での再測手順を実装時に追加する。
- チェーン再構成 selfcheck: 既存の `[ggpo:dbg] selfcheck` 機構を base チェーンにも拡張し、diffPages=0 を必須条件にする。
- dirty fraction 再計測: `load_diff_probe_114.ps1` を実装後も使える（median < 0.35 の条件は維持）。
