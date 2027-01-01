# Remote runner の run.log file lock

**Created**: 2026-12-03
**Severity**: low / operational
**Related slug**: `fps_input_diag_gate_1`
**Related profile**: `fps-dev-noltcg-ninja-input-diag`

## 症状

remote `.114` job `fps_input_diag_gate_1` は 30分 run timeout 時点で次を終了した:

```text
runner error: 別のプロセスで使用されているため、プロセスはファイル 'C:\Build\jobs\fps_input_diag_gate_1\run.log' にアクセスできません。
```

remote `.status` は:

```text
state=failed
detail=runner-error
```

ただし `buildExit=0`、run.log は 30分分存在し、`scratch/relay_artifacts/fps_input_diag_gate_1/run.log` へコピー済み。game crash ではない。

## 観測

- job 開始: 2026-12-03 21:11:35 JST
- remote timeout: 21:41:35 JST
- run.log tail: `vblank=44900`, `host_fps=9.0` まで進行
- detached local watcher の stdout は terminal milestone と run artifact copy まで完了していた

## 原因候補

local detached watcher が remote run.log を log delta 取得用に読み取り中、remote runner が timeout 完了ログの append / status 更新で同じファイルをロックした可能性が高い。

## 影響

- FPS remote diagnostic run の game 証拠は取れる。
- job status が `failed` になり、remote terminal 判定が運用ノイズで濁る。
- jump-in cycle ではなく FPS 実験系統での diagnostics / control run で再発しうる。

## その25 追加観測

`fps_gpu_readback_diag_gate_2` でも 30分 timeout 終端時に同じ `runner-error` が出た。remote `run.log` は 1,493,453 bytes / `vblank=45100` まで保全済みで、game crash / missing-target は tail に出なかった。local copy: `scratch\relay_artifacts\fps_gpu_readback_diag_gate_2\run.log`。

## 修正（2026-12-03 その27・実施済み）

`C:\Build\relay\job-runner.ps1` の run 終端 log append を retry + fallback 化し、terminal note 失敗が job 全体を `runner-error` にしないようにした。詳細と検証実測: `docs/ai/decisions/2026-12-03-remote-runner-runlog-lock-fix.md`。

## 現在状態

Remote runner 側の直接原因は修正済み。timeout job は `state=done` / `runDetail=timeout` / `exit=124` で記録され、normal short job は `state=done` / `runDetail=completed` / `exit=0` で完了した。既存 job は起動時 script のため次 job から反映。
