# 測定契約（pilot 判定の統一基準・2026-12-23）

生成器レベル pilot（A 現行／B 常駐＋PC ローカル／C B＋ホット direct call 連結）の判定で用いる測定範囲と基準を固定する。主戦略の切り替え: `decisions/2026-12-23-strategy-pivot-localized-state.md`。

## 理論モデルと rollback harness 実測の範囲の違い

| 観点 | 理論モデル（§6.81） | rollback harness 実測（`tools/rollback_gate/run_rb_harness_114.ps1`） |
|---|---|---|
| 式 | model (a): `(D+1) × (step + save) ≤ 16,670µs`／model (b): `load + (D+1) × (step + save) ≤ 16,670µs` | `step()` 呼び出し 1 回の実行時間（step 本体＋save を含む burst）を depth 別に計測し p50/p95 を出す |
| 計測範囲 | 1 フレームの理論予算（step・save・load の単価を掛けて評価） | 実フレーム実行: `step()` 内の guest 実行＋save（delta/full）＋チェックサム処理を含む実測 |
| save の扱い | 加重平均 1 値（194µs・iop delta ON）で単価化 | delta save と full save が混在する burst を直接計測（full save を含む/含まない burst は分離が必要） |
| load の扱い | model (b) のみ load 単価（3,900µs）で加算 | harness は load を step burst の外で計測しない（depth の burst には load が含まれない） |
| 比較対象 | depth 到達の理論判定 | 構成 A/B/C の相対比較（同レシピ・同 judge レシピのみ有効） |

比較は「理論モデルで depth が届くか」と「harness burst が改善したか」を混同しない。pilot の合格判定は harness burst の相対比較で行い、depth 到達の理論判定は `depth-budget-table.md` で別途行う。

## 判定は p50 だけでなく p95 と burst 実測で行う

- **p50**: 構成 A/B/C の中央値で主要判定。
- **p95**: 悪化があれば不合格（p95 は burst の尾を表す）。
- **burst（depth 4/8）**: depth 1 のみ改善しても合格にしない。depth 4 と depth 8 の burst p50 が同方向（改善）であることを確認する。
- **再測**: 合格判定は 1 回の測定で確定しない。再測で同方向の改善が再現することを確認する。
- **step 比較の権威**: verify の step p50 はメニュー支配で比較不能。harness burst が権威（`stage2-conversion-verification.md`）。

## save は full save を含む burst と含まない burst を分離する

- 加重平均 194µs（iop delta ON・delta 96〜102µs／full 3,233〜3,641µs）は単価としての近似であり、常に使える前提にしない。
- burst 測定では full save が入ったフレームと delta のみで構成されるフレームを分離して報告する（`save-breakdown` の `saveFull`／`saveDelta` 内訳を参照）。
- pilot の合格判定では、save の構成（full save の頻度）が構成 A/B/C で変わっていないことを確認する（save 側の変更がない構成同士の比較では save 内訳が同一であることを前提条件とする）。

## 合格基準（生成器レベル pilot）

- step p50 で **400〜500µs 以上削減**（または **10% 以上**）。
- p95 悪化なし。
- depth 4／8 の burst でも同方向（改善）。
- 再測で再現すること。
- 100µs 未満の改善、p95／burst 悪化、spill 相殺（shadow の利得が spill/reload で相殺される）は中止条件。

## 比較対象の統一

- A/B/C は同一の judge レシピ（`unified-release-ltcg-judge-114`）・同一の harness レシピ（`rb-harness-114`／`rb-harness-full-114`）・同一の verify レシピで測る。dev exe での性能比較は禁止。
- 構成間の差は pilot 対象領域の変換のみとし、env・入力スクリプト・フレーム数（1200）を固定する。
- 測定結果は構成別に task ファイルへ記録し、ベースライン（構成 A）の値を pilot 判定分岐文書に明記する。
- **測定分離**: B 構成は 2 関数を個別に測定してから合成する（1 件ずつ投入・判定し、両方の効果を確認してから C 構成へ進む）。A／B は同条件で交互測定し、p50 差のばらつきも評価する。
- **judge 枠の見積もり**: 通常 7〜8 回＋予備 1〜2 回。
