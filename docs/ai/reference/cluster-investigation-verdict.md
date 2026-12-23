# cluster 調査と上位 5 件調査の判定（2026-12-23・並行作業・実装しない）

新 judge 基準（`judge-criteria-redesign-2026-12-23.md`）に従い、cluster 調査と
上位 5 件調査を実施した。データは `harness_perfc1200_114` の照合表
（`docs/ai/tmp/hot_cluster_crosscheck_filled.csv`、34 関数）と生成コードの
静的解析（`docs/ai/tmp/cluster_investigate.py`・`scc_analysis.py`）。

## 上位 5 件調査（同一 run から取得）

| 関数 | exclusive (µs/frame) | spill 比率 | max live GPR | blocks | edges | 動的呼び出し (サンプリング ×61) |
|---|---:|---:|---:|---:|---:|---:|
| `sub_001234D0_0x1234d0` | 376.0 | 40.4% | 4 | 23 | 19 | ~2.39 回/frame |
| `sub_00122F10_0x122f10` | 327.2 | 28.2% | 6 | 24 | 22 | ~3.20 回/frame |
| `sub_0012DB10_0x12db10` | 200.5 | 3.25% | 18 | 18 | 8 | ~3.91 回/frame |
| `sub_0026A350_0x26a350` | 161.9 | 9.90% | 8 | 38 | 29 | ~3.20 回/frame |
| `sub_00297D80_0x297d80` | 110.0 | 8.82% | 8 | 12 | 9 | ~1.47 回/frame |

## cluster 調査（評価順序: SCC → edge 動的回数 → exclusive → materialize 推定 → Net Benefit）

- **SCC**: 上位 5 件はすべて SCC サイズ 1（循環なし）。連結は可能だが、
  クラスタ内 edge は 2 件のみ（全体 87 件のうち 2.3%）。クラスタ外 edge が
  85 件を占めるため、クラスタ内連結で境界 materialize を削減する効果は小さい。
- **materialize 回数推定**: 境界サイト（direct call + return + 外部 call）×
  動的呼び出し回数/frame。単価 0.2µs（spill+reload 対の L1 トラフィック見積り）で
  29.2／45.5／24.3／57.7／8.9 µs/frame。
- **Net Benefit（50% 仮定）**: 158.8／118.1／76.0／23.3／46.1 µs/frame。
  上位 5 件の合計は **422.3µs/frame**。depth 4 残差（model (a) −1,043µs）には
  届かない。さらに小関数（blocks 12〜38）の回帰リスク（`sub_001F6290` 先例:
  step +6,157µs）があるため、実効 Net Benefit はこの見積もりより小さい見込み。

## 判定

- **単関数 pilot: STOP を維持する**（適格上位 2 件合計 97.1µs < 400µs・task §6.184）。
- **cluster 単位 pilot: 不可**。クラスタ内 edge が 2.3% に過ぎず、materialize
  削減の余地が小さい。Net Benefit 合計 422.3µs は残差 1,043µs の 40% に過ぎず、
  小関数回帰リスクを差し引くと実効はさらに下がる。
- **全面移行: 禁止**（pilot で 400〜500µs の実測改善が前提であり根拠なし）。
- 次は load 帰属分析（`load-attribution-prep.md`）と depth 2 残差（model (b) で
  −361µs）の小さい目標への集中を優先する。
