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

## 関連

- `S:\Documents\Kilo_Commons\HokutoConvert\scratch\relay_artifacts\fps_remote_gate_pure_unset_off_1\run.log`
- `S:\Documents\Kilo_Commons\HokutoConvert\scratch\relay_artifacts\fps_remote_gate_minimal_off_1\run.log`
- `\\192.168.2.114\Build\relay\profiles.json`
