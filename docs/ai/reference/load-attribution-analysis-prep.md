# load 帰属分析の準備（2026-12-23・診断 probe 結果待ち・設計のみ）

前提: `PS2X_LOAD_BASE_DIFF_PROBE` の測定（`load-base-diff-probe-procedure.md`・`load-probe-result-branches.md`）が完了し、相違率が 50〜90% または <50% の分岐に入った場合に実施する。相違率 ≥90% の場合は帰属分析は不要（部分上書きは原理的に無効と確定）。

## 前提条件（部分上書き設計に入る前に全て満たすこと）

1. probe 測定で base n≥30／seat を確保し、相違率の平均と seat 間のばらつきを記録したこと。
2. memcmp_us が memcpy_us より十分小さいこと（同オーダー以上なら比較コストが利得を食い潰すため不採用・`load-probe-result-branches.md` の共通条件）。
3. 帰属分析（下記）で相違ページ集合が「直近の delta 適用で書き換えられたページ集合」と一致すること（一致しなければ ≥90% と同扱い）。
4. `PS2X_PAGE_DIFF_BASE` の失敗要因（チェーン契約違反: base ロード時点の live rdram は先行フレーム状態）が解消されていること。部分上書きは「anchor の内容を検証済みの dirty リストで部分上書きする」方式に限定し、load 時に live との差分で書き込む方式は採用しない（`load-reduction-alternative-design.md`）。

## 帰属分析の手順（追加計測）

1. **delta 適用ページ集合の記録**: `loadStateDelta` が適用するページ集合を `[load-delta-pages]` ログで記録する（probe と同レシピ・2-seat・target 24000・`PS2X_LOAD_BASE_DIFF_PROBE=1` と併用）。新規実装はログ追加のみで、書き込み挙動は変えない（既定 OFF の env ゲートで制御）。
2. **一致率の算出**: base ロード直前の probe 相違ページ集合と、直近の delta 適用ページ集合の重なり率（Jaccard）を seat 別・base 別に集計する。重なり率が 90% 未満なら帰属は不成立と判定し、部分上書きは設計しない。
3. **支配項の確認**: probe の `memcpy_us` が base avg（~3.4ms）の大半を占めるか確認する。占めなければ memcpy 置換では効かず、削減対象は `restoreStateExceptRdram` 側に移る。

## 部分上書き設計の前提（帰属が成立した場合のみ）

- 新 env `PS2X_LOAD_DELTA_PAGES`（既定 OFF・cached bool）。ON のときのみ delta エントリで部分上書きを使い、full/base エントリは従来どおり全量保持。
- delta リストのページ範囲を anchor の実内容と照合する sanity check（不一致時は全量コピーへフォールバック）。フォールバック発火頻度をログで計測する。
- 検証順序は固定: dev precheck → judge → harness 両モード → 2-seat verify → `pagediff-remeasure-off-114`／`-on-114` と同レシピの load 実測で base avg／load p50 の改善を確認。
- 決定論 FAIL 時は即時 OFF に戻し、原因を分類してから再開する。既定化は別途ユーザー判断。

## 判定基準

| 帰属分析の結果 | 判定 |
|---|---|
| 重なり率 ≥90%・memcpy_us 支配・memcmp_us ≪ memcpy_us | 部分上書きの設計に入る資格あり |
| 重なり率 <90% または memcmp_us ≧ memcpy_us | 部分上書きは不採用。load 削減は delta チェーン側（`loadStateDelta` の remainder スキップ既存機構）に集中 |
| probe 相違率 ≥90% | 帰属分析自体を行わない（部分上書きは原理的に無効） |

## 記録先

- 帰属分析の結果は `load-reduction-alternative-design.md` と task ファイルに記録する。
- 部分上書きの設計が始まった場合は `load-partial-overwrite-design.md` を新規作成する（本書は準備段階のみ）。
