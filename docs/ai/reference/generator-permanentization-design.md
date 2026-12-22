# 生成器側恒久化設計（pc-shadow／レジスタ保持を生成器に組み込む・2026-12-23・設計のみ・未着手）

現行の変換はすべて後段テキスト変換（`docs/ai/tmp/apply_gpr_shadow.py`・`apply_pc_shadow.py`・`inline_leaf.py`）で、生成物 17 parts を 1 件ずつ差し替える方式。生成器側恒久化はこれを生成器（`scratch/vendor_unified/PS2Recomp/ps2xRecomp`）の発行テンプレートに組み込み、全関数に一貫して発行する方式への移行である。

## 現行の後段変換との差分

| 観点 | 後段変換（現行） | 生成器側恒久化 |
|---|---|---|
| 適用単位 | 関数 1 件・staging コピー上で手作業 | 生成時に対象関数集合に自動適用 |
| liveness 計算 | `apply_gpr_shadow.py` のブロック後方伝播 | 生成器の CFG 構築時に直接計算 |
| pc 同期 | テキスト置換＋同期点挿入（`apply_pc_shadow.py`） | 発行時に `pc_local` を直接生成 |
| 再現性 | staging の aggregate を毎回再構築 | 生成器のバージョンで再現 |
| リスク | 1 件ずつ判定できる（回帰時の取り消しが 1 part） | 全関数一括変更（回帰時の切り分けが重い） |

## 生成器変更範囲（設計段階の見積もり）

1. **GPR shadow 発行**: `ps2xRecomp` の関数発行部に `shadow[32]` 宣言・`Ps2ShadowLoad`/`Ps2ShadowSpill` の発行・direct call 前の live-out マスク計算を追加。liveness は既存のブロック分割（ラベル境界）に依存するため、後段変換と同一の規則を生成器側に移植する。
2. **pc-shadow 発行**: entry switch 終了直後の `pc_local = ctx->pc`・全 `ctx->pc` の `pc_local` 置換・同期点（direct call・`runtime->*`（純クエリ除く）・`return`）の発行。
3. **対象関数集合**: 恒久化の初版は既存の採用実績がある関数（stage 2 採用 5 件・pc-shadow pilot・インライン化 1 件目）のみを対象リストで明示し、残りは後段変換のままにする（段階的移行）。
4. **生成物ヘッダ**: `ps2_runtime_macros.h` の shadow/pc-shadow ヘルパーは既存のまま流用（新規マクロは追加しない）。

## 等価性ゲートの通し方

- **全量再生成の差分検査**: 生成器変更後の全 17 parts を再生成し、現行 live（後段変換適用済み）と比較する。`generated_equiv_gate.py` のハードゲート（関数集合・stub 集合・re-entry case・noinline 数）＋ count drift の明示理由で差分を記録する。後段変換と生成器発行の差分は、発行順序・空白・コメントの差に限られることを目視＋差分統計で確認する。
- **段階移行のゲート**: 対象関数集合を 1 件ずつ追加し、各追加で `generated_equiv_gate`（現行 live 基準）→ smoke compile → dev precheck → judge → harness delta/full → 2-seat verify を通す（後段変換と同じ固定順序）。
- **決定論**: 既定 OFF の env ゲート（例: `PS2X_GENERATOR_SHADOW=0` で後段変換相当の発行に戻す）は設けず、対象関数集合が空のときは現行発行と同一になることを差分検査で担保する。既定化は別途ユーザー判断。

## 着手条件

- pc-shadow pilot（`sub_002ACB20`）の判定で効果が確認できること（実測改善）。効果なし／回帰の場合は恒久化に着手しない（後段変換の限界を解消する意味がなくなる）。
- インライン化の実測が「効果なし」（§6.177）だった経緯から、インライン化の生成器組み込みは pc-shadow の効果確認が前提。
- 生成器変更は nested repo（`scratch/vendor_unified/PS2Recomp`）の `ps2xRecomp` 側のみ。生成物は再生成して live へ差し替える。

## 停止条件

- 全量再生成で `generated_equiv_gate` のハードゲート違反（関数・stub・case・noinline の不一致）が 1 件でも出たら停止し、生成器変更を取り消す。
- 対象関数集合の追加で harness/verify が FAIL・決定論 mismatch・step 悪化（d1/d8 がベースライン比 +2% 超）のいずれかが出たら、その関数の対象リストからの除外＋後段変換への切り戻しで復旧し、恒久化の追加を停止する。
- 生成器変更が `ps2xRecomp` の他機能（発行以外の変換パス）に波及する場合は着手を見直す。

## 期待寄与

**未実測・上限見積もりのみ。** 後段変換の実測が harness 等価だった現状では、生成器側恒久化の寄与も同水準が見込みで、depth 4 残差 −1,043µs を単独では埋めない。恒久化の価値は「1 件ずつ投入する運用コストの解消」と「全関数の網羅適用による累積効果」にあり、寄与は実測で確定する。
