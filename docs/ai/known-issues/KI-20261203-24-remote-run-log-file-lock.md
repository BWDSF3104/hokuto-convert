# KI-20261203-24: remote runner が run.log を file lock で失敗した

## 状態

Open（1 件観測。remote build 自体は成功し、run phase 終端時に remote runner が `run.log` を file lock で開けず `detail=runner-error` になった。local watcher / copy 接続の関与は未確定だが、直接の失敗は remote runner 側ファイルアクセス）

## 観測（実測）

- `fps_v3_minimal_test_1` の terminal 通知:
  - `remote_run_terminal slug=fps_v3_minimal_test_1 profile=fps-pdb-vendor-fps-minimal-test state=failed buildExit=1 runExit=1 exit=1`
- remote status 照合:
  - `state=failed`
  - `detail=runner-error`
  - `updated=2026-12-03T13:56:28+09:00`
- detached watcher stdout 内の remote runner error:
  - `runner error: 別のプロセスで使用されているため、プロセスはファイル 'C:\Build\jobs\fps_v3_minimal_test_1\run.log' にアクセスできません。`
- run log 自体は remote job dir へ `1,170,891 bytes @ 2026-12-03T13:56:24+09:00` で存在し、local へ `scratch\relay_artifacts\fps_v3_minimal_test_1\run.log` として回収済み。
- local terminal `.status` / `.meta` は bg-build-notify の terminal cleanup 後の可能性が高く、照合時点では存在しなかった。terminal 証拠は `scratch\fps_v3_minimal_test_1_run.log` と detached watcher stdout で確認。
- その15 自力回収: remote job dir の build.log を local `scratch\fps_v3_minimal_test_1_build.log` へ copy して確認。build phase は `13:26:28 build exit: 0`。run phase は同秒 `run starting (timeoutMinutes=30)`、`13:56:28 runner error: ... run.log ... access denied`。remote `.status` は `state=failed`, `detail=runner-error`, `updated=13:56:28`。remote `run.log` は `1,170,891 bytes @13:56:24` まで `[perf] vsync=45516` / `[r011:state-hash] vblank=45500` まで出力があり、guest 側の crash / missing-target / Game thread returned は tail に出ない。
- したがって `fps_v3_minimal_test_1` の失敗は test content の破損ではなく、remote job の run phase 終端処理が 30 分 timeout 地点で実行中 `run.log` を開けなかった構成上の失敗として扱える。watcher の planned-frame milestone は remote stop までは行わないため、以後 FPS gate は criteria 到達時に agent が remote `stop` を先に実行して terminal を整える。
- 再検証 `fps_v3_minimal_test_2` は build `exit:0 @15:23:54`、criteria 到達後の agent remote `stop` で `state=stopped @15:38:51` になり、timeout 中の file lock は発生しなかった。full state compare は minimal2/minimal/pure/control だけで `DETERMINISTIC`、gate/main 混在では first diff `vblank3800` の `ram` / `parts_ram` で minimal2 側 `0xc1ff094b7a35bf71`。perf 窓 `demo:9000-13700 host_avg=13.6`。

## 状態解析への影響

- `fps_v3_minimal_test_1` は remote runner 側 file lock で failed になったが、run log には `vblank=100..45500` の state-hash / perf が出ている。
- `fps_v3_minimal_test_1` と `fps_v3_pure_speed_control_1` は `vblank3800` で `ram` / `parts_ram` が `0xc1ff094b7a35bf71` に分岐し、`fps_full_rebase_gate_2` と main run10 / run11 は `0x66e5357820a13936` 側。
- logs-on / logs-off の差ではなく、`vendor_fps` Step2 系統そのものが main / full-rebase 側と vblank3800 で RAM 分岐する可能性が上がった。

## 以後の扱い

- 同一 slug の remote run watcher は基本 1 本だけ。既存 watcher がある場合は追加 watcher を立てない。
- remote terminal 検証は remote status、remote job dir の run.log、local relay artifact、detached watcher stdout を併用する。local `.status` / `.meta` の欠落だけで失敗判定しない。
- 次の remote FPS gate 投入時は、run log 回収前に複数 watcher が同じ remote `run.log` を読まない運用へ寄せる。

## 関連

- `docs/ai/known-issues/KI-20261203-23-background-process-start-detached-launch.md`
- `docs/ai/known-issues/KI-20261203-22-fps-pure-speed-off-log-ram-divergence.md`
- `docs/ai/decisions/2026-12-03-background-process-start-detached-launch.md`

## 重複整理（2026-12-27）
- KI-20261203-remote-runner-runlog-file-lock.md は同一現象の重複記録。canonical は本ファイルとし、重複はarchiveへ移動した。
