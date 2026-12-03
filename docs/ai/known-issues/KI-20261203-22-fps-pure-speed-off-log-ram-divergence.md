# FPS pure speed control の off-log build / 診断 env 差で RAM 分岐

**Date**: 2026-12-03  
**Status**: Open

## 症状

`fps_v3_pure_speed_control_1`（remote profile `fps-pdb-vendor-fps-minimal-off`）の vblank 進行は `vblank13700` 到達後に remote stop されたが、main / `fps_full_rebase_gate_2` と state compare すると vblank3800 で `ram` / `parts_ram` だけ分岐した。

実測:
- pure speed: `ram=0xc1ff094b7a35bf71`
- `fps_full_rebase_gate_2`: `ram=0x66e5357820a13936`
- `main_capture_fullenv_10_run`: `ram=0x66e5357820a13936`
- `main_capture_fullenv_11_run2`: `ram=0x66e5357820a13936`
- `ctx`, `cpu`, `gpr128`, `cop0`, `cop1`, `cop2`, `vu0`, `delay`, `sched`, `ready`, `pending`, `alarm`, `deadline`, `eeCycle`, `heapEnd` は一致。

## 判定

`PS2X_SCHED_DETERMINISTIC=1`・`PS2X_STATE_HASH=100` を含む正典 env 側で、guest RAM 内容が off-log build 系統でずれている。dispatch 進行そのものではなく、診断ログ / GS stats / perf log / host presentation 経路の設定差が guest RAM のタイミング依存部分へ影響している可能性が高い。

## 影響

DriveReview v3 の `fps-pdb-vendor-fps-minimal-off` pure speed control は main integration admission gate を通さない。Step2 全体を不採用にする材料ではなく、原因を小単位へ切り分ける必要がある。

## 次の分離

- `fps_v3_minimal_test_1` / profile `fps-pdb-vendor-fps-minimal-test`:
  - build tree は `scratch/build/PS2Recomp_fps_pdb`。`AGRESSIVE_LOGS=ON` / `RUNTIME_LOGS=ON` / `IOP_RPC_TRACE=ON` で、pure speed の off-log build（`PS2Recomp_fps_pdb_off`）とは違う。
  - env は `PS2X_CALLBACK_STACK_DIAG=1` / `PS2X_R004_DIAG_STOP=1` / `PS2X_STATE_HASH=100` / `PS2X_GUEST_HEAP_GUARD=0` / `PS2X_SCHED_DETERMINISTIC=1` / `PS2X_PERF_LOG=1` を設定し、`PS2X_GS_STATS` は未設定。gate2 は `PS2X_GS_STATS=1` を設定する。
- したがって `fps_v3_minimal_test_1` は「off-log build 系統」ではなく、logs-on build で GS_STATS 欠落を分離する control に近い。
- 分岐が同じ vblank3800 に出るなら `PS2X_GS_STATS` 欠落または host pacing 差側。
- gate2 / main と一致するなら off-log build config 差側。

## 2026-12-03 minimal_test 実測による更新

- `fps_v3_minimal_test_1` は remote runner 側 `run.log` file lock で `failed` になった。その15 自力回収で remote build.log は `build exit:0 @13:26:28`、run timeout 30 分後の `13:56:28 runner error: run.log access denied` を確認。run log は `vblank100..45500` まで回収済みで、guest crash / missing-target ではなくジョブ終端処理側の失敗。
- 一意名コピー後の `r011_state_hash_compare.py` 実測:
  - `fps_v3_minimal_test_1` と `fps_v3_pure_speed_control_1` の `ram` / `parts_ram` は vblank3800 で `0xc1ff094b7a35bf71` に一致して分岐。
  - `fps_full_rebase_gate_2`、`main_capture_fullenv_10_run`、`main_capture_fullenv_11_run2` は vblank3800 で `0x66e5357820a13936` 側。
  - `ctx`, `cpu`, `gpr128`, `cop0`, `cop1`, `cop2`, `vu0`, `delay`, `sched`, `ready`, `pending`, `alarm`, `deadline`, `eeCycle`, `heapEnd` は一致。
- したがって logs-on / logs-off 単独の差ではなく、`vendor_fps` Step2 系統そのものが main / full-rebase 側と RAM 分岐している可能性が上がった。ただし minimal/pure の共通因子は `PS2X_GS_STATS` 未設定と LTO ON build tree で、gate2 / main は `PS2X_GS_STATS=1` かつ ninja dev LTO OFF 側。
- 次の分離 remote: `fps_v3_lto_gsstats_control_1` / profile `fps-pdb-vendor-fps`（logs-on / LTO ON / `PS2X_GS_STATS=1`）。ここが main / gate2 と一致するなら `PS2X_GS_STATS` 欠落側、分岐するなら LTO ON build tree 側の候補。
- control 途中 log 実測: `fps_v3_lto_gsstats_control_1` の watcher log に `vblank400..9100` があり、`vblank3800` で `ram=0xc1ff094b7a35bf71`。これは minimal/pure と一致し gate2/main の `0x66e5357820a13936` と分岐。control/pure/minimal 3 本だけの比較は `DETERMINISTIC`。
- `fps_v3_lto_gsstats_control_1` terminal 実測: remote status は `state=stopped`, `updated=2026-12-03T15:02:50`。remote job dir の `run.log` は `1,481,811 bytes @15:02:48`。local mirror log は `remote_run_terminal ... state=stopped buildExit=1 runExit=1 exit=1` で、これは FPS 例外方針に従い agent が remote stop した結果。
- 一意名コピー `scratch/fps_v3_lto_gsstats_control_1_full.log` 後の full state compare: `fps_v3_lto_gsstats_control_1_full` / `fps_v3_minimal_test_1` / `fps_v3_pure_speed_control_1` だけで `DETERMINISTIC`。gate2 / main 側との common 比較では `ram` / `parts_ram` first diff `vblank3800` で control 側 `0xc1ff094b7a35bf71`、gate2/main 側 `0x66e5357820a13936`。
- perf 窓比較: `ps2_perf_window_report.py --range demo:9000-13700` 実測で control の `demo:9000-13700 host_avg=13.9`。gate2 側の `demo:9000-13700 host_avg=11.3` より速いが、guest RAM が非決定。
- 現時点の判定: logs / `PS2X_GS_STATS` より LTO ON / PDB build tree 側の候補が強い。LTO ON 系は速いが main admission gate で要求する deterministic control ではない。次は LTO OFF 側 logs-on control（gate2）と LTO ON 側 logs-on control（control）の diff として、`vendor_fps` GS Step2 / bounds batching / host pacing 経路の小単位分離へ進む。
- `fps_v3_minimal_test_2` 再検証: agent remote `stop` で clean terminal `state=stopped @15:38:51`。full log `1,014,248 bytes`。minimal2 / minimal1 / pure / control の 4 本だけでは `DETERMINISTIC`、gate/main 混在では `vblank3800` RAM 分岐が再現。perf 窓 `demo:9000-13700 host_avg=13.6`。`fps_v3_minimal_test_1` の file lock は content ではなくジョブ終端処理構成の問題と確定。
- 切り分けは logs/env だけでなく、`vendor_fps` の GS Step2 / bounds batching / host pacing 経路の小単位 diff へ移す。
- `fps_v3_minimal_ltoff_1` / LTO OFF logs-on control: remote `state=stopped @16:00:49`、full log `1,025,459 bytes @16:00`。`demo:9000-13700 host_avg=11.3`。state compare では gate2 / main 側 `0x66e5357820a13936` と一致し、minimal2 / minimal1 / pure / control 側 `0xc1ff094b7a35bf71` とは `vblank3800` の `ram` / `parts_ram` で分岐。これにより logs-on / `PS2X_GS_STATS` 未設定の単独差ではなく、LTO ON / PDB build tree 側の RAM 分岐候補が強い。LTO OFF deterministic 側は gate2 と同じ host_avg で FPS 改善なし。

## その18 以降: v3 統合判断と flavor 分岐調査（2026-12-03）

- ユーザー判断: Step2 は LTO OFF deterministic control 基準で速度が変わらないため、現状 main へ統合しない。DriveReview v3 の最終判定として記録する。正典: `docs/ai/decisions/2026-12-03-fps-v3-step2-not-integrated.md`。
- 小変更単位の A/B は統合判断工程として終了。ただし flavor 間 RAM 分岐の領域特定と描画影響判定は調査対象として remote 診断を許可する。
- 調査用診断:
  - `vendor_fps/PS2Recomp/ps2xRuntime/src/lib/Kernel/EeScheduler.cpp` に `PS2X_STATE_RAM_CHUNKS=1` 追加。`[r011:state-parts]` の末尾に 1MB 単位 `ram_0..ram_31` hash を出力し、分岐する RAM 領域を絞り込む。
  - `vendor_fps/PS2Recomp/ps2xRuntime/src/lib/ps2_runtime.cpp` に main vendor 側の R013 採取装置を移植。`PS2X_R013_TARGET_VBLANK=13700` で `rdram.bin` / `frame.png` / `meta.txt` / `gp_watch.txt` / `gs_registers.txt` / `scheduler.txt` / `ee_context.txt` / `tick_ring.txt` を出す。
  - remote profiles.json に `fps-diag-rambranch-lton-off-dump` / `fps-diag-rambranch-ltoff-ninja-dump` を追加。バックアップ: remote `C:\Build\relay\profiles.json.bak-20261203-fps-ram-divergence`。
- 投入ジョブ: 最初に起動した `fps_rambranch_diag_lton_1` / `fps_rambranch_diag_ltoff_1` は vendor_fps の R013 移植前に sync していたため停止し、診断移植後の `fps_rambranch_diag_lton_2` / `fps_rambranch_diag_ltoff_2` を再投入した。
- v3 chunk 実測（2026-12-03 18:18 JST）:
  - `fps_rambranch_diag_lton_3` は target vblank13700 で clean terminal `exit=0`、run.log `945,886 bytes`、dump `36,245,060 bytes` 回収済み。
  - `fps_rambranch_diag_ltoff_3` は build exit0 後に run 継続中だが、partial log で vblank8600 まで到達。
  - `python docs\ai\tmp\r011_ram_chunk_first_diff.py scratch/fps_rambranch_diag_lton_3_full.log scratch/fps_rambranch_diag_ltoff_3_partial.log --vblank-max 10000` の first diff:
    - `ram` vblank3800
    - `ram_9` vblank3800
    - ltoff `ram_9=0x798ae3678de65962`, lton `ram_9=0x698eae16bf342a69`
  - 1MB chunk `ram_9` は候補アドレス範囲 `0x900000..0x9FFFFF`。v3 診断では全体の RAM 分岐をこの 1MB へ絞れた。
- 2026-12-03 18:25 JST v3 terminal full compare 更新:
  - `fps_rambranch_diag_ltoff_3` は remote `state=done`, `runExit=0`, updated `2026-12-03T18:23:18+09:00`。run.log `1,036,195 bytes`, dump local `scratch/fps_rambranch_diag_ltoff_3_dump` を回収。
  - full log chunk compare: first diff は `ram` / `ram_9` @ `vblank3800`。追加で `ram_3` @ `vblank12000`、`ram_1e` @ `vblank13700` が分岐。
  - target vblank13700 `rdram.bin` byte compare: `0x9d2600` 系列、`0x9d4600` 系列、`0x1e58710` に diff。first byte diff `0x9d2604`。
  - `gp_watch.txt`, `gs_registers.txt`, `scheduler.txt` は一致。`tick_ring.txt` の target dma/gif/pc/ra は一致。`frame.png` はサイズ差あり。
  - 分岐バイトは IEEE754 float の下位 LSB 差。例: `0x9d2604` ltoff `0x43597610` / lton `0x4359760c`, `0x9d4604` ltoff `0x443e5d84` / lton `0x443e5d83`, `0x1e58710` ltoff `0xc077c39a` / lton `0xc077c393`。
  - 現時点の候補: LTO ON/off-log flavor 差そのものではなく、guest heap 上の float state（timer 依存の物理量・位置・タイマ値の可能性）が LTO 系統で 1〜2 LSB ずれる経路。allocator list / dlmalloc / request / disp control は一致しているため、まずこれらの float field を所有する object 型と更新命令を特定する。

## その23 owner mapping 実測（2026-12-03）

- `0x9d2600` / `0x9d4600` は同一 heap block。header `0x009d23e0`, object `0x009d2400`, size `0x00010020`。target offset は `0x9d2600=+0x0200`, `0x9d4600=+0x2200`。object 参照は `0x00308970`, `0x00ab5a48`, `0x00ab5aa4`, `0x00de5e70`。`0x00308970` 窓には object pointer と size `0x00010000` があり、隣接 buffer descriptor として `0x008d23e0` / `0x00100000` を持つ。
- `0x009d2400` の内容は `{x,y,z,command-ish word}` 列で、z は `23000` / `0`、第 4 word は `0x26000000` / `0x26260026` など。GS/draw primitive packet か vertex buffer 候補。
- `0x1e58710` は heap block header `0x01e51420`, object `0x01e51440`, size `0x0000b120` 内の `+0x72d0`。gp_watch の record slot `0x2fc4c0=0x1e51040` は manager object (header `0x01e51020`, object `0x01e51040`, size `0x400`) を指し、manager object 内 `0x1e51040` / `0x1e51080` に pool 先頭 `0x1e51440` への pointer がある。
- manager object 内 `0x1e51120` に record base pointer 列があり、target は base `0x1e58690` の `+0x80`。pool 先頭からの record index は `124`。record idx 124 は parent `0x0077` 側 child 群で、`+0x7c` / `+0x80` に `±15.524` / `±3.871` 前後の対称 float pair がある。scene/object child vector 候補。
- target PC `0x1027a8` は syscall `0x44` `WaitSema` wrapper return。return 先 `ra=0x297d98` は display queue / packet 制御側の関数。allocator list / dlmalloc / request / disp control hash 一致と整合。
- frame PNG compare: lton/ltoff で byte diff `8949/1310720` (`0.683%`)、`>50` diff `2034` byte、`>200` diff `143` byte。max diff は `255` だが例示は輪郭縁の色差。全体シーン差ではなく描画境界の差として強い。
- 現時点の判定: この採取点では scheduler / gp_watch / gs_registers / target pc/ra/dma/gif 一致、allocator list 一致。分岐 field は draw buffer / record child vector の float LSB 差。ゲーム進行状態の分岐は未確認。更新命令と全シーン影響は未確定なので KI は Open として残す。

## 関連正典

- `docs/ai/decisions/2026-12-03-fps-main-integration-admission-gate.md`
- `docs/ai/decisions/2026-12-03-fps-perf-window-comparison-design.md`
- `tools/analysis/r011_state_hash_compare.py` の basename 衝突・一意名コピー注意（KI 索引ではなく tool usage 側へ移動）
