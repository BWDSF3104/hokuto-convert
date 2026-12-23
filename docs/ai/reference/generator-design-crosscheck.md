# 生成器 pilot 設計文書群の相互照合結果（2026-12-23・調査・文書化のみ）

対象: `generator-inventory-design`／`materialize-boundary-inventory`／`gpr-liveness-design`／`generator-pilot-file-plan`／`generator-pilot-b-config-example`／`equivalence-gate-pilot-procedure`／`generator-pilot-risk-and-rollback`／`generator-pilot-workplan`／`generator-level-pilot-verdict-branch`。

## 4 項目の照合結果

| # | 確認項目 | 結果 |
|---|---|---|
| 1 | materialize 境界の一覧と B 構成発行例の spill/reload 挿入位置の一致 | **修正あり**（下記「発見 1」）。direct call・return・dispatch・ラベル・再入の挿入位置は一致。外部 call の spill 幅が文書間で食い違っていた |
| 2 | liveness 設計のフォールバックと等価性ゲートの検証手段の対応 | **修正あり**（下記「発見 2」）。マスク照合の対象が誤って `audit_shadow_spill.py`（マスクを出力しない）になっていた |
| 3 | 合格・中止基準が判定分岐文書と作業分解で一致しているか | 一致。`generator-level-pilot-verdict-branch.md`・`generator-pilot-workplan.md`（段 4・段 6）・`generator-inventory-design.md` §4 はすべて step p50 400〜500µs 以上削減（または 10%）・p95 悪化なし・depth 4/8 burst 同方向・再測再現・100µs 未満中止 |
| 4 | 対象関数集合の段階追加仕組みがファイル別計画と戻し手順で一致しているか | 一致。`generator-pilot-file-plan.md`（設定ファイルで対象を限定・env 実行時指定はしない・既定は現行発行）と `generator-pilot-risk-and-rollback.md`（対象集合を空に戻す手順）で一致 |

## 発見 1: 外部 call の spill 幅の不整合（修正済み）

- `materialize-boundary-inventory.md` は外部 call 前を live-out spill としていたが、`gpr-liveness-design.md` は全量 spill／全量 reload としていた。
- 実ソース確認: `handleSyscall` は `getRegU32(ctx, 3)`・`ctx->r[]` を読む（`ps2_runtime.cpp:3255`）。live-out のみでは不十分であり、**全量 spill／全量 reload** が正しい。
- さらに後段変換の `apply_gpr_shadow.py` は direct call のみ spill し、外部 call 前には spill しない既存ギャップがある（`apply_gpr_shadow.py:155-165`）。生成器設計では全量 spill で解消する旨を両文書に明記した。
- 修正: `materialize-boundary-inventory.md`・`gpr-liveness-design.md`。

## 発見 2: liveness 単体検証の照合対象の誤り（修正済み）

- `gpr-liveness-design.md` と `equivalence-gate-pilot-procedure.md` は照合対象を `audit_shadow_spill.py` としていたが、同脚本は spill マスク自体を出力しない（violations のみ判定）。
- 照合対象は `apply_gpr_shadow.py` が発行した spill マスク（採用済みの stage 2 関数 5 件）に修正した。
- 修正: `gpr-liveness-design.md`・`equivalence-gate-pilot-procedure.md`。

## 発見 3: `bodyReadsPc()` の pc_local 対応の不明確さ（修正済み）

- `generator-pilot-file-plan.md` は `bodyReadsPc()` の判定対象トークンを維持できるとしていたが、pc_local モードでは `ctx->pc` を読む body が存在しないため、判定対象は `pc_local` の読み書きに移る必要がある。
- `bodyReadsPc()` の pc_local-aware 版への置き換えとして修正した。
- 修正: `generator-pilot-file-plan.md`。

## 未定義事項（実装前に決めること）

- 対象関数集合の設定ファイルの形式（関数名の一覧か、関数アドレスの範囲か）は未定。`generator-pilot-file-plan.md` の「設定ファイルで対象を限定」は形式を指していない。
- Translator 側の `GPR_*` → `SHADOW_*` 切り替えを発行ヘルパー集約で行うか、各ファイルの文字列分岐で行うかは未定（`generator-pilot-file-plan.md` で「望ましい」とだけ記載）。
- C 構成のインライン化で callee の `runtime->*` 呼び出しを含む場合の materialize 規則は `materialize-boundary-inventory.md` の原則でカバーされるが、callee 内の direct call の連鎖（ネストした連結）は未定義。
