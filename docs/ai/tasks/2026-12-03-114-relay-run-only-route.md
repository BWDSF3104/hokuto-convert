# .114 中継 run のみルート追加

**Status**: 完了
**Date**: 2026-12-03
**Next Action**: fps_rambranch_diag_lton_3 / fps_rambranch_diag_ltoff_3 終端後に relay_runonly_selftest_1 を再投入し、building を経ずに running から terminal へ遷移することと .104 mirror 追従を確認

## 意図 / 背景

- 現行 `.114` 中継は configure/build を飛ばすルートが無く、再実行や同一 exe の条件違いでもビルド付きジョブになっていた。
- ユーザー承認により、中継ランナー自体へ `runOnly` ルートを追加する。主線 jump-in サイクル、その18 RAM 分岐調査、その19 GPU GS 調査より低優先で、待ち時間の相乗りに拾う。

## 調査結果 / 変更内容

- 既存正典: `docs/ai/decisions/2026-12-02-114-relay-encoder-gate-queue.md` はゲート待ち運用。`docs/ai/decisions/2026-12-03-jumpin-batch-answer-fps-rebase.md` の「remote job-runner script / receiver 自体は変更しない」は本件の限定的例外で supersede する。
- バックアップ:
  - `\\192.168.2.114\Build\relay\job-runner.ps1.bak-20261203-run-only`
  - `\\192.168.2.114\Build\relay\profiles.json.bak-20261203-run-only`
- remote `C:\Build\relay\job-runner.ps1` 変更:
  - プロファイルに `runOnly: true` を追加できる。
  - `runOnly` のジョブは configure/build を飛ばし、`artifact` または `artifacts[0]` の対象 exe 存在を確認してから run 段階へ入る。
  - 対象 exe が無い場合は `state=failed`, `detail=runonly-artifact-missing` または `runonly-artifact-missing-config` を `.status` へ書く。
  - 非 `runOnly` の既存ジョブの configure/build/run 遷移は変更しない。エンコーダゲート・同時実行1件・`start/status/stop` 語彙は維持。
- local `S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build_remote.ps1` 変更:
  - `runOnly: true` のプロファイルでは、明示 `-SyncOnly` でない限り robocopy sync を飛ばす。
  - `runOnly` では `<slug>_build` ビルドマイルストーンを書かない。run terminal `<slug>_run.status` と run artifacts 回収は従来どおり。
  - `done` 時に `runOnly` のビルド成果物 (`artifacts`) は回収しない。`runArtifacts` は回収する。
- 検証用プロファイル追加:
  - `selftest-run-only`（既存 `C:\Build\relay-test\build\Release\selftest.exe` を再利用する run-only 検証用）。

## Verification

- `pwsh -NoProfile -File docs\ai\tmp\parse_ps_files.ps1 -Path '\\192.168.2.114\Build\relay\job-runner.ps1'` -> `parse_ok`
- `python docs\ai\tmp\validate_json.py "\\192.168.2.114\Build\relay\profiles.json"` -> `json_ok`
- `pwsh -NoProfile -File docs\ai\tmp\parse_ps_files.ps1 -Path 'S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build_remote.ps1'` -> `parse_ok`
- Common_Operations tests: `python -m pytest tests/ -v` -> `129 passed`
- Common_Operations smoke: `pwsh -NoProfile -File tests\smoke_safe_rmdir.ps1` -> `smoke result: 0 failure(s)`
- 検証 run: `relay_runonly_selftest_1` / `selftest-run-only` を既存 exe に対し sending。投入時 remote `state=queued`, `blockedBy=other-build`, `detail=waiting-gate` 確認済み。
- 2026-12-03 18:15 JST: `fps_rambranch_diag_ltoff_3` が queued で待機しているため、同一ゲート上の queued 競合を避けて `relay_runonly_selftest_1` を `stopped` にした。FPS RAM 診断終端後に再投入する。
- 一時停止 terminal:
  - remote status: `state=stopped`, updated `2026-12-03T18:15:10+09:00`
  - local terminal: `scratch/relay_runonly_selftest_1_run.log`
  - `relay_runonly_selftest_1_build` マイルストーンは生成されていない。`runOnly` での build milestone 抑制は停止 case でも確認。
- commit:
  - Common_Operations `33bf6b9` `feat: 114 relay run-only ルートを追加` (push済み)
  - HokutoConvert `569c486` `docs: 114 relay run-only ルートの設計記録を追加` (push済み)
- 2026-12-03 18:46 JST 検証 run 完了:
  - slug: `relay_runonly_selftest_2`（前回 `relay_runonly_selftest_1` の terminal slug 再利用を避けるため新 slug）
  - remote status: `state=done`, updated `2026-12-03T18:46:10+09:00`, `runDetail=completed`, `buildExit=0`, `runExit=0`, `exit=0`, artifact `build\Release\selftest.exe`
  - remote job dir: `C:\Build\jobs\relay_runonly_selftest_2` に `.status` 210 bytes、`build.log` 300 bytes、`job.json` 141 bytes、`run.log` 157 bytes
  - remote build.log: `run-only accepted; artifact=...` → `run starting` → `run exit: 0`。`building` 遷移なし。
  - remote run.log: `run-phase-selftest-runonly` 出力あり。
  - local terminal: `scratch/relay_runonly_selftest_2_run.log` `remote_run_terminal ... state=done buildExit=0 runExit=0 exit=0`
  - local milestone files: `relay_runonly_selftest_2_run.*` のみ。`relay_runonly_selftest_2_build` マイルストーンは生成されていない。

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）
