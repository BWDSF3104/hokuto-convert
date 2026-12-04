# run-only 軽量計測ルートの新設

**Date**: 2026-12-04
**Status**: 採用済み

## 目的

- ビルド済み `ps2EntryRunner.exe` を使う計測・診断 run を、remote relay の build 工程を経ずに実行する。
- FPS 計測のような短時間 run で build 側の job-runner race を回避し、`.status` / `run.log` だけで完結させる。

## 変更点

- remote `job-runner.ps1` の `Test-OtherBuildActive` を修正。
  - backup: `\\192.168.2.114\Build\relay\job-runner.ps1.bak-20261204-runonly-gate`
  - 従来は `building|running` のみを同時実行として待機していた。
  - 変更後は `building|running` は常に待機、`queued` は `job.json` の `requestedAt` が自分の投入より古い場合だけ待機する。
  - これにより複数 queued での mutual deadlock を避けつつ、全体で 1 つのジョブだけを進行させる。
- remote profiles に `runOnly: true` プロファイル群を追加。
  - backup: `\\192.168.2.114\Build\relay\profiles.json.bak-20261204-runonly-measure`
  - `fps-gpu-candidate-run-only-stage1-13700`
  - `fps-gpu-candidate-run-only-stage2-9000`
  - `fps-gpu-candidate-run-only-stage2-13700`
  - `fps-gpu-candidate-run-only-stage2-23300`
  - `fps-gpu-control-run-only-stage1-13700`
  - `fps-gpu-control-run-only-stage2-23300`
  - すべて既存 build artifact `scratch\build\PS2Recomp_fps_dev_noltcg_ninja\ps2xRuntime\ps2EntryRunner.exe` を使い、`buildCommand` / `configureCommand` は持たない。

## 検証

- validation run: `fps_gpu_candidate_runonly_stage1_1` / profile `fps-gpu-candidate-run-only-stage1-13700`
- remote `.status`: `state=done`, `runExit=0`, `exit=0`, `buildExit=0`, `runDetail=completed`, `runLog=run.log`
- remote `run.log` 末尾: `[r013:capture] reason=target-vblank vblank=13700 elapsed_s=36.2345 dir=scratch\r020_gpu_candidate_runonly_stage1_13700`, `[r013:dump-return]`, adapter close, `[2026-12-04 14:33:08] run exit: 0`
- dump 10点: `meta.txt`, `ee_context.txt`, `gp_watch.txt`, `gs_registers.txt`, `iop_state.txt`, `iop_ram.bin`, `rdram.bin`, `scheduler.txt`, `tick_ring.txt`, `frame.png`
- meta: `vblank=13700 host_tick=2175 loop_tick=2176 elapsed_s=36.2345 dma/gif=7435 frame=0`

## 計測結果（candidate F battle side run-only）

- target9000: `host_tick=1056 elapsed_s=17.5846 dma/gif=4607`
- target13700: `host_tick=2224 elapsed_s=37.0512 dma/gif=7435`
- target23300: `host_tick=3535 elapsed_s=58.9014 dma/gif=12576`
- derived host_tick/sec:
  - demo `9000-13700`: `(2224-1056)/(37.0512-17.5846)=60.000`
  - battle `13700-23300`: `(3535-2224)/(58.9014-37.0512)=60.000`
  - common `100-23300`: overall `3535/58.9014=60.016`
- state compare: control target23300 vs candidate run-only target23300 は `vblank100..23300` `DETERMINISTIC`, `fields_first_diff={}`。

## target13700 再確認 run（2026-12-04）

- `fps_gpu_candidate_runonly_stage2_13700_2` / profile `fps-gpu-candidate-run-only-stage2-13700` は remote `.status` `state=done`, `buildExit=0`, `runExit=0`, `exit=0`, updated `2026-12-04T14:38:20.6168037+09:00`。
- remote `run.log` 末尾: `[r013:capture] reason=target-vblank vblank=13700 elapsed_s=37.0512 dir=scratch\r020_gpu_candidate_runonly_stage2_13700`, `[r013:dump-return]`, `[2026-12-04 14:38:20] run exit: 0`。
- meta: `vblank=13700 host_tick=2224 loop_tick=2225 elapsed_s=37.0512 dma/gif=7435 frame=0`。
- 既存 target13700 計測値と同一で、run-only 軽量ルートの再現確認として採用。通知 `fps_gpu_candidate_runonly_stage2_13700_2_run` の ack は `already-recorded`。

## 運用ルール

- stage2 以降の perf 計測 run は原則 `fps-gpu-candidate-run-only-*` / `fps-gpu-control-run-only-*` を使う。
- ビルドを伴うジョブは従来どおり build profile を使う。
- run-only 投入時は `background_build_remote.ps1` に対して `-SyncVendorFps` を付けない。remote 側 scratch が最新のときは明示 sync を先に使う。
- ランナースクリプト改修中は ntfy 通知を送らない。
