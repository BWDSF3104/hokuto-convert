# depth 残差の見通し（インライン化「効果なし」判定後・2026-12-23）

現行実測（live `c2020f65…`・nested `e69dd7d`）: step 4,183µs・save 194µs（iop delta 既定 ON）・load 3,900µs。depth 4 model (a) 残差 −1,043µs（−24.9%）、model (b) 残差 −1,823µs（−43.6%）。算出: `depth-budget-table.md`・`depth_recalc.py`。

本書の寄与値はすべて**上限見積もり**であり、確定値ではない。根拠は既存記録の実測値のみ。

## インライン化の実測結果（§6.177）

インライン化 1 件目（`sub_0020D340` → `sub_001EA620`・834 sites）は harness delta d1 −2.45%・d8 −1.54%、full d1 −0.4%・d8 +0.12% で、モード間で一貫しない。**効果なし**と判定し、残り 7 件は投入停止。呼び出し除去の寄与は実測上ノイズ内である。

## 残候補の上限合算（depth 4・model (a) 残差 −1,043µs に対して）

| 候補 | 上限寄与（depth 4 合計） | 根拠（実測・既存記録） | 状態 |
|---|---|---|---|
| pc-shadow 全件（5 件） | −300µs（上限・楽観） | 静的消去数 2,293〜13,643 アクセス/関数・sync 比率 0.5〜44.3%。実測 step 効果は pilot 判定待ち | pilot judge 進行中 |
| stage 2 予備（`sub_001E3480`／`sub_002920A0`） | −10µs（上限） | 本体小（reads 29/17・writes 15/7）。stage 2 採用 5 件は harness burst 等価で step 改善未測定 | staging 済み |
| scheduler delta | −15µs（上限） | −1〜−3µs/save（構造的コンテナのみ・threads 等は常時キャプチャ） | 準備完了 |
| `vuInterpreter` dirty ゲート | −115µs（上限・実現見込みなし） | remainder 内訳 22〜23µs/save（save-breakdown・既定 ON）。バトル中 dirty が常時 true の見込みで効果 0 の可能性が高い | 保留 |
| load 診断 probe | 0（診断のみ） | 帰属分析前は部分上書きの利得を認めない（page-diff は §6.155 で load 悪化＋決定論崩壊） | 準備完了 |

**上限合算**: pc-shadow −300 + 予備 −10 + scheduler −15 = **−325µs**（`vuInterpreter` の上限 −115µs を加えても **−440µs**）。depth 4 model (a) 残差 −1,043µs に対して **不足分は約 −600〜−720µs**。model (b) 残差 −1,823µs に対しては load 削減なしでは到達しない。

## 結論

- 現行候補群（pc-shadow・stage 2 予備・scheduler delta・`vuInterpreter` ゲート）では depth 4 model (a) にも届かない見込み。**不足分約 −600〜−720µs は構造改善の次の段位**（生成器側恒久化・hot cluster のレジスタ保持拡張・load 帰属分析に基づく部分上書き設計）が要る。
- 目標水準は下げない。候補の実測が上限を下回れば、不足分はさらに大きくなる。

## 次の構造改善候補（既存記録で未着手・前提条件が揃っているもの）

| # | 候補 | 前提条件 | 期待寄与の根拠（上限・未実測） | 停止条件 |
|---:|---|---|---|---|
| 1 | pc-shadow 次点群（`1d64b0`/`1e5ac0`/`15db10`/`1faff0`） | pilot（`sub_002ACB20`）判定 PASS | 静的消去 2,293〜13,643・sync 比率 12.6〜44.3% | pilot 効果なし／回帰で停止。`15db10` は sync 比率 44.3% で最後寄り |
| 2 | stage 2 予備（`sub_001E3480`／`sub_002920A0`） | pc-shadow pilot 判定完了 | 数 µs（本体小） | harness/verify FAIL・step 悪化で取り消し |
| 3 | scheduler delta | pc-shadow pilot 判定完了 | −1〜−3µs/save（天井が低い） | save-breakdown で改善不能なら不採用（合格基準 (d)） |
| 4 | load 診断 probe | pc-shadow pilot 判定完了 | 診断のみ（0）。帰属分析で部分上書きの設計資格を得るか判定 | 相違率 ≥90% なら部分上書きは原理的に無効と確定 |
| 5 | hot cluster の GPR shadow 拡張（`sub_0015DB10` 29,257・`sub_00270A50` 10,716・`sub_001FAFF0` 9,000・`sub_0016EAD0` 6,091 scalar アクセス） | spill 監査・preconvert のゲート整備済み（`stage2_preconvert_check.ps1`） | 未実測。stage 2 採用 5 件は harness 等価だったため、効果は関数ごとに実測判定 | spill 監査 PASS だけでは採用しない（`sub_001F6290` 棄却の教訓）。harness/verify FAIL・step 悪化で取り消し |
| 6 | 生成器側恒久化（pc-shadow・インライン化の生成器組み込み） | pilot／インライン化の実測効果が確認できること | 未実測。生成物レベルの 1 件ずつ投入の限界を解消する段位 | 実測効果が出なければ着手しない |

## 2 件の設計（hot cluster GPR shadow 拡張／生成器側恒久化）の優先順位

- **1 位: hot cluster GPR shadow 拡張**（`hot-cluster-gpr-shadow-design.md`）。理由: 既存脚本の流用で着手コストが最も低く、pilot（`sub_00270A50`）の試験変換で監査 PASS を確認済み。生成器変更なしで 1 件ずつ判定できるため、回帰時の取り消しが 1 part に閉じる。
- **2 位: 生成器側恒久化**（`generator-permanentization-design.md`）。理由: 全関数一括変更で回帰の切り分けが重く、着手条件として pc-shadow pilot の実測効果が前提。価値は運用コストの解消と網羅適用の累積効果にあり、depth 残差 −600〜−720µs の不足分を単独で埋めるとは言えない。1 位の実測結果（pilot で改善が出るか）を見てから着手条件を再判定する。

## 前提条件が揃っていない候補（着手しない）

- **`vuInterpreter` dirty ゲート**: dirty 発生頻度の実測がない（バトル中常時 true の見込み）。頻度測定が前提。
- **load 部分上書き実装**: 相違ページの帰属分析（probe 結果）がない。`PS2X_PAGE_DIFF_BASE` の失敗（§6.155）とチェーン契約の再確認により、診断なしの実装はしない。
- **checkpoint 最適化**: `advanceEeTimers` skip は無効実測で revert 済み・粒度変更は呼び出し回数を減らさない（2026-12-16 deep decomposition）。機構解析済みで新規候補ではない。
- **PGO**: BLOCKED（§6.94・計装 exe 即死）。再検証しない。
