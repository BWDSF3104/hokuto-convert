# GPU candidate stage2 remote runner-error

**Date**: 2026-12-04
**Status**: 初回投入失敗・再投入で継続中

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

## 原因候補

- remote `job-runner.ps1` の build 直後の `Log("build exit: ...")` またはその前後の file I/O が一時的に失敗し、outer catch で `runner-error` 化した可能性。
- `ninja: no work to do.` 自体は成功であり、guest run 失敗や profile JSON 破損ではない。profiles.json は `json_ok` 確認済み。
- control が同一 build tree で成功しているため、candidate 固有の実装破損ではなく初回ジョブ投入時の一時的な job-runner/file contention 候補として扱う。

## 処置

- `fps_gpu_candidate_stage2_23300_1_run` は ack 済み。
- 同一 profile で `fps_gpu_candidate_stage2_23300_2` を再投入した。remote gate で control 実行中は queued になる可能性がある。
