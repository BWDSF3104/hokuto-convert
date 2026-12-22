# GPR ctx トラフィック削減候補（step 内訳の実証・2026-12-23）

## 実測内訳（`docs/ai/tmp/gpr_traffic_analysis.py`・live `8f37a60d…`）

- scalar GPR アクセス: **688,503**（`GPR_U32` 249,573・`GPR_U64` 178,618・`SET_GPR_S32` 129,092・`SET_GPR_U64` 76,623）対 vector: **20,747**（`GPR_VEC` 10,406・`SET_GPR_VEC` 10,341）＝ **scalar:vec = 33:1**。
- `ctx->pc` 書き込み: **612,564 箇所**（命令ごとに pc を更新）。
- レジスタは `__m128i r[32]` 単位で保持され、`GPR_U32`/`GPR_U64` は lane 抽出（`PS2_EXTRACT_EPI32_0` 等）— 1 レジスタ = 1 つの `__m128i` ロード/ストアであり、隣接レジスタのベクトル化余地は構造上ほぼない。
- scalar 最多関数: `sub_0015DB10` 29,257・`sub_00270A50` 10,716・`sub_001FAFF0` 9,000（stage 2 影化未適用・direct 768）。

## 支配項の特定

1. **ctx メモリ往復**（scalar アクセスの実コスト）: shadow 変換でレジスタファイルをローカル `__m128i shadow[32]` に保持し、境界でのみ spill/load する（stage 1/2 の主経路・実証済み）。
2. **呼び出し境界の spill/reload**: direct call 35,054 箇所の前後に shadow 変換済み関数は spill/load を挟む。leaf インライン化（`direct-call-inlining-design.md`）が対象。
3. **`ctx->pc` の毎命令更新**: 612,564 箇所。pc は re-entry switch の入力であり、ブロック境界でのみ同期すれば等価になる可能性があるが、dispatch/checkpoint/return での取りこぼしが決定論崩壊につながるため高リスク。

## 候補ごとの寄与見積もりと検証手順

| 候補 | 支配項 | 寄与見積もり | 検証手順 | リスク |
|---|---|---|---|---|
| stage 2 影化の積み上げ（次点 4 件＋予備 2 件） | (1) | step −100〜−400µs（4 件積み上げ・実測確定） | `stage2-injection-plan.md` の固定ゲート順序 | 小関数への適用は悪化事例あり（`sub_001F6290` 棄却） |
| hot leaf の direct-call インライン化 | (2) | step −100〜−400µs（上位 7 leaf 積み上げ・推定） | `direct-call-inlining-design.md` の診断 run | 生成器側恒久化なし・shadow 呼び出し元は 2 件目以降 |
| pc ローカル保持（pc-shadow） | (3) | step −1〜−3%（推定・未実測） | 設計は `gpr-pc-shadow-design.md`（同期点規則・pilot `sub_002ACB20` staging PASS・drift 0）。ブロック境界同期のみ案は静的証拠で棄却済み（pc は関数内部の条件判定からも読まれる） | 同期点漏れ＝決定論崩壊。pilot 通過をもって全関数安全とはしない |
| scalar→vector 変換 | — | **見送り（構造上余地なし）** | — | レジスタ単位が既に `__m128i` のため |

## 優先順位

stage 2 積み上げ → leaf インライン化の実証 → pc ローカル保持の静的証拠収集。scalar→vector は候補から除外する。
