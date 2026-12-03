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

## 次候補（未実装）

1. FPS diagnostic run の `runTimeoutMinutes` を watcher 完了より前に余裕を持たせる。
2. remote runner の log append を一時ファイルから rename する方式へ変更する。
3. local watcher が共有ロックを避ける read-share を使う。
4. 診断 run では remote log ではなく remote status + 定期 artifact copy のみで完了判定する。

本件は main dispatch blocker ではない。
