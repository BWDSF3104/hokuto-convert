# GPU candidate stage2 remote runner-error

**Date**: 2026-12-04
**Status**: 原因特定済み・run-only 軽量ルートで回避

## 症状

- `fps_gpu_candidate_stage2_23300_1` / `fps-gpu-authoritative-candidate-stage2-23300` は remote job dir に `job.json`, `build.log`, `.status` を作成。
- `build.log` は `job accepted` と `build:` まで出力し、`ninja: no work to do.` まで表示。
- 本来続くはずの `build exit: 0`、`run starting`、`run.log` がないまま `.status` が `state=failed` / `detail=runner-error` になった。
- 同一 buildDir / 同一 Ninja プロファイル系の control `fps_gpu_authoritative_control_stage2_23300_1` は `build exit: 0`・`run starting`・`state=running` に到達した。

## 証拠

- remote status: `\\192.168.2.114\Build\jobs\fps_gpu_candidate_stage2_23300_1\.status`
- remote build.log: `\\192.168.2.114\Build\jobs\fps_gpu_candidate_stage2_23300_1\build.log`
- remote control status: `\\192.168.2.114\Build\jobs\fps_gpu_authoritative_control_stage2_23300_1\.status`
- local terminal: `scratch/fps_gpu_candidate_stage2_23300_1_run.log` に `state=failed buildExit=1 runExit=1`

## 原因

- remote `job-runner.ps1` の build 工程で、build command の `cmd.exe` プロセスが非常に短時間で終了した後、build exit を job-runner 本体が処理する前に job-runner 側の process/status I/O が失敗した。
- 失敗箇所は `Start-Process` で build を起動した直後から `Log("build exit: ...")` を書く前の範囲。失敗後は outer catch が `.status` を `state=failed` / `detail=runner-error` で上書きするため、`build exit` 行や `run.log` 作成前に終了する。
- control 側は同一 build tree で `build exit: 0`・`run starting` へ到達しており、profile JSON・guest code・ninja 失敗ではない。candidate 初回は `ninja: no work to do.` での即時終了と local submitter の status 観測が重なった job-runner/process status race と判断する。

## 処置

- `fps_gpu_candidate_stage2_23300_1_run` は ack 済み。同一 profile で `fps_gpu_candidate_stage2_23300_2` を再投入し成功した。
- 計測・診断 run 用に `runOnly: true` プロファイルを追加し、ビルド工程をスキップする軽量ルートを用意した。
- remote `job-runner.ps1` の gate を `requestedAt` 順に queue するよう修正し、queued 同時投入で deadlock しないようにした。backup: `job-runner.ps1.bak-20261204-runonly-gate`。
