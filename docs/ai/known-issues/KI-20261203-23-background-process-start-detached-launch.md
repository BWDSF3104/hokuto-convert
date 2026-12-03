# KI-20261203-23: background_process start の長時間プロセス投入が返らない

Status: 是正実施（`background_build_remote.ps1` に `-Detached` を追加し、以後の remote 投入は分離起動へ変更）

## 症状

- `S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build_remote.ps1` を `background_process start` で起動したとき、tool の戻り時間が同じ 2026-12-03 内で 0 秒／120 秒／1001 秒へばらついた。
- `fps_v3_minimal_test_1` 投入では、local 投入側が 1001 秒後に error で終了した。remote job 側は `running` として観測できる状態で、ジョブの失敗ではなく投入 tool の待ち問題として扱った。

## 実測事実

- 2026-12-03 の remote 投入はすべて同一の正典形 `background_process start` + `background_build_remote.ps1` であり、手順の逸脱はない。
- `background_process start` の戻り所要時間は 0 秒／0 秒／0 秒／120 秒／120 秒／30 秒／2 秒へばらついた。
- `fps_v3_minimal_test_1` の 12:50:33 投入は 1001 秒後に error で終了した。
- 悪化のタイミングは Kilo_Commons commit `493e0a1`（remote run への予定フレーム到達 watcher 追加）直後の初回投入と一致した。
- 120 秒級の遅延は `493e0a1` 以前（09:44／09:58）にも発生しており、素地はラッパーの長時間プロセス性にある。

## 原因（推定）

- `background_build_remote.ps1` は polling 中に標準出力へ remote status/log delta を書き続ける長時間プロセスである。
- `-WatchExisting` のフレーム監視が同じラッパー出力パイプを共有した可能性が高く、`background_process start` が子プロセスの出力ハンドルクローズ待ちへ進んだ可能性が高い。
- ただし `background_process start` 自体が長時間プロセスの起動で戻りが不安定な実例があるため、以後の投入形はこの前提で設計する。

## 是正

- `S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build_remote.ps1` に `-Detached` を追加した。
- `-Detached` 指定時は `Start-Process` で同じスクリプトの子 worker を起動し、stdout/stderr を `scratch\detached\<slug>.<stamp>.stdout.log` / `.stderr.log` へリダイレクトし、launcher は即 exit する。
- 以後の remote 投入と existing job watcher は `-Detached` を付けて `background_process start` で開始する。tool は分離 worker の標準出力ハンドルを持たず、状態ファイル・通知・status 取得で完了を取り込む。

## 検証

- 2026-12-03 13:41 JST に `docs/ai/tmp/measure_background_build_remote_detached.ps1` で `-Detached` launcher を `Start-Process -Wait` して終了待ちした結果、`measure_elapsed_seconds=1.4623365` を確認した。
- 直接起動プローブでは `detached_child_pid=15948` が返り、stderr は空だった。
- 分離 worker の diagnostic log:
  - `S:\Documents\Kilo_Commons\HokutoConvert\scratch\detached\its12_measure_probe_3.20261203T134127.stderr.log`
  - 内容は空。

## 以後の投入形

Remote submission:

```text
pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build_remote.ps1" -Slug <slug> -Profile <profile> -SyncVendorFps -Detached
```

Planned frame watcher:

```text
pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build_remote.ps1" -Slug <slug> -Profile <profile> -WatchExisting -PlannedFrame <frame> -PollSeconds 60 -LocalOutputDir scratch -MilestoneWorkdir "S:\Documents\Kilo_Commons\HokutoConvert" -Detached
```

いずれも `background_process start` で launch だけ行い、`monitor` や `ready.pattern` でジョブ終端を待たない。完了は `<slug>.status`, `<slug>_run.status`, frame milestone status, `bg-build-notify`, ntfy, または status 照合で取り込む。
