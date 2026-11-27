# KI-20261126-10: syscall $v1 候補のうち 5 値が PS2SDK 定義と直接対応しない

**Status**: Open（縮小: 名前未確定は `-0x54` のみ。`-0x53` / `-0x5A` / `0xFD` / `-0xFE` は隣接 PS2SDK 名の i-variant / 符号規約違い候補として位置づけ済み）
**Date**: 2026-11-26
**Related**: `docs/ai/tasks/2026-11-26-r003-elf-analysis.md`, `scratch/hk_syscall_v1_classification.txt`

## 症状

`scratch\ps2recomp_out_analyzer_jump_tables\ps2_recompiled_functions.cpp` から抽出した syscall 直前 `$v1` 候補 167 件のうち、5 件が PS2SDK `syscallnr.h` の正値・負値 macro のいずれとも一致しない。

## 対象値

- `sub_00102530` / `0x00102544`: `$v1 = -254` (`0xFFFFFFFE`)
- `sub_00102810` / `0x00102904`: `$v1 = -90` (`0xFFFFFFA6`)
- `sub_0010C640` / `0x0010C758`: `$v1 = -84` (`0xFFFFFFAC`)
- `sub_00102810` / `0x00102894`: `$v1 = -83` (`0xFFFFFFAD`)
- `sub_001024D0` / `0x001024F4`: `$v1 = 253` (`0xFD`)

## 影響

- 167 件の syscall 呼び出しのうち 162 件は PS2SDK / wiki 名へ静的分類できたが、残る 5 件は syscall 名を確定できない。
- 現行 runtime は `handleSyscall` の encoded id が `0` のとき `$v1` を読むため、これら 5 件は実行時に未対応 syscall として扱われる可能性がある。
- ただし今回の静的分類だけでは、これらが実際の boot blocker かどうかは確定できない。

## 候補

- game-specific syscall variant として docs に保留する。
- PS2Recomp の comment 生成が MIPS `addiu` の符号拡張を正しく反映していない可能性を、raw instruction bytes と突き合わせて確認する。
- runtime / code generator 側で syscall 番号解決を追加する案は、R003 docs/static 段階では実施しない。

## 2026-11-26 追加検証: raw bytes と wrapper 表の確定

- `docs\ai\tmp\r003_syscall_raw_immediates.py` / `scratch\r003_syscall_raw_immediates.txt` で raw word を decode。`0x102540=0x2403ff02`(-0xFE)、`0x102900=0x2403ffa6`(-0x5A)、`0x10C754=0x2403ffac`(-0x54)、`0x102890=0x2403ffad`(-0x53)、`0x1024F0=0x240300fd`(0xFD)。PS2Recomp の `addiu` 符号表記は raw bytes と一致し、**comment 生成の符号拡張誤り仮説は棄却**。
- 住所訂正: `-0x54` の `addiu` は `0x10C754`（`0x10C758` は後続の `syscall 0`）。
- `sub_00102810` は 32 件の wrapper 表（`addiu $v1` / `syscall 0` / `jr $ra`）。`sub_001024D0` / `sub_00102530` は 3 件ずつの wrapper 表。
- PS2SDK `syscallnr.h` 照合で `sub_00102810` の 29 値のうち 27 値が一致。不一致は `-0x53`（PS2SDK `iSetEventFlag = +0x53`）と `-0x5A`（PS2SDK `Copy = +0x5A`）。
- `sub_0010C640` は syscall wrapper ではなく本タイトル独自の例外ハンドラ。全 GPR を `0x301E80` へ保存、`EPC = 0x10C740` を set して `eret`、`0x10C740` で handler pointer（slot `0x2C4F10`）を `jalr`、その後 `0x10C754` で `syscall -0x54`、context 復元後に再度 `eret`。`-0x54` は例外ハンドラ復帰経路の syscall。
- 残存 unresolved は `-0x54` の syscall 名のみ。`-0x53` / `-0x5A` / `0xFD` / `-0xFE` は隣接 PS2SDK 名の i-variant / 符号規約違い候補として位置づけ済み（確定はしていない）。

## 2026-11-27 追加検証: PS2Recomp dispatcher と -0x54

- `scratch\vendor\PS2Recomp\ps2xRuntime\src\lib\Kernel\Syscalls\Dispatcher.cpp` を確認。PS2Recomp は `case 0x54` を `ClearEventFlag`、`case static_cast<uint32_t>(-0x55)` を `iClearEventFlag` として dispatch する。`case static_cast<uint32_t>(-0x54)` は存在しない。
- したがって本タイトルの `syscall -0x54` は PS2Recomp 現行 dispatcher では未対応 syscall として default 経路へ落ちる可能性が高い。CONFIRMED（PS2Recomp 現行コード上）。
- `-0x54` の正式な PS2 kernel 名は ps2sdk / psdevwiki の event flag 群では確定できない。`0x54 ClearEventFlag` / `-0x55 iClearEventFlag` の並びから外れるため、game-specific syscall variant または kernel exception epilogue 候補として UNKNOWN のまま保留する。
- 次の検証は runtime 観測が必要: `0x10C754` の `syscall -0x54` 実行時に `$v1`, `$a0..$a3`, `$v0`, COP0 `EPC/Cause/Status` がどう変化するか、PS2Recomp default 経路が例外を返すか、実機 / PCSX2 で同じ syscall が kernel 側でどう扱われるか。

## 2026-11-27 追加静的観測: heap/file syscall wrapper

- `func_102740` は syscall `$v1=0x3E` / `$v1=0x3F` を呼ぶ wrapper group 候補。heap expand 経路 `func_102E60` から呼ばれる。
- `func_10CE30` は syscall `$v1=0x5A` Copy wrapper と byte copy helper の複合候補。
- `func_10CE70` は syscall `$v1=0x74` SetSyscall wrapper 候補。
- これらは unresolved 5 値そのものではないが、syscall wrapper 表の符号・番号対応を確認する手がかりになる。

## 次の検証

- unresolved 5 値を含む関数 `sub_00102530`, `sub_00102810`, `sub_0010C640`, `sub_001024D0` の命令列を確認し、syscall wrapper か game-specific stub かを判定する。
- raw ELF bytes から `0x102540`, `0x102900`, `0x10c754`, `0x102890`, `0x1024f0` の immediate を再確認する。
- `-0x54` の runtime 観測条件: `sub_0010C640` 例外ハンドラ起動、`0x10C740` handler pointer slot `0x2C4F10` の値、`0x10C754` 前後の `$v1/$a0..$a3/$v0`、COP0 register 差分。
