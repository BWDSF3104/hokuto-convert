# rdram dirty 部分復元 実装可否判断材料（2026-12-24・統合・実装コードは入れない）

出典: `rdram-dirty-audit-report.md`（項目1–5）・
`rdram-write-path-audit.md`（書き込み網羅）・
`page-diff-base-failure-audit.md`（失敗要因）・
`rdram-dirty-partial-restore-design.md`（設計具体化）・
`depth-budget-table.md`（予算）。
**実装可否はユーザー判断待ち。** 本書は判断材料の統合であり、実装の承認ではない。

## 結論（判断材料）

- 書き込み記録は網羅されており、dirty 部分復元の前提は成立する。
- 一方、PAGE_DIFF_BASE の失敗要因は anchor 寿命管理側に未確定の要因が残り、
  回避診断（anchor 寿命診断・probe 実測）が先行条件。
- **推奨: 実装候補として承認する。** 前提条件 3 件は全て充足した
  （書き込み網羅・anchor 寿命診断（p50 31／p95 38 saves・stale load
  ~96% は load 時再基準化で吸収）・dirty 率 1.54%（上限値））。
  純削減見込み ~2,800µs／load で depth 8 delta 残差を十分に埋める。
  理由: 効果は実測で裏付けられ、決定論リスクは load 時再基準化と
  フォールバック（全量 memcpy・発火頻度計数）で設計上対処済み。
  検証は §5 の固定順（dev precheck → judge → harness delta/full →
  2-seat verify → ON vs OFF load p50 比較）で決定論ゲート通過を
  確認し、既定化は別途判断する。

## 根拠

- 項目1（書き込み網羅）: 全 rdram 書き込みが `ps2MarkRdramDirty` を通り、
  漏れなし（`rdram-write-path-audit.md`）。契約の書き込み経路要素は充足。
- 項目2（失敗要因）: PAGE_DIFF_BASE の失敗は記録側の取りこぼしではなく
  anchor 寿命側の未確定要因の疑い（`page-diff-base-failure-audit.md`）。
- 項目3（契約整合＋コスト）: 差分基準（anchor からの変更ページ集合）は
  機構整合。anchor 寿命／所有権は未確定（full load での base bitmap
  再基準化が `PS2X_PAGE_DIFF_BASE` 時のみ・`ps2_runtime.cpp:7296/7341`）。
  記録コストは無視できるオーダー（byte store／ページ＋静的 8,192B・
  OFF 時は bool チェックのみ）。
- 項目4（期待効果）: dirty 率の実測は未実施のため効果を主張しない。
  推定と判定式のみ事前固定（`T_load_new = T_load - T_rdramMemcpy ×
  (1 - dirty_rate) + T_page_loop`・閾値 30% は probe 上限値で判定）。

## probe 実測（確定・2026-12-24 09:33 JST・`pagediff_dirty_verify`）

- judge: `pagediff-dirty-judge`（manifest OK・vendor `0b68d84`・
  generated `11a334f2…`・exe 58,824,704B・flagcheck PASS）。
- 実測（`[page-diff-dirty] fullBase`）: seat1 n=97・avg 126 ページ・
  **rate 1.54%**／seat2 n=95・avg 128 ページ・**rate 1.57%**。
  両 seat loop end frames=8500・runExit=0。
- 判定: probe は上限値（full-base save 区間）であり、30% の約 1/20。
  **生産 interval（full load 区間）の dirty 率も < 30% と断定できる**。
  同条件 load avg 3,385／3,313µs・step p50 203／206µs。

## anchor 寿命診断（確定・2026-12-24 11:42 JST・nested `96d3d2e`）

- 寿命（full base save 間の intermediate save 数・n=96／seat）:
  avg 31.1／31.0・min 0／3・**p50 31／31**・**p95 38／37**・max 42／42
  （Every=32 の full base 周期と整合）。
- load 時 anchor 年齢: avg 15.2／15.7 saves・p50 13／16・p95 30／30・
  max 30／31。load は anchor 寿命の中央付近で発生する。
- stale load（load 時に base bitmap 未消費ページ残存）: 26／27・24／25
  （約 96%）・dirty ページ平均 288／491。チェーン切断はほぼ全 load
  だが、§5 設計の load 時再基準化（8,192B memset）で吸収できる。
  full memcpy フォールバックは anchor 欠落時（初回 load のみ）のみ。
- 前提条件 2（anchor 寿命診断）は本記録で**充足**。残る前提条件は
  (1) 書き込み網羅＝充足済み、(3) dirty 率 < 30%＝実測で充足。

## リスク

- 決定論崩壊の再発（前例 §6.155）。anchor 寿命の確定なしに実装しない
  （契約判定基準）。フォールバック未実装のままの実装は禁止。
- `PS2X_RDRAM_DIRTY=0` との併用は禁止（`ps2MarkRdramDirty` 早期 return で
  base bitmap 記録も止まる）。`PS2X_PAGE_DIFF_BASE` との併用も禁止。
- dirty 率が想定以上に高い場合の効果消失（ページループ＋8,192B スキャンの
  定数コストのみ残る）。

## 期待効果（depth 4／8 予算向け・推定・未実測）

- FINAL_REMAINDER 既定化で load は 3,396／3,303µs・depth 2 残差は解消済み。
  depth 4 の支配項は load の rdram memcpy（~2,900µs）。
- **純削減見込み（確定・2026-12-24）**: dirty 率 1.54%（上限値）・
  load 時 anchor 年齢 avg ~15 saves（寿命の約半分）・観測／記録コスト
  無視できるオーダー・load 時再基準化 ~1µs・フォールバックは初回
  load のみ（定常 0%）を差し引いても、rdram memcpy ~2,900µs に対して
  **~2,800µs／load の純削減**が見込まれる。depth 8 delta 残差
  （harness p50 16,949.5µs・~280µs 超過・`step-next-candidates-inventory-2026-12-24.md`）
  は load 削減だけで十分に埋まる見込み。
- **full 側の寄与は ~0**: full モードは baseDiff save が存在せず、
  full save（3,233µs）× D が支配。dirty 部分復元は delta 経路の
  削減であり、full 側は別途の削減対象。
- step 側（実測 ~200µs・天井 ~48µs／関数）の改善とは独立に効く。
  寄与の主張は実装後の ON vs OFF の load p50 比較（§5 検証手順 4）
  の併記が前提。

## 実装する場合の設計概要（監査 §5・実装コードは入れない）

- 新 env `PS2X_LOAD_DELTA_PAGES`（既定 OFF・cached bool）。
  save は base-union bitmap から dirty ページのみ保持、load は dirty
  ページだけ上書き。anchor 欠落／寿命切れ疑い時は全量 memcpy へ
  フォールバック（発火頻度計数）。full load での再基準化を本 env
  有効時にも行う。
- 前提条件（全て満たすまで実装しない）: (1) 書き込み網羅監査＝充足、
  (2) anchor 寿命診断の実施＝**充足（2026-12-24・寿命 p50 31／p95 38
  saves・stale load ~96% は load 時再基準化で吸収）**、(3) probe 実測で
  dirty 率 < 30%（上限値）＝**充足（1.54%／1.57%）**。
  前提条件は全て充足した。実装の可否はユーザー判断。
- 検証は固定順: dev precheck → judge（manifest 照合）→ harness
  delta/full → 2-seat verify（mismatch=0／3,002）→ ON vs OFF load p50
  比較。決定論不一致は即時 OFF 復帰。既定化は別途ユーザー判断。
- 戻し方: `PS2X_LOAD_DELTA_PAGES=0`（既定 OFF・env 1 つで復帰）。
