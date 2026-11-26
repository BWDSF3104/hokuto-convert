# KI-20261126-07: ps2EntryRunner が boot 後 tick 130 で pc=0x6 分岐に到達

**Status**: Open
**Date**: 2026-11-26
**Related**: `docs/ai/tasks/2026-11-26-r004-instruction-coverage.md`, `docs/ai/decisions/2026-11-26-ps2recomp-msvc-scratch-patch.md`

## 症状

`scratch/vendor/PS2Recomp` の実験パッチ適用後、`ps2EntryRunner.exe` は本 ELF を boot し、IOP module.pak 読み込み、GS 初期化、`\DATA\HK_I.IDX;1` と `\DATA\HK_B.BIN;1` の検索、tick 130 までの frame upload に成功した。その後 main thread が未解決アドレスへ分岐する。

初回観測:

```text
[guest-branch:missing-target] kind=DirectJump op=EE scheduler source=0x6 target=0x6 pc=0x6 ra=0x6 ...
```

scheduler に thread id / entry / stack dump を追加した再実行では、より再現性の高い失敗として次を確認。

```text
[EeScheduler:missing-target] thread=1 entry=0x100008 branch_pc=0x27f950 ra=0x182327c sp=0x1feffb0 gp=0x304070 ... sp[-16]=0x182327c ...
[guest-branch:missing-target] kind=DirectJump op=EE scheduler source=0x182327c target=0x182327c pc=0x182327c ... target[0x0]=0x0 ...
```

`branch_pc=0x27f950` は `sub_0027F8E0` 末尾の `jr $ra`。保存 `$ra` が `0x182327c` で、そのアドレスは code region 外かつ guest memory 上は 0。runtime heap base は `0x39b100` で、`0x182327c` は heap 範囲内の未初期化領域の可能性が高い。

## 再現コマンド

```powershell
& "S:\Documents\Kilo_Commons\HokutoConvert\scratch\build\PS2Recomp\ps2xRuntime\Release\ps2EntryRunner.exe" "S:\Documents\Kilo_Commons\HokutoConvert\scratch\extracted\SLPM_666.60" > scratch\ps2EntryRunner_run10.txt 2>&1
```

診断追加前の `scratch\ps2EntryRunner_run6.txt` では `pc=0x6` を観測。診断追加後の `scratch\ps2EntryRunner_run7.txt` 以降では `pc=0x182327c` を観測。

## 関連する実験パッチ

- `ps2xRuntime/src/lib/Kernel/Stubs/CD.cpp`: guest path に `0xFF` が含まれる場合、`\DATA\HK_B.BIN;1` へ置換。
- `ps2xIOP/src/emulator/imports/iop_cdvd.cpp`: `cdvdman:84` を `sceCdLayerSearchFile` として host file search に接続。
- `ps2xRuntime/src/lib/Kernel/EeScheduler.cpp`: missing target 時に thread id、entry、branch_pc、ra、sp、stack dump を出力。
- `ps2xRuntime/src/lib/ps2_runtime.cpp`: missing target 時に target 先 0x20 bytes を出力。

## 影響

- L3 は「boot して画面出力ループへ入る」段階まで到達した。
- 対戦画面到達・PCSX2 とのフレーム比較には未達。
- `pc=0x6` は関数ポインタ未初期化、jump table 未解決、または control-flow 解析の欠落の可能性が高い。

## run21 での保存 `$ra` 破損経路（2026-11-26）

`scratch\ps2EntryRunner_run21.txt` で、`sub_0028E300` の保存 `$ra` が `sub_00292250` の `$s0` 書き込みで `0x6` に上書きされる順序を確認した。

```text
line 2594: [watch:write-stack-range] range=saved-ra addr=0x1feff80 size=0x8 op=WRITE64 valueLo=0x12324c pc=0x26dbf4 ra=0x12324c sp=0x1feff40
line 2595: [dispatch:watch-call] target=0x28e300 source=0x12324c fallthrough=0x123254 kind=DirectCall ra=0x123254 sp=0x1feffb0 savedRaAddr=0x1feff80
line 2596: [watch:write-stack-range] range=saved-ra addr=0x1feff80 size=0x8 op=WRITE64 valueLo=0x123254 pc=0x28e308 ra=0x123254 sp=0x1feff70
line 2597: [dispatch:watch-call] target=0x292250 source=0x298034 fallthrough=0x29803c kind=DirectCall ra=0x29803c sp=0x1feffd0 savedRaAddr=0x1feff80 a0=0x6 s0=0x6
line 2598: [watch:write-stack-range] range=saved-ra addr=0x1feff80 size=0x10 op=WRITE128 valueLo=0x6 pc=0x292258 ra=0x29803c sp=0x1feff80
line 2602: [EeScheduler:missing-target] thread=1 entry=0x100008 branch_pc=0x28e514 ra=0x6 sp=0x1feffb0
```

静的側は次を確認した。

- `sub_0026DBF0_0x26dbf0` は frame `-0x70` で `sd $ra, 0x40($sp)` を `0x26dbf4` で実行する。`sp=0x1feff40` のとき保存先は `0x1feff80`。
- `sub_0028E300_0x28e300` は frame `-0x40` で `sd $ra, 0x10($sp)` を `0x28e308` で実行する。caller `sp=0x1feffb0` のとき保存先は `0x1feff80`。
- `sub_00297FE0_0x297fe0` は frame `-0x20` で `sd $ra, 0x10($sp)`、`sq $s0, 0x0($sp)` を使い、`0x298034` で `func_292250` を呼ぶ。
- `sub_00292250_0x292250` は frame `-0x50` で `$ra` を保存せず、`0x292258` の `sq $s0, 0x0($sp)` で callee frame base に `$s0` を書く。`target=0x292250` の caller `sp=0x1feffd0` なら callee frame base は `0x1feff80` で、`sub_0028E300` の保存 `$ra` と重なる。
- 生成コードに `func_297FE0` への直接 `jal` / 直接参照は見つからない。run21 trace では `0x1027a0 -> 0x297fe0 -> 0x1201b0 -> 0x1027c0 -> 0x292250` が観測され、`sub_001027A0` 系の syscall stub 経由または return target 経由で `sub_00297FE0` に到達している可能性が高い。
- `sub_001027A0` / `sub_001027C0` は syscall stub で、`handleSyscall(rdram, ctx, 0x0u)` を呼んだ後に `jr $ra` する。生成コードでは strict return diagnostics が無効な場合、return target が `dispatchGuestBranch` を通らないため `target=0x297FE0` の watch-call が出ない。

## 暫定方針

- `sub_0027F8E0` の保存 `$ra` が `0x182327c` になる呼び出し元を特定する。静的な `jal func_27F8E0` の fallthrough には `0x182327c` は存在しないため、dynamic module / indirect call / heap callback の可能性を確認する。
- `0x182327c` が heap allocation 由来なら、割り当て元と書き込み元を追跡する。現状 target 先は 0 なので、コードがロードされていない callback 候補。
- invalid 0xFF path 置換は暫定回避であり、本来の path 生成が失敗している原因を別途解析する。
- 現在の再現経路では `sub_00292250` の frame overlap による保存 `$ra` 破損が直接原因。次は `sub_00297FE0` へ到達する dynamic return / syscall stub の呼び出し元を特定し、PS2Recomp の return dispatch 診断または jump table / entry point 指定で解決できるか評価する。
