# Remote runner run.log lock 修正（2026-12-03 その27）

**ステータス**: 実施済み・検証済み

## 判断

`C:\Build\relay\job-runner.ps1` の run 終了処理が `run.log` へ terminal note を append する時点で file lock に当たると、outer catch が `state=failed` / `detail=runner-error` を書いていた。run.log 自体は無事でデータ回収できるケースで、job 失敗が game 失敗と混同される。ユーザー承認により、relay runner / receiver 変更禁止の例外として job-runner の終了／ログ処理限定の修正を許可する。

## 対象ファイルと保全

- 変更ファイル: `\\192.168.2.114\Build\relay\job-runner.ps1`
- バックアップ: `\\192.168.2.114\Build\relay\job-runner.ps1.bak-20261203-runlog-lock-fix`
- 検証用 profile 追加ファイル: `\\192.168.2.114\Build\relay\profiles.json`
- バックアップ: `\\192.168.2.114\Build\relay\profiles.json.bak-20261203-runlog-lock-selftest`
- receive-build.ps1 は変更していない。

## 実装

`job-runner.ps1` に `Try-LogRunTerminal` を追加し、run 終端 note の `run.log` append を retry 付き安全化した。

- run 完了時: `run exit: <exit>` を `run.log` へ 5 回試行。失敗時は `build.log` へ `run terminal note skipped: completed` として退避。
- run timeout 時: `Stop-ProcessTree` 後に `run timeout after <minutes> minutes` を `run.log` へ 5 回試行。失敗時は `build.log` へ `run terminal note skipped: timeout` として退避。
- terminal note の失敗を outer catch へ伝播させず、`.status` は `state=done`、`runDetail=timeout` / `completed`、`exit=124` / 実際の exit code のまま記録する。
- relay の状態語彙と `.status` / `.log` 形式は変更しない。

## 検証

### (a) timeout job

- slug: `relay_selftest_timeout_1`
- profile: `selftest-timeout`
- remote status:
  - `state=done`
  - `detail` なし、`runDetail=timeout`
  - `exit=124`
  - `runExit=124`
  - `buildExit=0`
- remote artifacts:
  - `.status` 211 bytes @ 2026-12-03 22:25:06
  - `build.log` 442 bytes @ 22:25:06
  - `run.log` 3405 bytes @ 22:25:06
  - `run.log` tail: `[2026-12-03 22:25:06] run timeout after 1 minutes`
- local terminal mirror: `exit:124`

### (b) normal short job

- slug: `relay_selftest_normal_1`
- profile: `selftest-run`
- remote status:
  - `state=done`
  - `runDetail=completed`
  - `exit=0`
  - `runExit=0`
  - `buildExit=0`
- remote artifacts:
  - `.status` 204 bytes @ 22:22:54
  - `build.log` 432 bytes @ 22:22:54
  - `run.log` 141 bytes @ 22:22:54
  - `run.log` tail: `[2026-12-03 22:22:54] run exit: 0`

### (c) script syntax / JSON

- `pwsh -NoProfile -File docs\ai\tmp\parse_ps_files.ps1 -Path '\\192.168.2.114\Build\relay\job-runner.ps1'` -> `parse_ok`
- `python docs\ai\tmp\validate_json.py "\\192.168.2.114\Build\relay\profiles.json"` -> `json_ok`

## 運用方針

- 既に起動済みの remote job は変更前の script を読み込んでいるため、即時には反映されない。次 job から反映される。
- local watcher や remote runner が `run.log` を一時的にロックしても、job status 自体は実際の run 終端状態として記録される。
- FPS gate 系で planned-frame watcher を使う場合、criteria 到達後は従来どおり agent 側 remote `stop` を先に行う。runner-error を game 失敗と扱わない。
