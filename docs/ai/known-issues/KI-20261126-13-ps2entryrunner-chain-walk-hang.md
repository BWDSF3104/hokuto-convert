# KI-20261126-13: ps2EntryRunner で main thread が sub_001CDD40 の chain walk から抜けない

**Status**: Open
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

## 次の調査候補

- `sub_001CDC80` / `sub_001CE960` / `sub_0023BCE0` を docs/static で読み、`sub_001CDD40` に渡される record と key の由来を特定する。
- `*(gp-0x7BB0)` の初期化元（record 配列確保箇所）と `+0x5E/+0x60/+0x62` の書き込み元を特定し、link 値の生成規則を確認する。
- runtime 変更を伴う場合は、診断専用として link walk の反復回数と link 値の dump に限定する（制御変更・機能追加は行わない）。
