# KI-20261126-07: ps2EntryRunner が boot 後 tick 130 で pc=0x6 分岐に到達

**Status**: Open
**Date**: 2026-11-26
**Related**: `docs/ai/tasks/2026-11-26-r004-instruction-coverage.md`, `docs/ai/decisions/2026-11-26-ps2recomp-msvc-scratch-patch.md`

## 症状

`scratch/vendor/PS2Recomp` の実験パッチ適用後、`ps2EntryRunner.exe` は本 ELF を boot し、IOP module.pak 読み込み、GS 初期化、`\DATA\HK_I.IDX;1` と `\DATA\HK_B.BIN;1` の検索、tick 130 までの frame upload に成功した。その後次で停止した。

```text
[guest-branch:missing-target] kind=DirectJump op=EE scheduler source=0x6 target=0x6 pc=0x6 ra=0x6 ...
```

## 再現コマンド

```powershell
& "S:\Documents\Kilo_Commons\HokutoConvert\scratch\build\PS2Recomp\ps2xRuntime\Release\ps2EntryRunner.exe" "S:\Documents\Kilo_Commons\HokutoConvert\scratch\extracted\SLPM_666.60" > scratch\ps2EntryRunner_run6.txt 2>&1
```

## 関連する実験パッチ

- `ps2xRuntime/src/lib/Kernel/Stubs/CD.cpp`: guest path に `0xFF` が含まれる場合、`\DATA\HK_B.BIN;1` へ置換。
- `ps2xIOP/src/emulator/imports/iop_cdvd.cpp`: `cdvdman:84` を `sceCdLayerSearchFile` として host file search に接続。

## 影響

- L3 は「boot して画面出力ループへ入る」段階まで到達した。
- 対戦画面到達・PCSX2 とのフレーム比較には未達。
- `pc=0x6` は関数ポインタ未初期化、jump table 未解決、または control-flow 解析の欠落の可能性が高い。

## 暫定方針

- `pc=0x6` 直前の trace 末尾 `0x2a2fe0` / `0x2aca80` / `0x2acab0` 付近を解析し、jump table または indirect branch の解決漏れかを確認する。
- invalid 0xFF path 置換は暫定回避であり、本来の path 生成が失敗している原因を別途解析する。
