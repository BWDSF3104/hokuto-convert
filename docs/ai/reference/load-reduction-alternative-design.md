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

## 具体化（2026-12-23 深夜・チェーン契約の再確認による）

`ggpo_session.cpp` の load チェーン（L1495–1583）は base を最初に `loadState` で全量復元してから delta を順次適用する。base ロード時点の live rdram は現在の先行フレーム状態であり、直前の base と一致する保証がない。したがって「dirty ページのみ上書き」は base 間差分では成立せず、`PS2X_PAGE_DIFF_BASE` の決定論崩壊（§6.155）はこの契約違反が主因と判定する。shadow バッファ方式（save 時に 32MB 二重コピー＋ロード時に全ページ比較）も比較コストが memcpy と同程度で利得がない。

実装可能な候補は **診断のみ**（挙動不変）に限定する:

1. `PS2X_LOAD_BASE_DIFF_PROBE`（既定 OFF・cached bool・`loadState` の full 経路のみ）: full memcpy の直前に、live rdram と `in.rdram` を 4KB ページ単位で `memcmp` し、相違ページ数・率・memcmp 所要時間・memcpy 所要時間を `[load-base-diff-probe]` でログする。書き込みは従来どおり全量 memcpy（probe は観測のみ）。
2. 診断 run: `pagediff-remeasure-off-114` と同レシピで probe ON のみ差し替え、base n≥30／seat を確保して相違率を実測する。
3. 判定: 相違率が 90% 超なら page 単位の部分上書きは原理的に無効と確定し、load 削減は delta チェーン側（`loadStateDelta` の remainder スキップ既存機構）と save 側に集中する。90% 未満でも live==直前 base の不変条件がないため、部分上書き実装は行わず、相違ページが「直近の delta 適用で書き換えられたページ集合」と一致するか別途検証するまで保留する。

検証: dev precheck → judge → probe ON の診断 run（決定論は probe 不在時の同レシピ verify で担保・probe は read-only）→ 相違率の記録。

## 診断結果（2026-12-23・§6.179）

probe judge PASS（nested `566b9ee`・generated `c2020f65…`・09:38 JST）→ 診断 run `load_base_diff_probe_run` exit 0 完了（10:18:27 JST・`summary.txt` 1,357,318B・集計 `docs/ai/tmp/aggregate_load_probe.py`）。

- 相違率: seat 1（n=7,526）mean 0.0004・median 0.0004・p95 0.0005・max 0.1675；seat 2（n=7,545）mean 0.0005・median 0.0004・p95 0.0005・max 0.4272。**計 15,071 loads の全件が <50%**（≥50% は 0 件、≥5% は 4 件のみ）。differ ページ median 3・p95 4。
- 比較コスト: memcmp_us mean 4,138µs 対 memcpy_us mean 2,819µs。**memcmp ≥ memcpy が 14,772/15,071（98.0%）**。

判定: 分岐表の <50% 分岐に入るが、共通条件（memcmp が memcpy と同オーダー以上なら相違率にかかわらず部分上書きは不採用）に該当するため、**全ページ走査型の部分上書きは不採用**。残る経路は帰属分析（相違ページ集合が直近の書き換えページ集合と一致するか）→ save 側 dirty リスト＋sanity check＋全量フォールバック型のみ。`memcpy_us` mean 2,819µs が load p50（~3,900µs）の大半を占めることも確認した。
