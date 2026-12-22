# 構造改善候補（step 内訳の実証に基づく寄与見積もり・2026-12-23 更新）

## 現行 step 内訳（fixed2・judge）

- step p50 4,183µs・avg 3,915µs（`unify-fixed-verify-114`）。
- exclusive 上位（`stage2-perfc-114`）: `sub_001E3480` 22.8/20.9%・`sub_001F7AD0` 12.9/14.8%・`sub_001F6290` 10.8/11.5%・`sub_002920A0` 9.5/9.6%・`sub_0021D6F0` 9.0/7.5%・`sub_00239440` 7.2/6.8%・`sub_0023C8A0` 5.5/4.7%・`sub_001FAFF0` 4.3/5.6%・`sub_00261470` 3.3/3.4%。
- depth 4 到達に必要な step 水準: model (a) ≤3,007µs／model (b) ≤2,227µs（`depth-budget-table.md`・load 3,900 実測）。depth 7: model (a) ≤1,764µs／model (b) ≤1,164µs。

## 生成物の実形状（寄与見積もりの前提）

- 関数冒頭は `switch (ctx->pc)` の re-entry goto テーブル、本文はラベル付きブロックの fallthrough／`goto`。ブロック内遷移は既に goto であり、**block chaining（ブロック統合）は fallthrough 化の余地がほぼなく、寄与は <1% と評価する**（旧見積もり −5〜−15% は根拠なしとして撤回）。
- ブロックごとのコストは `eeCheckpointDue(32)` と `isStopRequested` の呼び出しが支配的だが、`checkpointDue` はゲストサイクル計上・IOP flush 判定・アトミック読み取りを含む実処理で削減不可（IOP flush は既に 2,048 サイクルバッチ済み）。
- 残る構造的コストは (1) `ctx->gpr[]` のメモリ読み書き（stage 2 影化が対象）、(2) 生成関数間の direct call（`sub_001F7AD0` は 144・`sub_001FAFF0` は 768・各呼び出しで ctx スピル／再ロード）、(3) `dispatchGuestBranch` のテーブル遷移。

## 候補（寄与見積もり付き）

| 候補 | 機構 | 寄与見積もり | リスク |
|---|---|---|---|
| stage 2 影化の積み上げ（次点 4 件＋予備 2 件） | GPR 保持をレジスタ影へ（`stage2-injection-plan.md`） | step −100〜−400µs（4 件積み上げ・実測で確定） | 小関数への適用は悪化事例あり（`sub_001F6290` 棄却）・1 件ずつ実測判定 |
| hot leaf の direct-call インライン化 | 頻出の小関数を呼び出し元へ展開し ctx スピルを回避 | step −1〜−3%（推定・未実測） | 生成器側の変更・等価性差分ゲート必須・jump-in 欠落系統の再発リスク。次点候補の実測後に再評価 |
| `dispatchGuestBranch` の直接呼び出し化 | 頻出の dispatch 遷移を direct call 化 | step −1〜−3%（推定・未実測） | jump-in 欠落系統の再発リスク・runtime 証拠必須 |
| block chaining（ブロック統合） | fallthrough 化 | **<1%（評価により見送り）** | 形状上余地なし |

## depth への差

- 構造改善（stage 2 積み上げ＋direct-call インライン化の仮説値）でも depth 4 の model (a) 残差 −1,176µs を単独では埋めない見込み。save 削減（iop delta 投入中・scheduler 設計済み）と load 診断（`PS2X_LOAD_BASE_DIFF_PROBE`）の組み合わせが前提。
- 優先順位（推奨は本記録の明示）: stage 2 積み上げ → save 削減 → direct-call インライン化の実証（静的証拠が揃った場合のみ）。
