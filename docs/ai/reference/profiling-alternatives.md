# 時間ベース profiling の代替手段（ETW 見送り確定後の整理・2026-12-23）

ETW 計測は `wevtrace.dll` 不在のため見送り確定（ユーザー決定）。既存の PC 時間帰属と内訳計測で代替できる範囲と限界を明記する。

## 代替できる範囲

| 手段 | 計測内容 | 既存実装 |
|---|---|---|
| `PS2X_PERF_PC_TIME` | PC 別の時間帰属（`[step-deep] pc_excl_top`） | `ps2_frame_prof.cpp` の `dumpStepDeep` |
| `PS2X_PERF_PC_TIME_EXCL` | 排他時間（呼び出し側を除く） | `analyze_stage2_perfc.py` で関数別集計 |
| `PS2X_SAVE_PROFILE` | save の full／delta 平均・remainder セクション内訳 | `analyze_save_prof.py` |
| `PS2X_LOAD_PROF` | load の base／delta 平均・n | `analyze_timing.py` |
| `[ggpo:timing]` | step／save／load の p50/p95/p99 | `analyze_timing.py` |

## 限界

- PC 時間帰属は関数内の命令単位の細分化までは行かない（PC 単位のトップ 48 のみ）。
- ETW のようなカーネルレベルの CPU 使用率・スレッドスケジューリングの観測はできない（host 側の負荷切り分けは `check_remote_host_state.ps1` の CPU／録画プロセス確認に限る）。
- 時間ベースのフレーム内ブレイクダウン（dispatch／GS／DMA の時系列）は `PS2X_PERF_PC_TIME` の排他時間で近似する。
