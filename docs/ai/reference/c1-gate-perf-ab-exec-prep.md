# C1 決定論ゲート＋性能A/B 実行準備（build 完了通知で即実行）

**Date**: 2026-12-16。probe = `PS2X_EE_TIMER_LAZY`（既定OFF）。判定 exe = Release LTCG（c1_lazy_1_build 成果物・manifest は build log 参照）。

## 1. 決定論ゲート（online 2seat battle 区間）

probe OFF 基準と probe ON を同一 exe・同一 host・同一 env（probe のみ差分）で実行し、以下を確認。

**実行コマンド（2seat・battle 区間・ObsChecksum）**:
```
# seat1 / seat2 を online_seat_launch.ps1 で起動（battle 入口 f5505 以降）
# probe OFF（基準）:
pwsh -NoProfile -File tools/run/online_seat_launch.ps1 -Seat 1 ...   # PS2X_EE_TIMER_LAZY 未設定
pwsh -NoProfile -File tools/run/online_seat_launch.ps1 -Seat 2 ...
# probe ON:
$env:PS2X_EE_TIMER_LAZY=1  （両 seat・他 env は OFF と同一）
```
VS2P 連続対戦系で検証する場合は `docs/ai/tmp/vs2p_fight_run.ps1`（csSync ON・v2 asset・mash）を probe OFF/ON で各1回。

**判定条件（probe ON が基準を満たすこと）**:
- entry drift 0（seat1==seat2 battle entry frame）。
- checksum rate 1.0（`csync_verify_compare.py`: common==matched・diff==0）。
- entry gate MATCH（`[entry-gate] checksum MATCH ... -> starting GGPO` 両 seat 同 hash）。
- probe ON の checksum 系列が probe OFF 基準と一致（cross-run・rdram hash 系列 comparison）。

**不通過時**: 既定化候補にせず、原因＋再現条件を記録（probe OFF へ戻す・package は env OFF のまま）。

## 2. 性能A/B（同一 exe・同一 host・同一 env・probe のみ差分・同一到達区間）

**条件統一**: 同一 exe（c1_lazy_1 成果物）・同一 build 設定（Release LTCG）・同一 host（.104）・同一 env（`PS2X_SCHED_DETERMINISTIC=1` ほか両 run 同一）・`PS2X_SAVE_PROFILE=1`（calls/time counter のため・両 run 同一）・到達区間は同一（battle 区間 N frame）。

**実行**: probe OFF と probe ON（`PS2X_EE_TIMER_LAZY=1`）で各1 run（pure-speed または battle 区間）。

**集計テンプレート**:
| 指標 | probe OFF | probe ON | 差 | 目標比 |
|---|---|---|---|---|
| advanceEeTimers calls/frame（gEeTimerCalls/frame） | | | | |
| advanceEeTimers 時間/frame（gEeTimerTotalNs/frame・ms） | | | | |
| step 時間（ms/frame） | | | | |
| end-to-end steady（ms/frame） | | | | 目標 ~1.3ms/frame（~14%）削減との差 |

**判定**: probe ON で calls/frame が大幅減（batching 効果）かつ step/end-to-end が ~1.3ms/frame 削減に近づいたか。届かなかった場合 C1 不足時次候補（IPU/GIF batching・C1 decision doc 参照）へ。

**注**: probe dev exe の数値を判定 Release LTCG の数値として扱わない（本準備は Release LTCG 成果物で実施）。