# hot cluster 再測定の取得脚本・手順（2026-12-23・実行直前まで・計測 run は未実施）

**更新（2026-12-28）**: 現行 checkpoint 済み exe（`ef3a601`・target 20000）で再測済み。結果は `hot-cluster-remeasure-result-2026-12-23.md` の現行再測節（exclusive share ゲート不成立・pilot 停止）。本手順の取得コマンド列は次回再測時の参照として維持する。

`hot-cluster-remeasure-plan.md` の実行手順を、実物のアンカー確認付きで固定したもの。計測 run 自体は load probe 判定後・主線順序どおりに実行する。

## 実物アンカー（確認済み）

- `PS2X_PERF_PC_TIME`／`PS2X_PERF_PC_TIME_EXCL` の判定: `ps2_frame_prof.h:196`／`:202`（`std::getenv`・既定 OFF）。
- battle-window snapshot: `markPerfPcTimeBattleEntry()`（`ps2_frame_prof.cpp:362`）が `gPerfPcFnNsBattle`／`gPerfBranchFnNsBattle`／`gPerfPcExclNsBattle` へ現在の累計を複写し、`dumpPerfPcTime()`（`:382`）が battle 分（`marked ? cur - battle : cur`）を `[step-deep] pc_time_top`／`pc_excl_top` として出力する。
- direct-call edge timing: `control_flow_emitter.cpp:276-280` の `dcSample`（1-of-61 サンプリング）が `gPerfPcFnNs`／`gPerfBranchFnNs` へ target PC 別に累積する。`ps2_runtime.cpp:3132` の `t1`（ネストした guest 関数呼び出し直前）から exclusive（子を差し引く）時間を計測する。
- 集計脚本: `docs/ai/tmp/analyze_stage2_perfc.py`（`[step-deep] pc_excl_top` の top 48 PCs を関数範囲に集計・`TOP` 正規表現でパース）。
- 実行ラッパー: `docs/ai/tmp/stage2_perfc_114.ps1`（`PS2X_PERF_PC_TIME=1`・`PS2X_PERF_PC_TIME_EXCL=1`・`online_seat_launch.ps1`・StateLoadAt 4400・target 8500・`vs2p_mash_p1/p2.txt`・`PS2X_ONLINE_INPUT_LOG=1`・seat ごとに `loop end`＋`pc_excl_top` マーカーを fail-fast チェック）。

## 取得コマンド列（実行直前まで準備済み・計測 run はしない）

```powershell
# 前提: 現行 live の judge（load probe 適用済み・generated c2020f65…・vendor 566b9ee）が投入済み
#      かつ manifest 照合済み（vendor/generated/flagcheck・exe 更新日時/サイズ）。
pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build_remote.ps1" -Slug hot_cluster_remeasure -Profile stage2-perfc-114 -Detached
#    -> seat err log を .114 から取得し、以下の集計へ流し込む。
python docs/ai/tmp/analyze_stage2_perfc.py scratch/stage2_perfc_seat1_err.log scratch/stage2_perfc_seat2_err.log
#    -> 関数範囲ごとの exclusive share を照合表に転記する。
```

## direct-call edge 実測の取得方法

1. 上記 run の `[step-deep] pc_time_top`／`pc_excl_top`（battle window・`window=battle`）を seat 別に収集する。`pc_excl_top` は子を差し引いた exclusive 時間であり、関数内の直線実行時間の帰属に使う。
2. `gPerfBranchFnNs`／`gPerfPcFnNs`（direct call の 1-of-61 サンプリング）の target PC 別 ns と samples を集計し、edge 別（caller → callee）の時間と頻度を算出する。`branch_fn_ns`／`branch_fn_samples`（`ps2_frame_prof.cpp:407-408`）が集計対象。
3. edge 時間が小さい関数は連結（構成 C）の効果も小さいため、照合表の direct-call edge 列に転記する。

## 照合表への流し込み手順

1. `analyze_stage2_perfc.py` の出力から関数ごとの exclusive share を `hot-cluster-remeasure-plan.md` の照合表の「exclusive share（battle・再測）」列に転記する。
2. direct-call edge 実測から「direct-call edge 時間」列に転記する。
3. 静的分析（`gpr_traffic_analysis.py`・`trial_shadow_stats.py`）の結果を「scalar アクセス／reads／writes／spills／spill 比率／blocks／dispatch 安全」列に転記する。
4. 照合表の「判定」列に pilot 対象確定の判定基準（`hot-cluster-remeasure-plan.md` の判定基準）を当てはめ、pilot 対象を 1 件確定する。時間占有率だけで選ばない。
