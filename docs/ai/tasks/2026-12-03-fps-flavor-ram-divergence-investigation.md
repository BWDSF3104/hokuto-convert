# FPS flavor RAM 分岐調査

**Status**: 完了
**Date**: 2026-12-03
**Next Action**: record pool 0x01e51440 の record idx 124 field +0x80 と heap object 0x009d2400 の packet/vector field を更新する命令列を特定し、ゲーム進行影響の有無を DriveReview v3 最終報告へ確定する

## 意図 / 背景

ユーザー判断（2026-12-03）: Step2 は LTO OFF deterministic control 基準で速度が変わらないため、現状は main へ統合しない。これを DriveReview v3 の最終判定へ織り込む。小変更単位の A/B は統合判断のための工程だったので、今後は remote ジョブを割かない。ただしビルド flavor 間の RAM 分岐調査に remote 診断が必要な場合はその限りではない。

調査対象: LTO ON / PDB build tree 系と LTO OFF / ninja build tree 系で、`r011_state_hash_compare.py` による比較が vblank3800 の `ram` / `parts_ram` で分岐する原因。既存実測では `eeCycle`, `ctx`, `cpu`, `gpr128`, `cop1`, `sched`, `ready`, `pending`, `alarm`, `deadline`, `heapEnd` は一致し、RAM だけが分岐する。目的は (1) 分岐 RAM の領域・アドレス特定、(2) 同一 vblank の描画・進行状態の実影響判定、(3) 原因仮説の証拠付き絞り込み。

## 調査結果 / 変更内容

- DriveReview v3 最終判定を `docs/ai/decisions/2026-12-03-fps-v3-step2-not-integrated.md` に記録。Step2 は main 統合不採用。理由は LTO OFF deterministic control 基準で速度改善が確認できず、LTO ON / PDB family は vblank3800 RAM 分岐で main integration admission gate を通さないため。
- 診断装置移植: remote 比較で `ram` 単独 hash から 1MB 単位 `ram_0..ram_31` まで特定するため `PS2X_STATE_RAM_CHUNKS=1` を追加。target vblank 13700 で `rdram.bin`, `frame.png`, `gp_watch.txt`, `meta.txt`, `scheduler.txt`, `gs_registers.txt`, `tick_ring.txt` を採取するため main vendor 側の R013 装置を vendor_fps へ移植。
- 同期経路の落とし: remote sync は `scratch\vendor_fps` を対象にする。初回編集は `vendor/fps` だけに行われ、v1/v2 は診断なしで走った。以後 remote 診断は `scratch\vendor_fps` へ反映済みの v3 を使う。
- 比較補助スクリプト: `docs/ai/tmp/r011_ram_chunk_first_diff.py` と `docs/ai/tmp/r013_rdram_bin_diff.py` を準備。
- `fps_rambranch_diag_lton_3` build 完了/run 開始確認:
  - local milestone: `fps_rambranch_diag_lton_3_build.status` `exit:0`
  - remote status: `state=running`, `buildExit=0`, `pid=13480`, updated `2026-12-03T18:05:31+09:00`
  - remote build.log tail: `build exit: 0` → `run starting ... timeoutMinutes=35`
  - remote exe: `C:\Build\HokutoConvert\scratch\build\PS2Recomp_fps_pdb_off\ps2xRuntime\Release\ps2EntryRunner.exe` `56,331,776 bytes @ 2026/12/03 18:05`
  - detached watcher: `scratch/fps_rambranch_diag_lton_3_partial.log` へ copy。`ram_0..ram_1f` 出力を観測。
  - 部分 state compare: `python tools/analysis/r011_state_hash_compare.py scratch/fps_rambranch_diag_lton_3_partial.log scratch/main_capture_fullenv_14_run.log scratch/fps_v3_minimal_ltoff_1_full.log`
    - common vblanks `132`, first diff `ram` / `parts_ram` @ `vblank3800`
    - `fps_rambranch_diag_lton_3_partial` hash `0xc1ff094b7a35bf71`; main/ltoff hash `0x66e5357820a13936`

- `fps_rambranch_diag_lton_3` terminal 完了:
  - remote status: `state=done`, `buildExit=0`, `runExit=0`, `runDetail=completed`, updated `2026-12-03T18:14:02+09:00`
  - run.log local: `scratch/relay_artifacts/fps_rambranch_diag_lton_3/run.log` `945,886 bytes @ 2026-12-03 18:14:02`
  - 一意比較用 log: `scratch/fps_rambranch_diag_lton_3_full.log`
  - dump dir remote: `C:\Build\HokutoConvert\scratch\r013_fps_ram_branch_diag_lton_off_1`
  - dump local: `scratch/fps_rambranch_diag_lton_3_dump` 10 files `36,245,060 bytes`
    - `rdram.bin` `33,554,432 bytes @18:14:02`, `frame.png` `582,986 bytes @18:14:02`, `meta.txt` `267 bytes @18:14:02`
  - target vblank13700 の state parts: `ram=0x98d501faa67e29f3`, `ram_0=0xf4cbe302f561327`, `ram_1=0x5d46e4f1e1f6db4e`, `ram_1c=0xa96777069d622325`, `ram_1d=0xa96777069d622325`
- `fps_rambranch_diag_ltoff_3` build 完了/run 開始確認:
  - local milestone: `fps_rambranch_diag_ltoff_3_build.status` `exit:0`
  - remote status: `state=running`, `buildExit=0`, `pid=13732`, updated `2026-12-03T18:14:36+09:00`
  - remote exe: `C:\Build\HokutoConvert\scratch\build\PS2Recomp_fps_dev_noltcg_ninja\ps2xRuntime\ps2EntryRunner.exe` `56,749,056 bytes @ 2026/12/03 18:14`
- chunk 絞り込み partial 実測:
  - `python docs\ai\tmp\r011_ram_chunk_first_diff.py scratch/fps_rambranch_diag_lton_3_full.log scratch/fps_rambranch_diag_ltoff_3_partial.log --vblank-max 10000`
  - first diff `ram` / `ram_9` @ `vblank3800`
  - `ram_9` ltoff `0x798ae3678de65962`, lton `0x698eae16bf342a69`
  - 候補領域: 1MB chunk `0x900000..0x9FFFFF`

- `fps_rambranch_diag_ltoff_3` terminal 完了:
  - remote status: `state=done`, `buildExit=0`, `runExit=0`, `runDetail=completed`, updated `2026-12-03T18:23:18+09:00`
  - run.log local: `scratch/relay_artifacts/fps_rambranch_diag_ltoff_3/run.log` `1,036,195 bytes @ 2026-12-03 18:23:18`
  - 一意比較用 log: `scratch/fps_rambranch_diag_ltoff_3_full.log`
  - dump dir remote: `C:\Build\HokutoConvert\scratch\r013_fps_ram_branch_diag_ltoff_ninja_1`
  - dump local: `scratch/fps_rambranch_diag_ltoff_3_dump` 10 files
    - `rdram.bin` `33,554,432 bytes`, `frame.png` `582,176 bytes`, `meta.txt` `270 bytes`
  - target vblank13700 meta: `reason=target-vblank`, `host_tick=6009 loop_tick=6010 elapsed_s=521.289`, `pc=0x1027a8`, `ra=0x297d98`, `dma=7435`, `gif=7435`, `gs_write=0`, `vif_write=0`
- full chunk compare 実測:
  - `python docs\ai\tmp\r011_ram_chunk_first_diff.py scratch\fps_rambranch_diag_lton_3_full.log scratch\fps_rambranch_diag_ltoff_3_full.log`
  - common vblanks `137`, range `0..20000`
  - first diff `ram` / `ram_9` @ `vblank3800`
  - additional first diffs: `ram_3` @ `vblank12000`, `ram_1e` @ `vblank13700`
  - `ram_9` ltoff `0x798ae3678de65962`, lton `0x698eae16bf342a69`
  - `ram_3` ltoff `0x8900868d857d999d`, lton `0x775ed0a8e2045c23`
  - `ram_1e` ltoff `0x1e435c285dcc2176`, lton `0xc5f20439cd9a6df`
- target `rdram.bin` byte compare 実測:
  - `python docs\ai\tmp\r013_rdram_bin_diff.py scratch\fps_rambranch_diag_ltoff_3_dump\rdram.bin scratch\fps_rambranch_diag_lton_3_dump\rdram.bin`
  - 64KB chunk diff: `0x009d0000`, `0x01e50000`; first diff chunk `0x009d0000`, total diff chunks `2`
  - 4KB chunk diff: `0x009d2000`, `0x009d4000`, `0x01e58000`; first diff byte `0x009d2604`
  - `python docs\ai\tmp\r013_rdram_range_diff.py ... 0x009d2600,0x009d2680 0x009d4600,0x009d4680 0x01e58700,0x01e58760`
  - `0x9d2600` 側 diff: `+0x04`, `+0x10`, `+0x14`, `+0x34`, `+0x60`, `+0x70`, `+0x74`
  - `0x9d4600` 側 diff: 同じ `+0x04`, `+0x10`, `+0x14`, `+0x34`, `+0x60`, `+0x70`, `+0x74`
  - `0x1e58700` 側 diff: `+0x10` のみ
  - 例: `0x9d2604` ltoff `0x43597610` / lton `0x4359760c`, `0x9d4604` ltoff `0x443e5d84` / lton `0x443e5d83`, `0x1e58710` ltoff `0xc077c39a` / lton `0xc077c393`
  - 分岐バイトは IEEE754 float の下位 LSB が 1〜2 だけ違う形で、allocator list / dlmalloc / request / disp control 値の差ではない。
- target 付随比較:
  - `gp_watch.txt`, `gs_registers.txt`, `scheduler.txt` は byte 一致。
  - `tick_ring.txt` は loop 番号窓は違うが target vblank13700 で `dma=7435`, `gif=7435`, `pc=0x1027a8`, `ra=0x297d98` は一致。
  - `frame.png` は ltoff `582,176 bytes` / lton `582,986 bytes` で差。
  - PNG pixel compare (`docs/ai/tmp/r013_png_frame_compare.py`): `640x512 RGBA`、byte diff `8949/1310720` (`0.683%`)。diff 内訳は `>1`: `4216`、`>5`: `3328`、`>50`: `2034`、`>100`: `885`、`>200`: `143`。max diff は `255` だが例示は輪郭縁の色差。全体シーン差ではなく描画境界の差として強い。

- その23 owner mapping 実測:
  - `0x9d2600` / `0x9d4600` は同一 heap block。header `0x009d23e0`、object `0x009d2400`、size `0x00010020`。target offset は `0x9d2600=+0x0200`、`0x9d4600=+0x2200`。
  - object `0x009d2400` への参照は static descriptor `0x00308970`、dynamic refs `0x00ab5a48` / `0x00ab5aa4` / `0x00de5e70`。`0x00308970` 窓には `0x009d2400` と `0x00010000` が並び、隣接 entry に別 buffer `0x008d23e0` / size `0x00100000` がある。
  - `0x009d2400` 先頭は `{x,y,z,command-ish word}` 列。z は `23000`、第 4 word は `0x26000000` / `0x26260026` など。分岐する `0x9d2600` 系列も `{x,y,z,command-ish word}` で、z は `23000` / `0`。GS/draw primitive packet か vertex buffer 候補。
  - `0x1e58710` は heap block header `0x01e51420`、object `0x01e51440`、size `0x0000b120` 内の `+0x72d0`。gp_watch の `record_pool 2fc4c0=0x1e51040` は manager object block (header `0x01e51020`, object `0x01e51040`, size `0x400`) を指す。manager object 内の `0x01e51040` と `0x01e51080` に pool 先頭 `0x01e51440` への pointer がある。
  - manager object 内 `0x01e51120` に record base pointer 列 `0x01e581f4`, `0x01e582e0`, `0x01e583cc`, `0x01e584b8`, `0x01e585a4`, `0x01e58690`, `0x01e5877c`, `0x01e58868`。`0x1e58710` は base `0x1e58690` からの `+0x80`。pool 先頭からの index は `124`。
  - record idx 124 は parent key `0x0077`、sibling 列の一部で、`+0x7c` / `+0x80` に `±15.524` / `±3.871` 前後の float pair を持つ。隣接 child record と対称で、scene/object child の位置または offset vector 候補。
  - target PC `0x1027a8` は syscall `0x44` = `WaitSema` wrapper の return。return 先 `ra=0x297d98` の function は `-0x7DAC($gp)` / `-0x7DA8($gp)` を引数に syscall 群を呼ぶ表示 queue / packet 制御経路。allocator list / dlmalloc / request / disp control hash が一致していることと整合。
  - 現時点判定: この採取点では scheduler / gp_watch / gs_registers / target pc/ra/dma/gif 一致、allocator list 一致。分岐 field は display packet / draw buffer と record manager child vector の float LSB 差。ゲーム進行状態の分岐はこの採取点では未確認。ただし更新命令と全シーン影響は未確定で、DriveReview v3 最終報告にはこの留保を保つ。

## その23 計画反映（2026-12-03・ユーザー承認済み）

- 正典: `docs/ai/decisions/2026-12-03-its23-approved-execution-plan.md`。
- 分岐調査の決着を DriveReview v3 クローズの直近マイルストーンにする。
- `0x9d2600` / `0x9d4600` / `0x1e58710` の float field について、owner、FP / timer 分岐原因、ゲーム進行への影響の有無を判定する。
- 決着後は DriveReview v3 最終報告へ引き渡し、Step2 不統合の判断と RAM 分岐調査の結論を統合する。

## 結論（DriveReview v3 引き渡し）

- 分岐の実体は draw / scene heap の float LSB 差。`0x9d2600` / `0x9d4600` は `{x,y,z,command-ish}` packet / vertex buffer 候補、`0x1e58710` は record pool child record の vector field。
- この採取点では allocator / request / disp control / scheduler / target pc/ra/dma/gif が一致し、ゲーム進行状態の分岐は未確認。frame diff は 0.683% byte、主として輪郭縁の色差。
- したがって RAM 分岐は main dispatch blocker ではない。Step2 main 統合は deterministic FPS 改善がないため不採用のままとする。
- 更新命令の完全特定は DriveReview v3 blocker にはしない。追加で調べるなら record pool 系統と packet buffer 系統の分離実験になるが、現状の承認済み範囲では行わない。

## Verification

- 2026-12-03 18:17 JST: `fps_rambranch_diag_lton_3` は exit0・run.log/dump 回収済み。`fps_rambranch_diag_ltoff_3` は build exit0・run 継続中。terminal 後に chunk/dump 比較を完了する。
- 2026-12-03 18:25 JST: `fps_rambranch_diag_ltoff_3` は exit0 terminal。full log/dump 回収済み。lton/ltoff full RAM chunk compare と target `rdram.bin` byte compare 完了。target state の allocator/GS/scheduler は一致し、分岐は `0x9d2600` 系列・`0x9d4600` 系列・`0x1e58710` の float field に限定。次はこの field の owner と FP/timer 分岐原因の解析。
- 2026-12-03 19:30 JST: owner mapping 実測完了。`0x9d2600` / `0x9d4600` は heap object `0x009d2400` 内の `{x,y,z,command-ish}` 列、`0x1e58710` は record pool `0x01e51440` の record idx `124` field `+0x80` と特定。PNG compare で描画境界差を数値化。ゲーム進行影響はこの採取点では未確認、更新命令と全シーン影響は未確定。

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）
