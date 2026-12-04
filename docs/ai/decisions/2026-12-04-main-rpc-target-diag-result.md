# main RPC target diag run1 結果記録（2026-12-04）

**Date**: 2026-12-04
**Status**: 結果記録済み・次診断材料（jump-in candidate は生成しない）

**Related**:
- `docs/ai/tasks/2026-12-02-review-closeout-mainline-capture.md`
- `docs/ai/decisions/2026-12-04-main-1e1a70-revert-stoppoint-28a1b4-classification.md`
- `docs/ai/known-issues/KI-20261204-28-main-rpc-target-diag-cap-saturation.md`

## Run

- slug: `main_rpc_target_diag_run_1`
- status: local status `exit:0`, notify ack `already-recorded`
- elapsed: `2676.96` 秒
- dump: `scratch\r025_main_rpc_target_diag_1`
- meta: `reason=stall`, `vblank=12430`, `host_tick=124499`, `loop_tick=124500`, `pc=0x28a1b4`, `ra=0x28a1b4`, `sp=0x1fefea0`, `gp=0x304070`, `dma=6324`, `gif=6324`, `gs_write=0`, `vif_write=0`, `env stall=1`, `stall_samples=60`, `sample_ticks=300`, `target_vblank=0`, `frame=1`, `frame_size=640x512`

## State compare

- command:
  - `python tools/analysis/r011_state_hash_compare.py scratch\main_no_diag_wall_run_1.log scratch\main_rpc_target_diag_run_1.log`
- saved output: `scratch\main_rpc_vs_no_diag_state_compare.txt`
- result: `verdict=DETERMINISTIC`, `common_vblanks=124`, vblank range `100..12400`, `fields_first_diff={}`
- identical fields: `ctx`, `eeCycle`, `heapEnd`, `parts_alarm`, `parts_cop0`, `parts_cop1`, `parts_cop2`, `parts_cpu`, `parts_deadline`, `parts_delay`, `parts_gpr128`, `parts_heapend`, `parts_pending`, `parts_ram`, `parts_ready`, `parts_sched`, `parts_vu0`, `ram`, `sched`
- 評価: RPC target diagnostic active 化はこの wall の状態軌跡を変えていない。`vblank=12430 pc=0x28a1b4 dma/gif=6324` の no-diag 基準は保たれている。

## RPC target log

- `[r010:rpc-target]` 行数: 24
- 全 24 件が `target=0x2988d0 source=0x2988a4 kind=DirectCall`
- 共通値: `produce=2`, `consume=2`, `index_a=0x1d`, `index_b=0x1c7f40`, `flag=1`, `mgr=0xac88e0`, `sema=0xa`, `pumpThread=4`
- `a0` は各組で `0` / `1` が交互に観測される。
- `0x123790` と `0x2984b4` は target log として未観測。ただしこれは未到達の確定ではなく、共有 report cap 24 が早期の `0x2988d0` 反復で飽和したため判定不能。

## Lifecycle / semaphore evidence

- pump / manager logs:
  - line 268: `[r010:pump-body] source=0x29d7b8 produce=1 consume=0 sema=0xa flag=0`
  - line 279: `[r010:pump-body] source=0x29d7b8 produce=1 consume=1 sema=0xa flag=1`
  - line 818: `[r010:mgr-create] source=0x1231d4 mgrBefore=0x0`
  - line 901: `[r010:pump-body] source=0x29d7b8 produce=2 consume=2 sema=0xa flag=1`
  - line 7899: `[r010:mgr-destroy] source=0x28a1d4 mgrBefore=0xac88e0`
  - line 7903: `[r010:mgr-create] source=0x28a244 mgrBefore=0x0`
- gp_watch:
  - `signal_sema=0x9`, `pump_sema=0xa`, `pump_thread=0x4`, `flag=1`, `produce=2`, `consume=2`, `index_a=0x36`, `index_b=0xb6`
- scheduler:
  - running thread: `1`
  - ready queues: `q4(1)=[3]`
  - thread1: `pc=0x102788`, `ra=0x29bf24`, `status=0`, `wait=0`
  - thread2: `entry=0x2984a0`, `ra=0x2984b4`, `status=2`, `wait=2(id=4)`
  - thread3: `entry=0x29daf0`, `ra=0x29db1c`, `status=1`
  - thread4: `entry=0x29d7b0`, `ra=0x29d7e8`, `status=2`, `wait=2(id=10)`
  - semaphore4: `count=0`, `waiters=1`
  - semaphore10: `count=0`, `waiters=1`
- tick_ring: loop `117300` から `124500` まで `vblank=12430`, `pc=0x28a1b4`, `ra=0x28a1b4`, `dma=6324`, `gif=6324` が継続。

## 評価

- 現行 main wall は `vblank=12430 pc=0x28a1b4` の semaphore wait / pump / record manager lifecycle 系統として維持。
- RPC target log は `0x2988d0` 到達を明確に示すが、`0x123790` / `0x2984b4` の到達有無は共有 cap 飽和で確定できない。
- `0x2984b4` は scheduler dump の thread2 return address として存在するため、thread2 の RPC 経路付近が wall 状態に関与していることは確認できる。
- jump-in missing-target 候補は生成していない。次は jump-in table ではなく、target 別観測と semaphore owner 観測を分離すべき。

## 次の診断候補（判断依頼用）

- `[r010:rpc-target]` の共有 24 件 cap をやめ、target 別 cap（例: `0x123790`, `0x2984b4`, `0x2988d0` 各 N 件）へ変更する。
- `0x28a1b4` 手前の direct call target について、scheduler checkpoint ではなく command/block 境界での target counter を出す。
- semaphore4 / 10 の Signal 側を thread 単位で low-volume log し、manager recreate 前後の produce/consume index 差分を追う。
- これらは diagnostic code 変更と長時間 run を伴うため、ユーザー承認後に単点案として実施する。
