# 構造改善候補（現行 step 内訳に基づく寄与見積もり・2026-12-23）

## 現行 step 内訳（fixed2・judge）

- step p50 4,183µs・avg 3,915µs（`unify-fixed-verify-114`）。
- exclusive 上位（`stage2-perfc-114`）: `sub_001E3480` 22.8/20.9%・`sub_001F7AD0` 12.9/14.8%・`sub_001F6290` 10.8/11.5%・`sub_002920A0` 9.5/9.6%・`sub_0021D6F0` 9.0/7.5%・`sub_00239440` 7.2/6.8%・`sub_0023C8A0` 5.5/4.7%・`sub_001FAFF0` 4.3/5.6%・`sub_00261470` 3.3/3.4%。
- depth 7 到達に必要な step 水準: model (a) ≤1,764µs／model (b) ≤1,164µs（`depth-budget-table.md`）。現行 4,183µs から −2,419µs（model a）／−3,019µs（model b）の削減が必要。

## 候補（寄与見積もり付き）

| 候補 | 機構 | 寄与見積もり | リスク |
|---|---|---|---|
| block chaining（基本ブロック間 direct call の削減） | 同一関数内のブロック遷移を direct call から goto／インライン化へ | step −5〜−15%（−200〜−600µs） | 生成器側の変更・等価性差分ゲート必須 |
| dispatchGuestBranch の直接呼び出し化 | 頻出の dispatch 遷移を direct call 化 | step −3〜−8%（−120〜−330µs） | jump-in 欠落系統の再発リスク・runtime 証拠必須 |
| 影化の全面展開（条件付き） | GPR 保持の全面化（§3 の条件を満たす関数のみ） | step −2〜−5%（−80〜−200µs） | 小関数への適用は悪化事例あり（`sub_001F6290` 棄却） |

## depth 7 との差

- 構造改善の合計見込み（−320〜−1,130µs）でも depth 7 の model (a) 残差 −2,419µs を単独では埋めない。load 削減（page-diff 代替方式）と save 削減（iop delta 等）の組み合わせが前提。
- 優先順位は寄与／リスク比で block chaining → dispatch 直接化 → 条件付き影化の順を推奨する（推奨は本記録の明示であり、候補の並び順ではない）。
