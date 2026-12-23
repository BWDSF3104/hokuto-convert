# hot cluster 再測定照合表テンプレート（2026-12-23・未実施・流し込み待ち）

`hot-cluster-remeasure-plan.md` の照合表を、実測・静的分析の値を流し込める CSV 形式に整えたもの。判定は `docs/ai/tmp/hot_cluster_crosscheck.py` が自動で行う（exclusive share ゲート＋関数別適格判定＋照合表の Markdown 出力）。

## 流し込み手順

1. `stage2-perfc-114` 相当の再測（`PS2X_PERF_PC_TIME=1`＋`PS2X_PERF_PC_TIME_EXCL=1`）で battle 窓の `[step-deep] pc_excl_top` を取得し、`analyze_stage2_perfc.py` で関数別 `excl_us`／`share_pct` を集計する。
2. 静的分析で残りを埋める: `gpr_traffic_analysis.py`（scalar／reads／writes）、`trial_shadow_stats.py`（spills）、`boundary_inventory.py`（境界頻度＝境界イベント数 ÷ `dyn_call_count` × 1,000）、`gpr_liveness_estimate.py`（最大同時 live GPR）、生成コードの直接 call 数（`direct_call_edge_count`）。
3. `hot-cluster-crosscheck-template.csv` をコピーして値を埋め、`python docs/ai/tmp/hot_cluster_crosscheck.py <filled.csv>` を実行する。exit code 2 はゲート STOP。

## カラム定義

| カラム | 出所 | 備考 |
|---|---|---|
| `excl_us` / `share_pct` | `analyze_stage2_perfc.py` | battle 窓 exclusive。時間占有率だけで選ばない |
| `dyn_call_count` | perf サンプリング（動的） | 静的直接 call 数では代替しない |
| `gpr_read_count` / `gpr_write_count` | 動的計測が無ければ静的分析 | 動的不可の場合は静的値で埋め、報告に明記する |
| `materialize_boundary_freq` | `boundary_inventory.py` ÷ `dyn_call_count` | direct call・dispatch・return・checkpoint return の合計を 1,000 回あたりで表す |
| `max_live_gpr` | `gpr_liveness_estimate.py` | 構成 C の連結時の同時 live 見積りにも使う |
| `direct_call_edge_count` / `direct_call_edge_us` | 静的数え上げ／edge 実測 | 構成 C の寄与見積もりに使う |
| `dispatch_safe` | 静的検査 | `dispatchGuestBranch` が STRICT 外に現れなければ 1 |
| `blocks` / `spills` | 静的分析 | spill 比率 = `spills / (reads + writes)` |

## 自動判定

- **exclusive share ゲート**（適格関数の exclusive time 上位 2 件の合計）: 400µs 未満 → **STOP**（exit 2）／400〜800µs 未満 → MARGINAL（400µs 削減には 50% 超の削減可能性が必要）／800〜1,000µs → 50% 仮定で PASS／1,000µs 超 → PASS。
- **関数別適格**: `dispatch_safe`、blocks ≥ 100、直接 call edge ≥ 50 件、spill 比率 < 10% の 4 条件。不適格は理由付きで表示する。
- 除外対象はテンプレートに入れない（`sub_001F6290` 再投入禁止、`sub_001E3480` 不適、`sub_00261470` positive control、採用済み stage 2 関数 5 件）。
