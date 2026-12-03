# main run18 止点分類（0x1fad40 適用後の 0x28a1cc）

**Date**: 2026-12-04  
**Status**: 分類完了（jump-in 欠落ではなく semaphore wait 系）  
**Related task**: `docs/ai/tasks/2026-12-02-review-closeout-mainline-capture.md`

## 結論

`main_capture_fullenv_18_run2` の新止点 `0x28a1cc` は、jump-in 未登録 table 候補ではなく **semaphore wait 系** として分類する。

根拠:

- `scratch/main_capture_fullenv_18_run2.log` に `[guest-branch:missing-target]` は 0 件。
- `python tools/r004/r004_harvest_run_targets.py ... --log scratch/main_capture_fullenv_18_run2.log ...` は `no missing-target reports found in logs` を返し、候補ファイルは生成されない。
- `scratch/r013_stall_dump_main_fullenv_18_run2/scheduler.txt` に semaphore wait が直接記録されている。
- 止点 PC `0x28a1cc` は `scratch/vendor/PS2Recomp/ps2xRuntime/src/runner/generated/ps2_recompiled_functions_part_014.cpp:12604` に `label_28a1cc` として登録済み。

したがって次の jump-in table 追加は行わない。次は semaphore `4` / `10` の signal 経路と record manager destroy 後の create 欠落を解析する。

## run18 実測

Run:

- slug: `main_capture_fullenv_18_run2`
- terminal: `exit:0`, elapsed `1時間8分59秒`
- log: `scratch/main_capture_fullenv_18_run2.log`, `1,227,377` bytes @ `2026-12-04 00:04:12`
- dump: `scratch/r013_stall_dump_main_fullenv_18_run2`, 10 files
- meta: `reason=stall`, vblank `64006`, pc `0x28a1cc`, ra `0x28a1cc`, tick `35400`, dma/gif `34515`, allocFail `0`

State compare:

- Command:
  `python tools/analysis/r011_state_hash_compare.py scratch/main_capture_fullenv_17_run.log scratch/main_capture_fullenv_18_run2.log`
- Result: `DETERMINISTIC`, common vblanks `100..64000`, first diff none.

Effect of `0x1fad40` candidate:

- Old wall in run17: `pc=0x1fad40`, missing-target self-jump spin.
- Run18: old `0x1fad40` spin is absent and execution stops at `0x28a1cc`.
- Candidate `0x1fad40` は旧壁解消の runtime evidence として保持する。ただし今回の terminal は vblank `64006` で、run17 の missing-target 初出 vblank `82700` より前であり、単純な進行距離ではない。
- 現時点では revert ではなく、新止点 `0x28a1cc` の semaphore wait 解析を優先する。

## scheduler 証拠

`scratch/r013_stall_dump_main_fullenv_18_run2/scheduler.txt`:

- thread `2`: `pc=0x1027a8`, `ra=0x2984b4`, `entry=0x2984a0`, `status=2`, `wait=2(id=4)`
- thread `4`: `pc=0x1027a8`, `ra=0x29d7e8`, `entry=0x29d7b0`, `status=2`, `wait=2(id=10)`
- semaphore `4`: `count=0`, `max=255`, `waiters=1`
- semaphore `10`: `count=0`, `max=16`, `waiters=1`

Generated code mapping:

- `sub_002984A0_0x2984a0` は `scratch/vendor/PS2Recomp/ps2xRuntime/src/runner/generated/ps2_recompiled_functions_part_014.cpp:80566` にある。
  - `0x2984a8`: `lui $v0, 0x36`
  - `0x2984ac`: `jal func_1027A0` (`syscall 0x44` = WaitSema)
  - delay slot: `lw $a0, -0x28FC($v0)` → `0x35D704`
  - 戻り `ra=0x2984b4`。これは scheduler.txt の thread2 と一致。
- `sub_0029D7B0_0x29d7b0` は `scratch/vendor/PS2Recomp/ps2xRuntime/src/runner/generated/ps2_recompiled_functions_part_014.cpp:106387` にある。
  - `0x29d7d0` を呼ぶ。
  - `sub_0029D7D0_0x29d7d0` 内で `jal func_1027A0`（WaitSema）があり、delay slot は `lw $a0, -0x7D94($gp)` → `gp 0x304070 - 0x7D94 = 0x29C2DC`。
  - 戻り `ra=0x29d7e8`。これは scheduler.txt の thread4 と一致。

## 0x28a1cc 付近のコード証拠

`scratch/vendor/PS2Recomp/ps2xRuntime/src/runner/generated/ps2_recompiled_functions_part_014.cpp:12604`:

- `label_28a1cc`
- `0x28a1cc`: `jal func_265590`
- `0x28a1d4`: `jal func_1CEBF0`
- `0x28a244`: `jal func_1CEC50`

Related runtime diagnostics:

- `[r010:mgr-destroy] source=0x28a1d4 mgrBefore=0x1ccf940` is emitted at `scratch/main_capture_fullenv_18_run2.log:8462`.
- In prior cycles the same sequence was followed by `[r010:mgr-create] source=0x28a244 mgrBefore=0x0`.
- In `main_capture_fullenv_18_run2.log`, the last destroy at line 8462 is **not** followed by the `mgr-create` diagnostic; the next recorded ticks immediately repeat `pc=0x28a1cc`.

Interpretation:

- `0x28a1cc` は `func_265590` / `func_1CEBF0` 呼び出し境界付近で、scheduler thread が semaphore wait に陥っている状態と整合する。
- record manager destroy 診断は出ているが、同一スレッドが `0x28a244` の create 経路へ入っていない可能性がある。
- ただし gp dump 時点では `gp-7BB0(record_slot)=0x1ccf940` であり、manager slot が clear されたか create 経路で更新されたかは terminal dump だけでは確定できない。

## 次の診断方針

Jump-in table 追加ではなく、以下を単点診断として扱う。

1. semaphore `4` / `10` を signal する想定経路を特定する。
2. thread2 の sema id 取得元 `0x35D704`、thread4 の sema id 取得元 `0x29C2DC` の生成値・所有者を調べる。
3. `func_265590` / `func_1CEBF0` / `func_1CEC50` 周辺の record manager lifecycle が destroy 後に create へ進む条件を確認する。
4. SIF / RPC server 側（thread4 候補）が sema `10` の signal を待つ構造かを確認する。
5. 診断が済むまでは `0x1fad40` 候補は applied のまま保持し、新規 table 候補は apply しない。
