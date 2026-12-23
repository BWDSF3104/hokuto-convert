# 2026-12-03 その12: background_process start の長時間ブロックを detached 投入で是正

Status: 実施済み。以後の `background_build_remote.ps1` remote 投入と planned frame watcher は `-Detached` 付きへ変更。**2026-12-23 superseded**: 切り離し方式は専用フォルダ `\Kilo\BackgroundBuild\` のスケジュールタスク自動切り離しへ移行（`-Detached` は互換のみ）。詳細: Common_Operations `docs/ai/decisions/2026-12-23-scheduled-task-auto-detach.md`。

## 指示の要旨

ユーザー指示（2026-12-03 その12）は、`background_process start` の長時間ブロックについて原因と構造的是正を記録・実施するもの。要点は次。

1. `background_process start` は長時間プロセスの起動で戻りが不安定であり、1001 秒 error の実例がある。以後の投入はこの前提で設計する。
2. watcher をラッパーのプロセスツリーから分離し、標準出力を保持しない別プロセスとして起動し、状態ファイル経由でのみ連携する。
3. 投入形をツール呼び出しが構造的に待てない形へ変更し、変更後の初回投入で数秒以内に返ることを実測する。
4. `fps_v3_minimal_test_1` へは remote job として介入しない。完了は status / 成果物で取り込む。

## 原因の確定・推定

- 確定: 2026-12-03 の remote 投入は同一正典形であり、手順逸脱はない。
- 確定: `background_process start` の戻り所要時間は 0 秒／120 秒／1001 秒級へばらついた。`fps_v3_minimal_test_1` 投入は 1001 秒後に error で終了した。
- 推定: 12:47 の commit `493e0a1` で追加した planned frame watcher がラッパー出力ハンドルを保持し、`start` がパイプ閉鎖待ちになった可能性が高い。120 秒級は watcher 追加前にもあり、長時間 polling ラッパー自体が素地。

## 是正方針

- `background_build_remote.ps1` に `-Detached` を追加し、launcher は `Start-Process` で自身と同じスクリプトを detached child として起動する。
- child の stdout/stderr は `scratch\detached\<slug>.<stamp>.stdout.log` / `.stderr.log` へリダイレクトし、tool 側へパイプを残さない。
- launcher は child PID と diagnostic log 経路を出力して即 exit する。
- 以後、remote submission と `-WatchExisting` watcher は `-Detached` を既定で付けた `background_process start` 投入へ変更する。

## 検証

- `docs/ai/tmp/measure_background_build_remote_detached.ps1` で `-Detached` launcher を `Start-Process -Wait` で計測。
- 2026-12-03 13:41 JST 実測:
  - `measure_elapsed_seconds=1.4623365`
  - `detached_child_pid=15948`
  - detached stderr `S:\Documents\Kilo_Commons\HokutoConvert\scratch\detached\its12_measure_probe_3.20261203T134127.stderr.log` は空。
- `background_process start` による分離起動プローブでは `bgp_23a348d6b0018g4IDI3Ulw8Z8b` が短時間で `exited` へ遷移した。

## 正典コマンド

Remote submission:

```text
pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build_remote.ps1" -Slug <slug> -Profile <profile> -SyncVendorFps -Detached
```

Planned frame watcher:

```text
pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build_remote.ps1" -Slug <slug> -Profile <profile> -WatchExisting -PlannedFrame <frame> -PollSeconds 60 -LocalOutputDir scratch -MilestoneWorkdir "S:\Documents\Kilo_Commons\HokutoConvert" -Detached
```

`background_process start` で launch だけ行い、`monitor` や `ready.pattern` で終端を待たない。完了は local status / milestone / `bg-build-notify` / ntfy / status 照合で取り込む。

## 関連

- Known issue: `docs/ai/known-issues/KI-20261203-23-background-process-start-detached-launch.md`
- 前の長時間ジョブターン手放し方針: `docs/ai/decisions/2026-12-03-long-job-turn-release.md`
