# R011 state hash component field extension

作成日: 2026-11-29

## 目的

現在の `[r011:state-hash]` は `ram` / `ctx` / `sched` の 3 成分だけで、决定論性の分歧箇所が粗すぎる。R011 の次段階では、guest CPU 状態と scheduler 状態を分解した component hash を追加し、run 間で最初にズレる field を特定できるようにする。

## 現状

正典観測: `scratch/vendor/PS2Recomp/ps2xRuntime/src/lib/Kernel/EeScheduler.cpp` の vblank 時 hash 生成。

現在の `ctx` hash は以下だけを含む。

- `pc`
- `$0` .. `$31` の low 32 bit

現在の `sched` hash は `EeKernelSnapshot` の struct memory を直接 FNV-1a で hashed する。

- thread / semaphore / event flag は ID 昇順に publish 済み。
- ready queue order は size しか scalar に含まれず、queue 内 ID 列は含まれない。
- pending invocation / alarm / deadline は件数だけ。
- raw struct hash は padding や struct layout 変更の影響を受けやすい。

## 決定

既存の互換性を守るため、既存行 `[r011:state-hash]` の field 名・順番・hex 形式は変更しない。

代わりに新行 `[r011:state-parts]` を追加し、component field を separate hash として出す。

```text
[r011:state-parts] vblank=<n>
 cpu=<hex> cop0=<hex> cop1=<hex> cop2=<hex> vu0=<hex>
 gpr128=<hex> delay=<hex> sched=<hex> ready=<hex> pending=<hex> alarm=<hex> deadline=<hex> ram=<hex>
```

## CPU component 範囲

`cpu` は以下を正規化順で hash する。

- `pc`
- `insn_count`
- `hi`, `lo`, `hi1`, `lo1`, `sa`
- `$0` .. `$31` の full 128 bit
- `llbit`, `lladdr`
- `in_delay_slot`, `branch_pc`

`gpr128` は CPU hash と重複してよいが、GPR だけの変化した場合一覧を出すために独立 field を保持する。

## COP / VU0 component 範囲

`cop0` は `ps2_runtime.h` の COP0 field すべてを宣言順で hash する。

`cop1` は次を含む。

- `f[0]` .. `f[31]` の raw bit
- `f_acc` の raw bit
- `fcr31`

`cop2` は `cop2_ccr[0]` .. `cop2_ccr[31]` を hash する。

`vu0` は以下を宣言順で hash する。

- `vu0_vf[0]` .. `vu0_vf[31]` の raw float bit
- `vi[0]` .. `vi[15]`
- `vu0_q`, `vu0_p`, `vu0_i`, `vu0_r`, `vu0_acc`
- `vu0_status`
- `vu0_mac_flags`, `vu0_clip_flags`, `vu0_clip_flags2`
- `vu0_cmsar0` .. `vu0_cmsar3`
- `vu0_vpu_stat` .. `vu0_vpu_stat4`
- `vu0_tpc`, `vu0_tpc2`
- `vu0_fbrst` .. `vu0_fbrst4`
- `vu0_itop`, `vu0_top`, `vu0_info`, `vu0_xitop`, `vu0_pc`
- `vu0_cf[0]` .. `vu0_cf[3]`

## Scheduler component 範囲

`sched` は struct memory 直接 hash をやめ、以下を explicit field として hash する。

- `eeCycle`, `sliceEndCycle`, `nextEventCycle`, `runningThreadId`, `vsyncTick`
- next thread / semaphore / event flag / alarm id
- thread count, semaphore count, event flag count, alarm count
- pending invocation count, deadline count
- thread snapshot fields を ID 昇順で field ごとに hash
- semaphore snapshot fields を ID 昇順で field ごとに hash
- event flag snapshot fields を ID 昇順で field ごとに hash

`ready` は priority queue ごとに `queue.size()` と、queue 内 thread id 列を front から順に hash する。

`pending` は pending invocation の `kind`, `tag`, `sequence`, `context.pc`, `$sp`, `$gp`, `$ra` を front から順に hash する。

`alarm` は alarm id, tick, handler, argument, gp, sp を ID 昇順で hash する。

`deadline` は event type, id, value, deadline cycle, sequence を order 列として hash する。

## RAM component 範囲

`ram` は全 RAM full hash を維持しつつ、低コスト診断用に page 単位 hash を追加できる。

第一版では互換性を優先し、既存 `ram` と同じ full hash を `ram` として出す。追加の page range 診断が必要になったら別 field を増やす。

## 検証方法

比較 tool は `tools/analysis/r011_state_hash_compare.py` を拡張し、既存 `[r011:state-hash]` と新 `[r011:state-parts]` を両方読む。

最小 test:

1. 同一 binary・同一 env で 2 run 実行。
2. `vblank` 系列が一致しているか確認。
3. 分歧 vblank で最初に違う component field を報告。
4. `cpu` 一致で `sched` 分歧なら scheduler。`ram` 分歧なら guest memory。`cop0` / `cop1` / `cop2` / `vu0` 分歧なら対応 subsystem。

## 制約

- 决定論性 test で host wall clock や display timing を state hash に混ぜない。
- hash 対象を増やすために guest 実行順序を変えない。
- debug field を正典化せず、診断用 env で制御可能にする。
- state hash が重くなりすぎる場合は page 単位や sample 単位へ縮退できるが、縮退時は観測名に `sample` を付けて full hash と区別する。
