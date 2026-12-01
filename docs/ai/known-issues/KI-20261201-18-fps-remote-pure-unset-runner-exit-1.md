# FPS remote pure-unset gateでps2EntryRunner.exeが1秒でexit 1

作成日: 2026-12-01
状態: Open

## 現象

Remote job `fps_remote_gate_pure_unset_off_1` は build は成功したが run phase が異常終了した。

- slug: `fps_remote_gate_pure_unset_off_1`
- profile: `fps-pdb-vendor-fps-pure-unset-off`
- remote status: `state=done`, `exit=1`, `buildExit=0`, `runExit=1`, `runDetail=completed`
- build log: `\\192.168.2.114\Build\jobs\fps_remote_gate_pure_unset_off_1\build.log`
  - `build exit: 0`
  - `run starting` 直後に `run exit: 1`
- run log: `\\192.168.2.114\Build\jobs\fps_remote_gate_pure_unset_off_1\run.log`
  - 175 bytes
  - 実行開始行と `run exit: 1` だけ
  - raylib初期化ログ、state-hash、heap summary、terminal summary がない

## 比較

同じ exe を使った `fps_remote_gate_minimal_off_1` では `runExit=0` となり、実行ログ 838,460 bytes、state-hash、terminal summary が揃っていた。

両者の run command 差:
- minimal-off: `PS2X_CALLBACK_STACK_DIAG=1`, `PS2X_R004_DIAG_STOP=1`, `PS2X_STATE_HASH=100`, `PS2X_GUEST_HEAP_GUARD=0`, `PS2X_SCHED_DETERMINISTIC=1` を設定
- pure-unset: 環境変数を一切設定しない

## 暫定判断

- `fps-pdb-vendor-fps-pure-unset-off` は「正常なFPS control」ではなく、diagnostic stop / deterministic scheduling / state-hash なしの異常終了を示す。
- pure-unset の exit 1 だけで low FPS の原因を host pacing / GS raster / log overhead とは断定できない。
- 次の remote gateは `fps-pdb-vendor-fps-minimal-test` を送信し、perf log のみの control を取る。

## 2026-12-01 14:20 JST triage

- `fps_remote_gate_diag_stop_only_off_2` / profile `fps-pdb-vendor-fps-diagstop-only-off` は `runExit=0`。
- ただし run log 末尾は `scheduler-collect-complete reports=1 last_pc=0x1fe6d0` で止まり、`fps_remote_gate_minimal_test_1` の `last_pc=0x1fc4c0` 進行路とは別。
- この結果から「pure-unset の exit 1 を止めるには最低限 `PS2X_R004_DIAG_STOP=1` が必要」という線は前进したが、`0x1fe6d0` の scheduler missing target 自体が新しい blocker 候補。
- 次gate `fps_remote_gate_sched_only_off_2` は `PS2X_SCHED_DETERMINISTIC=1` だけを設定し、scheduler 単独で exit 1 を回避できるかを確認する。
  - 2026-12-01 14:53 JST 途中確認: remote status は `running`, remote run log は `689,586` bytes / `5325` lines @ `14:41:03`。
  - log末尾: `source=0x280dcc target=0x1fc4c0` missing target後、`source=0x1fc4c0 target=0x1fc4c0` self DirectJumpが続き、`run exit` 行はまだ無い。
  - 解釈: scheduler-onlyは pure-unsetの即 `exit 1` 自体は回避したが、`R004_DIAG_STOP=1` が無いため通常FPS完了にはならず、known terminal `0x1fc4c0` 近傍でループしている可能性が高い。remote profileの `runTimeoutMinutes=30` で stop/fail になるまで待つ。

## 2026-12-01 15:49 JST debug UI off gate result

- `fps_remote_gate_debug_ui_off_1` は `exit=0` / `buildExit=0` / `runExit=0` で完了。terminalは `last_pc=0x1fc4c0`。
- state compare: `fps_remote_gate_minimal_test_1` vs `fps_remote_gate_debug_ui_off_1` は `DETERMINISTIC`, common vblank `100..13600`, `fields_first_diff={}`。
- perf compare: aligned 100-vblank buckets `300..13600` で minimal_test `host_avg=13.4`, debug_ui_off `host_avg=12.9`。debug UI OFFは pure-unset triage後のFPS向上にならない。
- この issueの remaining FPS overheadは debug UIではなく host pacing / VSync / `flush_transfer` 分離側として扱う。

## 関連

- `S:\Documents\Kilo_Commons\HokutoConvert\scratch\relay_artifacts\fps_remote_gate_diag_stop_only_off_2\run.log`
- `S:\Documents\Kilo_Commons\HokutoConvert\scratch\relay_artifacts\fps_remote_gate_pure_unset_off_1\run.log`
- `S:\Documents\Kilo_Commons\HokutoConvert\scratch\relay_artifacts\fps_remote_gate_minimal_off_1\run.log`
- `\\192.168.2.114\Build\relay\profiles.json`
