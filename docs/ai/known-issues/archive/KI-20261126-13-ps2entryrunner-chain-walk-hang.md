# KI-20261126-13: ps2EntryRunner で main thread が sub_001CDD40 の chain walk から抜けない

**Status**: Resolved（run91 以降、record manager pool が生成され `sub_001CDD40` の無限循環は未観測。現行 blocker は R004 dispatch candidate loop 側へ移行）
**Date**: 2026-11-26
**Related**: `docs/ai/known-issues/archive/KI-20261126-08-ps2entryrunner-return-target-zero.md`, `docs/ai/decisions/2026-11-26-r010-callback-stack-isolation-experiment.md`, `docs/ai/tasks/archive/2026-11-26-r010-architecture-decision.md`, `docs/ai/tasks/archive/2026-11-26-r006-asset-formats.md`

## 症状

現行 executable `scratch\build\PS2Recomp\ps2xRuntime\Release\ps2EntryRunner.exe` で `scratch\extracted\SLPM_666.60` を実行した診断 run（`scratch\ps2EntryRunner_run26.txt`、tick 12840 まで、ログ 13.7 MB）で、main thread が `sub_001CDD40` の chain walk loop から抜けない。

`run:tick` 183 サンプルの pc 分布:

| pc | ra | 件数 |
|---|---|---:|
| `0x1cddc4` | `0x1cddcc` | 140 |
| `0x1cddcc` | `0x1cddcc` | 42 |
| `0x297fe0` | `0x0` | 5 |
| `0x12338c` | `0x12338c` | 1 |

`0x1cddc4` / `0x1cddcc` は `sub_001CDD40` 内の link walk 本体。`0x297fe0 / ra=0x0` は GS callback sentinel return で、KI-20261126-08 の分類どおり正常 sentinel。

## 進行が止まっている証拠

ログタグ集計（tick 12840 時点）:

- `[sceCdSearchFile:ok]` 8 件、`[sceCdSearchFile:hex]` 5 件 — CD 検索は成功している。
- `[sceSifSetDma:CALL]` / `[sceSifSetDma:DESC]` 各 13 件、`[IOP] loaded IRX` 11 件（`sio2man`, `dbcman`, `sio2d`, 無名 2, `libsd`, `sdrdrv`, `cdvdstm`, 無名 1, `mcman`, `mcserv`）。
- `[gs:gif]` 1 件、`[gs:prim]` 1 件、`[gs:texa]` 1 件、`[gs:kick]` 2 件、`[sceGsSyncVCallback:set]` 1 件。
- tick 行の `dma=1 gif=1 gsw=0 vif=0` が 171 サンプルすべてで変化しない。GS 書き込み 0、VIF 書き込み 0、DMA 1 のまま。

つまり CD 検索・IOP module load・GS 初期化 1 transfer の後、guest は描画も IO も進めていない。

## 該当コード（`scratch\ps2recomp_out_skip\ps2_recompiled_functions.cpp`）

`sub_001CDD40` (`0x1cdd40-0x1cdef0`) の link walk 本体:

```text
0x1cddac: jal         func_1CE6D0
0x1cddb4: lh          $a0, 0x62($v0)
0x1cddb8: lh          $v1, 0x10($s0)
0x1cddbc: beq         $a0, $v1, . + 4 + (0xA << 2)
0x1cddc4: jal         func_1CE6D0
0x1cddcc: lh          $a0, 0x62($v0)
0x1cddd0: lh          $v1, 0x10($s0)
0x1cdddc: bne         $a0, $v1, . + 4 + (-0x7 << 2)
```

`sub_001CE6D0` は 236-byte record accessor:

```text
0x1ce6d0: sll         $v0, $a0, 4
0x1ce6d4: lw          $a1, -0x7BB0($gp)
0x1ce6d8: subu        $v0, $v0, $a0
0x1ce6dc: sll         $v1, $v0, 2
0x1ce6e0: lw          $v0, 0x0($a1)
0x1ce6e4: subu        $v1, $v1, $a0
0x1ce6e8: sll         $v1, $v1, 2
0x1ce6ec: jr          $ra
0x1ce6f0: addu        $v0, $v0, $v1 (Delay Slot)
```

`$v0 = *(gp-0x7BB0) + index*236` を返す。`gp = 0x304070` なので pointer slot は `0x2FC4C0`。

walk は `idx = record[idx].+0x62` を辿り、`record[idx].+0x62 == $s0->+0x10` になるまで続く。`sub_001CDD40` は link field `+0x5E` / `+0x60` / `+0x62`（u16、`-1` = 終端）と key `+0x10` を使う。

caller: `sub_001CDC80`（`0x1cdcd0`, `0x1cdd14`）、`sub_001CE960`（`0x1cea44`）、`sub_0023BCE0`（`0x23bd50`, `0x23bde0`）。

## 現在の解釈

- 確定: main thread は `sub_001CDD40` の link walk に留まり、DMA / GIF / GS / VIF のカウンタは増加していない。
- 確定: `Return target=0x0` はこの停止とは無関係で、KI-20261126-08 の sentinel 分類が現行 build でも妥当（`0x10caf8` 2 件、`0x10c250` 1 件、`0x298050` 6 件、`0x10dafc` 7 件）。
- 強い推定: link chain が循環している、または探索 key（`$s0->+0x10`）が chain 中に存在しないため終端条件に到達しない。
- 未確認: chain の実データ（`*(gp-0x7BB0)` 配下の 236-byte record 配列）の link 値、`sub_001CDD40` の呼び出し元がどの record を渡しているか、この walk が asset 読み込み待ちなのか scene/object 管理なのか。

## 2026-11-26 診断実験による原因特定

診断は `scratch\vendor\PS2Recomp\ps2xRuntime\src\lib\ps2_runtime.cpp` の `dispatchGuestBranch` に追加した **観測専用**ブロック（`targetPc == 0x1CDD40` と `targetPc == 0x1CE6D0` の有限回 dump、上限 detach 12 件 / walk 60 件）で行った。制御変更・機能変更は入れていない。再ビルドは `cmake --build scratch/build/PS2Recomp --config Release --target ps2EntryRunner`（増分、`ps2_runtime.cpp` のみ再コンパイル）。ログは `scratch\ps2EntryRunner_run27_diag.txt`。

観測結果:

```text
[r010:detach] rec=0x380 pool=0x0 key=0x39 parent=0x0 child=0x3e next=0x0 flags=0x8
[r010:walk] idx=0 pool=0x0 ptr=0x0
[r010:walk] idx=384 pool=0x0 ptr=0x16200
[r010:walk] idx=-1 pool=0x0 ptr=0xffffff14
[r010:walk] idx=0 pool=0x0 ptr=0x0   (以降 idx=0 が連続)
```

- `pool` は `*(gp-0x7BB0)`（slot `0x2FC4C0`、`gp=0x304070`）で、**hang 時点で 0（NULL）**。
- そのため `sub_001CE6D0(index)` は常に `0` を返し、`record+0x62` はアドレス `0x60` の値（0）を読み、`idx=0` で固定される。
- 探索 key は `key=0x39`（57）で、`idx=0` はこれと一致しないため終端条件に到達しない。
- 実行は tick 2280 以降も pc `0x1cddc4` / `0x1cddcc` に留まり `dma=1 gif=1 gsw=0 vif=0` のまま。

## 静的側に確定した生成順序

- `gp-0x7BB0` へ **書き込むのは `sub_001CEC50`（`0x1cec68`）と `sub_001CEBF0`（`0x1cec40` で 0 クリア）だけ**。
- `sub_001CEC50` の caller は `sub_00123020` の `0x1231d4` と `sub_0028A190` の `0x28a244`。`sub_001CEBF0` の caller は `sub_0028A190` の `0x28a1d4`。
- `sub_00123020` は `0x123120` で `func_27F8E0` を呼ぶが、`func_1CEC50` はその後の `0x1231d4` で呼ばれる。つまり **record manager 生成より先に record 系コードへ到達する順序**。
- `sub_0027F8E0`（`0x27f8e0-0x27f960`）は `func_27F5A0()` が 0 の間 `func_27F960` と `func_28FAA0` を呼ぶ retry loop を持つ（`0x27f91c` の `bnez`、`0x27f934` の `b -0x9*4` → `0x27f914`）。
- `func_27F5A0` は `gp[-0x7AA8]`（slot `0x2FC5C8`）が 0 より大きいかを返すだけ。
- `func_28FAA0` は `j func_100C10`（`$a0=0`）の tail jump。
- `sub_001CE1B0`（link 追加）は walk 前に `-1` を検査するが、`sub_001CDD40` の predecessor search は `-1` を検査しない。
- `sub_001CFE30(pool_ptr, index)` が `record+0x10 = index` を代入し、`sub_001CEC50` は 192 件（`s1 < 0xC0`、stride `0xEC`）を `+0x10 = 0..191`、`+0x24 |= 8` で初期化する。`key == index` 不変条件は pool 生成後にのみ成立する。
- retry loop の離脱条件も特定: `gp[-0x7AA8]`（slot `0x2FC5C8`）を参照するのは 3 箇所だけ。`sub_0027F5A0`（read）、`sub_0027F5B0`（`0x27f5c4` で 0 クリア）、`sub_0027F5D0`（`0x27f5d8` で 1 代入）。`sub_0027F5B0` は `lui $a3, 0x28` / `addiu $a3, -0xA30` で **`$a3 = 0x27F5D0`** を作って `func_29C340` へ tail call するため、`0x27F5D0` は completion callback として要求機構へ渡される。`func_27F5D0` への直接 `jal` / `j` は generated code 中に 0 件、ELF 画像内の 4-byte word 検索でも `0x0027F5D0` は 0 件（`docs\ai\tmp\r010_callback_ptr_scan.py` / `scratch\r010_callback_ptr_scan.txt`）。flag を 1 にするのは `func_29C340` 側の機構が callback を起動する経路だけで、その経路が現行実行で起動していない。

## completion callback 経路の解析（2026-11-26・docs/static）

静的に確定した登録・完了・起動の各段階:

- 登録: `sub_0027F5B0`（`0x27f5c0`）は `$a3 = 0x27F5D0` を作って `func_29C340` へ tail call。`sub_0029C340`（`0x29c340-0x29c4c0`）は
  - `$a0`（request id）が `0` または `0x25` 以上なら即 return 0（`0x29c35c` / `0x29c364`）。有効域は `1..0x24`。
  - 記述子 table `0x3645BC + id*20` の byte `+0x13`（`0x3645CF`）が 0 なら return 0、byte `+0`（`0x3645BC`）が 0 でも return 0。
  - 条件を満たすとき `func_29C4C0(0x364A70 + gp[-0x78D4]*124, id, ...)` を呼び、**callback を `entry+0x30`、callback 引数を `entry+0x34`** に保存（`0x29c550` / `0x29c558`）。`entry+0 = 0x11`（`0x29c510`、後に `sb` で id へ上書き `0x29c578`）、`entry+0xC = id-1`、`entry+0x14/0x18/0x1C` = 記述子 field。
  - `func_1027D0` = **`ReferSemaStatus(gp[-0x7D94], &sp[0x20])`**（syscall 0x47）で `count < max` を検査し、満たすとき `entry+4 = 2`（`0x29c454`）、`entry+8 = -1`（`0x29c458`）。満たさないときは `entry+4/8` を書かずに return。
  - 終端で `func_102780(gp[-0x7D94])` = **`SignalSema`**（syscall 0x42）。cursor は `gp[-0x78D4]`（mod 0x10、16 entries）と `gp[-0x78E8]`（mod 0x8000）。
- 起動主体: `entry+0x30` を `jalr` するのは **`sub_0029D7D0`（`0x29d89c` / `0x29d8a8`）だけ**。もう一つの `0x28181c` は `gp[-0x7A78]` の vtable 参照（`0x30` → `0x0` → `jalr`）で別機構。
- `sub_0029D7D0` の唯一の caller は `sub_0029D7B0`（`0x29d7b8`）。`sub_0029D7B0` は `jal func_29D7D0` の後に `b -0x3*4` で先頭へ戻る **無限 pump loop**。
- pump loop の entry `0x29D7B0` は `sub_0029B640`（`0x29bab8`）が **`CreateThread`（syscall 0x20）で生成**する。パラメータ block は `sp+0x40`: `+0x44 = 0x29D7B0`（`lui 0x2A` / `addiu -0x2850`）、`+0x48 = 0x3873F0`（stack）、`+0x4C = 0x2000`、`+0x50 = gp`、`+0x54 = 4`（priority）。生成 id は `gp[-0x7D98]`。もう 1 本（`0x29DAF0`、stack `0x3993F0`、id `gp[-0x7DA4]`）も同じ関数で生成。`sub_0029B640` の caller は `sub_0027E860`（`0x27e868`）→ `sub_0027F780`（`0x27f788`）→ `sub_0027F9B0`（`0x27f9f0`）→ `sub_00123020`（`0x1230ec`）。
- pump 本体 `sub_0029D7D0` は `func_1027A0(gp[-0x7D94])` = **`WaitSema`**（syscall 0x44）で開始し、`gp[-0x78D8] == gp[-0x78D4]` なら即 return。`entry+0` が `0x11` / `0x1D` の場合のみ処理し、RPC 系では `func_102B00($s1)` = **`sceSifDmaStat`**（syscall 0x76）の結果が **負（完了）のときだけ** `jalr entry+0x30` で callback を呼ぶ。`>= 0`（未完了）なら `SignalSema` してやり直す。完了処理後 `gp[-0x78D8]` を進める（`0x29d990` / `0x29d998`）。
- 対になる 2 番目の要求 table は `0x3652B0`（64 entries、cursor `gp[-0x78E0]` mod 0x40、counter `gp[-0x78EC]`、handle `gp[-0x7DA0]`）で、登録は `sub_0029D3A0`、entry 初期化は `sub_0029D6A0`。

## 動的実測（2026-11-26・run28 / run29）

診断は `scratch\vendor\PS2Recomp\ps2xRuntime\src\lib\ps2_runtime.cpp` の `dispatchGuestBranch` に追加した観測専用ブロック（`0x29B640` / `0x29C340` / `0x29D7B0` / `0x29D7D0` / `0x1CEC50` / `0x1CEBF0` / `0x1CFE30`、上限 4〜24 件）。制御変更なし。ログは `scratch\ps2EntryRunner_run28_diag.txt` と `scratch\ps2EntryRunner_run29_diag.txt`。

```text
[r010:reqinit]   source=0x27e868 produce=0 consume=0 sema=0xffffffff pumpThread=-1
[r010:pump-body] source=0x29d7b8 produce=1 consume=0 sema=0xa flag=0
[r010:pump-body] source=0x29d7b8 produce=1 consume=1 sema=0xa flag=1
[r010:mgr-create] source=0x1231d4 mgrBefore=0x0
[r010:rec-init]  a0=0x0    mgr=0x0
[r010:rec-init]  a0=0x10eb mgr=0x0
[r010:pump-body] source=0x29d7b8 produce=2 consume=2 sema=0xa flag=1
[r010:detach]    rec=0x380 pool=0x0 key=0x39 parent=0x0 child=0x3e next=0x0 flags=0x8
```

- **pump thread は生成され実行されている**（`source=0x29d7b8` で pump 本体が 3 回実行、`activeThreads=4`）。
- **completion callback は実行されている**: `gp[-0x7AA8]`（flag）は `0 → 1` に変化し、pump が `consume` を `produce` に追従させている。callback 未実行は今回の hang の原因ではない。
- hang 時点では `produce=2 / consume=2` で**未処理の要求は無い**。
- `func_1CEC50` は `sub_00123020` の `0x1231d4` から**呼ばれている**。しかしその直後の record 初期化ループで **manager slot が 0 のまま**（`mgr=0x0`）。`sub_001CEC50` は `func_11F530(0x3E0)` の返り値を `gp-0x7BB0` へ無検査で保存するため、**確保が 0 を返すと manager が作られない**。
- `func_11F530(size)` は `func_11F210(size, 0x20)` の tail call。`sub_0011F210` は確保失敗時に `$s0 = 0` のまま `0x11f4a0` 側（`func_11EB00` / `func_105448` / `func_27EE10(0,1)`）へ進んで 0 を返す。
- hang 直前の trace は `pc=0x11fe18 ra=0x122f88` → `pc=0x1ce77c ra=0x122f90`。つまり `sub_00122F10`（caller は `sub_001234D0` の `0x123528`）が `func_1CE770`（dirty list flush）を呼び、NULL manager の `+0xDC` / `+0xE0` を読んで `rec=0x380` という不正な record pointer を得ている。

## heap 確保失敗の根本原因（2026-11-26・run30〜run33）

詳細と修正案は `docs/ai/decisions/2026-11-26-r010-heap-alloc-failure-cause.md`。

- 連鎖: `sub_001CEC50 → func_11F530(0x3E0) → func_11F210` が失敗 → 理由は free list head `[0x3088EC] == 0` → 理由は arena base `[0x3088D0] == 0` → 理由は `func_11F570` の arena 要求 `0x1700000` が `func_28FF40 → func_119830 → func_119858 → func_119CB8(nb=0x1700040)` で 0 を返したが、**`sys_alloc`（`func_119A60`）・`func_11C270`・guest `sbrk`（`func_102E60`）へ到達していない**。
- `func_11F210` の失敗条件を静的に確定: `[0x3088EC]`（free list head）が 0 なら即失敗（`0x11f278`）。それ以外は `needed = align_pad(size)+pad+0x20` を収容できる free ブロックを探す。失敗時は `0x11f498 → func_11EB00`（残容量 `[0x3088D8]-[0x3088DC]`）→ `func_105448`（書式 `0x2EFBF0`）→ `func_27EE10(0,1)` の OOM 報告。
- heap 制御 block: `0x3088D0` base / `0x3088D4` end / `0x3088D8` size / `0x3088DC` 確保済み / `0x3088E8,EC,F0` free list `{tail,head,count}` / `0x3088F4,F8,FC` 確保済み list。`func_11F570` は arena 返り値の NULL 検査をせず、返り値 0 のまま「アドレス 0 のブロック」を free list に登録する（`freeCount=1` かつ `freeHead=0` の実測と一致）。
- 初期化順序は原本どおり: `sub_00123020` の `0x123020-0x1231e4` は直線列で `0x1230b4 jal func_120210`（heap init）を飛ばす分岐が無い。`func_1CEC50` は `0x1231d4`。
- guest `sbrk`（`sub_00102E60`）は cursor `[0x2C4B0C]`（ELF 初期値 `0x39B100`）に要求を足した値が syscall `0x3E EndOfHeap` の返り値を超えると `-1` を返す。移植側 `EndOfHeap` は `guestHeapLimit()` を返す。
- 移植側の欠陥候補: `SetupHeap(0x39B100, 0xFFFFFFFF)` に対し `System.cpp:575-587` が `kDefaultGuestHeapEnd = 0x01F00000` 固定で上限を決定。ゲームの要求終端は `0x39B100 + 0x530000 + 0x1700000 = 0x1FB1100` で **0x1F00000 より 0xB1100 大きい**。PS2 本来の 32 MB 環境（0x2000000）なら収まる。ただし今回は `sbrk` 自体が未実行なので、これは同一経路上の 2 番目の欠陥であり直接トリガーではない。
- dlmalloc 静的状態（ELF `.data` @ `0x2C7ED8`）: `[0x2C81C8]=0x2C7ED8`、bins 自己リンク `0x2C81D8`、`[0x2C81E0]=0x2C81D8`、`[0x2C81DC]=0`、`[0x2C85F0]=0xFFFFFFFF`。
- 未確定: `func_119CB8` が `nb=0x1700040` で `sys_alloc` 前に 0 を返す分岐。`nb=0x530040` では memalign 側 `0x1199dc` まで到達しており失敗はサイズ依存。`[0x2C81E0]`（top）と `[0x2C81DC]`（top size）の実行時値は未観測。

## 判断

- 直接原因は確定: **`gp-0x7BB0` の record manager pointer が NULL のまま `sub_001CDD40` の predecessor search が実行され、`-1` ガードがないため `idx=0` で無限循環している**。
- その一段上流も確定: **`sub_001CEC50` 内の `func_11F530(0x3E0)`（= `func_11F210(0x3E0, 0x20)`）が 0 を返し、`sub_001CEC50` に NULL 検査が無いため manager が生成されない**。`func_11F210` が 0 を返す条件は確定済みで、free list head `[0x3088EC] == 0`（arena base `[0x3088D0] == 0`）のケース。
- 否証した仮説: 「completion callback `0x27F5D0` が実行されないため `gp[-0x7AA8]` が 0 のまま」という仮説。実測で callback は実行され flag は 1 になっている。`sub_0027F8E0` の retry loop も hang の直接原因ではない（hang 時点に未処理要求は無い）。
- 「原本の初期化順序の不具合」ではない: `func_1CEC50` は呼ばれており、`sub_0028A190`（destroy + create）も実行痕跡が無い（`[r010:mgr-destroy]` は 0 件）。
- 未解決: `func_119CB8`（dlmalloc malloc）が `nb=0x1700040` で `sys_alloc`（`func_119A60`）へ進む前に 0 を返す内部分岐、dlmalloc の top（`[0x2C81E0]`）と top size（`[0x2C81DC]`）の実行時値、移植側 heap 上限 `0x1F00000` とゲーム要求終端 `0x1FB1100` の不一致が直接トリガーかどうか、`rec=0x380` が NULL manager のどの offset から読まれるか。

## 2026-11-27 追加: R004 dynamic entry 経路との関係

- run54 では `0x2a46b0` / `0x145750` 登録により object dispatch が state4 まで進み、`0x145750` 経由で request handler 候補 `0x145550` へ到達する可能性が高まった。
- ただし KI-13 の直接原因である record manager NULL / heap 確保失敗が解消した証拠はまだ無い。dynamic entry 登録は「到達経路を増やす」段階であり、heap 確保失敗そのものの解消とは区別する。

## 2026-11-27 追加: completion callback helper 静的確認

- `func_27F5A0` は `gp-0x7AA8 > 0` を返す flag getter。
- `func_27F5B0` は `gp-0x7AA8` を 0 にし、`$a3 = 0x27F5D0` として `func_29C340` へ tail call する completion callback 登録候補。
- `func_27F5D0` は `gp-0x7AA8 = 1` を書く completion callback 候補。
- これは KI-13 内で以前から追跡している retry loop 離脱条件と同じ flag を使う。dynamic entry 登録で request handler へ到達した後は、この flag が 1 になる経路と record manager 生成の順序を突き合わせる。

## 2026-11-27 追加: pump callback helper 静的保存

- `scratch\r004_pump_callback_helpers_disasm.txt` に `func_29C340`, `func_29C4C0`, `func_29D7B0`, `func_29D7D0` の disasm を保存。
- `func_29C340` は request id `1..0x24` を `0x3645BC` descriptor table で検査し、`0x364A70 + gp-0x78D4*124` entry へ callback/args を登録し、`SignalSema` 相当 `func_102780` を呼ぶ completion callback 登録候補。

## 2026-11-27 追加: pump entry 初期化

- `func_29C4C0` は `0x364A70` 要求 entry を初期化し、`entry+0x30` に callback、`entry+0x34` に args を保存する helper 候補。
- `func_29D7B0` / `func_29D7D0` は pump thread loop と `WaitSema` / `SignalSema` / `sceSifDmaStat` 経由の callback 起動本体候補。
- dynamic entry 登録で request handler へ到達した後は、この entry 初期化が呼ばれているか、`entry+0x30` が completion callback として正しいかを動的ログで確認する。

## 2026-11-27 追加: wait vsync helper

- `func_28FAA0` は `$a0=0` で `func_100C10` へ tail jump する wrapper 候補。
- `func_100C10` は `func_100400`, `func_102BF0`, `func_102C80` を使い VSync bit を待つ wait helper 候補。
- retry loop 離脱後の `func_28FAA0` 経路が VSync wait に入り、record manager 生成待ちと混同しないようにする。

## 2026-11-27 追加: run57 で record manager 生成と pump 完了の動的証拠

- `scratch\r004_gen_diag15_run57.log` で `[r010:mgr-create] source=0x1231d4 mgrBefore=0x0` を確認。
- 直後の `[r010:rec-init]` 4 件は `a0=0xac8ce0/0xac8dcc/0xac8eb8/0xac8fa4`, `mgr=0xac88e0` で、manager pointer が NULL ではない。
- `[r010:walk]` も `pool=0xac88e0`, `ptr=0xac88e0/0xac89cc/0xac8ab8` を返し、旧 run27 の `pool=0x0` による `idx=0` 循環とは異なる。
- `[r010:pump-body]` は `produce=1 consume=1` まで進み、completion callback flag も `1` を確認。
- したがって run57 時点では「record manager NULL による chain walk 循環」は再現していない。現在の停止は dynamic entry 未登録 `pc=0x2a4670` であり、KI-13 の直接原因は解消または回避されている可能性が高い。heap 確保失敗そのものが完全に解消したかは `alloc_fails=0` / `heap_guards=0` の証拠から強く示唆されるが、manager 生成の全経路が安定したかは run58 以降で確認する。

## 次の調査候補

- `sub_0011F210` の確保失敗条件を docs/static で特定し、heap 制御 block（`0x310000-0x7724` = `0x3088DC`、`0x310000-0x7714` = `0x3088EC`）の初期化元を特定する。
- `sub_001CEC50` の `func_11F530` 呼び出しで返された実際の値を診断ログで取得する（`gp-0x7BB0` の値変化と `func_11F210` の返り値）。確保失敗なら、その前に確保済みの総量と heap 上限を実測する。
- `func_1CE770` が NULL manager を読む箇所（`+0xDC` count / `+0xE0` 配列）を確認し、`rec=0x380` の出所を特定する。
- 修正が必要かどうかは上記の確保失敗理由の判定後に判断する。`sub_00123020` の呼び出し順序変更、callback 強制実行、`sub_001CDD40` の loop 回避は行わない。
