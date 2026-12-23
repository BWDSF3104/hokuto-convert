# load 診断 probe 結果分岐（2026-12-23・結果記録済み §6.179）

前提: `PS2X_LOAD_BASE_DIFF_PROBE` は挙動不変の診断のみ（`load-reduction-alternative-design.md`・`load-base-diff-probe-procedure.md`）。適用脚本は anchor チェック PASS・挙動不変修正済み、ラッパー `load_base_diff_probe_114.ps1` と profile `load-base-diff-probe-114` は .114 配置済み。適用は pc-shadow pilot judge 判定後（iop delta 既定 ON 判定は §6.174 で完了済み）。

## 測定

- レシピ: `pagediff-remeasure-off-114` と同レシピ（2-seat・alternating scripts・StateLoadAt 4400・target 24000・`PS2X_LOAD_BASE_DIFF_PROBE=1`・`PS2X_PAGE_DIFF_BASE=0`）。probe 行 ≥30/seat を fail-fast。
- 収集: `[load-base-diff-probe]` 行（pages=8192・differ・fraction・memcmp_us・memcpy_us）を seat 別に集計。決定論は probe 不在時の同レシピ verify で担保する（probe は read-only）。

## 結果分岐

| 相違率（differ/pages の平均） | 判定 | 次手 |
|---|---|---|
| ≥ 90% | page 単位の部分上書きは原理的に無効と確定。base load は全量 memcpy のまま | load 削減は delta チェーン側（`loadStateDelta` の remainder スキップ既存機構）に集中。base 部分上書きは追跡しない。depth 4 model (b) は step 削減のみで取りに行く |
| 50〜90% | 部分上書きの理論利得はあるが、live==直前 base の不変条件がないため実装しない | 帰属分析: 相違ページ集合が「直近の delta 適用で書き換えられたページ集合」と一致するか検証するまで保留。一致しなければ ≥90% と同扱い |
| < 50% | 部分上書きの設計に入る資格を得る | 帰属分析（相違ページの帰属特定）→ 設計（sanity check＋全量フォールバック必須・`PS2X_LOAD_DELTA_PAGES` 既定 OFF）→ dev precheck → judge → harness → verify → load 実測の固定順序 |

共通条件: memcmp_us が memcpy_us と同オーダー以上なら、相違率にかかわらず部分上書きは不採用（比較コストが利得を食い潰す）。測定結果は `load-reduction-alternative-design.md` と task ファイルに記録する。既定化は別途ユーザー判断。

## 測定結果（2026-12-23・§6.179）

計 15,071 loads（seat 1 n=7,526・seat 2 n=7,545）: 相違率 mean 0.0005・median 0.0004・p95 0.0005・max 0.4272・**全件 <50%**。memcmp_us mean 4,138µs 対 memcpy_us mean 2,819µs・memcmp ≥ memcpy が 98.0%。

適用: <50% 分岐に入るが、共通条件（memcmp が memcpy と同オーダー以上なら相違率にかかわらず不採用）に該当し、**全ページ走査型の部分上書きは不採用**。次手は帰属分析 → save 側 dirty リスト＋sanity check＋全量フォールバック型のみ（詳細: `load-reduction-alternative-design.md` の「診断結果」節）。

## load 削減の次手候補（probe 結果によらず準備できるもの）

1. **delta チェーン側の remainder スキップ既存機構の確認**: `loadStateDelta` が既に remainder スキップを持つことを前提に、base 間 delta の適用コストが load p50 の残り支配項でないか、probe 測定と並行して既存ログで確認する（新規実装なし）。
2. **base load の memcpy 呼び出し自体の計測**: probe の `memcpy_us` が base avg（~3.4ms）の大半を占めるか確認する。占めなければ memcpy 置換（例: ページ単位コピー）では効かないと確定し、削減対象を restoreStateExceptRdram 側に移す。
3. **BASE_INTERVAL の感度**: base 間 delta の長さは `PS2X_GGPO_BASE_INTERVAL`（既定 60）で決まる。load 頻度への影響は既存測定で把握済みのため、新規実験は probe 結果の帰属分析が示唆した場合のみ。
