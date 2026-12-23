# load 削減設計（2026-12-23・並行作業・実装しない）

load p50 3,900µs の内訳帰属、save 側 dirty リスト＋sanity check＋全量フォールバック型の
設計、部分復元で削れる上限見積り、決定論ゲートとの関係を文書化する。
前提は `load-reduction-alternative-design.md` の §6.179 判定（全ページ走査型の
部分上書きは不採用・memcmp ≥ memcpy が 98.0%）。

## 1. load p50 3,900µs の内訳帰属

| 支配項 | 値 | 出典 |
|---|---:|---|
| `loadState` の 32MB rdram 全量 `memcpy` | base avg ~3,400µs・`memcpy_us` mean 2,819µs | §6.153 実測・§6.179 probe 集計 |
| `restoreStateExceptRdram`（rdram 以外の状態復元） | 残り ~500µs（3,900 − 3,400 の差分） | 帰属推定（単独計測は未実施・要確認） |
| load p50（実測） | 3,900µs（3,923／3,894） | page-diff 再測 Off・§6.155 |

- 支配項は rdram の全量コピー。`restoreStateExceptRdram` 側の削減余地は
  上限でも ~500µs であり、load 削減の主対象は rdram コピーである。
- probe の相違率: 15,071 loads の全件が <50%・mean 0.0005・differ ページ
  median 3・p95 4。実際に変わるページは平均 0.05% のみ。

## 2. save 側 dirty リスト＋sanity check＋全量フォールバック型

1. **dirty リストの記録**: save 側（`saveStateDelta`）で変更ページの集合を
   記録する。load 側の推測ではなく save 側の実測記録であり、load 時に live
   との差分で書き込む方式（`PS2X_PAGE_DIFF_BASE` の失敗要因）は採用しない。
2. **部分復元**: base ロード時に dirty ページのみをコピーする。full/base
   エントリは従来どおり全量保持し、delta エントリだけが対象。
3. **sanity check**: dirty リストのページ範囲を anchor の実内容と照合する。
   不一致時は全量コピーへフォールバックし、決定論を壊さない。
   フォールバック発火頻度をログで計測する（発火時は性能効果がなくなるため）。
4. **env ゲート**: 新 env `PS2X_LOAD_DELTA_PAGES`（既定 OFF・cached bool）。
   ON のときのみ delta load で部分上書きを使い、OFF は現行挙動と bit 一致。

## 3. 部分復元で削れる上限見積り

- 上限: `memcpy_us` mean 2,819µs から再計算する（base avg ~3,400µs は
  `restoreStateExceptRdram` 等を含む近似値であり、コピー部分の上限は
  2,819µs とする）。dirty 率の差異（probe 相違率 0.05% 対 `saveStateDelta`
  の dirty 記録 3.55%）は差分基準の違いであり、dirty リストの差分基準を
  anchor からの変更ページ集合と明文化する（`load-dirty-completeness-contract.md`）。
- 現実的な期待値: dirty リストの取りこぼし・sanity check のオーバーヘッド・
  フォールバック発火を考慮し、base avg −1.0〜−2.0ms のレンジで扱う
  （`load-reduction-alternative-design.md` の期待利得と同レンジ）。
- depth への寄与: model (b) の load 削減は depth 2 の残差（−361µs）解消に
  十分寄与する見込み。depth 4（model (b) −1,823µs）には単独では届かない。

## 4. 決定論ゲートとの関係

- 検証順序は固定: dev precheck → judge → harness 両モード（delta/full）→
  2-seat verify → `pagediff-remeasure-off-114`／`-on-114` と同レシピの load 実測。
- `PS2X_LOAD_DELTA_PAGES` ON/OFF で決定論が一致しない場合は即時 OFF に戻し、
  原因を分類してから再開する。既定化は別途ユーザー判断。
- dirty リストの取りこぼしは restore 不整合（決定論崩壊）につながるため、
  sanity check＋フォールバックを必須とする。
