# load 削減の代替方式設計（page-diff 不採用後の次点・設計のみ）

背景: `PS2X_PAGE_DIFF_BASE=1` は load p50 を悪化させ、持続的な決定論崩壊を引き起こしたため既定 OFF 維持（§6.155）。load の支配項は `PS2Runtime::loadState` の 32MB rdram 全量 `memcpy`（base avg ~3.4ms・§6.153 実測）。

## 活かせる材料

- dirty fraction の中央値 0.0355（§6.100・n=817・p90 0.0375）。base load のうち実際に変わるページは平均 3.55% のみ。
- `PS2X_PAGE_DIFF_BASE` の失敗は dirty ページのみ書き込む方式の実装バグ（取りこぼし疑い）であり、dirty fraction 自体の前提は崩れていない。

## 代替案: 検証済み dirty ページの限定コピー（安全側）

1. **anchor からの差分適用**: full/base エントリは従来どおり全量保持。delta エントリは既存の dirty ページリスト（save 側で記録済み）を使って、anchor から変更ページのみをコピーする。page-diff との違いは「load 時に dirty ページを書き込む」のではなく「anchor の内容を検証済みの dirty リストで部分上書きする」点で、dirty リストは save 側の記録であり load 側の推測に依存しない。
2. **検証**: delta リストのページ範囲を anchor の実内容と照合する sanity check（不一致時は全量コピーへフォールバック）。フォールバック時は決定論を壊さない。
3. **ゲート**: 新 env `PS2X_LOAD_DELTA_PAGES`（既定 OFF・cached bool）。ON のときのみ delta load で部分上書きを使う。OFF は現行挙動と bit 一致。

## 期待利得の算出

- 現行 Off（§6.153）: base avg 3,475/3,453µs・load p50 3,923/3,894µs・base n≈11,000／seat。
- dirty fraction 0.0355 なら base load のコピー量は約 3.55% に削減可能で、理論上の base avg 削減は最大 ~3.3ms。ただし page-diff の実測（On で load p50 +700µs 悪化・決定論崩壊）が示すとおり、オーバーヘッドと実装バグのリスクがあるため、期待値は base avg −1.0〜−2.0ms のレンジで扱い、実測で確定する。
- depth への寄与: model (b) の load 削減は depth 2 の残差（−760µs・save 327 基準）解消に十分寄与する見込み。

## 決定論リスク

- dirty リストの取りこぼしは restore 不整合（決定論崩壊）につながるため、sanity check（dirty リストのページ範囲を anchor の実内容と照合）＋フォールバック（全量コピー）で二重に防ぐ。フォールバック発火時は性能効果がなくなるため、発火頻度をログで計測する。
- `PS2X_LOAD_DELTA_PAGES` ON/OFF で決定論が一致しない場合は即時 OFF に戻し、原因を分類してから再開する。

## 検証手順（実行順固定）

1. dev precheck（`ninja_main_dev_noltcg.ps1 -Mode build`・`background_build.ps1 start`）。
2. judge（`unified-release-ltcg-judge-114`・manifest 確認）。
3. harness 両モード（`rb-harness-114`／`rb-harness-full-114`・`PS2X_LOAD_DELTA_PAGES=ON` の専用 profile を用意）。
4. 2-seat verify（battle 成立・決定論・step 比較）。
5. `pagediff-remeasure-off-114`／`-on-114` と同レシピの load 実測で base avg／load p50 の改善を確認。

## リスク

- dirty リストの取りこぼしは restore 不整合につながるため、sanity check＋フォールバックを必須とする。決定論 FAIL 時は即時 OFF に戻す。
- 既定化は別途ユーザー判断。
