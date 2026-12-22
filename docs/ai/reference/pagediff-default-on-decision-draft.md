# page-diff base default-ON 判断草案（判断自体は再測後・2026-12-22）

## 現状

- `PS2X_PAGE_DIFF_BASE` は既定 OFF（env ゲート）。page-diff base は half の base を dirty ページのみに書き込む仕組み（nested `ce62ae4`）。
- judge `pagediff_judge_ce62ae4`（generated `d3641cfe`・flagcheck PASS）で OFF／ON 両方とも決定論 PASS（2 attempts × 6,500 frames・mismatch=0）。ただし load サンプルが稀で効果未証明: OFF load p50 4,278–6,156µs（n=3–25）／ON 5,060–9,655µs（n=4–25）。

## 既存の根拠

- dirty fraction は §6.100 で median 0.0355（n=817・p90 0.0375・max 0.5570 は初回 anchor 区間のみ）で gate <0.35 を通過。期待削減は `(1 − 2×0.0355) × 2.9ms ≈ 2.7ms`／base load。
- load 分布（judge・N=60＋BASE_DELTA anchor 32）: base avg ~2,918µs／delta avg ~112µs。支配項は `PS2Runtime::loadState` の 32MB rdram 全量 `memcpy`。
- §6.109 の未証明の原因は 3 層（loopback 低遅延・入力周期性・計測窓）で、再測レシピは `docs/ai/reference/pagediff-load-remeasure-design.md` に固定済み。

## 再測（投入準備済み・§6.117／§6.120）

- `pagediff-remeasure-off-114` → `pagediff-remeasure-on-114`（同レシピ・交互入力・frame delay 0・BASE_INTERVAL 10・LOAD_PROF・target 24,000）。
- 合格条件: load n≥100・base n≥30／seat・ON の base avg／load p50 が OFF より有意に低い（avg＋n を併記・p50 単独で判断しない）・seat 間 mismatch=0・`verify_battle_established.py` PASS。
- 効果が load p50 で ~1ms 未満なら既定 OFF のまま次工程へ。

## 戻し方

- 既定化しても `PS2X_PAGE_DIFF_BASE=0` で即時 OFF に戻せる（env ゲート・起動時確定）。生成物差し替えは不要。
- 再測で ON が悪化した場合も env 既定 OFF のまま保持し、原因を `decisions/` に記録する。

## 再測結果の置き場

- Off/On 比較表: 本文書末尾の「再測結果（記入待ち）」節に記入。
- 詳細実測: `docs/ai/tasks/2026-12-19-native-first-audit-replan-step-reduction.md`（§6.13x）。
- 現在地: `docs/ai/current-task.tsv`（`task_manager` 経由のみ更新）。
- 判定（既定化／維持）の記録: `docs/ai/decisions/`（ユーザー判断後）。

## selfcheck

- Off/On ともに `verify_battle_established.py` PASS・`checksum_seat_compare.py` mismatch=0・loop end frames=24,000 を確認してから比較する。
- load n≥100・base n≥30／seat を満たさない場合は再測（合格条件未達として既定化しない）。

## 決めない場合に止まるもの

- 既定 OFF のまま page-diff 既定化を保留し、stage 2 変換と save 削減候補の評価を続ける（既定化の保留は性能目標の延期ではない）。
- 再測で ON が悪化した場合は `decisions/` に原因を記録し、既定 OFF を維持する。

## 再測結果（記入待ち）

| 指標 | Off | On |
|---|---|---|
| load n／seat | 11,634 / 11,728 | 9,964 / 10,172 |
| base n／seat | 11,011 / 11,081 | 9,679 / 9,869 |
| base avg（µs） | 3,475 / 3,453 | 3,385 / 3,354 |
| load p50（µs） | 3,923 / 3,894 | 4,629 / 4,524 |
| seat mismatch | 212 / 18,502 | 18,236 / 18,502 |
| battle 成立 | PASS（両 seat `inBattle=1`） | PASS（両 seat `inBattle=1`・loop end 24,000） |

## 判定表（Off/On 比較）

| # | 判定項目 | 合格条件 | 不合格時の扱い |
|---|---|---|---|
| 1 | サンプル数 | load n≥100・base n≥30／seat | 再測（既定化しない） |
| 2 | load p50 | ON が OFF より低い（avg＋n を併記・p50 単独で判断しない） | 効果未証明として既定 OFF 維持 |
| 3 | base avg | ON が OFF より有意に低い | 効果未証明として既定 OFF 維持 |
| 4 | selfcheck | `verify_battle_established.py` PASS・loop end frames=24,000 | 再測（原因を記録） |
| 5 | 決定論 | `checksum_seat_compare.py` seat mismatch=0 | 既定化せず原因分類 |
| 6 | 効果の大きさ | load p50 で ~1ms 以上の改善 | ~1ms 未満なら既定 OFF 維持が既定案 |

全項目 PASS の場合のみ既定化をユーザー判断に上げる。

## On 完了時の判定手順（実行順固定）

1. On の両 seat で loop end frames=24,000・`inBattle=1` を確認（`analyze_timing.py` で load p50・base avg を取得）。
2. `verify_battle_established.py` で battle 成立ゲート PASS を確認。
3. `checksum_seat_compare.py` で seat mismatch=0 を確認。
4. 本表の On 列を記入し、判定表（6 項目）を逐一評価する。
5. 判定結果を task ファイルに §6.15x として記録し、既定化の場合はユーザー判断を仰ぐ（既定 OFF 維持ならその旨を記録して次工程へ）。

## 判定（2026-12-22・§6.155）

**既定 OFF 維持。** 判定表の評価: 1. サンプル数 PASS・2. load p50 **FAIL**（On 4,629/4,524 が Off 3,923/3,894 より悪化）・3. base avg PASS（3,385/3,354 が僅かに改善）・4. selfcheck PASS（loop end 24,000・`inBattle=1`）・5. 決定論 **FAIL**（On 18,236/18,502 mismatch・frame 266 から持続的乖離。Off は 212 件の間欠的乖離のみ）・6. 効果の大きさ FAIL（改善なし・むしろ悪化）。

原因分類: `PS2X_PAGE_DIFF_BASE=1` の base load 経路（dirty ページのみ書き込み）が rdram 状態を不整合にし、持続的な決定論崩壊を引き起こす疑いが強い。既定化しない。原因の特定（dirty ページ判定の取りこぼしか、load 順序か）は別タスクとして残す。
