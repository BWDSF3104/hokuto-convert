# KI-20261126-07: ps2EntryRunner が boot 後 tick 130 で pc=0x6 分岐に到達

**Status**: Resolved
**Date**: 2026-11-26
**Related**: `docs/ai/tasks/2026-11-26-r004-instruction-coverage.md`, `docs/ai/decisions/2026-11-26-ps2recomp-msvc-scratch-patch.md`, `docs/ai/decisions/2026-11-26-r010-callback-stack-isolation-experiment.md`, `docs/ai/known-issues/archive/KI-20261126-08-ps2entryrunner-return-target-zero.md`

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

## run22 での callback stack overlap 候補（2026-11-26）

`scratch\ps2EntryRunner_run22.txt` は strict return diagnostics ON で実行し、run21 と同じ saved-ra 破損を再現した。run22 では、GS callback 用の invocation stack が main stack と重なり、`sub_0028E300` の保存 `$ra` が callback 内の `sub_00292250` に上書きされる可能性が高い。

確認した runtime 側の経路:

- crt0 `sub_00100008_0x100008` は `SetupThread` を `$a1=0xFFFFFFFF`, `$a2=0x10000` で呼ぶ。`System.cpp` は main `$sp` を `0x1FF0000` にし、`excludeAsyncCallbackStackRange(0x1FF0000, 0x2000000)` を呼ぶ。
- `reserveAsyncCallbackStack(0x4000, 16)` は `0x1FEFFF0` を返す。`EeScheduler::invocationStackTop()` は callback invocation の `$sp==0` をこの値に正規化する。
- `EeScheduler` の `VBlankStart` は GS callback を `$sp=m_gsVSyncCallbackSp=0`, `$ra=0` で queue する。`setGsVSyncCallback` は callback `$sp` を保存せず常に `0` にする。
- `sub_00297F50_0x297f50` は `0x297fbc` で `$a0=0x297FE0` にして `func_100FC0` を呼び、`sub_00100FC0_0x100fc0` は `ps2_stubs::sceGsSyncVCallback` 経由で callback を登録する。
- `sub_0028FAA0_0x28faa0` は `sub_00100C10_0x100c10` へ tail jump する。`sub_00100C10` は `ctx->pc = getRegU32(ctx, 31)` 後に `ps2_stubs::sceGsSyncV` を呼び、`WaitVSyncTick` は `EeScheduler::waitVSync` で VBlank 完了を待つ。

run22 の動的証拠:

```text
line 2610: [watch:write-stack-range] range=saved-ra addr=0x1feff80 size=0x8 op=WRITE64 valueLo=0x12324c pc=0x26dbf4 ra=0x12324c sp=0x1feff40
line 2611: [dispatch:watch-call] target=0x28e300 source=0x12324c fallthrough=0x123254 kind=DirectCall ra=0x123254 sp=0x1feffb0 savedRaAddr=0x1feff80
line 2612: [watch:write-stack-range] range=saved-ra addr=0x1feff80 size=0x8 op=WRITE64 valueLo=0x123254 pc=0x28e308 ra=0x123254 sp=0x1feff70
line 2613: [dispatch:watch-call] target=0x292250 source=0x298034 fallthrough=0x29803c kind=DirectCall ra=0x29803c sp=0x1feffd0 savedRaAddr=0x1feff80 a0=0x6 s0=0x6
line 2614: [watch:write-stack-range] range=saved-ra addr=0x1feff80 size=0x10 op=WRITE128 valueLo=0x6 pc=0x292258 ra=0x29803c sp=0x1feff80
line 2619: [EeScheduler:missing-target] thread=1 entry=0x100008 branch_pc=0x28e514 ra=0x6 sp=0x1feffb0 ... sp[-48]=0x6
```

静的な frame 関係:

- `sub_00123020_0x123020` は frame `-0x30`。`0x12324c` から `func_28E300` を呼ぶ。run22 の caller `$sp=0x1feffb0` はこの関数の frame base と整合する。
- `sub_0028E300_0x28e300` は frame `-0x40` で `sd $ra, 0x10($sp)` を `0x28e308` で実行する。caller `$sp=0x1feffb0` なら callee frame base は `0x1feff70`、保存 `$ra` は `0x1feff80`。
- `sub_0028E300` の epilogue は `0x28e50c` で `ld $ra, 0x10($sp)`、`0x28e514` で `jr $ra`。run22 の `branch_pc=0x28e514` はこの return 指令。
- `sub_00297FE0_0x297fe0` は frame `-0x20` で `sd $ra, 0x10($sp)`、`sq $s0, 0x0($sp)` を使い、`0x298034` で `func_292250` を呼ぶ。callback invocation `$sp=0x1fefff0` なら frame base は `0x1feffd0`、保存 `$ra` は `0x1feff80`。
- `sub_00292250_0x292250` は frame `-0x50` で `$ra` を保存せず、`0x292258` の `sq $s0, 0x0($sp)` で callee frame base に `$s0` を書く。caller `$sp=0x1feffd0` なら callee frame base は `0x1feff80` で、main 側の `sub_0028E300` 保存 `$ra` と同一アドレスになる。
- `sub_00297FE0` の epilogue は `0x298044` で `ld $ra, 0x10($sp)`、`0x298050` で `jr $ra`。callback 側も同じ `0x1feff80` を保存 `$ra` として使う。

未確認点:

- `target=0x297FE0` の直接 `[dispatch:watch-call]` は run22 にも出ない。callback 登録と trace 経由の到達は確認できたが、invocation queue から `sub_00297FE0` に入る瞬間のログは追加していない。
- callback 側の `sub_00297FE0` return が `target=0x6` になった場合、`guest-branch:missing-target` は 16 件上限に達した後だとログされない。run22 では `source=0x298050 target=0x6` を直接確認できていない。
- `SetupThread(stack=-1, size=0x10000)` の exclusion が main stack の下側ではなく上側 `[0x1FF0000,0x2000000]` を除外している点は静的確認だが、これが callback stack overlap の直接原因であることは追加ログでの最終確認が望ましい。
- 静的コード確認: `scratch\vendor\PS2Recomp\ps2xRuntime\src\lib\Kernel\Syscalls\System.cpp` の `SetupThread` は `stack=-1` で `sp=PS2_RAM_SIZE-stackSize=0x1FF0000` にし、`excludeAsyncCallbackStackRange(0x1FF0000,0x2000000)` を呼ぶ。`scratch\vendor\PS2Recomp\ps2xRuntime\src\lib\ps2_runtime.cpp` の `reserveAsyncCallbackStack` は `m_asyncCallbackStackTop` から `0x4000` を確保して `top-0x10` を返すため、callback invocation `$sp` が `0x1FEFFF0` になり main stack の下側使用領域と重なる。

## PS2 SDK/crt0 stack 意味論確認（2026-11-26）

- PS2Tek の `0x3C InitMainThread/RFU060` 説明は、`SetupThread` が thread の stack pointer を返し、`stack == -1` では stack pointer が `end of RDRAM - stack_size` になるとしている。`stack != -1` では `stack + stack_size` を使う。参照: `https://israpps.github.io/ps2tek/PS2/BIOS/EE_Syscalls.html`。
- PS2SDK crt0 は `_stack` と `_stack_size` を `$a1` / `$a2` として syscall 60 へ渡し、返り値を `$sp` に設定する。参照: `https://ps2dev.github.io/ps2sdk/ee_2startup_2src_2crt0_8c_source.html`。
- Play! の `sc_SetupThread` は `stackBase == -1` なら `stackAddr = ramSize - 4KB`、`thread->stackBase = stackAddr - stackSize`、返す stack pointer は `stackAddr - STACKRES` にする。参照: `https://raw.githubusercontent.com/jpd002/Play-/master/Source/ee/PS2OS.cpp`。
- 本 runtime の `SetupThread` は `stack=-1` で `sp=PS2_RAM_SIZE-stackSize=0x1FF0000` を返し、`initialStack=sp` として `excludeAsyncCallbackStackRange(0x1FF0000,0x2000000)` を呼ぶ。run22 の main thread では `$sp=0x1feffb0`、保存 `$ra=0x1feff80` が観測されており、main stack は `0x1FF0000` から下側へ伸びている。
- したがって、PS2Tek/Play! の「main stack は RAM 上位側の予約領域」という説明と run22 の下側使用領域を合わせると、callback exclusion を `[0x1FF0000,0x2000000]` へ置くだけでは main stack の実際の使用領域 `[0x1FE0000,0x1FF0000)` を保護できない。callback stack 隔離案は exclusion/reserve を main stack 予約領域の下側または main stack 使用領域と重ならない領域へ移す方向で評価する。実装は明示的な承認まで行わない。

## 暫定方針

- 第一候補は async callback stack の隔離。`SetupThread(stack=-1, size=0x10000)` では main `$sp` が `0x1FF0000` になり、main stack は下側へ伸びる。一方 `excludeAsyncCallbackStackRange` は `0x1FF0000..0x2000000` を除外し、callback stack top は `0x1FEFFF0` になる。このため callback frame が main frame の保存 `$ra` 領域と重なる。
- 次は `SetupThread` / `excludeAsyncCallbackStackRange` / `reserveAsyncCallbackStack` の範囲指定を評価し、callback stack を main stack の予約領域の下側へ移す案、または callback 実行中に main 側の保存 `$ra` 領域を保護する案を比較する。実装着手は明示的な指示が必要。
- 候補評価: PS2Tek は `SetupThread(stack=-1)` の返り stack pointer を `end of RDRAM - stack_size` と説明し、Play! は `stackAddr = ramSize - 4KB`、`stackBase = stackAddr - stackSize`、返り `$sp = stackAddr - STACKRES` として RAM 上位に main stack 領域を置く。本 runtime は `sp=0x1FF0000` を返しつつ exclusion を `[0x1FF0000,0x2000000]` に置いているが、run22 の main `$sp=0x1feffb0` / saved `$ra=0x1feff80` は main stack が `0x1FF0000` から下側へ使われていることを示す。したがって exclusion/reserve を main stack 予約領域 `[0x1FE0000,0x1FF0000)` または main stack 使用領域と重ならない下側領域へ移す案を優先評価する。実装は明示的な承認まで行わない。
- 静的候補: `System.cpp` の `SetupThread` で `stack=-1` の exclusion を `stackBase=sp` ではなく `sp-stackSize` にし、`excludeAsyncCallbackStackRange(0x1FE0000,0x1FF0000)` とする案。この場合 `reserveAsyncCallbackStack(0x4000,16)` は `m_asyncCallbackStackTop=0x1FE0000` から確保し、callback invocation `$sp` は `0x1FDFFF0` 付近になり、run22 の main saved `$ra=0x1feff80` と重ならない。
- heap/callback floor 評価: `ps2_runtime.cpp` の `kGuestHeapHardLimit` は `0x01F00000`、`m_asyncCallbackStackFloor` は load 後 `std::min(std::max(hardLimit, suggestedHeapBase), PS2_RAM_SIZE)`。`suggestedHeapBase` が `0x1F00000` 以下なら floor は `0x1F00000` で、callback stack を `0x1FE0000` 以下へ移しても `0x1FDC000..0x1FE0000` 付近に確保でき、heap hard limit とは衝突しない。ただし本 ELF の heap が `-1` で stack base まで使う前提では runtime の `0x1F00000` cap 自体が別問題。PS2 kernel の 4KB top pad / STACKRES 相当をどう再現するかは未評価。
- `sub_00297FE0` への dynamic entry 特定は従来どおり続ける。ただし run22 では `sub_00292250` の frame overlap 自体が main thread 失敗の直接原因として強い。
- invalid 0xFF path 置換は暫定回避であり、本来の path 生成が失敗している原因を別途解析する。

## 解消確認（run24・2026-11-26）

- `SetupThread(stack=-1, stackSize=0x10000)` の exclusion を `sp-stackSize..sp`、つまり `0x1FE0000..0x1FF0000` へ変更した実験版で `scratch\ps2EntryRunner_run24_callback_isolation_diag.txt` を取得した。
- run24 では `callback-stack:setup-thread` が `exclusionBase=0x1fe0000 exclusionEnd=0x1ff0000` を出力し、callback reserve は `oldTop=0x1fe0000 newTop=0x1fdc000 returnedSp=0x1fdfff0` になった。
- 以前の `EeScheduler:missing-target thread=1 entry=0x100008 branch_pc=0x28e514 ra=0x6 sp=0x1feffb0` は 0 件で、tick 10680 まで boot loop が継続した。
- 残存する `guest-branch:missing-target kind=Return target=0x0` は別問題として `docs/ai/known-issues/archive/KI-20261126-08-ps2entryrunner-return-target-zero.md` に分離した。

## 2026-11-27 追加: 現在の boot 到達点

- run55 では `0x2a46b0`, `0x145750`, `0x145550` 登録により tick 33240 まで進み、last tick pc は `0x144f50`。
- 元の `pc=0x6` / `pc=0x182327c` 型の boot 停止は解消済みで、現在は dynamic entry 未登録と request/DMA / heap 確保失敗の切り分けが中心。
- run57 では `0x144f50` と `0x1451b0` 登録により tick 8520 まで進み、`[r010:mgr-create]` / `[r010:rec-init]` / `[r010:pump-body] produce=1 consume=1` / `[sceDmaSend]` / textured `[gs:prim]` を確認。現在の停止は dynamic entry 未登録 `pc=0x2a4670`。
