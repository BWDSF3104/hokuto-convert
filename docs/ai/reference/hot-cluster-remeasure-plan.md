# hot cluster 再測定の実行計画（2026-12-23・新主線 2・未実施）

主戦略の切り替え（`decisions/2026-12-23-strategy-pivot-localized-state.md`）の 2 番目。生成器レベル pilot の対象確定のために、現行 battle（live `c2020f65…`・nested `566b9ee`・load probe 適用済み）で時間帰属を再測定する。既存の stage 2 perfc（`stage2-perfc-114`・§6.134）は `5d362f5f…` 世代の測定であり、現行 live では再測が必要。

## 取得方法（既存インフラの流用・新規実装なし）

1. **battle 限定の時間帰属**: `PS2X_PERF_PC_TIME=1` + `PS2X_PERF_PC_TIME_EXCL=1`（`stage2_perfc_114.ps1` と同レシピ: 2-seat・`online_seat_launch.ps1`・StateLoadAt 4400・target 8500・`vs2p_mash_p1/p2.txt`・`PS2X_ONLINE_INPUT_LOG=1`）。`[step-deep] pc_excl_top`（top 48 PCs）を `analyze_stage2_perfc.py` で関数範囲に集計する。`ps2_frame_prof.cpp` の battle-window snapshot（`gPerfPcFnNsBattle`）により battle 期間のみを帰属させる。
2. **direct-call edge 実測**: 同じ run で `gPerfBranchFnNs`／`gPerfPcFnNs`（1-of-61 サンプリング・`control_flow_emitter.cpp` の `dcSample`）を取得し、direct call の edge 別時間と呼び出し頻度を集計する。dispatchGuestBranch 経由の edge は `ps2_runtime.cpp:3176` の branch timing と対比する。
3. **GPR アクセス密度・spill 見込み**: 静的分析（`gpr_traffic_analysis.py`・`trial_shadow_stats.py`）で scalar アクセス数・reads/writes・spills・spill 比率・blocks を取得する。trial は分析コピーのみで、live は変更しない。

## 照合表の形式

| 関数 | part | exclusive share（battle・再測） | direct-call edge 時間 | scalar アクセス | reads | writes | spills | spill 比率 | blocks | dispatch 安全 | 判定 |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---|---|

- exclusive share は時間占有率。**時間占有率だけで対象を選ばない**: scalar アクセス密度と spill 比率を照合し、spill 相殺リスクの高い候補は後順位にする。
- direct-call edge 時間は、関数境界連結（構成 C）の寄与見積もりに使う。edge 時間が小さい関数は連結の効果も小さい。

## pilot 対象確定の判定基準（exclusive share ゲート・外部レビュー反映）

- **exclusive share ゲート（前提条件）**: hot cluster 再測定は実装開始の前提条件。対象 2 関数の合計 exclusive time が **400µs 未満なら 400µs 削減は理論上成立しないため pilot を止める**。削減可能割合 50% の仮定では合計 **800〜1,000µs** が必要。
- **候補評価式**: `Net Benefit = exclusive time × 削減可能割合 − materialize コスト − call コスト`。最大同時 live GPR 数と native stack spill も評価に含める。
- **exclusive share**: battle 再測で上位圏（目安: top 5 以内）。
- **GPR 読み書き**: scalar アクセスが上位圏かつ spill 比率が 10% 未満（spill 相殺の回避）。
- **規模**: blocks が数百以上（レジスタ常駐の効果が現れる規模）。本体小（reads 30 前後）の関数は対象外。
- **direct call 数**: 連結の効果を見込める数（目安: 50 件以上）。direct call が 0 件の関数は構成 C の比較ができないため pilot 対象にしない。
- **dispatch 安全性**: pc ローカル保持（構成 B）を適用できること（`dispatchGuestBranch` が `STRICT_RETURN_DIAGNOSTICS` 外に現れないこと）。

## 除外・扱い

- `sub_001F6290`: **再投入禁止**（§6.161・step p50 4,183→10,340µs の回帰事例）。
- `sub_001E3480`: GPR 影化対象として不適（reads 29・spills 4・本体小・exclusive share は高いが絶対利得は数 µs）。
- `sub_00261470`: **positive control 扱い**（stage 1 影化で step 改善を確認済みの対象。測定系の sanity check として用い、候補にはしない）。
- 既に採用済みの stage 2 関数（`sub_0021D6F0`／`sub_0028DAA0`／`sub_0023C8A0`／`sub_00239440`／`sub_001F7AD0`）は再測定の対象外（影化済み）。

## 実行順序（主線 1 完了後）

1. load probe の judge → probe 診断 run（相違率分岐の判定）。
2. 現行 live の judge（load probe 適用済み・generated `c2020f65…`）で perfc 再測（`stage2-perfc-114` 相当・`PS2X_PERF_PC_TIME_EXCL=1`）。
3. 静的分析（`gpr_traffic_analysis.py`・`trial_shadow_stats.py`）で照合表を作成し、pilot 対象を 1 件確定する。
4. 生成器レベル pilot（`generator-level-pilot-verdict-branch.md` の 3 構成）へ進む。
