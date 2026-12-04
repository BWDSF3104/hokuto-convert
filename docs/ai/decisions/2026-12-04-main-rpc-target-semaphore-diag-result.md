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

## 通信処理本体の完了条件解析 初期結果

**方向**: ユーザーが `通信処理本体の完了条件解析` を main wall の本命調査方向として承認。

### 0x123790 本体の静的解析

`0x123790` の body は RPC の完了待ちではなく、pending buffer / manager の cleanup として読める。

- `0x123790` は `0x30B110` を読み、非 0 なら `0x11EE00` を呼ぶ。
- `0x11EE00` は allocator 側では `0x11EE50` で block を free list へ戻し、`0x11ECD0` で adjacent free を coalesce する形になっている。
- `0x123790` は `0x11EE00` の戻り後に `0x30B110` を 0 にする。
- 次に `0x124290(0x30B114)` を呼び、`0x30B134` / `0x30B13C` が非 0 なら同じ allocator free 経路へ回して 0 にする。
- 最後に `0x11EB30(0x30B110, 0x48)` を呼ぶ。`0x11EB30` は安全範囲判定付きで `0x11A700` (= `memset`) を呼ぶ。
- `0x30B110` は元の `0x1237E0` 系で `0x11F530` 確保後に格納される buffer pointer として観測できる。
- `0x30B114` / `0x30B118` の初期 dump 値は `MemB` / `lock` を ASCII として持っており、この領域は通信処理というより memory/table lock 用の管理 block として読むのが自然。

したがって、`0x123790` 本体の「RPC 完了条件」を直接追うより、request table / pump / thread2 wait 側の完了条件へ書き換えるべき。

### 実際の完了条件系

main 側の request 完了条件は以下に分かれる。

- produce / consume cursor:
  - `produce = gp-0x78D4`
  - `consume = gp-0x78D8`
- pump-body `0x29d7d0`:
  - `WaitSema(pump_sema=gp-0x7D94)` 復帰後、`consume != produce` のときだけ request table を処理する。
  - request table base は `0x364A70`。entry stride は `consume * 31 * 4 = consume * 0x7C`。
  - entry offset `0x30` の handler を `jalr` で呼ぶ。
- main consumer `0x29c340`:
  - `ReferSema(pump_sema=gp-0x7D94)` 後、`sub_0029C4C0` で request entry を構成し、`produce` / `consume` cursor を modulo 更新して `SignalSema(pump_sema)` する。
- thread2 RPC loop `0x2984a0`:
  - `WaitSema(gp-0x28FC 参照の semaphore id=4)` へ入る。
  - 復帰後 `0x298890` を呼び、`0x2988d0` を index 0 / 1 の 2 件処理してまた wait へ戻る。
- main loop 側の semaphore 4 signal:
  - main loop `0x1234d0` 系から `0x2984d0` へ抜ける経路があり、`0x2984d0` は `SignalSema(gp-0x28FC 参照の semaphore id=4)` として読める。

### Stage 0 dump での request table 初期観測

dump: `scratch/r028_main_rpc_target_diag_lightweight_gpu_12430_3`

`rdram.bin` から `docs\ai\tmp\parse_request_table_12430.py` で読んだ範囲:

```text
produce=2 consume=2
entry[00] base=0x00364a70 status=0x00000011 field04=0x00000001 field0c=0x0000000d handler=0x0027f5d0
entry[01] base=0x00364aec status=0x00000011 field04=0x00000001 field0c=0x0000000c handler=0x0027f5d0
entry[02..15] status=0x00000000
```

handler `0x27f5d0` の body は request 完了そのものではなく、return delay slot で `gp-0x7AA8` flag を 1 にするだけの small handler として読める。

### 次の調査案

`0x123790` 本体の RPC 完了条件を追う方向は、次のように細分化するのが妥当。

1. `0x123790` は cleanup / free として扱い、RPC 完了条件そのものの本命からは外す。
2. request table の status / handler / field04 / field0c を dump と run log で追う。
3. pump-body `0x29d7d0` が `consume != produce` で entry を処理するのか、status `0x11` / `0x1d` 系のどちらへ進むのかを特定する。
4. thread2 の `WaitSema(id=4)` 復帰後 `0x2984b4` から `0x298890` / `0x2988d0` に入るのか、あるいは wait 解除後に main 側が特定 status を必要とするのかを分離する。
5. 新しい diagnostic 追加が必要な場合は、runtime 変更前の単点変更案として提示し、ユーザー判断を得る。

## 01:20 JST pump-body 静的追跡

`sub_0029D7D0_0x29d7d0` を直接読んだ結果、pump 側の完了動作は status byte 書き換えではなく consume cursor 進行と entry offset `0x04` 設定として見えた。

- pump 入口:
  - `WaitSema(gp-0x7D94)` から復帰する。
  - `consume = gp-0x78D8`, `produce = gp-0x78D4` を読む。
  - `consume == produce` なら末尾 `0x29d9a0` へ飛んで return。
- request entry 計算:
  - base `0x364A70`。
  - `consume * 31 * 4 = consume * 0x7C` の stride。
- status 分岐:
  - entry offset `0x00` status が `0x11` なら handler 処理側へ進む。
  - status が `0x1D` でも handler 処理側へ進む。
  - どちらもでない status は handler を飛ばして entry offset `0x74` 処理側へ抜ける。
- handler 処理前:
  - entry offset `0x24` が 0 なら handler 呼び出しを飛ばす。
  - entry offset `0x24` が非 0 なら `sub_00105688_0x105688` 系で一時 block を確保し、戻りが 0 なら再試行する。
  - その後 syscall wrapper 経由で `SignalSema(gp-0x7D84)`、`WaitSema(gp-0x7D88)`、syscall `0x76` の組み合わせを実行し、`syscall 0x76` の戻りが非負なら `WaitSema(gp-0x7D88)` ループへ戻る。
- handler 呼び出し:
  - entry offset `0x30` の handler pointer を `jalr` で呼ぶ。
  - delay slot で handler arg として entry offset `0x34` を読む。
  - return address は `0x29d8b0`。
- handler 復帰後:
  - entry offset `0x74` を読む。
  - global scratch table `0x3673B4` / `0x3673B8` / `0x367360` 系へ値を書き、`sub_0011A548_0x11a548` で entry offset `0x78` 以降や request payload block をコピーする箇所がある。
  - entry offset `0x04` に `1` を書く。
  - consume を 1 増やし、`consume & 0xF == 0` なら `consume - 0x10` で 16 slot modulo へ戻す。

したがって、今回の dump に見えた `status=0x11`, `field04=1` の entry は、pump 自体が status を 0 に戻すわけではなく、その entry を pump が 1 回消費済みであることを示している可能性が高い。`sub_0027F5D0_0x27f5d0` の handler は `gp-0x7AA8` flag を 1 にするだけなので、この handler が RPC 完了本体ではない。

次の静的追跡候補:
- pump 入口の `WaitSema(gp-0x7D94)` / 内部 `SignalSema(gp-0x7D84)` / `WaitSema(gp-0x7D88)` / syscall `0x76` の意味を syscall wrapper と main 側 producer から確認する。
- request entry offset `0x74` の意味と、`0x2988d0` 反復 RPC が pump 完了ではなく別 loop 側であることを切り分ける。
- thread2 `WaitSema(id=4)` 復帰後経路が request pump 完了信号として使われるかを dump / log で分離する。

## 01:34 JST producer / pump / thread2 semaphore 静的分離

`sub_0029C340_0x29c340`, `sub_0029C4C0_0x29c4c0`, `sub_002984A0_0x2984a0`, `sub_00298890_0x298890`, `sub_002988D0_0x2988d0`, `sub_002984D0_0x2984d0`, `sub_00298CD0_0x298cd0` を直接読んだ結果、request pump 側と thread2 RPC 完了待ち側は semaphore が別系統として分離できた。

### request producer / pump wake

`sub_0029C340_0x29c340` は request entry を作って pump を起こす側として読める。

- request index / type 系の table を読み、valid でないと return 0 相当で抜ける。
- `sub_0029C4C0_0x29c4c0` を `0x29c3e4` で呼び、produce slot の request entry を構成する。
- `sub_0029C4C0_0x29c4c0` は entry offset `0x00` に `0x11` を書く。
- 同じく entry へ次を書く:
  - offset `0x0c`: request index / type-1 相当の値
  - offset `0x14`, `0x18`, `0x1c`, `0x20`, `0x28`, `0x2c`, `0x30`, `0x34`: 引数・handler pointer・arg pointer 相当
  - offset `0x24`: `sub_0029B0D0_0x29b0d0` の戻り値。valid でない場合は末尾で 0 に戻される。
  - offset `0x74`, `0x78`: 0 で初期化
- producer 側は `gp-0x78E8` を 1 増やし、`& 0x7FFF` で modulo 0x8000 に戻す。
- `gp-0x78D4` produce cursor を 1 増やし、`& 0xF` で modulo 16 に戻す。
- 最後に `SignalSema(gp-0x7D94)` を呼ぶ。ここで呼ぶ wrapper は `sub_00102780_0x102780` = syscall `0x42` = SignalSema。

したがって main 側の request 投入は `produce` 更新 + `SignalSema(pump_sema)` で完了し、thread2 RPC loop の `WaitSema` を直接 signal してはいない。

### pump 内部 DMA / handler 完了条件

`sub_0029D7D0_0x29d7d0` の handler 前処理は次順。

1. `sub_00105688_0x105688` = `sceSifSetDma` 系を呼び、戻り 0 なら retry。
2. `sub_00102780_0x102780` = `SignalSema(gp-0x7D84)`。
3. `sub_001027A0_0x1027a0` = `WaitSema(gp-0x7D88)`。
4. `sub_00102B00_0x102b00` = syscall `0x76` を呼ぶ。Dispatcher では `ps2_stubs::sceSifDmaStat` へ対応する。
5. `sceSifDmaStat` の戻りが非負なら `WaitSema(gp-0x7D88)` へループし、戻りが負なら抜ける。
6. 抜けたら `sub_001027A0_0x1027a0` = `WaitSema(gp-0x7D84)`。
7. entry offset `0x30` handler を `jalr` し、delay slot で entry offset `0x34` を arg にする。return address は `0x29d8b0`。

重要: 現 runtime の `sceSifDmaStat` stub は `SIF.cpp` で常に `-1` を返す。コメント上は transfer が `sceSifSetDma` 即反映であるため、pump の DMA 完了待ちループは host stub 側では 1 回で負値終了する。つまり `0x76` の反復は guest 上の DMA 完了待ち形状であって、host runtime の IOP DMA 完了を表していない。

### thread2 RPC 完了待ち semaphore

thread2 loop `sub_002984A0_0x2984a0` は次。

- `lui $v0,0x36` + delay slot `lw $a0,-0x28FC($v0)` で `0x35D704` に格納された semaphore id を読み、`WaitSema` へ入る。
- 復帰後 `sub_00298890_0x298890` を呼び、index 0 / 1 の RPC slot を 2 件処理して再び `WaitSema` へ戻る。

semaphore id の作成側は `sub_00298CD0_0x298cd0` として確認できた。

- `sub_00102760_0x102760` = syscall `0x40` = `CreateSema` を呼ぶ。
- 戻り値を `0x35D704` へ格納する。

signal 側は `sub_002984D0_0x2984d0` として確認できた。

- `0x35D704` の semaphore id を読み、`sub_00102780_0x102780` = `SignalSema` を呼ぶ。
- `sub_002984D0` の caller は generated part_000 の `0x123538` 付近にあり、main loop 側の後続 subsystem 呼び出しの後に呼ばれている。

したがって診断ログで出ていた `signal id4 ra=0x123540`, `wait id4 ra=0x2984b4` は、pump 内部の `gp-0x7D84` / `gp-0x7D88` / `0x76` 完了条件とは別の thread2 RPC 完了 wake として扱える。

### thread2 RPC slot 側の処理条件

`sub_00298890_0x298890` は `sub_002988D0_0x2988d0` を RPC slot 0 / 1 の 2 件ぶん呼ぶだけ。

`sub_002988D0_0x2988d0` は base `0x35D700` 系の RPC entry を index 0 / 1 で計算し、entry offset `0x54` が `1` のときだけ処理へ進む。

- entry offset `0x4c` を `sub_0029A570_0x29a570` へ渡す。
- 戻り値を entry offset `0x38` へ書く。
- 戻りが 1 のときは `sub_0029A3C8_0x29a3c8` / `sub_0029A4A0_0x29a4a0` / `sub_0029A6B0_0x29a6b0` 系を使い、entry offset `0x14` 以降の 32 byte へ byte 単位で response を埋める。
- 処理終了時に entry offset `0x3c` に `1` を書き、失敗・分岐では offset `0x3c` を 0 にして offset `0x14` 以降を 32 byte 分ゼロで埋める経路がある。

次の静的追跡候補:
- `sub_0029A570_0x29a570`, `sub_0029A3C8_0x29a3c8`, `sub_0029A4A0_0x29a4a0`, `sub_0029A6B0_0x29a6b0` が RPC entry offset `0x54` / `0x38` / `0x3c` をどの状態へ進めるかを確認する。
- pump 側 entry `status=0x11`, `field04=1` の消費 mark と thread2 RPC entry offset `0x54=1` の生成・消費が同じ request を指すかを、address / index 変換式で対応付ける。

