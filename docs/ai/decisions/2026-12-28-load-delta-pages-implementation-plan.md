# PS2X_LOAD_DELTA_PAGES 実装計画（2026-12-28・具体化）

**Date**: 2026-12-28
**Decision**: hot-cluster pilot 停止後の主線は load 削減。`PS2X_LOAD_DELTA_PAGES`（既定 OFF）の実装計画を具体化する。実装開始は probe 診断の帰属分析完了後とする。

## 前提（充足済み）

- dirty リスト完全性契約（`load-dirty-completeness-contract.md`）: 差分基準は anchor（直前の full save）からの変更ページ集合。書き込み経路網羅性監査は `load-write-path-audit.md` で完了（guest store マクロ・DMA・メモリコピー・host 側ハンドラ・ゼロ初期化・VU／MMIO 生成コード側再確認済み）。anchor 寿命は delta チェーンの基点（anchor 破棄時は全量フォールバック）。
- load probe 診断（`load_base_diff_probe_current`・checkpoint 済み exe・target 24000・probe ON のみ差し替え）で相違率・memcmp/memcpy コストを再実測する。帰属分析（相違ページ集合が直近の書き換えページ集合と一致するか）を完了してから実装に入る。

## 実装範囲（env ゲート・既定 OFF）

1. `loadState` の full 経路で、anchor が存在し `PS2X_LOAD_DELTA_PAGES` が ON の場合のみ、dirty リスト（save 側記録・anchor 基準）のページを部分上書きする。OFF は現行挙動と bit 一致。
2. sanity check: dirty リストのページ範囲を anchor の実内容と照合し、不一致時は全量コピーへフォールバック。フォールバック発火頻度をログで計測する。
3. anchor が無い／dirty リストが無い場合は全量コピー（現行挙動）。

## 検証順序（固定）

1. dev precheck（`ninja_main_dev_noltcg.ps1 -Mode build`・`background_build.ps1 start`）。
2. judge（`unified-release-ltcg-judge-114`・manifest 確認）。
3. harness 両モード（既存 profile `rb-harness-deltapages-delta-114`／`rb-harness-deltapages-full-114` 相当・`PS2X_LOAD_DELTA_PAGES=ON`）で決定論 mismatch=0・loop end 成立。2-seat verify は既存 `load-delta-pages-verify-114`（`tools/rollback_gate/load_delta_pages_verify_114.ps1`）で実施する。
4. 2-seat verify（battle 成立・決定論・step 比較）。
5. `pagediff-remeasure-off-114`／`-on-114` と同レシピの load 実測で base avg／load p50 の改善を確認。

## 合格・中止基準

- 合格: harness 両モード決定論 PASS・2-seat verify PASS・load p50 改善（期待値 base avg −1.0〜−2.0ms レンジ・実測で確定）・フォールバック発火頻度が低水準。
- 中止: 決定論 mismatch・フォールバック頻度過多・load p50 悪化。ON/OFF で決定論が一致しない場合は即時 OFF に戻し、原因を分類してから再開する。
- 既定化は別途ユーザー判断。

## 期待利得

- memcpy_us mean 2,819µs が load p50（~3,900µs）の大半を占める。dirty 率 3.55% ならコピー量は約 3.55% に削減可能（理論上限 base avg −3.3ms・期待値 −1.0〜−2.0ms）。depth 2 残差（−760µs・model (b)）の解消に十分寄与する見込み。
