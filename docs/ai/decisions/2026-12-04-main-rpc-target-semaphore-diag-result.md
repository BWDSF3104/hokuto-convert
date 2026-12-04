# main RPC target 別診断と semaphore 診断結果

**Date**: 2026-12-04
**Status**: 診断完了・数値確認
**Related task**: `docs/ai/tasks/2026-12-02-review-closeout-mainline-capture.md`
**Related decision**: `docs/ai/decisions/2026-12-04-main-f-lightweight-fps-log-removal.md`

## 目的

FPS 計測ログ軽量後の main scratch で、承認済みの次診断を実施する。

- `[r010:rpc-target]` を target 別 cap にする。
- `0x28a1b4` 手前の direct call target を command/block 境界で数える。
- semaphore 4/10 の signal 側を thread 単位で low-volume に記録する。
- manager destroy/create 前後の produce/consume/index 差分を追う。

修正は行わず、観測のみとする。

## 追加した診断観測

### RPC target 観測

- 環境変数:
  - `PS2X_MAIN_RPC_TARGET_DIAG=1`
  - `PS2X_MAIN_RPC_TARGET_DIAG_MAX` 既定 64
- 対象 target:
  - `0x123790`
  - `0x2984b4`
  - `0x2988d0`
- target 別 counter:
  - `target_total`
  - logged cap 内 full log
  - `target_total % 256` で summary 最大 8 件
- direct boundary counter:
  - `source=0x28a1b4`, `target=0x123790`, `kind=DirectCall`
  - `direct_total`

### semaphore 観測

- 環境変数:
  - `PS2X_MAIN_SEMA_DIAG=1`
  - `PS2X_MAIN_SEMA_DIAG_FROM_VBLANK=1`
  - `PS2X_MAIN_SEMA_DIAG_SIGNAL_MAX` 既定 256
  - `PS2X_MAIN_SEMA_DIAG_OTHER_MAX` 既定 64
  - `PS2X_MAIN_SEMA_DIAG_SUMMARY_EVERY` 既定 256
  - `PS2X_MAIN_SEMA_DIAG_MAX_SUMMARIES` 既定 8
- 観測 id:
  - 4
  - 9
  - 10
- 全 semaphore call で id 単位 `id_total` を数える。
- signal call は signal 単位 `signal_total` / `signal_event_total` を数える。
- log 出力は signal 系と other 系で分離し、共有 cap 飽和を避ける。

## Build

- `main_rpc_diag_build_1`: RPC target 診断追加, `exit:0`
- `main_rpc_diag_build_2`: semaphore per-op cap 追加, `exit:0`
- `main_rpc_diag_build_3`: semaphore summary 修正, `exit:0`
- log tail:
  - build1: `ps2_runtime.cpp`, `ps2_runtime.lib`, `psEntryRunner.exe`
  - build2: `Sync.cpp`, `ps2_runtime.lib`, `psEntryRunner.exe`
  - build3: `Sync.cpp`, `ps2_runtime.lib`, `psEntryRunner.exe`

## Run

- 初期 RPC 診断 run: `main_rpc_diag_gpu_run_1`
  - `exit:0`
  - meta: `vblank=12430`, `host_tick=2044`, `elapsed_s=34.1226`
  - `main-sema` 共有 cap 1024 饱和で id10 観測が不足した。
- semaphore per-op 診断 run: `main_rpc_diag_gpu_run_2`
  - `exit:0`
  - meta: `vblank=12430`, `host_tick=2036`, `elapsed_s=33.9706`
  - `main-sema` log 数: 1040
  - id10 signal 観測がまだ不十分。
- 最終診断 run: `main_rpc_diag_rpc_run_3` ではなく `main_rpc_diag_gpu_run_3`
  - `exit:0`
  - dump: `scratch/r028_main_rpc_target_diag_lightweight_gpu_12430_3`
  - meta:
    - `vblank=12430`
    - `host_tick=2048`
    - `loop_tick=2049`
    - `elapsed_s=34.168`
    - `pc=0x28a1b4`
    - `ra=0x28a1b4`
    - `dma=6324`
    - `gif=6324`
    - `frame=0`, `frame.png=2328` bytes black
  - host tick/sec: `2048 / 34.168 = 59.939`

## State compare

Command:

```text
python tools/analysis/r011_state_hash_compare.py scratch/main_no_diag_wall_run_1.log scratch/main_f_lightweight_gpu_run_3.log scratch/main_rpc_diag_gpu_run_2.log scratch/main_rpc_diag_gpu_run_3.log > scratch\main_rpc_diag_lightweight_state_compare.txt
```

Result:

```text
common_vblanks=124
verdict=DETERMINISTIC fields_first_diff={}
```

state hash 基盤と診断観測により実行状態は変わっていない。

## RPC target 数値

最終 run の主要ログ:

```text
[r010:rpc-target] label=main-123790 target=0x123790 source=0x28a1b4 kind=DirectCall target_total=1 direct_total=1 a0=1 a1=3479936 produce=2 consume=2 index_a=35 index_b=1c7f40 flag=1 mgr=0xac88e0 sema=0xa pumpThread=4 s30b110=0xab62c0 s30b114=0x426d654d s30b118=0x6b636f6c s30b120=0x0
[r010:main-direct-call] source=0x28a1b4 target=0x123790 return=0x28a1bc kind=DirectCall direct_total=1 ra=0x28a1bc produce=2 consume=2 index_a=35 index_b=1c7f40 mgr=0xac88e0 sema=0xa pumpThread=4
```

Target totals:

| target | target_total | 備考 |
|---|---:|---|
| `0x123790` | 1 | `0x28a1b4` からの DirectCall として到達 |
| `0x2984b4` | 0 | dispatch target として到達せず |
| `0x2988d0` | >= 2048 | summary が `2048` まで出た。反復 RPC target |

重要:

- `0x123790` は未到達ではない。壁直前の direct call として 1 回観測された。
- `0x2984b4` は dispatch target としては 0 件。ただし semaphore 4 の wait call の `ra=0x2984b4` は thread2 側に多数観測される。つまり `0x2984b4` 相当地点は dispatch ではなく WaitSema 復帰アドレスとして現れている可能性が高い。
- 旧 problem だった共有 cap 飽和は解消し、`0x2988d0` が多い中でも `0x123790` 到達を分離できた。

## Manager lifecycle 数値

wall destroy/create 前後:

```text
[r010:mgr-create] source=0x1231d4 mgrBefore=0x0 produce=1 consume=1 index_a=35 index_b=1c7f40 sema=0xa pumpThread=4 flag=1
[r010:mgr-destroy] source=0x28a1d4 mgrBefore=0xac88e0 produce=2 consume=2 index_a=35 index_b=1c7f40 sema=0xa pumpThread=4 flag=1
[r010:mgr-create] source=0x28a244 mgrBefore=0x0 produce=2 consume=2 index_a=35 index_b=1c7f40 sema=0xa pumpThread=4 flag=1
```

destroy/create 瞬間:

- `produce/consume`: `2 -> 2` で動かない。
- `index_a`: `35 -> 35` で動かない。
- `index_b`: `1c7f40 -> 1c7f40` で動かない。
- `sema`: `0xa` 固定。
- `pumpThread`: `4` 固定。

dump 最終 gp:

```text
gp-7DA0(signal_sema)=0x9 gp-7D94(pump_sema)=0xa gp-7D98(pump_thread)=0x4 gp-7AA8(flag)=0x1 gp-78D4(produce)=0x4 gp-78D8(consume)=0x4 gp-78E0(index_a)=0x1b gp-78EC(index_b)=0xdb
```

したがって manager destroy/create 自体が cursor を動かしたわけではなく、その後の pump-body 処理で produce/consume が 3/4 へ進み、index が変化した。

## Semaphore signal 数値

最終 run のログ数:

- `[main-sema-diag]`: 610 件
- signal id4 full log: 256 件 (128 before + 128 after)
- signal id10 full log: 8 件 (4 before + 4 after)
- wait-before id4 full log: 31 件
- wait-before id10 full log: 5 件

Summary で確認できた総量:

- id4: `signal_event_total=2048`, `id_total=3073`
- id9: `signal_event_total=256`, `id_total=768`
- id10: signal 総量は 8 件。full signal logs:
  - vblank 2: thread1 signal, thread4 wait
  - vblank 68: thread1 refer+signal, thread4 wait
  - vblank 12430: thread1 refer+signal, thread4 wait at 12431
  - vblank 12432: thread1 refer+signal, thread4 wait at 12433

Pattern:

- semaphore 10 (`pump_sema`) は thread1 (main 系) が signal し、thread4 (pump) が wait する。
- semaphore 4 は thread1 (main 系) が signal し、thread2 が wait する。signal 側の `ra=0x123540`、wait 側の `ra=0x2984b4` が繰り返し出る。

## 診断コード上の注意点

- `[main-sema-diag]` の full log では非 signal op の `signal_total` 表示が 0 になる箇所がある。数値確定には `signal_event_total` summary を優先する。
- `main_rpc_diag_gpu_run_2` と `main_rpc_diag_gpu_run_3` で target-vblank 後の `Game thread returned. PC=` が meta の wall PC と異なる。state compare は DETERMINISTIC であり、target-vblank capture 後に host loop が進むことによる表示差として扱う。behavioral regression とは判定しない。

## 次の候補（修正案のみ提示、未実施）

1. `0x123790` 自体は direct call として到達しているため、jump-in target 追加ではなく `0x123790` 本体の RPC 呼び出し完了条件を調べるのが本命候補。
2. `0x2984b4` は dispatch target として 0 件だが、semaphore 4 wait の return address として thread2 側に存在する。次調査は dispatch table 候補ではなく `WaitSema` 復帰後の thread2 状態に限定すべき。
3. semaphore 10 は wall 前後でも main→pump signal→pump wait の pattern が成立している。semaphore signal 欠落よりも、main thread が壁で止まる側を優先調査する。
4. `0x2988d0` の反復 (`>=2048`) は RPC target 側の高頻度 call であり、wall 単独原因とは分離されている。候補追加対象にはしない。
