# 表示回復後の次工程準備（load probe・hot-cluster・generator pilot）

**Date**: 2026-12-27
**Superseded（2026-12-28）**: 表示回復は r3 で確定し、hot-cluster 現行再測定で exclusive share ゲートが不成立となったため generator pilot は停止した（`decisions/2026-12-28-generator-pilot-stop-after-remeasure.md`）。load probe 診断 `load_base_diff_probe_current` が実行中。
**Decision**: 表示回復（GGPO battle routeで最終・対戦定常点が正常）まで実施しない。ここでは準備と合格基準だけ記録する。

## 実行順序（回復後）

1. load read-only diagnostic probe を既定OFFで追加し、決定論ゲート（ON/OFF state hash一致）で検証する。
2. hot-cluster 再測定はprobe結果を待って対象集合を確定する。
3. generator pilot はA（静的）→B（境界単体）→C（統合）の順で、生成物切替はフルjudgeでのみ行う。

## load read-only diagnostic probe

- 目的: load の分布を step+save 窓から分離して測定する（`reference/frame-step-measurement-design.md` §3 の専用プローブ案）。
- 条件: 既定 OFF・cached bool 分岐のみ。`runtime.step` 呼び出しをフレーム単位で計測し、load を差し引かず直接記録する。hash は窓外。
- 合格基準: probe ON/OFF で state hash が一致（決定論ゲート）。計測は .114 で judge 投入後に実証し、.104 の計測 run と競合させない。
- 競合回避: 計測 run 中は同一ホストで他 job を投入しない。録画プロセス（.114）には触らない。

## hot-cluster 再測定

- 目的: 段 0 以降の shadow/pc_local 対象集合の hot cluster を再測定する。既存 verdict（`reference/cluster-investigation-verdict.md`）は top-5 SCC が全て size 1 で cluster pilot を却下した記録があるため、再測定は対象集合の変更を伴う場合のみ行う。
- 条件: 測定は read-only probe で行い、生成物切替・既定化・pilot 判定はフル judge でのみ行う。
- 合格基準: 新 judge 基準（`reference/judge-criteria-redesign-2026-12-23.md`）の exclusive-share ゲート（400µs 停止）・Net Benefit・境界 A/B/C の 3 層検証。pilot 成功は step p50 絶対 −400µs 以上・p95 悪化 >100µs は失敗。等価性・決定論・battle 成立は維持条件。

## generator pilot（GPR residency＋PC local＋limited function-boundary linking）

- A/B/C 比較条件は既存記録どおり: A=静的（発行不変・fail-closed）、B=境界単体（対象関数＋shadow[32]/pc_local）、C=統合（全量再生成＋generated_equiv_gate で live と比較）。
- 合格基準は上記新 judge 基準。単関数 pilot・cluster pilot・scan 型部分上書き load は既に却下済みのため再提案しない。
- 実装開始は表示回復後とし、mainline・generator・transform への混入は隔離ツリーでのみ試行する。
