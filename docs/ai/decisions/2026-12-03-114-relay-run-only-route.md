# .114 中継の run のみルート追加（2026-12-03 その20）

**Date**: 2026-12-03
**Status**: Accepted（実装・検証完了）
**Priority**: 低（主線 jump-in、その18 RAM 分岐調査、その19 GPU GS 調査より後）

## 決定

- `.114` 中継に `runOnly` ルートを追加する。プロファイルへ `"runOnly": true` を持たせ、configure と build を飛ばして run 段階だけ実行する。
- `runOnly` ジョブは対象 exe（プロファイルの `artifact`、無ければ `artifacts[0]`）の存在を確認してから run に入る。存在しない場合は `failed` / 理由が分かる `detail` を `.status` へ書く。
- 既存の `start <slug> <profile>` / `status <slug>` / `stop <slug>` 語彙、`.status` / `.log` の形式、エンコーダゲート、同時実行1件の意味論は変更しない。

## 変更先

- remote 中継 runner:
  - `\\192.168.2.114\Build\relay\job-runner.ps1`
  - `\\192.168.2.114\Build\relay\profiles.json`
- local submitter:
  - `S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build_remote.ps1`

## 保全

- `job-runner.ps1` バックアップ:
  - `\\192.168.2.114\Build\relay\job-runner.ps1.bak-20261203-run-only`
- `profiles.json` バックアップ:
  - `\\192.168.2.114\Build\relay\profiles.json.bak-20261203-run-only`

## remote runner の挙動

- 非 `runOnly` プロファイル:
  - 従来どおり `queued -> building(detail=configure/build) -> running -> done/failed/stopped`。
- `runOnly: true` プロファイル:
  - 従来どおり gate で `queued`。
  - gate 解除後、`artifact` / `artifacts[0]` を `workRoot` 配下で確認。
  - 対象 exe があれば configure/build を飛ばし、直接 run phase へ進む。status には `buildExit=0` を残す。
  - 対象 exe が無ければ `state=failed`、`detail=runonly-artifact-missing` または `runonly-artifact-missing-config`。

## local submitter の挙動

- `runOnly: true` のプロファイルでは、明示的に `-SyncOnly` を渡さない限り robocopy sync を飛ばす。
- `runOnly` では `<slug>_build` ビルドマイルストーンを書かない。run terminal `<slug>_run.status` / `.log` / `.meta` / `.watch.json` と `runArtifacts` 回収は従来どおり。
- `done` 時に `runOnly` のビルド成果物 `artifacts` は回収しない。これにより同一 exe の再実行時に巨大 exe / PDB の無駄転送を避ける。

## 使い方

基本形は従来と同じで、profile を `runOnly` 付きに変えるだけ:

```text
pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build_remote.ps1" -Slug <slug> -Profile <runOnlyProfile> -Detached
```

`fps` 系 profile の再実行例（概念）:

```json
{
  "runOnly": true,
  "artifact": "scratch\\build\\...\\ps2EntryRunner.exe",
  "runCommand": "... \"scratch\\build\\...\\ps2EntryRunner.exe\" \"scratch\\extracted\\SLPM_666.60\"",
  "runArtifacts": ["run.log"]
}
```

## 検証用プロファイル

- `selftest-run-only`:
  - `workRoot`: `C:\Build\relay-test`
  - `artifact`: `build\Release\selftest.exe`
  - `runOnly`: `true`
  - 既存 exe をそのまま run phase だけで使う軽量検証用。

## 検証状況

- 2026-12-03 投入:
  - slug: `relay_runonly_selftest_1`
  - profile: `selftest-run-only`
  - 投入時 remote status: `state=queued`, `blockedBy=other-build`, `detail=waiting-gate`
- 次確認: 現行 FPS remote 診断のビルド/実行が終わった後、`relay_runonly_selftest_1` が `building` を経ずに `running` へ遷移し、`run.log` と local mirror が生成されることを確認する。
- 2026-12-03 18:46 JST 検証完了:
  - `relay_runonly_selftest_1` は queued 競合を避けるため停止済み。検証完了は新 slug `relay_runonly_selftest_2` で確認。
  - remote status: `state=done`, `runDetail=completed`, `buildExit=0`, `runExit=0`, `exit=0`, updated `2026-12-03T18:46:10+09:00`。
  - remote `build.log`: `run-only accepted; artifact=...` → `run starting` → `run exit: 0`。`building` 遷移は出ない。
  - local milestone: `relay_runonly_selftest_2_run.*` のみ生成。`relay_runonly_selftest_2_build` は未生成。
  - remote `run.log` に `run-phase-selftest-runonly` 出力を確認。
  - 判定: `runOnly` ルートは remote 側で configure/build 省略・artifact gate・run phase 実行、local 側で sync/build milestone/artifact 回収抑制、run terminal mirror 生成を満たす。
