# KI-20261126-13: ps2EntryRunner で main thread が sub_001CDD40 の chain walk から抜けない

**Status**: Open（直接原因は特定済み: record manager pool NULL + predecessor search の `-1` ガード欠落。残る未確定は `gp[-0x7AA8]` が 0 以下に留まる理由）
**Date**: 2026-11-26
**Related**: `docs/ai/known-issues/KI-20261126-08-ps2entryrunner-return-target-zero.md`, `docs/ai/decisions/2026-11-26-r010-callback-stack-isolation-experiment.md`, `docs/ai/tasks/2026-11-26-r010-architecture-decision.md`, `docs/ai/tasks/2026-11-26-r006-asset-formats.md`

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

## 判断

- 直接原因は確定: **record manager pool pointer が NULL のまま `sub_001CDD40` の predecessor search が実行され、`-1` ガードがないため `idx=0` で無限循環している**。
- 「link の循環」ではなく、**生成順序の依存**（manager 生成前に record 系コードが呼ばれる）と **search の終端検査欠落**の組み合わせ。
- 残る未確定: `gp[-0x7AA8]`（`0x2FC5C8`）が 0 以下に留まる理由。これを設定する生成元と、未実装 stub / syscall がその値を止めいているかの確認が必要。

## 次の調査候補

- `gp[-0x7AA8]`（slot `0x2FC5C8`）への書き込み元を `docs\ai\tmp\r010_gp_slot_refs.py` で特定し、`sub_0027F8E0` の retry loop が抜ける条件を実測で確認する。
- `sub_00123020` の `0x123120`（`func_27F8E0`）と `0x1231d4`（`func_1CEC50`）の順序が原本どおりかを、`sub_0028A190`（生成・破棄の両方を持つ caller）の呼び出し経路と比較して確認する。
- 修正が必要かどうかは上記の順序判定後に判断する。必要な場合も `sub_00123020` 側の呼び出し順序変更ではなく、依存の欠落箇所（未実装 stub / syscall）の特定を優先する。

- `sub_001CDC80` / `sub_001CE960` / `sub_0023BCE0` を docs/static で読み、`sub_001CDD40` に渡される record と key の由来を特定する。
- `*(gp-0x7BB0)` の初期化元（record 配列確保箇所）と `+0x5E/+0x60/+0x62` の書き込み元を特定し、link 値の生成規則を確認する。
- runtime 変更を伴う場合は、診断専用として link walk の反復回数と link 値の dump に限定する（制御変更・機能追加は行わない）。
