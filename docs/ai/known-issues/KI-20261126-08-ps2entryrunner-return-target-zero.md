# KI-20261126-08: ps2EntryRunner で Return target=0x0 の guest-branch missing target が残る

**Status**: Open
**Date**: 2026-11-26
**Related**: `docs/ai/known-issues/KI-20261126-07-ps2entryrunner-boot-reaches-tick-130.md`, `docs/ai/tasks/2026-11-26-r004-instruction-coverage.md`, `docs/ai/tasks/2026-11-26-r003-elf-analysis.md`

## 症状

`SetupThread` の callback stack exclusion を `0x1FE0000..0x1FF0000` へ変更した実験版 run24 では、以前の問題だった `EeScheduler:missing-target branch_pc=0x28e514 ra=0x6` は解消した。ただし `guest-branch:missing-target` が 16 件観測され、すべて `kind=Return op=JR $ra target=0x0` である。boot loop は tick 10680 まで継続するため、この問題は現在のところ致命的停止にはなっていない。

## 観測ログ

`scratch\ps2EntryRunner_run24_callback_isolation_diag.txt` で確認した source 例:

```text
source=0x10caf8 target=0x0 pc=0x0 ra=0x0 sp=0x1fdfff0
source=0x10c250 target=0x0 pc=0x0 ra=0x0 sp=0x1fdfff0
source=0x298050 target=0x0 pc=0x0 ra=0x0 sp=0x1fdfff0
source=0x10dafc target=0x0 pc=0x0 ra=0x0 sp=0x1fdbff0
```

`0x298050` は `sub_00297FE0` の epilogue 付近、`0x10dafc` / `0x10c250` / `0x10caf8` は syscall stub / SCE stub 系の return 経路候補である。trace には `0x297fe0 -> 0x1201b0 -> 0x1027c0 -> 0x292250` や `0x1027a0` 系の syscall stub 往復が含まれる。

## 影響

- G1 の boot loop blocker は解消候補だが、control-flow / dynamic entry / syscall return target の解決は未完了。
- 対戦画面到達・PCSX2 とのフレーム比較へ進む前に、Return target=0x0 が本来どの return target であるべきかを特定する必要がある。
- `guest-branch:missing-target` のログ上限 16 件に達しているため、全発生件数と最終的な影響範囲は未確認。

## 静的解釈（2026-11-26）

- `EeScheduler` は GS callback / alarm / interrupt などの invocation を queue する際に `$ra=0` を設定する。`scratch\vendor\PS2Recomp\ps2xRuntime\src\lib\Kernel\EeScheduler.cpp` の `VBlankStart` 処理では `SET_GPR_U32(&invocation.context, 31, 0u)` を行う。
- guest callback が epilogue で `jr $ra` すると `target=0x0` になる。`PS2Runtime::dispatchGuestBranch` は `Return` で `targetPc=0` を missing function として報告するが、`EeScheduler` は `context.pc == 0u` を invocation 完了として扱い、`running->invocations` を pop して継続する。
- したがって run24 の `Return target=0x0` は、callback 完了 sentinel である可能性が高い。以前のような main thread の saved `$ra` 破損とは性質が異なる。
- ただし `guest-branch:missing-target` として 16 件出力されるため、診断ノイズであり、callback return を正常完了として扱うか、専用の kernel return sentinel を導入するかは未確定。

## 次の調査候補

- `sub_00297FE0` の epilogue `0x298050` 付近で `$ra` が 0 になる理由を strict return diagnostics で追跡する。
- `sub_001027A0` / `sub_001027C0` / `sub_0010DAF0` 系の syscall stub が `jr $ra` する前に `$ra` を保持しているか確認する。
- analyzer TOML の `entry_points`, `jump_tables`, `patches` で dynamic entry を明示解決できるか評価する。
- PCSX2 で同じ call/return 経路を観測し、guest 本来の return target を比較する。
