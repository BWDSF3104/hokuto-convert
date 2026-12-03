# KI-20261126-08: ps2EntryRunner で Return target=0x0 の guest-branch missing target が残る

**Status**: Resolved (callback sentinel として分類。診断ノイズと報告上限の問題は残る)
**Date**: 2026-11-26
**Related**: `docs/ai/known-issues/archive/KI-20261126-07-ps2entryrunner-boot-reaches-tick-130.md`, `docs/ai/decisions/2026-11-26-r010-callback-stack-isolation-experiment.md`, `docs/ai/tasks/archive/2026-11-26-r010-architecture-decision.md`, `docs/ai/tasks/2026-11-26-r004-instruction-coverage.md`, `docs/ai/tasks/2026-11-26-r003-elf-analysis.md`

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

## 2026-11-26 追加検証: 全発生経路の分類

使用スクリプト: `docs/ai/tmp/hk_parse_return_target_zero.py`, `docs/ai/tmp/hk_count_callback_invocations.py`  
出力: `scratch/hk_return_target_zero_classification.txt`, `scratch/hk_callback_invocation_counts.txt`

`scratch/ps2EntryRunner_run24_callback_isolation_diag.txt` の `guest-branch:missing-target` は 16 行で、すべて `kind=Return op=JR $ra target=0x0` だった。`PS2Runtime::reportMissingFunction()` の `kMaxMissingFunctionReports = 16u` により、これは全発生件数ではなく報告上限に達した先頭 16 件である。同じログ内の callback invocation 集計では `queue/start kind=Interrupt ra=0x0` が 135 件、`queue kind=GsCallback ra=0x0` が 120 件、`start kind=GsCallback ra=0x0` が 119 件、`invoke-current kind=SyscallOverride ra=0x0` が 3 件あり、sentinel return の総数は報告上限より大きい可能性がある。

先頭 16 件の内訳:

| source PC | 関数 | invocation kind | 件数 | 判断 |
|---|---|---:|---:|---|
| `0x10dafc` | `sub_0010D850` epilogue | Interrupt | 7 | interrupt handler 正常完了 sentinel |
| `0x298050` | `sub_00297FE0` epilogue | GsCallback | 6 | GS callback 正常完了 sentinel |
| `0x10caf8` | `sub_0010CAC0` leaf return | SyscallOverride | 2 | syscall override handler 正常完了 sentinel |
| `0x10c250` | `sub_0010C210` copy/stub return | SyscallOverride | 1 | syscall override handler 正常完了 sentinel |

根拠:

- `EeScheduler::dispatchIrq()` は interrupt invocation で `SET_GPR_U32(&invocation.context, 31, 0u)` を行う。`sub_0010D850` は entry で `sd $ra, 0x90($sp)`、epilogue `0x10dad0` で `ld $ra, 0x90($sp)` を行うため、invocation 開始時の `$ra=0` を保存・復元して `jr $ra` で `0x0` へ戻る。
- `EeScheduler` の GS VSync callback 生成部は `SET_GPR_U32(&invocation.context, 31, 0u)` を行う。`sub_00297FE0` は entry `0x297fe8` で `sd $ra, 0x10($sp)`、epilogue `0x298044` で `ld $ra, 0x10($sp)` を行うため、同じく sentinel return になる。
- `System.cpp` の syscall override 呼び出しは `SET_GPR_U32(&invocation.context, 31, 0u)` を行い、完了時に `$v0` を parent へ写す。`sub_0010CAC0` と `sub_0010C210` は leaf/stub として `jr $ra` を実行し、`0x0` へ戻る。
- `PS2Runtime::dispatchGuestBranch()` は `Return` に対して `hasFunction(0)` が false のため `reportMissingFunction()` を呼ぶが、その後 `ctx->pc = targetPc` で `0x0` を設定する。`EeScheduler` は `context.pc == 0u` を invocation 完了として pop するため、機能上の停止原因にはならない。

## 判断

- `Return target=0x0` は、callback stack 隔離実験後の boot loop 継続とは独立した正常 sentinel である。以前の問題だった `branch_pc=0x28e514 ra=0x6` の main stack overlap とは性質が異なる。
- G1 の次の実質 blocker は `Return target=0x0` そのものではなく、CD invalid path / asset filename mapping / dynamic entry / syscall 番号の静的検証へ移る。
- 残る問題は診断ノイズと報告上限である。`guest-branch:missing-target` が sentinel ばかりで 16 件を使い切ると、本当に解決すべき missing target が後続ログへ隠れる可能性がある。

## 2026-11-27 追加: run54 監視

- run54 以降の runner 監視宣言では `return-target-zero` pattern を追加し、`Return target=0x0` が sentinel として大量に出ている場合でも watch 側で検知できるようにした。
- これは sentinel 自体の解消ではなく、診断ノイズと本当の missing target を分離するための監視補助。

## 次の調査候補

- `guest-branch:missing-target` の報告上限を sentinel 検出と分離できるか評価する。runtime 変更をする場合は、`Return target=0x0` かつ active invocation があるケースを diagnostic-only で別カウントする最小実験に限定する。
- CD invalid path blocker の `pathAddr=0x33487824` と asset filename mapping を追跡する。
- analyzer TOML の `entry_points`, `jump_tables`, `patches` で dynamic entry を明示解決できるか評価する。
- PCSX2 で同じ call/return 経路を観測し、guest 本来の return target を比較する。
