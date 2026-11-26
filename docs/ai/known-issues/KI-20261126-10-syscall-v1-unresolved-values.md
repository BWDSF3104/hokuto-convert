# KI-20261126-10: syscall $v1 候補のうち 5 値が PS2SDK 定義と直接対応しない

**Status**: Open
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

## 次の検証

- unresolved 5 値を含む関数 `sub_00102530`, `sub_00102810`, `sub_0010C640`, `sub_001024D0` の命令列を確認し、syscall wrapper か game-specific stub かを判定する。
- raw ELF bytes から `0x102540`, `0x102900`, `0x10c754`, `0x102890`, `0x1024f0` の immediate を再確認する。
