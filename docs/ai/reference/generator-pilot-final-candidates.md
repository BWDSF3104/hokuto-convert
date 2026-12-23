# 生成器レベル pilot 最終候補 2 件（2026-12-23・比較表のみ・未着手）

hot cluster 再測定（`hot-cluster-remeasure-plan.md`）で確定するまでの最終候補を、既存実測（`hot-cluster-candidate-ranking.md` の trial 統計）から 2 件まで絞ったもの。**最終確定は再測定の exclusive share・direct-call edge 実測との照合で行う**（時間占有率だけで選ばない）。

## 比較表

| 指標 | `sub_001D64B0_0x1d64b0`（part_007） | `sub_001DC410_0x1dc410`（part_007） |
|---|---:|---:|
| scalar アクセス | 3,717 | 2,632 |
| reads | 2,398 | 1,619 |
| writes | 1,321 | 1,015 |
| spills（trial 統計） | 70 | 75 |
| spill 比率 | 1.9% | 2.8% |
| blocks | 565 | 342 |
| returns | 2 | 2 |
| direct calls（pc 分析） | 70 | 75 |
| dispatch 安全 | はい | はい |
| pc-shadow staging | 既存（`staging_pcshadow_1d64b0_current`・`68e98529…`） | なし |
| GPR shadow 監査（trial） | PASS（violations=0） | PASS（violations=0） |
| exclusive share（battle 再測） | 未測 | 未測 |

## 選定の根拠

- 両者とも spill 比率が 2〜3% と低く、spill 相殺リスクが小さい。returns が 2 件のみで全量 spill の頻度も低い。
- dispatch 安全のため、GPR 常駐＋PC ローカル（構成 B）から連結（構成 C）まで同一関数で比較できる。
- `sub_001D64B0` は scalar が多く pc-shadow staging が既存（合成の検証が容易）。`sub_001DC410` は scalar は少ないが spill 統計がほぼ同等で、pilot が失敗した場合の代替として独立している。
- 候補から外した理由: `sub_00270A50` は dispatch 不安全で pc-shadow との合成ができない（後段変換 pilot の対象として既に投入済み）。`sub_0015DB10` は scalar 最大だが spills 2,179 件の絶対量が最大で相殺リスクが高い。`sub_00108D58` は returns 61 件で全量 spill が頻発する。

## 最終確定の手順

1. hot cluster 再測定で exclusive share と direct-call edge 時間を取得する。
2. exclusive share が上位圏（top 5 以内）かつ direct-call edge 時間が連結の効果を見込める数であることを確認する。
3. 1 件を pilot 対象として確定し、生成器レベル pilot（`generator-level-pilot-verdict-branch.md` の A/B/C 構成）で判定する。もう 1 件は pilot 判定後の次点とする。
