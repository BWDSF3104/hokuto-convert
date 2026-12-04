# main 1e1a70 revert 後の 0x28a1b4 止点分類

**Date**: 2026-12-04  
**Status**: 分類完了（jump-in 欠落ではなく semaphore wait 系）  
**Related task**: `docs/ai/tasks/2026-12-02-review-closeout-mainline-capture.md`

## 結論

`apply_1e1a70_fullenv_run` の新止点 `0x28a1b4` は、jump-in 未登録 table 候補ではない。次は semaphore `4` / `10` の signal 経路と pump / record manager  lifecycle の診断に移る。

`0x1e1a70` は退行として revert 済み。同候補を再投入して `0x28a1b4` を jump-in で埋めようとする経路は採らない。

## 実測

Run:

- slug: `apply_1e1a70_fullenv_run`
- terminal: `exit:0`, elapsed `17分45秒`
- log: `scratch/apply_1e1a70_fullenv_run.log`, `911,335` bytes @ `2026-12-04 10:01:41`
- dump: `scratch/r019_stall_dump_main_fullenv_1e1a70`, 10 files
- meta: `reason=stall`, vblank `12430`, pc `0x28a1b4`, ra `0x28a1b4`, sp `0x1fefea0`, dma/gif `6324`, tick `6360..8760`
- `[guest-branch:missing-target]`: 0 件
- state compare `apply_2165f0_fullenv_run`: common vblank `100..12400`, `DETERMINISTIC`
- state compare `main_hostfps_unset_2_run`: common vblank `100..12400`, `DETERMINISTIC`

Jump-in harvest:

- `python tools/r004/r004_harvest_run_targets.py --log scratch/apply_1e1a70_fullenv_run.log --out scratch/r004_candidates_apply_1e1a70_fullenv.txt --generated-dir scratch/vendor/PS2Recomp/ps2xRuntime/src/runner/generated --register scratch/vendor/PS2Recomp/ps2xRuntime/src/runner/register_functions.cpp`
- 結果: missing-target 0 件のため candidate 生成なし。

## scheduler 証拠

`scratch/r019_stall_dump_main_fullenv_1e1a70/scheduler.txt`:

- thread `1`: `pc=0x102788`, `ra=0x29bf24`, `entry=0x100008`, `status=0`, `wait=0(id=0)`
- thread `2`: `pc=0x1027a8`, `ra=0x2984b4`, `entry=0x2984a0`, `status=2`, `wait=2(id=4)`
- thread `3`: `pc=0x1027a8`, `ra=0x29db1c`, `entry=0x29daf0`, `status=1`, `wait=0(id=0)`
- thread `4`: `pc=0x1027a8`, `ra=0x29d7e8`, `entry=0x29d7b0`, `status=2`, `wait=2(id=10)`
- semaphore `4`: `count=0`, `max=255`, `waiters=1`
- semaphore `10`: `count=0`, `max=16`, `waiters=1`

`status=2` は `EeThreadStatus::Waiting`、`wait=2` は `EeWaitReason::Semaphore`。thread `2` / `4` は WaitSema syscall 停止点 `0x1027a8` で semaphore wait に入っている。

## gp_watch 証拠

`scratch/r019_stall_dump_main_fullenv_1e1a70/gp_watch.txt`:

- `record_pool 2fc4c0=0x1e51040`
- `gp-7BB0(record_slot)=0x1e51040`
- `35d704=0x4`
- `gp-7DA0(signal_sema)=0x9`
- `gp-7D94(pump_sema)=0xa`
- `gp-7D98(pump_thread)=0x4`
- `gp-7AA8(flag)=0x1`
- `gp-78D4(produce)=0x2`
- `gp-78D8(consume)=0x2`

これは record manager slot が destroy 後に新しい manager へ更新された状態を示す。run18 分類で懸念した「destroy 後 create 欠落」ではなく、create 相当の manager 参照は terminal dump 時点で存在している。

## code 証拠

`scratch/vendor/PS2Recomp/ps2xRuntime/src/runner/generated/ps2_recompiled_functions_part_014.cpp:12577`:

- `label_28a1b4`
- `0x28a1b4`: `jal func_123790`
- `0x28a1bc`: `jal func_1476B0`
- `0x28a1c4`: `jal func_148210`
- `0x28a1cc`: `jal func_265590`
- `0x28a1d4`: `jal func_1CEBF0`
- `0x28a244`: `jal func_1CEC50`

ログでは stop 直前に次が出ている:

- `[r010:mgr-destroy] source=0x28a1d4 mgrBefore=0xac88e0`
- `[r010:mgr-create] source=0x28a244 mgrBefore=0x0`

`sub_001CEBF0` は `gp-7BB0` の record manager を解放・clear する経路。  
`sub_001CEC50` は `func_11F530(0x3E0)` で確保して `gp-7BB0` へ書く manager create 経路。  
terminal gp dump の `gp-7BB0=0x1e51040` は create 後の manager slot が有効であることを示す。

## 分類

- 新止点は `[guest-branch:missing-target]` を伴わない。
- `0x28a1b4` 自体は生成済み function 内。
- thread `2` / `4` は semaphore `4` / `10` の WaitSema で停止。
- record manager lifecycle 診断は destroy/create まで進んでいる。
- run18 の `0x28a1cc` 分類と同じ semaphore wait / pump signal 系統。

したがって `0x28a1b4` に対する jump-in table 行追加は行わない。

## scheduler priority 証拠

`scratch/r019_stall_dump_main_fullenv_1e1a70/scheduler.txt` では main thread `1` が `prio=0/1 status=0` で Running、thread `3` が `prio=4/4 status=1` (Ready)、thread `2` / `4` はそれぞれ `prio=8/8` / `prio=4/4` で semaphore wait に入っている。

`EeScheduler::hasReadyAtOrAbovePriority()` は `m_readyQueues[0..currentPriority]` を見る。main thread の currentPriority が 1 の場合、priority 4 の Ready thread を preempt 対象として拾わないため、pump / signal 側 thread が走る前に main thread 側のループが続く可能性がある。これは scheduler 優先度反転候補であり、jump-in table 候補ではない。

## 次の診断候補（実装前の報告）

次は wait 機構側の単点診断案として扱い、ユーザー判断を仰ぐ。

1. scheduler 優先度反転の有無を先に確認する。
   - main thread が Ready thread に yield しない条件と、terminal 直前の scheduler ready queue を log する。
2. `SignalSema` / `iSignalSema` 呼び出しを `sema id` と caller PC で観測する診断を追加する。
   - 狙い: semaphore `4` と `10` の signal 欠落箇所を特定する。
3. thread `2` の sema id 取得元 `0x35d704` と thread `4` の sema id 取得元 `gp-7D94` の guest 内 owner を特定する。
4. thread `4` の pump body が `produce` / `consume` を進める経路と、SIF / RPC server 応答側の完了条件を比較する。
5. 診断結果が出るまで、jump-in candidate loop では新規 apply を行わない。
