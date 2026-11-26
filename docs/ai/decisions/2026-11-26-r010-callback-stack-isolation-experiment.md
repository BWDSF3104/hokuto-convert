# R010 G1 callback stack 隔離実験の結果

**Date**: 2026-11-26
**Related**: `docs/ai/known-issues/KI-20261126-07-ps2entryrunner-boot-reaches-tick-130.md`, `docs/ai/tasks/2026-11-26-r010-architecture-decision.md`, `docs/ai/tasks/2026-11-26-r004-instruction-coverage.md`

## 決定

- `SetupThread(stack=-1, stackSize=0x10000)` の async callback stack exclusion を、上位 `[0x1FF0000,0x2000000]` から main stack 予約領域 `[0x1FE0000,0x1FF0000)` へ変更する案を実験適用する。
- 変更は `scratch/vendor/PS2Recomp/ps2xRuntime/src/lib/Kernel/Syscalls/System.cpp` 内でのみ行う。`scratch/` は git 追跡外のため、実験用 runtime 変更自体は commit しない。
- この実験は G1 blocker の原因特定・解消を目的とした限定的実験であり、Phase 06 以降の本実装開始ではない。

## 実験条件

- Branch: `experiment/r010-callback-stack-isolation`
- Baseline commit: `603e309ec4197b2b4077d6ebfe60ce9c662bb140`
- Build log: `scratch/build_ps2EntryRunner_callback_isolation.log`
- Run log: `scratch/ps2EntryRunner_run24_callback_isolation_diag.txt`
- 環境変数: `PS2X_CALLBACK_STACK_DIAG=1`
- Strict return diagnostics: CMake cache の `PS2X_STRICT_RETURN_DIAGNOSTICS:BOOL=ON` を維持

## 変更内容

`System.cpp` の `SetupThread` で、`stack == 0xFFFFFFFFu` の exclusion を次へ変更した。

```cpp
const uint32_t exclusionBase = stack == 0xFFFFFFFFu
    ? (sp >= stackSize ? sp - stackSize : 0u)
    : stack;
const uint32_t exclusionEnd = stack == 0xFFFFFFFFu ? sp : stack + stackSize;
```

これにより `SetupThread` の exclusion は `0x1FE0000..0x1FF0000` になる。

## 検証

- Build: `cmake --build scratch/build/PS2Recomp --config Release --target ps2EntryRunner`
- Build process id: `bgp_21615c369001gg1HYRapyG5T7O`
- Build log 末尾に `ps2EntryRunner.vcxproj -> ...ps2EntryRunner.exe` を確認。`warning LNK4088: /FORCE` は既存の許容 warning として継続。
- 成果物: `scratch/build/PS2Recomp/ps2xRuntime/Release/ps2EntryRunner.exe`
- 成果物更新日時: `2026/11/26 13:21:08`
- 成果物サイズ: `56294912` bytes
- Run process id: `bgp_2161674ea001hqYinujV7dBaQ3`

## 結果

- `callback-stack:setup-thread` は `stack=0xffffffff stackSize=0x10000 sp=0x1ff0000 initialStack=0x1ff0000 exclusionBase=0x1fe0000 exclusionEnd=0x1ff0000` を出力。
- `reserveAsyncCallbackStack(0x4000,16)` は `oldTop=0x1fe0000 newTop=0x1fdc000 returnedSp=0x1fdfff0` を返す。
- 以前の run23 baseline で観測した `EeScheduler:missing-target thread=1 entry=0x100008 branch_pc=0x28e514 ra=0x6 sp=0x1feffb0` は run24 では 0 件。
- run24 は tick 10680 まで `run:tick` を継続し、activeThreads=4、dma=1、gif=1 を維持。
- `guest-branch:missing-target` は 16 件観測されるが、すべて `kind=Return op=JR $ra target=0x0` であり、以前のような `branch_pc=0x28e514 ra=0x6` による EeScheduler 停止ではない。
- 停止前に `scratch/ps2EntryRunner_run24_callback_isolation_diag.txt` を保存し、process を停止した。

## 判断

- G1 blocker の第一候補だった callback stack overlap は、`SetupThread` exclusion を main stack 予約領域 `[0x1FE0000,0x1FF0000)` に変更することで解消した可能性が高い。
- ただし残存する `guest-branch:missing-target kind=Return target=0x0` は、syscall stub / callback return / dynamic entry の return target 解決が未確定であることを示す。boot loop は継続しているが、対戦画面到達や PCSX2 との一致は未検証。
- 次は control-flow / jump table / dynamic entry 解析へ進む。runtime の exclusion 変更は実験用として維持し、main への統合は control-flow 残存問題の評価後に行う。
