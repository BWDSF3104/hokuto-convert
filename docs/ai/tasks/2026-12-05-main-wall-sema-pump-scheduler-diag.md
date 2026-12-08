# 主線 wall 解決診断：sema 4/10 signal 経路・pump/record manager lifecycle・scheduler 優先度反転

**Status**: 完了
**Date**: 2026-12-05
**Next Action**: GS fix 検証 step 3 進行中: gsfix_build 完了実確認（exe 58,863,104B @14:44:27・build exit 0）→ unified-runner-only 並行 5 run（gsfix_run1..5・全 running・target 700000・~30-35分）→ 完了後評価: crash 消滅（system-error/throw-site/EDEADLK ゼロ）+ stall 消滅（clean 高 vblank・stall dump 非発生）+ 旧 stall 窓通過（vblank>1800）+ backpressure 発火確認（[pcsx2gs-summary] queue_bytes ~64MB）→ step 4 非退行（r011_state_hash_compare DETERMINISTIC・fields_first_diff={}）→ 全通過で root cause 確定 + KI-20261208-37 クローズ候補報告（known-issue 更新/archive は報告に委ねる）。失敗・退行は範囲広げず記録して停止。.104 並行: observe_circle_1 完了（CIRCLE タイトル no-op・タイトル→デモ遷移 ~5012）

## 意図 / 背景

- 主線の現行 wall: full env capture run で main thread（thread 1・prio 0/1）が block `0x1d5720-0x1d5770` 内の `jalr $a0`（0x1d5754・`lw $v1,-0x7BA4($gp)` → `[v1+0xC4]` ゲート）で未登録 return stub `0x1e1a70`（word=0x3e00008=`jr $ra`）へ遷移 → `[guest-branch:missing-target]` → scheduler が `makeDormant` で thread 殺傷 → runnable thread 無 → `run()` return → EE 凍結（vblank=98500 以降 ctx/cpu/gpr hash 固定・ram hash は決定論的に継続変化するが run 間で同一・IOP 側 vblank は 166348 まで進行して R013 stall 発火）。
- `0x1e1a70` の単点 jump-in 適用は退行確定・**再投入禁止**（`known-issues/KI-20261204-25-jumpin-1e1a70-regression.md`）。退行 run（`apply_1e1a70_fullenv_run`）の止点 `0x28a1b4` は semaphore wait 系と分類済み（`decisions/2026-12-04-main-1e1a70-revert-stoppoint-28a1b4-classification.md`）。
- 退行原因候補: scheduler 優先度反転 — 退行 run terminal で main thread1 `status=0`（Running・prio 0/1）、thread3（RPC pump）`status=1`（Ready・prio 4/4）。`EeScheduler::hasReadyAtOrAbovePriority()` は `m_readyQueues[0..currentPriority]` を見るため currentPriority=1 の main は priority 4 の Ready thread に preempt されない可能性。
- 本タスクの目的（ユーザー指示 2026-12-05 16:16 JST・診断先行）:
  1. sema 4/10 の signal 経路（thread 2 は sema 4 wait・thread 4 は sema 10 wait・count=0・waiters=1）
  2. pump／record manager の lifecycle（gp-7BB0 slot・sub_001CEBF0 destroy / sub_001CEC50 create・gp-7D94 pump_sema=0xa / gp-7D98 pump_thread=0x4）
  3. scheduler の優先度反転（`hasReadyAtOrAbovePriority` の判定範囲を含む）
- 制約: 診断結果を記録し、対処が必要なら単点変更案として切り出す。待ち機構や scheduler の変更本体は判断材料が揃った時点で停止してユーザー判断を仰ぐ。`0x1e1a70` 再投入禁止。主線標準採取スクリプト群の GPU GS 化は予約解除済み（ユーザー指示 2026-12-05・8 スクリプト切替・共通範囲 DETERMINISTIC 検証済み・GPU 維持・`backlog.md` 実施済み項目および `decisions/2026-12-05-main-capture-gpu-switch-tmp-premise-correction.md` 参照）。入力線は保留。ビルド/run 起動はランチャー呼び出しをフォアグラウンドで行わず `background_build.ps1 start` 等の制御が即座に戻る方式。

## 調査結果 / 変更内容

### 証拠源（2026-12-05 静的読解＋既存 dump）

- wall dump: `scratch/r031_main_wall_gpu_fullenv_1`（GPU・pc=0x1e1a70）・`scratch/r018_stall_dump_main_fullenv_2165f0`（CPU・pc=0x1e1a70）。両者の state-hash は common vblank 100..166900 `DETERMINISTIC`（`sched` フィールド含む全一致）→ wall の thread/semaphore 状態は CPU/GPU で同一。
- 退行 dump: `scratch/r019_stall_dump_main_fullenv_1e1a70`（pc=0x28a1b4）・`scratch/r024_main_no_diag_wall_1`。
- code: `scratch/vendor/PS2Recomp/ps2xRuntime/src/lib/Kernel/EeScheduler.cpp`・`include/runtime/ee_scheduler.h`・generated `sub_0029DAF0`（thread3 entry）。
- 記録: `decisions/2026-12-04-main-1e1a70-revert-stoppoint-28a1b4-classification.md`・`decisions/2026-12-04-main-rpc-target-semaphore-diag-result.md`・`known-issues/KI-20261204-25-jumpin-1e1a70-regression.md`。

### 0. EeScheduler 機構（静的確認）

- `EeThreadStatus`（ee_scheduler.h:26-34）: Running=0 / Ready=1 / Waiting=2 / WaitingSuspended=3 / Suspended=4 / **Dormant=5**。`EeWaitReason`: None=0 / Sleep=1 / **Semaphore=2**。
- `makeDormant`（EeScheduler.cpp:2157-2166）: `removeReady` + `removeFromWaitObject` + status=Dormant + wait/resumeCompletion/suspendCount/wakeupCount/invocations クリア。
- `selectReady`（2130-2141）: `m_readyQueues` を index 0→N-1 順に走査し、最初に非空の queue の front を取得 → strict priority（**数値が小さいほど高優先**）。
- `hasReadyAtOrAbovePriority(P)`（2855-2862）: `m_readyQueues[0..clamp(P,0,N-1)]` **のみ**を参照。P より大きい（低優先）queue は見ない。
- `checkpointDue`（844-858）: slice 期限超過時、`running != nullptr && hasReadyAtOrAbovePriority(running->currentPriority)` なら yield（`m_rescheduleRequested`/`m_timeSliceExpired`=true・return true）。否则 `renewTimeSlice()` して**降伏せず継続**（return false）。
- `run()` ループ（489-510）: `m_currentThreadId==0` → `selectReady()`；`!next && m_pendingInvocations.empty()` → `copyMainContextToRuntime` + `publishIdleDebugContext` + `publishSnapshot` + **`waitForEvent()`**（499-506）→ continue。
- missing-target 経路（729-742）: `reportMissingFunction(...)` → **`makeDormant(*running)`** → `m_currentThreadId=0` → continue。entry 復帰（pc=0）も同様に makeDormant（579-589）。

### 1. wall 凍結機構（Scenario A・0x1e1a70・現行 blocker）— 確定

- main（thread1・prio 0/1）が 0x1d5754 の `jalr $a0`（`lw $v1,-0x7BA4($gp)` → `[v1+0xC4]` ゲート経路・$a0=r4=**0x1e1a70**・ra=0x1d575c）で**未登録** `0x1e1a70`（word=0x3e00008=`jr $ra`）へ遷移。r031 ee_context: pc=0x1e1a70・r4=0x1e1a70・r31=0x1d575c・insn_count=0。
- runtime missing-target → `makeDormant(main)` → status=5（Dormant）・`m_currentThreadId=0`。
- `run()`: `selectReady()` → `ready_queues=none`（thread2/3/4 とも Semaphore wait）→ null・invocation 無 → **`waitForEvent()`**。
- **main は sema4/9/10 の唯一の signaler**（§2）。main Dormant 後だれも signal せず → `waitForEvent()` にイベント来ず → EE 凍結。
- r031 実測: `running_thread=0`・`ready_queues=none`・thread1 status=5 wait=0・thread2 status=2 wait(id=4)・thread3 status=2 wait(id=9)・thread4 status=2 wait(id=10)・sema4/9/10 とも count=0 waiters=1・dma=gif=53310（stall）・gs_write=0/vif_write=0・meta reason=stall vblank=369900 elapsed_s=437.7。
- gp_watch r031: record_slot(`gp-7BB0`)=0x1ccf940（有効）・`35d704`=0x4・signal_sema(`gp-7DA0`)=0x9・pump_sema(`gp-7D94`)=0xa・pump_thread(`gp-7D98`)=4・flag(`gp-7AA8`)=1・produce(`gp-78D4`)=4・consume(`gp-78D8`)=4。
- **結論: wall 凍結は「main thread が未登録地址で殺傷され → semaphore wait 群が未 signal のまま → scheduler がイベント待ちで固まる」。signal 欠落・manager/pump 欠陥ではない。優先度反転も here には applicable（main は Running でなく Dormant・ready thread 無し）。**

### 2. sema 4/9/10 signal 経路（点1）

| sema | id 取得元 | waiter | signaler | 根拠 |
|---|---|---|---|---|
| 4 | `35d704=0x4`（`sub_00298CD0` が CreateSema して格納） | thread2（prio8・RPC loop `sub_002984A0`） | main 系（`sub_002984D0`→`SignalSema`・caller は main loop `0x123538` 近傍） | decision rpc-semaphore-diag |
| 9（signal_sema） | `gp-7DA0=0x9` | thread3（prio4・entry `sub_0029DAF0`） | main 系（signal_sema のため・signal 側 caller は未確定） | r031 gp_watch |
| 10（pump_sema） | `gp-7D94=0xa` | thread4（pump・`gp-7D98(pump_thread)=4`・pump-body `sub_0029D7D0`） | main 系 producer `sub_0029C340`（request entry 構成 → produce cursor 更新 → `SignalSema(gp-7D94)`） | decision rpc-semaphore-diag |

- **発見: signal 経路自体は健全（main が signal・waiter が wait）。wall 凍結の原因は「signal 消失」ではなく「main が走らない（Dormant）」。** decision rpc-semaphore-diag も「semaphore signal 欠落よりも、main thread が壁で止まる側を優先調査」と結論済み。
- thread3 の状態違い: wall（r031）は thread3 `status=2 wait sema9`（Waiting・sema9 waiters=1）に対し、退行（r019）は thread3 `status=1`（Ready・sema9 waiters=0）。→ thread3 の遷移が両シナリオで異なる（退行は 0x1e1a70 適用で flow が変化）。
- 未確定: sema9（signal_sema）の signal 側 caller（main 系と推定だが静的に未特定）。thread3（`sub_0029DAF0`・0x36xxxx 領域 touch）の正確な役割。

### 3. pump / record manager lifecycle（点2）

- manager slot `gp-7BB0`: wall r031=**0x1ccf940**（有効）、退行 r019=**0x1e51040**（有効）。**両シナリオとも有効。**
- lifecycle: destroy（`sub_001CEBF0` @0x28a1d4・gp-7BB0 を解放/clear）→ create（`sub_001CEC50` @0x28a244・`func_11F530(0x3E0)` 確保して gp-7BB0 へ記述）。decision: 「destroy 後 create 欠落ではなく、terminal 時点で create 相当 manager 参照が存在」。rpc-semaphore-diag でも destroy/create 前後で produce/consume/index は動かず（2→2・35→35）、その後 pump-body で進行。
- pump-body `sub_0029D7D0`（thread4）: `WaitSema(pump_sema=sema10)` 復帰後、`consume != produce` のときだけ request table（base 0x364A70・stride 0x7C）を処理。`consume == produce` なら末尾 0x29d9a0 へ return（wait へ戻る）。
- produce/consume: wall r031 `produce==consume==4`（drained）、退行 r019 `produce==consume==2`（drained）。index_a/index_b は wall 0x31/0x4f1。
- **発見: manager lifecycle は健全（slot 有効・destroy→create 動作）。pump は drained（produce==consume）で thread4 は sema10（pump_sema）待ち。新 work は main（producer）が走って SignalSema 必要。manager/pump 欠陥は凍結原因ではない。**

### 4. scheduler 優先度反転（点3）

- **機構は確定**: `hasReadyAtOrAbovePriority(P)` は `[0..P]` のみ参照・`checkpointDue` は同一or高優先の Ready thread があるときだけ降伏し否则 slice 更新して継続。→ **Running の thread は自分より低優先（数値大）の Ready thread に absolutely 降伏しない。slice を更新し続ける。**
- **Scenario B（退行・0x28a1b4・r019）**: main（prio1）Running + thread3（prio4）Ready。`hasReadyAtOrAbovePriority(1)`=[0..1] は thread3（prio4）を見ない → main は slice を更新し続け、thread3 は starve。KI-20261204-25 の仮説: 0x1e1a70 登録で main が走り続け、thread3/thread4 の pump/signal が完了できず semaphore wait に留まった。
- **未確定（hypothesis）**: 優先度反転が退行停止の**因果**である点は未確認。既存 priority-diag ログ（`main_sema_diag_run` vblank 10001-10045・`main_lowlog_wall_run_1` vblank 0-191）はいずれも readyCount=0/highReady=0（starvation 証拠なし）で、**stall 領域（退行 vblank 12430 / wall vblank 98500+）を未カバー**。確認には stall 領域をカバーする priority-diag run が必要だが、Scenario B は禁止済み 0x1e1a70 再適用を要する。
- **Scenario A（wall・0x1e1a70・r031）では優先度反転は applicableでない**: main は Dormant（Running でなく）、`ready_queues=none`。wall 凍結は §1 の通り main 殺傷 + waitForEvent。
- **注意**: ユーザー指示 #3 の状態記述（main Running prio1・thread3 Ready prio4）は **Scenario B（退行 r019）に一致**。wall（r031）は main Dormant・thread3 sema9 Waiting であり一致しない。

### 5. wall（Scenario A）vs 退行停止（Scenario B）の区別

| | Scenario A（wall・現行 blocker） | Scenario B（退行・revert 済み/再投入禁止） |
|---|---|---|
| 条件 | 0x1e1a70 未登録 | 0x1e1a70 を `jr $ra` 登録 |
| main thread1 | status=5（Dormant）・pc=0x1e1a70 | status=0（Running）・pc=0x102788（meta は 0x28a1b4） |
| thread3 | status=2（Waiting sema9） | status=1（Ready・prio4） |
| thread2/4 | Waiting sema4/sema10 | Waiting sema4/sema10 |
| ready_queues | none | thread3 Ready（prio4） |
| 凍結機構 | main 殺傷 → waitForEvent（event 来ず） | 優先度反転候補（main Running が thread3 を starve）— 未確認 |
| 終端 | vblank 166348（CPU）/369900（GPU） | vblank 12430（より早い・dma/gif 6324） |

- 両者は**別機構**。wall は dispatch gap（main → 未登録地址）、退行停止は wait/pump/scheduler 側。0x1e1a70 登録は wall を進めずにより早い停止（12430） brought → 退行として revert（KI-20261204-25）。

### 6. 未確定・追加調査項目

- sema9（signal_sema）の signal 側 caller: **特定済み（§8・案B runtime）** — sub_0029B640 / sub_0029C1C0 / sub_0029D060（dominant）/ sub_0029D3A0 の 5 site から sub_00102780（syscall wrapper・$v1=0x42）経由。signal 側 thread 帰属のみ未 log（main / pump 系と推定）。
- thread3（`sub_0029DAF0`・0x29daf0-0x29dd30・0x36xxxx 領域 touch）の正確な役割と、pump（thread4）との関係。
- 退行 r019 で meta pc=0x28a1b4 と scheduler thread1 pc=0x102788 が食い違う件（capture trigger 時 vs dump 時の pc との推定・未検証）。
- Scenario B で main が spin（busy-wait）か computing か（stall 検測だが Running）。
- 優先度反転の Scenario B における因果（stall 領域 priority-diag 必要・Scenario B は禁止済み 0x1e1a70 再適用を要するため検証困難）。

### 7. 単点変更案（診断）と判断待ち項目

**単点変更案（診断目的・案A/案B は実施済み・r032）**:
- （案A）**実施済み（r032・2026-12-05・結果 §8）**: wall 0x1d5754 の `jalr $a0` 直前に $a0 とゲート条件（`[v1+0xC4]`・`lw $v1,-0x7BA4($gp)`）を log する単点診断（ps2_runtime.cpp `dispatchGuestBranch`・targetPc==0x1e1a70 ゲート・cap 16・`[wall-diag-a]`）。**runtime 動作は変えない観測のみ。**
- （案B）**実施済み（r032・2026-12-05・結果 §8）**: sema9（signal_sema）の signal 側 caller 特定用の単点診断（Sync.cpp `signalSemaphoreImpl`・id==9 ゲート・full log cap 24 + 256 ごとの summary・`[wall-diag-b-sema9]`）。**観測のみ。**

**判断状態（待ち機構 / scheduler 変更本体）**:
- （本体1）`hasReadyAtOrAbovePriority` / `checkpointDue` の変更: Running thread が stall している条件下で低優先 Ready thread へ降伏させる（または time-slice 降伏規則見直し）。→ Scenario B の優先度反転対策になるが、**scheduler 変更本体**のため判断待ち（未実施）。
- （本体2）missing-target の handling 変更: **承認（2026-12-05）済み・実施済み・検証中（§9 参照）** — 遷移先の runtime 先頭ワードが `jr $ra`（0x03E00008）の target のみ graceful return 扱い、他は makeDormant 維持。0x1e1a70 の静的再投入は引き続き禁止（KI-20261204-25）。
- （本体3）wait/pump signal 機構の変更: main 死亡/停止時 sema4/9/10 の waiter が永久 wait する問題への機構的対策。判断待ち（未実施）。

**禁止**: 0x1e1a70 の再投入（KI-20261204-25・退行確定）。

### 8. runtime 裏取り（r032・案A/案B 実施済み run・2026-12-05）

**run と検証**:
- ジョブ `main_wall_diag_1`（増分ビルド → 診断 run 統合・exit:0・6分14秒）。exe 更新 2026-12-05 17:37:56 / 56,801,792 bytes（ビルド前 03:57:07 / 56,800,256）。dump `scratch/r032_wall_diag`（10 ファイル @17:43:50）。ログ `scratch/main_wall_diag_1.log`。
- env: 正典 GPU fullenv（`tools/analysis/r004/main_run_capture_fullenv.ps1`）＋ `PS2X_WALL_DIAG=1`。ラッパー `tools/analysis/r004/main_wall_diag_build_run.ps1`（ビルド → env 設定 → 正典スクリプト呼出・inline `$env:` 引用崩壊回避）。
- 診断は観測のみ（`PS2X_WALL_DIAG` ゲート・動作変更なし・scheduler 本体変更なし）: 案A = ps2_runtime.cpp `dispatchGuestBranch`（targetPc==0x1e1a70・cap 16・`[wall-diag-a]`・実質 1 行のみ＝wall 一回性）、案B = Sync.cpp `signalSemaphoreImpl`（id==9・full cap 24 + summary 256ごと・`[wall-diag-b-sema9]`）。
- **state-hash r031 vs r032**: common vblank 100..191500（1915 サンプル）`DETERMINISTIC`・`fields_first_diff={}`（ram/sched/ctx 含む全フィールド一致）→ r031 から逸脱なし・wall も同一位置。stall capture vblank の差（r032=191000/elapsed 346.1s vs r031=369900/437.7s）はホスト側 pacing のみ（r032 は cerr 診断增多）。guest 状態は同一。
- run 終端: pc=0x1e1a70 ra=0x1d575c・dma=gif=53310・activeThreads=4・frame snapshot ok=1・heap allocFailCount=0 guardHits=0・`[run] exiting loop`。

**案A 結果 — Scenario A（§1）の機構が runtime で確定**:
- `[wall-diag-a] source=0x1d5754 target=0x1e1a70 kind=IndirectCall fallthrough=0x1d575c a0=0x1e1a70 v1_gate=0x1 gatePtr_gp-7BA4=0xab5800 gateVal_ptr+C4=0x1 callerRa_sp=0x2889e0 ra=0x1d575c gp=0x304070 sp=0x1feff20 report=1`。
- 呼び出し鎖（generated code と runtime 照合・part_014.cpp）: `sub_002887E0`（0x2887E0..0x288B70）内 @0x2889d0 `jal sub_001D5DC0` → $v0 = manager->[0xCC]（handler index・delay slot 0x2889dc `daddu $a0,$v0,$zero`）→ @0x2889d8 `jal sub_001D5720`（return 0x2889e0 = sp[0] = callerRa_sp）→ table[0x2D8C14+idx*16] 読出 → $a0=0x1e1a70 → ゲート `[0xab5800+0xC4]`=1 → @0x1d5754 `jalr $a0` → 未登録 → missing-target → thread1 `makeDormant`。@0x2889e0 の 2 つ目 `jal sub_001D5DC0` は wall で未到達。
- `sub_001D5DC0`（0x1d5dc0-0x1d5dd0・2 命令）= `[[gp-0x7BA4]+0xCC]` の getter（manager object 0xab5800 → handler index）。
- **0x1e1a70 の runtime 先頭ワード = 0x03E00008 = `jr $ra`**（missing-target dump で確認）・0x1e1a80 から関数プロローグ（`addiu $sp,-0x30`）。→ 原作では正当な空 handler（「何もしない」・実行すれば 0x1d575c へ戻って継続）。recompiler は未登録 target として makeDormant → 凍結。wall は guest 側の欠陥ではなく recompiler 側 missing-target handling の問題。
- wall 直前の系列: mgr-destroy(0x28a1d4)/mgr-create(0x28a244) 最終ペア（mgrBefore=0x1ccf940・produce=2/consume=2・index_a=0xd）＋ sceSifSetDma×2（pc=0x29d85c ∈ pump body sub_0029D7D0 領域・list=0x3893d0・0x11922e0→0x15a000/0x14000 と 0x1843b00→0x182000/0x11000・thread 帰属は未 log）。mgr lifecycle は run 全体で destroy/create ×6 ペア＋初期 create(0x1231d4) の反復イベント → wall の直接原因ではない（場面の文脈）。

**案B 結果 — sema9 signal caller 特定（§6 未確定の埋め）**:
- 5 site とも `jal sub_00102780` 経由（0x102780-0x102790・`$v1=0x42` syscall wrapper・generated code は `handleSyscall` 前に pc を 0x102788 `jr $ra` へ進めるため caller_pc=0x102788 となる。caller_ra = jal site + 8）。
- site: **0x29bbc0 ∈ sub_0029B640**（R010 初期診断 target にも列入）/ **0x29c2c0 ∈ sub_0029C1C0** / **0x29d368 ∈ sub_0029D060（dominant・full log 24 中 20）** / **0x29d488・0x29d574 ∈ sub_0029D3A0**。
- total=1024・last signal vblank=81212（summary: 256@13538・512@31075・768@64021・1024@81212）→ wall（≈98450）の約 17k vblank 前に signal 停止・以降なし。stall 時 sema9 count=0 waiters=1（thread3）— r031 gp_watch と整合。
- 未確定: signal 側 thread id（案B は未 log）→ 帰属推定（main / pump 系）。追加観測が必要なら単点診断で補える。

**stall 状態（r032 dump vs r031 一致）**:
- scheduler.txt: running_thread=0・ready_queues=none・thread1 status=5（Dormant）pc=0x1e1a70 entry=0x100008・thread2/3/4 status=2 wait sema4/9/10（全 count=0・waiters=1）・3 thread とも pc=0x1027a8（syscall wrapper の `jr $ra`・wait=2(id=N) と整合）。
- gp_watch.txt: record_slot(gp-7BB0)=0x1ccf940・35d704=0x4・gp-7DA0=0x9・gp-7D94=0xa・gp-7D98=4・gp-7AA8=1・produce=4/consume=4・index_a=0x31・index_b=0x4f1・sbrk 0x39b100 — r031 と全部一致。
- ee_context.txt: pc=0x1e1a70・r4=0x1e1a70・r31=0x1d575c・r3=0x1・r13=0x1ccfe2c・r14=0xa・r5=0x30bb08・r16=0x308920・r28=0x304070・r29=0x1feff20 — r031 と一致。

**結論**: §1 Scenario A 機構が runtime で完全に裏付けられた。新たに実行可能な単点修正案は不存在 — 修正候補は従来どおり本体1〜3（判断待ち）の領域であり、0x1e1a70 再投入は禁止（KI-20261204-25）。追加観測候補（未実施・必要時）: sema9 signal 側 thread id・dispatch 時 handler index（manager->[0xCC]）値・manager object 0xab5800 の正体。

### 9. 本体2（missing-target graceful handling）— 承認・実施・検証中（2026-12-05）

**承認（ユーザー 2026-12-05）と条件**: 主線ツリー（`scratch/vendor`）のみ。遷移先の runtime 先頭ワードが `jr $ra`（0x03E00008）と確認できた target のみ graceful な return 扱いを適用し、それ以外の missing-target は従来どおり makeDormant を維持（一律の緩和なし）。0x1e1a70 の静的登録による再投入は引き続き禁止（KI-20261204-25）— 変更は runtime の missing-target 処理側。検証必須（GPU 正典採取 run + 変更前 run（r031/r032）との state-hash 比較 + 通過・先への進み方の記録）。本体1・3 は未承認のため不実施。検証先で新たな対処が見えた場合は単点変更案として切り出して判断待ちで停止。

**設計（最小変更・実施済み）**:
- 挿入点: EeScheduler run loop の `!m_runtime.hasFunction(context.pc)`（EeScheduler.cpp:605）内の `else` 分岐（invocations 空・旧 611）先頭、`[EeScheduler:missing-target]` 診断（旧 613）の前。
- ロジック: 遷移先（context.pc）の先頭ワードを m_rdram から range guard 付きで読出 → `0x03E00008`（`jr $ra`）かつ `$ra != 0` かつ `$ra != context.pc`（退行スピンガード）の場合のみ: `[missing-target:graceful-return]`（thread/pc/word/ra/entry/vblank）を log + `context.pc = $ra` + `continue`（return uemulate・$ra から実行再開）。**それ以外は従来経路（診断 log + sp/s1tbl/s4 dump + reportMissingFunction + makeDormant + m_currentThreadId=0）を一切変更しない。**
- スピンガードの根拠: graceful return は命令を実行しないため $ra 不変 → 2 回目 miss では pc==ra が常に成立し従来 handling に落ちる（self-spin / 2-cycle 防止）。wall case（ra=0x1d575c ≠ pc=0x1e1a70）は通過。
- 再開メカニズム: $ra=0x1d575c は登録済み関数 sub_001D5720（0x1d5720-0x1d5770）内 → lookupFunction + generated switch が 0x1d575c から再開 → epilogue → `jr $ra` → 0x2889e0（sub_002887E0 継続）= 原作 semantics（空 handler の return）。
- 不変: dispatchGuestBranch 側 reportMissingFunction（log #1 `[guest-branch:missing-target]` はイベント証拠として残る）/ invocations 分岐（607-610）/ policy 処理（SkipCallDebug・ContinueToTarget・Stop）。
- env ゲートなし（承認条件どおり常時有効・イベント量は自ずと低減 + スピンガードで暴走防止）。

**実施**: `scratch/vendor/PS2Recomp/ps2xRuntime/src/lib/Kernel/EeScheduler.cpp` に graceful ブロック（約 30 行）挿入。主線ツリーのみ（vendor_fps 無変更・scratch は gitignore 対象のためコミット対象外）。

**検証（完了 2026-12-05 19:09 JST — inconclusive）**:
- ビルド前 exe 状態: 2026-12-05 17:37:56 / 56,801,792 bytes（wall-diag build 由来）。
- ジョブ `main_body2_1_build_run`（pid 7420・18:52 JST 投入・非同期）: `tools/analysis/r004/main_body2_verify_build_run.ps1` = ninja 増分ビルド（主線ツリー・dev LTO OFF）→ 正典 GPU fullenv 採取（`tools/analysis/r004/main_run_capture_fullenv.ps1`・stall env は r031/r032 と同一）＋ `PS2X_R013_TARGET_VBLANK=150000` 追加（wall ≈98500 を越えた run 上限・状態比較には影響なし）→ dump `scratch/r035_main_body2_fullenv_1`。ログ `scratch/main_body2_1_build_run.log`。
- 比較計画: `python tools/analysis/r011_state_hash_compare.py scratch/main_wall_diag_1.log scratch/main_body2_1_build_run.log`（r032 ベースライン）— 期待: wall 手前（100..98400）全フィールド一致 + first diff は wall 地点（≈98500）以降（変更が wall 地点でのみ効いた証拠）。通過観察: `[missing-target:graceful-return]` 発火（0x1e1a70）・`Game thread returned` PC・新しい停止点の有無と内容・停止理由（target 150000 / stall）。
- **回収結果（2026-12-05 19:09 JST）— 検証は inconclusive**:
  - ジョブ `main_body2_1_build_run` 完了（exit:0・elapsed 16m6s）。exe 18:55:50 / 56,801,792 bytes（ビルド前 17:37:56 と同一バイト数）だが `findstr` で画像内 `[missing-target:graceful-return]` 文字列を確認、ビルドログは `EeScheduler.cpp.obj` 再コンパイル（[1/4]→[3/4] link）を示す → graceful コードは画像に込み済み。dump `scratch/r035_main_body2_fullenv_1` 一式（frame.png 黒画面・scheduler.txt/ee_context.txt/gp_watch.txt 等）。
  - **graceful ブロックは一度も発火しない**: run ログ全体で `[missing-target:graceful-return]` 0・`[EeScheduler:missing-target]` 0・`[guest-branch:missing-target]` 0・`0x1e1a70` 参照 0 → **wall（0x1e1a70@≈98450）に到達せず、graceful handling は一度も実行されていない**。
  - **run は早期終端**: capture `reason=stall vblank=12430 elapsed_s=278.06`・`Game thread returned. PC=0x28a1b4 RA=0x29ac2c`。state-hash 比較: r031（`main_wall_gpu_fullenv_1_run.log`）/ r032（`main_wall_diag_1.log`）との common 100..12400 = **DETERMINISTIC（124 サンプル全フィールド一致）** → vblank 12400 までは r031/r032 と同一。比較計画の期待（wall 手前 100..98400 一致 + first diff ≈98500）は **body2 run が 12430 で終端したため wall 到達前に打ち切り**、first diff は観測不能。
  - **r031/r032 との対照**: r031 は game thread が wall に到達（missing-target 3 行・log 8952-8954: `target=0x1e1a70 branch_pc=0x2889d8 ra=0x1d575c` sp[0]=0x2889e0 policy=1・`a0[0]=0x3e00008`）、`Game thread returned. PC=0x1e1a70`・capture@369900（state-hash 370400 まで）。r032 も同 wall（capture@191000・state-hash 191500 まで）。両者とも vblank 12430 を **通過**している。
  - **乖離は説明未確定**: body2 は state-hash 12400 一致かつ graceful が no-op（missing-target 0）であるにもかかわらず 12430 で早期終端。停止 pc `0x28a1b4` は `KI-20261204-25` + `docs/ai/decisions/2026-12-04-main-1e1a70-revert-stoppoint-28a1b4-classification.md` による **semaphore wait 系統の停止点**（jump-in 候補ではない）。KI-25 回帰 run も `0x28a1b4@vblank=12430` で終端するが `ra=0x28a1b4`（==pc）・dma/gif=6324；本 run は `ra=0x29ac2c`（≠pc）→ **KI-25 と同一 terminal ではない**し、本 run は 0x1e1a70 を静的再投入していない。乖離原因（12400..12430 間の semaphore signal タイミング非決定論 / ホスト側要因 / 他）は未特定 — 仮説: game thread が 0x28a1b4 で semaphore wait にブロックして stall した（scheduler.txt で sema4/sema10 waiters=1）、r031/r032 の game thread はブロックせず通過した。
  - **r035 scheduler.txt**: thread1（game・entry=0x100008・prio=0/1）pc=0x102788 status=0 wait=0；thread2 pc=0x1027a8 status=2 wait=sema4；thread3 pc=0x1027a8 status=1；thread4 pc=0x1027a8 status=2 wait=sema10；sema4 waiters=1 / sema10 waiters=1（r031/r032 の wall 時 wait 状態と整合）。ただし `Game thread returned. PC=0x28a1b4` と scheduler.txt の thread1 pc=0x102788 は不整合 — dump と return log のタイミング/文脈は未確認。
  - heap-callback-summary: guardHits=0 guardSkips=0 allocFailCount=0 guard=off（heap 健全・乖離と無関係）。
  - **結論**: 本体2 の graceful handling（0x1e1a70 での graceful return）は **wall に到達しなかったため未検証**。graceful コード自体は画像込み・実装正しく（コードレビュー: range guard / 0x03E00008 判定 / ra≠0 / ra≠pc スピンガード / log / pc=$ra+continue を確認済み）だが runtime 検証は未実施。次の一歩は (a) body2 run の 12430 早期終端（0x28a1b4 semaphore wait 停止点）原因の調査、または (b) wall（≥98450）に到達する構成で再 run して graceful handling を発火・検証 — いずれも単点変更/検証の判断項目として切り出して判断待ちで停止（本体1・3 は未実施のまま）。

### 10. 本体2 再調査（再 run `main_body2_rerun_1`）— 12430 非決定論・graceful 依然未検証（2026-12-05）

**承認**: ユーザー 2026-12-05 に再調査を承認（12430 終端の再現性切り分け + 壁到達 run での検証完了）。主線優先・入力線はその後。

**再 run**: `main_body2_rerun_1`（pid 14628・18:5x JST 投入・`tools/analysis/r004/main_body2_verify_build_run.ps1 -DumpDir scratch/r036_main_body2_rerun_1`）。ビルドは `ninja: no work to do.`（exe は 18:55:50 / 56,801,792 bytes の graceful 版のまま = **同一構成確認**）。exit:0・elapsed 1分18秒。

**結果 — 12430 は再現せず（非決定論）**:
- run は **vblank=644**（elapsed_s=50.01）で早期終端: `Game thread returned. PC=0x2840a8 RA=0x29ac2c`（stall capture）。**12430（0x28a1b4）ではない**。
- state-hash 比較: r031/r032/body2 と common 100..600 = **DETERMINISTIC（全フィールド一致）** → vblank 600 までは r031/r032/body2 と同一。body2 vs r031 は 12400 まで DETERMINISTIC。
- → **終端点が非決定論**: body2 は 12430（0x28a1b4）、再 run は 644（0x2840a8）で停止 — 同一 exe・同一構成で停止点が異なる。12430 は再現可能な乖離ではなく非決定論的停止。

**停止の性質 = 自己ループスピン / semaphore デッドロック（KI-25 回帰と同一クラス）**:
- r036 tick_ring: `pc=0x2840a8 ra=0x2840a8`（**pc==ra 自己ループ**）、loop=1680..3000 で vblank=644 / dma=509 / gif=509 / gsw=0 / vif=0 **凍結** → スピン停止（進行なし）。
- KI-25 回帰 terminal は `vblank=12430 pc=0x28a1b4 ra=0x28a1b4 dma/gif=6324`（pc==ra 自己ループ・dma/gif 凍結）— **同一クラス**。`0x28a1b4` は `decision 2026-12-04-main-1e1a70-revert-stoppoint-28a1b4-classification.md` により semaphore wait 系統の停止点。
- r036 scheduler.txt: thread2（wait sema4）/ thread3（wait sema9）/ thread4（wait sema10）全 status=2・各 sema waiters=1；thread1 status=1 wait=0；**running_thread=0・ready_queues=none** → 実行可能 thread 不在 = semaphore デッドロック停止。（r035/body2 も thread2 wait sema4・thread4 wait sema10 で同様。）

**graceful は依然未検証**:
- 再 run ログ全体で `[missing-target]` 0・`[missing-target:graceful-return]` 0・`0x1e1a70` 参照 0 → **wall（0x1e1a70@≈98450）に到達せず、graceful handling は一度も発火していない**。
- body2（12430）と再 run（644）はともに wall（≈98450）の**手前で停止** → **graceful exe の run は wall に到達しない**。r031/r032（graceful 前 exe）は wall 到達したが別 exe。
- graceful コードは no-op（missing-target 0 → `if (!hasFunction(pc))` 分岐が評価されない；guest state は 600/12400 まで r031 と同一）→ 非決定論的停止は graceful コードのせいではない。

**結論**:
- 12430 早期終端は**非決定論**（再 run で再現せず・停止点は run 間で漂移: 644 / 12430 / wall@98450-capture-369900 / 191000）。性質は自己ループスピン / semaphore デッドロック停止（pc==ra・sema4/9/10 waiters=1・running_thread=0）— KI-25 回帰停止点（semaphore wait 系統）と同一クラス。
- **本体2 の graceful handling 検証は未完了のまま** — wall 到達 run が得られない（graceful exe の run は非決定論的 semaphore デッドロックで早期停止する）。
- **調査は実行可能な単点修正案を示唆しない** — 非決定論的停止は単一再現点ではなく（個別 pc への単点変更は不可）、停止クラス（semaphore デッドロック / sema pump）は本体1（降伏規則）/ 本体3（signal 機構）の領域と隣接（未承認）。**指示どおりここで判断待ちで停止**: さらなる再 run 試行で wall 到達 run を得るか / 非決定論的 semaphore デッドロック停止を調査するか（本体1/3 関連）/ その他 — はユーザー判断に委ねる。

**境界**: 本体1（降伏規則）/ 本体3（signal 機構）は未実施のまま（未承認）。0x1e1a70 静的再投入は禁止のまま。host 側ハーネス作成禁止。主線の他判断待ち項目に影響なし。

### 11. 本体2 wallhunt 系列（最大5 run）— 承認 2026-12-05 19:59 JST

**承認（ユーザー 2026-12-05 19:59 JST）**: 本体2（missing-target graceful handling）の検証のための再 run を最大5本まで実施。条件:

1. 設定は r035／r036 と同一: graceful 適用済み exe（18:55:50 / 56,801,792 bytes）、wrapper `tools/analysis/r004/main_body2_verify_build_run.ps1`（ninja 増分ビルド → `PS2X_R013_TARGET_VBLANK=150000` → `tools/analysis/r004/main_run_capture_fullenv.ps1` GPU 正典採取）。
2. 各 run 記録: 終端 vblank、終端 PC／RA、graceful 発火の有無（`[missing-target]` / `[missing-target:graceful-return]` ログ）、r031／r032 との共通範囲 state-hash 比較結果。
3. 壁（0x1e1a70、vblank 約98500）へ到達した run が得られた時点で系列を打ち切り、検証を完了（graceful 発火の確認、DETERMINISTIC 比較、壁の先の挙動の記録）。
4. 5本すべて早期停止 → 早期停止率と各停止の内訳を記録し、判断待ちで停止。その先（semaphore デッドロック自体の調査＝本体1／3 隣接領域）は本次承認に含む。
5. 入力線（案C→案A）の作業と並行してよい（入力線は .114 remote、主線は local — local runner 同時1本の競合なし）。

**系列命名**: slug `main_body2_wallhunt_N`（N=1..5）、dump `scratch/r037..r041_main_body2_wallhunt_N`、log `scratch/main_body2_wallhunt_N.log`、status `scratch/main_body2_wallhunt_N.status`。投入: `background_build.ps1 start <slug> -Command "pwsh -NoProfile -File tools/analysis/r004/main_body2_verify_build_run.ps1 -DumpDir scratch/r03X_main_body2_wallhunt_N" -Workdir <root> -OutputDir scratch`。逐次実行（local runner 同時1本）。完了判定は終了コード不只らログ末尾＋dump 更新日時/サイズ。

**run 記録**:

- **run 1**: `main_body2_wallhunt_1`（dump `scratch/r037_main_body2_wallhunt_1`）— 2026-12-05 20:01 JST 投入・pid 15812・20:07 完了通知（exit:0・6分14秒）。**回収済み — 壁到達・graceful 発火 → 系列は run 1 で打ち切り（条件3 fulfilled）**。
  - **build**: `ninja: no work to do.`（no-op）・exe 18:55:50 / 56,801,792 bytes（graceful 版のまま = 同一構成確認・r035/r036 と同一設定）。
  - **run**: exit:0・log 1,954,224 bytes @20:07:15・dump 10 ファイル @20:07:15（ee_context/frame.png/gp_watch/gs_registers/iop_ram.bin/iop_state/meta/rdram.bin/scheduler/tick_ring）。
  - **終端**: `[r013:capture] reason=target-vblank vblank=183800 elapsed_s=366.233`（wrapper TARGET=150000 — capture vblank と target 値の乖離は未調査: dump 書き込み中の overshoot / runner 終端 semantics の可能性・壁検証には影響しない）+ `Game thread returned. PC=0x21b0c0 RA=0x13581c`（log 12001 行・capture と同一行 = clean shutdown join）+ frame.png saved + heap-callback-summary 健全（heapEnd=0x1fcb180・allocFailCount=0・guardHits=0・guard=off）+ `[run] exiting loop`。**stall・semaphore デッドロック・早期終端なし**。
  - **壁到達＋graceful 発火（条件3 核心）**: 初回 `[guest-branch:missing-target] kind=IndirectCall op=JALR source=0x1d5754 target=0x1e1a70 pc=0x1e1a70 ra=0x1d575c`（log 8793 行・**vblank=98404**）→ 直後に `[missing-target:graceful-return] thread=1 pc=0x1e1a70 word=0x3e00008 ra=0x1d575c entry=0x100008 vblank=98404`（8794 行）。**graceful-return 計 1450 件**（missing-target 1467 行 / 0x1e1a70 参照 1466）— word=0x3e00008（jr $ra）・ra=0x1d575c が壁スタブ形状と一致。ゲームは未登録スタブを繰り返し呼び、その都度 graceful に ra へ戻って生存した。
  - **state-hash 比較（条件2）**: vs r031（main_wall_gpu_fullenv_1_run.log）・vs r032（main_wall_diag_1.log）— common vblank 100..184400（1844）で **first diff は vblank=98500**（分岐 field: ctx/cop1/cpu/delay/gpr128/ram/sched = ゲーム実行状態・eeCycle/heapEnd/cop0/cop2/vu0/alarm/pending/ready/deadline は全域同一）→ **壁前 98400 まで同一・98500（= 壁 98404 の最初のサンプル）で乖離** = graceful exe は壁を通過して継続、pre-graceful（r031/r032）は壁で凍結 — 期待どおりの乖離 signature。verdict=NON_DETERMINISTIC（fields_first_diff@98500）は壁通過の期待結果（退行ではない）。
  - **壁の先の挙動（条件3）**: ゲームは 98404 から 184400 まで（壁の先 ~85,000 vblank）実行継続・graceful return 1450 回を生存・heap 健全・frame 描画継続（frame.png）・clean target capture + shutdown。終端 PC=0x21b0c0（shutdown join 時の clean exit 経路・stall ではない）。
  - **観察（調査スコープ外）**: 早期停止 run（r035 12430 / r036 644）は実行速度 ~13-69 vblank/s、本 run は ~502 vblank/s（r032 も ~510）— 同一 exe・同一 env。host タイミング/競合が候補だが、非決定論的早期停止の調査は本体1/3 隣接（未承認）のため行わない。
- **系列結論**: **run 1 で壁（0x1e1a70@vblank 98404）到達＋graceful 発火（1450 件）→ 条件3 成立、系列は run 1 で打ち切り（run 2-5 は投入しない）。本体2（missing-target graceful handling）の検証は完了**: graceful handling は壁を「game thread dormant/死亡」（r031/r032: Game thread returned. PC=0x1e1a70）から「ra へ戻って継続」へ変換したことを実測で確認（ゲームは壁を通過し ~85,000 vblank 継続・heap 健全・clean 終端）。0x1e1a70 の静的再投入は禁止のまま（KI-20261204-25・退行の教訓）; graceful runtime handling が検証済み回避策。**（訂正 2026-12-05・§12 run 記録参照: 本 run（r037）と後続長尺 run（r038）はいずれも新しい未登録 target 0x21b0c0（~vblank 102000）で凍結 — 「target-vblank による clean 終端」は凍結状態での target 発火であり、「壁の先 ~85,000 vblank 活性進行」は活性進行ではなく凍結経過。graceful が 0x1e1a70 を通過させる結論自体は有効。）**

### 12. 壁の先ゲーム進行品質調査 — 承認 2026-12-05 20:40 JST（11:40 UTC）

**承認（ユーザー 2026-12-05）と条件**:
1. graceful handling 有効の現行構成で、壁（0x1e1a70・vblank≈98400）の先へ長尺の正典採取 run を回し、ゲームがどこまで・どのように進行するか（到達 vblank、画面／状態の推移、state-hash の継続性、frame の内容）を実測して記録。**run と観測のみ・実装変更なし**。
2. 壁の先で新しい停止点（未登録 target、stall 等）が見つかった場合は切り分けと記録までを行い、対処は単点案として切り出して判断待ち。
3. 非決定論的早期停止が発生した場合、その回の終端情報（vblank／PC／RA）を保留中の早期停止調査の材料として記録し、再 runして調査を継続。**早期停止自体の原因調査は本次承認に含む**。
4. 0x1e1a70 の静的登録は引き続き行わない（graceful が検証済みの回避策として確定）。
5. .104 のローカル runner は同時1本まで。今夜のコントローラ実機テスト（Mode B・.104）が走っている間は主線のローカル採取 run を重ねない。
6. 記録は本タスクファイルへ。節目ごとに状態報告へ明示。

**実施計画（長尺 run・run1）**:
- 設定: graceful 適用済み exe（2026-12-05 18:55:50 / 56,801,792 bytes・r035/r036/r037 と同一・変更なし）＋ ninja 増分ビルド（no-op 想定・構成確認）＋ 正典 GPU fullenv 採取（`tools/analysis/r004/main_run_capture_fullenv.ps1`・stall env は r031/r032/r037 と同一）。
- ラッパー: `tools/analysis/r004/main_wall_progress_long_build_run.ps1`（param `-DumpDir` / `-TargetVblank`・`PS2X_R013_TARGET_VBLANK` を設定して正典スクリプトを呼出・inline `$env:` 引用崩壊回避）。
- run 上限: `PS2X_R013_TARGET_VBLANK=1000000`（壁 ≈98404 の先 ~900,000 vblank・wallhunt run1 の ~86,000 の約10倍・見込み ~33分 @ ~502 vblank/s）。stall 検測（20 サンプル無進捗）は安全網として機能し、真正の停止点で早期終端する。
- slug `main_wall_progress_long_1`・dump `scratch/r038_main_wall_progress_long_1`・log `scratch/main_wall_progress_long_1.log`・status `scratch/main_wall_progress_long_1.status`。投入: `background_build.ps1 start`（制御即返回・local .104）。
- 観測項目: (a) 終端 vblank と終端理由（target-vblank / stall / game thread returned）・終端 PC／RA。(b) `[missing-target:graceful-return]` と `[guest-branch:missing-target]` の件数と target 内訳（0x1e1a70 以外の新しい未登録 target 有无）。(c) state-hash 継続性（vs r031/r032/r037・共通範囲の一致と乖離点）。(d) tick_ring / dma-gif-gs-vif カウンタの推移（描画活動の継続）。(e) frame.png（終端画面の内容・必要なら画像解析）。(f) heap-callback-summary（健全性）。
- 早期停止対応（条件3）: 終端 vblank／PC／RA を記録（早期停止調査の材料）→ 再 run。再 run は最大5 attempt（wallhunt 系列の前例・早期停止 run は 50秒〜5分と低成本）。5 attempt 連続早期停止 → 早期停止率と内訳を記録して判断待ちで停止。壁到達 run が得られた時点でその run の進行データを記録（条件1）。
- 競合管理（条件5）: 投入前に .104 でローカル runner 非実行を確認済み（2026-12-05 20:4x JST・ps2EntryRunner プロセスなし・直近 .status は input_plana_verify_1 完了済み）。主線 run 実行中に Mode B（.104 実機テスト）が起動された場合は同時1本制約が冲突するため、実行中 runner は理由なく停止せず、Mode B 側との調整をユーザーに報告。
- 境界: 実装変更なし（run と観測のみ）・0x1e1a70 静的再投入禁止・本体1/3 未承認・host ハーネス禁止・早期停止の原因調査は本次承認に含まない（記録のみ）。

**run 記録**:

- **run1（`main_wall_progress_long_1`・target 1000000・graceful 現行構成 exe 18:55:50・.104 local）**: 2026-12-05 20:4x JST 投入（job pid 13644 / runner 10504）・完了通知 exit:0・6分28秒。log `scratch/main_wall_progress_long_1.log`・dump `scratch/r038_main_wall_progress_long_1`（10 ファイル @20:50:34）。
  - **終端**: `[r013:capture] reason=stall vblank=253200 elapsed_s=380.897` + `Game thread returned. PC=0x21b0c0 RA=0x13581c` + `[run] exiting loop`。heap 健全（heapEnd=0x1fcb180・allocFailCount=0・guardHits=0・guard=off）。frame=1（640x478・gs-read-local:display1）。
  - **壁通過（graceful）**: `[missing-target:graceful-return]` **1450 件**（全て 0x1e1a70・vblank 98404-99994）・`[guest-branch:missing-target]` 16 件（cap・全て 0x1e1a70）・`[EeScheduler:missing-target]` **1 件（0x21b0c0）**。0x1e1a70 と 0x21b0c0 以外の新しい未登録 target なし（条件2 チェック: 0x21b0c0 のみ新規）。
  - **state-hash**: vs r037（wallhunt・`scratch/main_body2_wallhunt_1.log`）common vblank 100..184400（1844）**DETERMINISTIC・fields_first_diff={}**（全 field・sched/parts_sched 含む）→ 184400 まで wallhunt と完全一致（両 run 同一点凍結）。
  - **新しい停止点 = 未登録 target 0x21b0c0（main 凍結 → sema4/9/10 デッドロック）**:
    - `[EeScheduler:missing-target] thread=1 entry=0x100008 pc=0x21b0c0 branch_pc=0x135814 ra=0x13581c sp=0x1fef970 gp=0x304070` → 通常経路（graceful 非適用）→ makeDormant。
    - **graceful 非適用理由**: 0x21b0c0 先頭ワード = 0x2402ffff（`addiu $v0,$zero,-0x1`）≠ `jr $ra`（0x03E00008）→ graceful（`jr $ra` スタブ限定・§9）発火せず → 従来 makeDormant。
    - **scheduler.txt（凍結状態）**: running_thread=0・ready_queues=none・thread1（game・prio0/1）status=5（Dormant）pc=0x21b0c0・thread2/3/4 status=2（Waiting）sema4/9/10 各 count=0 waiters=1 → **semaphore デッドロック**（元 wall r031/r032 と同一クラス: main Dormant → signal 不在 → waitForEvent 凍結）。
    - **tick_ring（凍結時点）**: 最終活性 loop=18960 vblank=99834（pc=0x297d98・dma=54599 増加中）→ 初凍結 loop=19080 **vblank=101639**（pc=0x21b0c0・dma=gif=54760 凍結）→ 以降 pc=0x21b0c0 一定・dma/gif=54760 凍結（vblank のみ継続 = 凍結経過・guest 進行なし）。**ゲームは壁（98404）の先を活性実行できるのは ~1400-3200 vblank（~99834-101639）で 0x21b0c0 凍結**。gs_write=0/vif_write=0 は KI-20261128-17 既知の GS 書換カウンター捕捉漏れ（stall 検測は dma/gif 基準）。
    - **0x21b0c0 同定**: generated code 存在（`generated/ps2_recompiled_functions_part_009.cpp:93593`・`addiu $v0,$zero,-0x1`（v0=-1）に続き `bne $a2,$v0` 等 — -1 を返す実関数の内部点）だが **未登録**（`register_functions.cpp` 0 件）→ `hasFunction=false` → missing-target。**既知候補**: `r004_candidates_static_pointer*.txt`（static_pointer/_review/素）検出済み・apply 未実施。branch_pc=0x135814 = `jalr $v0`（`part_001.cpp:94997`・間接呼び・元 wall 0x1d5754 `jalr $a0` と同パターン）。0x21b0 近傍登録済み: sub_00219FB0/A040/A3C0/A6C0（0x21a008-0x21a800）— 0x21b0c0 は別領域。
  - **§11 結論の訂正（重要・r037 wallhunt 再解釈）**: §11 は wallhunt を「target-vblank clean 終端・壁の先 ~85,000 vblank 活性進行・stall/semaphore デッドロックなし」と記録 → **誤解釈**。証拠: r037 meta = `reason=target-vblank vblank=183800 pc=0x21b0c0 dma=54760 gif=54760 gs_write=0 vif_write=0`（r038 と同一凍結状態）・r037 tick_ring も vblank ~102000（loop 19920）から pc=0x21b0c0・dma/gif=54760 凍結・r037 vs r038 state-hash 100..184400 DETERMINISTIC（sched 含む全 field 一致 → r037 scheduler 状態も r038 と同一 = thread1 Dormant + sema4/9/10 デッドロック）。→ **wallhunt「clean 終端」の正体**: ゲームは 0x21b0c0（~102000）で凍結し、凍結状態で vblank が進行し target 150000（capture 183800）到達で target-vblank 発火（stall 検測 20 サンプル貯留より target が先発）。r038 は target 1000000（遠方）のため stall 検測が先発（253200）。**「~85,000 vblank 進行」は活性進行ではなく凍結経過**。「frame 描画継続」は凍結前（~102000）最終フレーム（DEMO PLAY）のことであり凍結後活性描画ではない。**訂正後結論**: graceful は 0x1e1a70 wall を「dormant/死亡」→「ra へ戻って継続」へ変換（1450 件・壁通過し活性実行 ~99834 まで）は有効だが、**壁直後（~101639）に新しい未登録 target 0x21b0c0 で再凍結**（sema4/9/10 デッドロック・同一クラス）。「本体2 検証完了」は「graceful は 0x1e1a70 通過（実測）・ただし壁の先に新しい停止点 0x21b0c0 があり ~102000 で再凍結」へ訂正。
  - **画面証拠（frame.png・モルガナ側確認・Kilo 側 image input 非対応）**: **DEMO PLAY（アトラクトモードのデモ対戦）** — ジャギ（左）対 シン（右）・タイマー 71・両者体力全量・GUARD 表示・BOOST／AURA ゲージ・ステージ/キャラ/HUD 正常描画。→ ゲームはタイトルを経てデモプレイに入り、その最中に 0x21b0c0 で凍結。（以後の frame 確認は状態報告に明記すればモルガナ側で確認可 — Kilo 側 local read は image input 非対応・grok も結果なし。）
  - **単点修正案（条件2 — 不実施・判断待ち）**: **案: 0x21b0c0 を dispatch/jump-in 候補として単点登録**（根拠: generated code 存在・既知 static_pointer 候補・`jalr $v0` 間接呼び到達）。登録すれば main 継続し makeDormant→デッドロック回避。留保: (a) 退行リスク（KI-20261204-25 教訓・ただし 0x21b0c0 は -1 返す実関数で 0x1e1a70 の jr $ra スタブと性質不同）(b) 先に further 未登録 target の可能性（whack-a-mole・登録後再 run で次停止点確認要）(c) sema4/9/10 デッドロック自体は本体1/3（未承認）領域 — 0x21b0c0 登録しても他 missing-target でデッドロック残る。検証経路（承認時）: jump-in 単点サイクル（1 件追加 → ninja 増分 → fullenv 採取 → 検証）。**境界: 0x1e1a70 静的再投入禁止・本体1/3 未承認・host ハーネス禁止・本次は run と観測のみ（条件1）— ここで判断待ちで停止。**

### 13. 0x21b0c0 単点登録（jump-in 単点サイクル）— 承認 2026-12-06 00:22 UTC / 検証: 通過＋進行・新停止点 0x225210

**承認（ユーザー 2026-12-06 00:22 UTC）**: 主線ツリー（scratch/vendor）で未登録 target 0x21b0c0 を jump-in 単点サイクル（`docs/ai/reference/r004-jump-in-gap-loop.md` 標準手順）で1件だけ登録し検証。**登録はこの1件のみ・連鎖登録しない**。0x1e1a70 は引き続き禁止。検証観点: state-hash が旧凍結点（~101639）まで r037/r038 と一致→以降は乖離（進行）が正しい姿 / 0x21b0c0 通過＋vblank 102000 以降へ進行（通過証跡）/ 次の停止点があれば pc・先頭ワード・呼び出し元を記録して停止（追加登録しない）/ 進行したら frame 確認。結果分岐: 0x21b0c0 と無関係な早期終了（r035/r036 型）は結論を出さず最大3回再 run / 検証通過なら記録＋判断待ち報告。

**登録（単点サイクル・実施済み）**:
- **分類**: 0x21b0c0 は未登録 target への遷移停止点（self-jump spin ではない）。実関数の内部地点（先頭ワード 0x2402ffff `addiu $v0,$zero,-0x1` ≠ `jr $ra`）/ `jalr $v0`（0x135814）経由到達。
- **candidate**: r038 ログから harvest（`r004_harvest_run_targets.py` → 2 候補: 0x21b0c0 `REGISTER_BLOCK_ENTRY`・range 0x21B090-0x21B110・code_loc=True・scheduler_missing_target・hits=1 ＋ 0x1e1a70 `NOT_INSTRUCTION_BOUNDARY`）。**0x21b0c0 のみ**を恒久 candidate `tools/analysis/r004/candidates/r004_candidates_jumpin_21b0c0.txt` へ作成（**0x1e1a70 は登録禁止のため除外**）。
- **pre-audit**: FAIL `NOT_REGISTERED 0x21b0c0`（期待どおり・kinds=BLOCK）。
- **apply dry-run**: part_009 +2 edits / register +1 line / prototypes 0（他 part は SKIP「no instruction comment」）→ 0x21b0c0 のみ適用確認。
- **apply**: `APPLIED: 2 generated edits, 1 register lines, 0 prototypes` → `register_functions.cpp[289838] = sub_0021B090_0x21b090; // 0x21b0c0`（関数 sub_0021B090 の内部 block entry・range 0x21B090-0x21B110・func_start=False＝jump-in 先）＋ part_009 `case 0x21b0c0u: goto label_21b0c0`（L93527）/ `label_21b0c0:`（L93594）。
- **post-audit**: **PASS**（total_problems=0・not_in_register=0・case/label missing=0）。

**検証 run（`main_apply21b0c0_verify_1`・wrapper `tools/analysis/r004/main_wall_progress_long_build_run.ps1` = ninja 増分ビルド→fullenv 採取 `PS2X_R013_TARGET_VBLANK=200000`・.104 local・graceful 構成維持）**:
- 投入/完了: 2026-12-06 09:3x JST 投入（job pid 10076）/ 完了通知 exit:0 / 11分16秒。**build exit:0・exe 更新 56,802,816 bytes @ 2026-12-06 9:32:12**（登録前 18:55:50 / 56,801,792 から変化＝part_009+register 再コンパイル確認）。log `scratch/main_apply21b0c0_verify_1.log`・dump `scratch/r039_main_apply21b0c0_fullenv_1`。
- **0x21b0c0 通過（登録成功）**: ログ内 `0x21b0c0` 参照 = **0 件**（missing-target 再発なし）。ゲームは旧凍結点（~vblank 100000）を通過。
- **進行（条件3 達成）**: ゲームは 0x21b0c0（~100000）から **~vblank 170600 まで活性進行**（dma/gif 54760→**91719**（+36959）/ tick_ring 最終活性 vblank 134407 dma=73550 増加中→初 0x225210 sample vblank=170600 dma=91719）。graceful-return **12145 件**（0x1e1a70・r038 の 1450 より遙か多＝0x21b0c0 通過後に多数到達）。**旧凍結点より ~69,000 vblank 先へ進行** — 有意な前進。
- **state-hash（r038 ベースライン）**: `python tools/analysis/r011_state_hash_compare.py scratch/main_wall_progress_long_1.log scratch/main_apply21b0c0_verify_1.log` → common **100..99900 一致** → **vblank=100000 で乖離**（ctx/parts_cpu/parts_ram/parts_sched/ram/sched 等・eeCycle 105800）verdict=NON_DETERMINISTIC。→ **乖離点 100000＝r038 の 0x21b0c0 凍結点**（graceful 98404-99994 の直後。tick_ring の初凍結 101639 は 120-tick サンプル遅れ・state-hash 100-vblank 分解能が ~100000 を捕捉）。r039 は 0x21b0c0 を通過して進行 / r038 は凍結 → 乖離＝**進行乖離（正しい姿）・退行ではない**。
- **新しい停止点 = 0x225210（~vblank 170600）・記録のみ・追加登録しない（条件）**:
  - `[EeScheduler:missing-target] thread=1 entry=0x100008 pc=0x225210 branch_pc=0x280f30 ra=0x280f38 sp=0x1fefe90 gp=0x304070`。
  - **先頭ワード = 0xac800084（`sw $zero, 0x84($a0)`）**（generated code `part_010.cpp:2179` 存在＝再コンパイル済みだが **未登録** → hasFunction=false）。`jr $ra` スタブでない → graceful 非適用 → makeDormant。
  - **scheduler.txt（r039）**: running_thread=0・ready_queues=none・thread1（game・prio0/1）status=5（Dormant）pc=0x225210・thread2/3/4 status=2（Waiting）sema4/9/10 各 count=0 waiters=1 → **sema4/9/10 デッドロック**（0x21b0c0／元 wall と同一クラス）。
  - 呼び出し元 branch_pc=0x280f30・ra=0x280f38。**0x21b0c0 と同一クラス（jump-in gap・実関数の未登録内部地点 → makeDormant → sema デッドロック）**。追加登録は行わない（条件）— 判断待ち。
- **終端**: `reason=target-vblank vblank=206200 elapsed_s=580.143` + `Game thread returned. PC=0x225210 RA=0x280f38` + `[run] exiting loop`。**ただし実態は 0x225210（~170600）で凍結**し、凍結状態で vblank が target 200000（capture 206200）まで進行して target-vblank 発火 — wallhunt §11 訂正と同じ pattern（target-vblank が凍結を.mask）。tick_ring 終端も pc=0x225210・dma=91719 凍結。
- **heap**: 健全（heapEnd=0x1fcb180・allocFailCount=0・guardHits=0・guard=off・callbackTop=0x1fd4000・minGap=0x10e80）。
- **frame.png**（r039・640x478・gs-read-local:display1・保存成功）: 凍結（~170600）時の最終フレーム。**Kilo 側 local read は image input 非対応・grok 結果なし → モルガナ側確認要**（状態報告に明記済み。デモ対戦画面または新画面と予想 — 確認待ち）。

**結論（検証成功・判断待ち）**:
- **0x21b0c0 単点登録の検証は通過**: 登録後 0x21b0c0 missing-target 消滅（参照0）/ ゲームは旧凍結点（~100000）を通過し ~170600 まで活性進行（dma +36959・graceful 12145）/ state-hash は 100..99900 一致→100000 乖離（進行乖離・正しい姿）/ 退行なし（さらに進行・heap 健全）。
- **ただし壁の先に新しい停止点 0x225210**（未登録・`sw $zero,0x84($a0)`・part_010:2179・branch_pc=0x280f30・→ sema4/9/10 デッドロック）— 0x21b0c0 と同一クラス（jump-in gap）。条件どおり記録のみ・追加登録なし。
- **判断待ち項目**: (a) 0x225210 の単点登録を継続するか（whack-a-mole 継続・ただしさらに同クラス候補が控える可能性）。(b) sema4/9/10 デッドロック機構自体（本体1/3・未承認領域 — 解消しない限り他の missing-target でもデッドロックが再発）。(c) 一旦ここで止めるか（0x21b0c0 による前進は確認済み・次は判断待ち）。**0x21b0c0 のみ承認済み・連鎖登録しない— ここで判断待ちで停止。**

### 14. セマフォ／デッドロック調査の方法確定（ユーザー決定 2026-12-07・記録のみ・実装未実施）

ユーザー決定（2026-12-07）により、次回以降のセマフォ／デッドロック調査の方法を次のとおり定める:

- **100 vblank ごとの state-hash サンプリングはデッドロック調査に使わない。** state-hash は決定性の確認（2つの run の比較）にのみ使う。
- **デッドロック調査はトリガー方式とする:** デッドロック条件（動けるスレッド 0 かつ全 sema が count 0 で待機あり）を検知した瞬間に1回だけ capture する。
- **SignalSema のイベントだけを小さなリングバッファに残す**（合図がいつ止まったか、最後に誰が出したかが分かる形）。先行例: sema9 signal 観測（diag B）。

背景: 本タスクの wall/sema 調査（§1 wall 凍結機構・§2 sema 4/9/10 signal 経路）と 2026-12-07 のゲート run 観測（0x1e1a70 等の graceful return・旧 wall ~170,600 通過）を踏まえた決定。

状態: **記録のみ。トリガー／リングバッファの実装は行わない。** セマフォ調査そのものは引き続き保留（本体1／3 は未承認）。

### 15. セマフォ／デッドロック検知診断の実装と jump-in 調査への並行取り込み（ユーザー指示 2026-12-07・§14 の方法の実装）

§14 の決定（記録のみ）をユーザー指示により実装指示が上書き: 診断を実装する。機構の変更（本体1／3）は行わない。

**実装（env ゲート・既定 OFF・観測のみ・無効 run では速度・コスト影響なし）:**
- env: `PS2X_SEMA_DEADLOCK_DIAG`（`ps2_log.h` の `sema_deadlock_diag_enabled()`・static const 判定・既定 OFF・R013 と同方式）。
- SignalSema リングバッファ: `ee_scheduler.h` の固定長 64 エントリ（`{vblank, threadId, semaId}`・`EeScheduler::signalSemaphore` 入口で push・合図がいつ止まったか／最後に誰が出したかが追える形・先行例: `PS2X_SEMA_DIAG` sema4 signal 観測）。
- トリガー判定: `EeScheduler::run()` の idle 分岐（`selectReady()` null・動けるスレッド 0）で整数比較のみ — 待機ありの sema がすべて count 0 かつ待機あり → デッドロック条件成立。判定・push とも env 無効時は cached bool 分岐のみ。
- capture: トリガー時1回だけ `captureSemaDeadlockOnce()` — `[sema-deadlock:trigger]`（vblank・thread 数）+ `[sema-deadlock:thread]`（id/status/wait_reason/wait_sema/pc/ra）+ `[sema-deadlock:signal]`（リング最古→age 順・vblank/thread/sema）。jump-in 手順の停止点分類（semaphore wait／spin／loop の切り分け）へ流し込む情報（wait_reason・wait_sema・pc・ra・signal 履歴）を含む。
- run スクリプト: `unified_line_run.ps1 -SemaDiag`（`PS2X_SEMA_DEADLOCK_DIAG=1`・opt-in・既定 OFF）。
- 変更ファイル: `ps2_log.h`・`runtime/ee_scheduler.h`・`EeScheduler.cpp`・`unified_line_run.ps1`。

**並行調査の方法（jump-in 調査への取り込み）:**
- セマフォ専用 run は立てない。jump-in 調査（メイン線の検証 run）と並行して同一 run で調査する（`-SemaDiag` オフ＝jump-in 検証・オン＝セマフォ調査を同一 run 構成で比較）。
- フレームレート影響なしの制約: env 無効 run では判定パスが cached bool 分岐のみ・capture はトリガー時1回・リング push は signal 時のみ（固定長・alloc なし）。実測で ON/OFF の vblank/sec を比較して確認する（結果は下記追記）。

**状態:** 機構変更（本体1／3）は行っていない。セマフォ調査そのものは保留 continuation（本体1／3 未承認）。A/B 実測結果は下記追記（フレームレート影響なしを確認・ただし one-shot capture が vblank=2 の起動過渡トリガーで消費された）。

**A/B 実測結果（2026-12-07・`sema_diag_build` exe（exit:0・11分14秒・エラー/C4819 0・exe 58,722,304 bytes @10:07:30・前回 +1,536 bytes）・job `sema_diag_ab`（exit:0・1分52秒）・ハーネス `docs/ai/tmp/sema_diag_ab.ps1`（docs/ai/tmp・gitignore 対象）):**
- 構成: 同一 exe・`unified_line_run.ps1 -Line main -TargetVblank 20000`・OFF（env なし）→ ON（`-SemaDiag`）の順次 run（local runner 同時1本）。両 run とも exit:0・`reason=target-vblank`。
- OFF: vblank=20437・elapsed_s=53.9747・378.6/sec
- ON: vblank=21214・elapsed_s=54.0211・392.7/sec
- **結論: フレームレート影響なし。** elapsed_s がほぼ同一（53.97 vs 54.02 秒・Δ0.09%）— 診断（signal 時リング push・idle 時整数比較・capture）の実測コストは検出不能。rate の +3.72% 差は停止チェックの overshoot 差（target 20000 に対し 20437 vs 21214・host 側停止検知時点のばらつき）による metric artifact であり、スループット差ではない。
- **重要発見: トリガーが vblank=2（起動過渡）で発火し、one-shot capture が消費された。** `[sema-deadlock:trigger] vblank=2 threads=4` — 全 4 thread status=2・wait_reason=2・pc=0x1027a8・wait_sema=16/4/9/14。signal リングは full（64 エントリ・すべて vblank=2）。ON ログの `[sema-deadlock:*]` 69 行 = capture 1 回（trigger 1 + thread 4 + signal 64）。すなわち「idle＋待機 sema 全 count 0」の条件は起動時の正当なアイドル状態にも一致し、one-shot 方式では実際の壁（vblank ~100000+ の sema4/9/10・~170600 の 0x225210）の capture が記録されない。
- 修正案の決定（ユーザー指示 2026-12-07）: **(c) idle 継続条件（連続 N 回一致で発火）を採用し実装**。(a) しきい値ガード・(b) 再アームは不採用。
- **N = 1024 連続 idle パス**（`kSemaDeadlockIdleStreakLimit`・`ee_scheduler.h`）。根拠:
  - 「連続」の定義: 条件（idle ＋ 待機あり sema 全 count 0）が成立する idle 分岐パスが連続し、間にスレッド実行（makeRunning／invocation dispatch）が一切挟まらないこと。条件不成立時とスレッド実行時は streak=0（リセットは cached bool ゲート・OFF パスは不変）。
  - 下界（起動過渡を発火させない）: vblank=2 のアイドルは起動過渡 — signal アクティビティが活発（リングが vblank=2 の signal で full）で、スレッド実行が idle チェーンを断続的にリセットする。過渡チェーンは 1024 はるかに下（検証 run で実測確認）。
  - 上界（本物のデッドロックを発火させる）: デッドロックは stall 検知窓（20 sample × 120 tick = 2400 tick → 2400+ idle パス）以上持続する。vblank はスケジューラ所有イベントのため凍結中も進行する（0x225210 は ~170600 凍結 → target 206200 まで ~35600 tick 進行を実測）。N=1024 < 2400 なので、stall 終端でも target 終端でも凍結中盤に発火し、リングには凍結直前の直近 64 signal が残る。
  - 偽陽性リスク: 正当な全 thread sema アイドルが 1024 連続パス（スレッド実行なしの 1024+ wakeup）続くケース — 実測検証（ON run・target 20000・capture ゼロ期待）で確認。
- trigger ログに `streak=` フィールド追加（発火時点の継続パス数＝証拠）。
- 変更ファイル: `ee_scheduler.h`（メンバ＋定数）・`EeScheduler.cpp`（idle 分岐の streak ロジック＋実行時リセット＋trigger フィールド）。
- 検証結果（2026-12-07・`sema_trigger_fix_build` exit:0・29秒・exe 58,722,816 bytes @10:25:06（前回 +512 bytes）・エラー/C4819 0・job `sema_trig_fix_verify` exit:0・1分48秒）:
  - 構成: 正典ランナー2回呼び（§2 方針）・ON（`-SemaDiag -RunName sema_trig_fix_on`）→ OFF（`-RunName sema_trig_fix_off`）順次・target 20000・キャッシュは RunName 派生の cold 別個（対称・公正比較）。
  - **起動時 capture 不出**: ON ログの `[sema-deadlock:*]` = **0 行**（vblank=2 の起動過渡では発火せず・20K vblank 通算でもトリガーなし）。OFF も 0（診断無効・当然）。
  - **フレームレート影響なし**: ON 20763 vblank / 52.0173 秒 = 399.2/sec・OFF 20035 / 50.0154 秒 = 400.6/sec → rate 差 **-0.35%**（run 間ばらつき範囲内。前回 A/B は逆方向 +3.72%）。elapsed_s の差（52.02 vs 50.02）は停止チェックの overshoot 差（763 vs 35）による metric artifact でスループット差ではない。
  - 両 run `[run] exiting loop`・`reason=target-vblank`・dump 各10ファイル。
  - 状態: **実装済み・検証済み**（トリガー修正 (c) 有効: N=1024 で起動過渡を発火させない。実デッドロック発生時の capture は発生時に記録される — 再現はユーザー指示どおり不要）。

**専用観測 run の取りやめと並行待機方針（ユーザー訂正指示 2026-12-07 10:55・20261207-105553）:**
- 10:53 の専用セマフォ観測 run 指示は訂正により**取り下げ**: デッドロックは必ず起きるものではなく、専用 run で待ち受けるものではない。セマフォデッドロック調査と jump-in 調査は**並行**（09:53 の並行指示どおり）。
- 既に開始済みの `r062_sema_obs_run`（正典 `-Line main -SemaDiag -TargetVblank 200000 -RunName r062_sema_obs`・10:53:40 起動）は訂正指示により**停止**（プロセスツリー kill・10:56 確認: runner/wrapper 消滅）。停止時 vblank ~65479（旧凍結点 ~170600 の手前・boot/intro 段階）・`[sema-deadlock:*]` **0 行**（トリガー静穏 — N=1024 で起動過渡が発火しないことを実 run でも確認）。部分成果物は `scratch/runs/r062_sema_obs/` に保持（dump 未終端・ログ 27,895 B）。
- **以後の方針**: jump-in 検証 run に `-SemaDiag`（`PS2X_SEMA_DEADLOCK_DIAG=1`）を付けてトリガー（N=1024）を**常時待機**させる。デッドロックが capture されたら本 §15 に capture 内容を記録し報告。**capture されなければ何もしない**（専用 run で追わない）。
- 「統合で解消した可能性」の記録は十分 run 数揃えてから行い、単発の run で結論しない。
- 集計: `scratch/sema_diag_ab_summary.txt`・ログ `scratch/sema_diag_ab_off.log` / `scratch/sema_diag_ab_on.log`。

## 2026-12-07 制限なし裁定と state-hash 確認／r064 stall（04:1x）

- **ユーザー裁定（04:10）**: FPS 制限を**つけない**のが正しい（env 無時 `SetTargetFPS` 非呼出の post-fix 挙動を維持）。run に `-FpsLimit` は付けない。
- **state-hash 確認（制限なしで決定論変化なし）**: r066（制限なし・12000・-Diag）vs r067（制限あり 60・12000・-Diag）→ `r011_state_hash_compare.py` 共通 vblank 100..12100（121）**DETERMINISTIC**・`fields_first_diff={}` → 制限なしでも guest 決定論に変化なしを実証。
- **r064 stall（open blocker）**: r064（制限なし・400000・-SemaDiag）は vblank 12445 で `reason=stall`（missing-target／sema capture 0＝plain wait）。r063（pre-fix・制限 60）は 200000 完走のため stall は pacing 感受性（制限なし timing で顕在）。>200000 探索は本 stall が block；制限なしでの ~12445 停止点調査を次のステップとする。
- **r069/r070: stall 点可変＋signature 一致**: r069 stall@81198、r070 stall@**288256（200000 超過到達）**。stall 時点 `scheduler.txt` は r069/r070 同一 signature: running=prio0 thread1（pc=0x102788）、thread2(prio8)→sema4・thread4(prio4)→sema10（count=0・waiters=1）、thread3(prio4) ready(q4) 未スケジュール。`-SemaDiag` trigger 0 行。＝決定論 wall ではなく **intermittent な guest scheduler/sema 待ち停止**（priority-inversion 型）。stall dump（rdram/scheduler/ee_context 等）は stall 毎に disk 採取済み。
- **next（stall 解決の本命）**: sema 4/10 の signaller と prio0 thread1 の機関解析（誰が sema 4/10 を signal すべきか・なぜ prio4 ready thread3 が走らないか）を guest 側で行う。
- **stall 機関解析（r070・04:3x）**: tick_ring で running thread が `pc=0x1cd128` loop 中に `dma/gif` counter 凍結・vblank 横ばい。gp_watch で `pump_sema(gp-7D94)=0xa(10)`・`pump_thread(gp-7D98)=4`・`signal_sema(gp-7DA0)=9`・`produce=consume=0xa`。scheduler で thread4(pump)→sema10 待ち・thread2→sema4 待ち。＝ **producer（running thread1）が GS/DMA 完了待ちで spin／consumer（pump thread4）が pump_sema 待ち** の相互待ち（pump 停止→DMA/GS/vblank 凍結）。main-wall pump/sema 系の intermittent デッドロックと判断。次 runner `r071_nolimit_500k`（no-limit・500000・-SemaDiag -MainSemaDiag）投入済み。
- **r071: 全待ちデッドロック変異・324642 まで無 wall**: r071（no-limit・500000・-MainSemaDiag）は vblank 324642 で stall。stall 時 scheduler は **running=0・ready_queues=none・全 thread 待ち**（thread1 status=5・thread2→sema4・thread3→sema9・thread4→sema14）＝ r069/r070（prio0 占有＋ready 未スケジュール）と別の**全待ち変異**。-MainSemaDiag は sema10 の signal_total＝id_total の半額（pump ping-pong）を捕獲。200000 超～324642 まで jump-in fatal wall なし；停止要因は intermittent scheduler/sema デッドロック。次 `r072_nolimit_600k`（no-limit・600000）投入済み。
- **デッドロック解消調査（04:5x・runtime scheduler）**: 実装 = `ps2xRuntime/src/lib/Kernel/EeScheduler.cpp`＋`include/runtime/ee_scheduler.h`。preemption は `checkpointDue`（slice  expiry＋`hasReadyAtOrAbovePriority`）が **dispatch-chunk 境界でのみ評価**（run():840/867）→ 単一 chunk 内の長い guest spin は ready 高 prio を.starve する（r069/r070 の starve 変異）。全待ち変異（r071）= ready 空＋全 thread sema 待ち（count=0）→ signaller 不在の hard deadlock。semaphore の wait/signal 自体（`waitSemaphore`:1501／`signalSemaphore`:1438）は標準実装で異常なし。
- **改修方法候補**: (A) **chunk 内 preemption** — guest loop／MMIO／syscall 境界に周期的 checkpoint を追加し ready 高 prio を即時 preempt（starve 変異対策）。(B) **全待ち状態でも interrupt/event を配送して waiter を wake**＋DMA/GS pump の producer/consumer model 修正（全待ち変異対策・hard deadlock）。(C) deadlock recovery（observation `captureSemaDeadlockOnce` は既在；recovery は決定論リスク高・非推奨寄り）。**推奨: B の no-ready 経路解析を先**（hard deadlock のため）、次に A。実装はユーザー指示待ち。

## 上流先行事例の照合と改修判断材料（2026-12-07 04:5x）

r070/r071 証拠（scheduler.txt／gp_watch／tick_ring／stack）との照合:
- **(a) 等優先度 slicing（#441）＝該当しない**: producer thread1=prio0/1・pump thread4=prio4/4 で優先度非共有。thread3/4 は prio4 共有だが stall 時 ready は片方のみ（r069/r070 thread3 ready・thread4 wait／r071 両 wait）で等優先度 ready 競合なし。starve 変異は「高 prio(4) ready が prio0 running を preempt しない」preemption 失敗であり等優先度 slicing ではない（#441 patch は strict-higher preempt のため本ケースも解消せず・原因せず）。
- **(b) lost-wakeup／no-current-thread／ownership＝部分該当**: 本 runtime の semaphore は ownership 概念なし（GetThreadId owner 無し）→ ownership 破損 N/A。lost-wakeup は二形で顕在: starve 変異は makeReady（wakeup） occurring but scheduling not executed（preemption 失敗）；全待ち変異（r071 running=0・ready=none）は signaller 不在／interrupt 未配送で waiter が wake されない。GoW fork 型「スレッド無し WaitSema 偽装成功」は無し。.focus = run() no-ready 経路（interrupt/event 配送）と wakeup 後 scheduling。
- **(c) guest-cycle 順序付け（#423）＝該当**: stall 点が run 毎に可変（12445→81198→288256→324642）＝stall trigger timing が host-timing／thread interleaving 依存。#423 系（全 sleep 時 host wall-clock が順序を決める）と整合。state-hash DETERMINISTIC（初期 vblank）と stall 点非決定は別層。
- **(d) 改修判断材料（実装しない・判断待ち）**: PR #137 N=1 fiber scheduler＝工数大／リスク高（yield-resumption hazard 前例 SDBZ black-screen・未マージ draft）→ 現時点非推奨。#441 patch＝工数小だが本 issue 非該当。Fixer backport＝工数大・selective fix（DI/EI preempt・masked interrupt pending・DMAC 完了割込）のみ有効。**自前 targeted 改修（A chunk 内 preemption＝starve／B 全待ち状態の interrupt 配送＝hard deadlock）を先推奨**。適用はユーザー判断待ち。

## 改修詳細設計（B）（A）（2026-12-07 05:0x・設計のみ・実装なし）

### (B) 主改修: 全待ち状態の interrupt/event 配送＋DMA/GS pump model 修正

**no-ready 経路の解析（完了）**: run() は ready 空／current=0 で `waitForEvent()`（EeScheduler.cpp:2883）に入る。waitForEvent は (i) events/stop ありなら即 return、(ii) deterministic mode: deadlines＋EE timer deadline の最小まで guest cycle を advance（accountCycles）し checkpointPending、(iii) non-deterministic: hostDeadline wait_until→timeout 時 deadline まで advance。**no-ready でも guest cycle は次 deadline まで進む**。だが **deadline/timer/event が一切無い場合（2894 の indefinite wait）は永久停止**。r071 の全待ち（ready none・全 sema count=0）は signaller を wake する deadline/event が無いため indefinite wait に到達した変異。
**失われる割込源**: DMA/GS 完了割込は **running thread の polling（producer が dma/gif を読む）に紐付き、独立 deadline/event としてスケジュールされない**。ゆえに全待ち状態（running 無し）では DMA/GS 完了が処理されず、完了待ち waiter が wake されない。EE timer/VBlank は deadline 配送されるが handler が signaller を wake せず（signaller も blocked）連鎖しない。
**配送設計**: DMA/GS 完了を **guest-cycle deadline/event として scheduleEvent**（完了予定 cycle）。no-ready waitForEvent は該 deadline まで advance→割込 dispatch→完了 waiter を wake。トリガ＝next deadline（timer/deadline/DMA 完了の最小）。wakeup 後 scheduling＝割込 dispatch で makeReady（rescheduleRequested）→通常 priority dispatch（strictly-higher preempt）。
**pump model 修正**: producer（DMA/GS 完了待ち spin）／consumer（pump_sema 待ち）相互待ちの解消は、**DMA/GS 完了通知を pump sema／完了割込として独立配送**し、consumer が完了を待って block しない形にする（完了時に pump を signal／完了割込で wake）。semaphore 扱いは標準のまま変更なし；変えるのは完了通知の配送経路。
**決定論への影響**: DMA 完了タイミングが guest polling 依存→deadline 依存に変わり同一 vblank の guest 順序が変わる可能性。許容範囲: state-hash が baseline と DETERMINISTIC なら問題なし；逸脱時は vblank 同期の順序依存を確認し、不可なら完了割込 dispatch 点を vblank 境界に揃える。検証: 修正前後 state-hash compare（初期 vblank・同一 target）＋複数 run 再現性。
**検証方法**: 修正後 no-limit 400000/600000 を ≥5 run、stall 再現率・到達 vblank・全待ち変異の消滅を確認；state-hash compare で baseline 同一性確認。「直った」判定＝全待ち変異ゼロ＋stall 再現率低下＋state-hash DETERMINISTIC 維持。

### (A) 従改修: chunk 内 preemption

**checkpoint 配置**: 現行は dispatch-chunk 境界（run():840 checkpointDue(kGuestDispatchCycles)）のみ。chunk 内に (i) guest loop 後方分岐（back-edge）、(ii) MMIO read/write、(iii) syscall 境界へ周期 checkpoint を追加。
**頻度**: event-driven（back-edge/MMIO/syscall 毎）推奨。固定 timer より性能影響小・spin loop（back-edge 反復）で効く。根拠: 現行 chunk size と spin の back-edge 間隔の試算；計測で調整。
**preempt 条件**: **strictly-higher priority の ready のみ**即時 preempt（等優先度は slice expiry の時のみ・#441 教訓）。prio4 ready が prio0 running を preempt でき starve 解消、等優先度 thrash 回避。
**決定論への影響と検証**: preempt で実行順序が変わる可能性→state-hash compare（初期 vblank）で baseline 同一性確認；複数 run 再現性確認。starve 解消は stall 再現率・到達 vblank で確認。

### 共通（何を変更／どこを／なぜ直る／リスク／検証）

- **(B)**: 変更＝DMA/GS 完了の deadline/event スケジュール＋no-ready 配送＋pump 完了通知。場所＝EeScheduler.cpp（waitForEvent/scheduleEvent）＋DMA/GS 完了通知箇所。なぜ直るか＝全待ちでも完了割込が配送され waiter が wake するため。リスク＝完了タイミング変化による決定論影響。検証＝上記。
- **(A)**: 変更＝chunk 内 checkpoint＋strictly-higher preempt。場所＝EeScheduler.cpp run() guest 実行ループ／checkpointDue。なぜ直るか＝spin 中にも高 prio ready が preempt されるため。リスク＝preempt 増加の性能低下・順序変化。検証＝上記。
- **r072 検証（05:0x）**: stall@326826。scheduler signature は r071 と同一の**全待ち変異**（running=0・ready=none・thread1 status=5・thread2→sema4・thread3→sema9・thread4→sema14）。＝ **(B) 的全待ち変異の再確認**（主改修の妥当性を裏付け）；starve 変異（A）は再発せず。設計前提と矛盾なし。stall 点は可変（324642→326826）だが signature 一定。
- **前提矛盾の発見（05:1x）**: r071/r072 の全待ち変異の正本は **main thread1 が missing-target `pc=0x1fb090`（未登録）→ makeDormant（status=5）→ main 死亡 → consumer（thread2/3/4）が main が signal する sema で永久待ち**。stall 前に graceful missing（0x1e1f00〜f20・vblank ~306411-416）。＝ **R004 jump-in 欠落 wall（main-wall）** であり scheduler preemption／DMA deadline 問題ではない。**(B)/(A) 設計は main thread の dormant 化をfixせず・前提矛盾→要修正**。訂正修正案＝ jump-in 単点登録 `0x1fb090`（または main missing-target 処理）。(B)/(A) 実装は保留・方向待ち。

## 厳格な解析規則（2026-12-07 05:19・ユーザー指示）

1. **root cause を先に特定し、修正案はその後に**: stall の表面症状（スレッド待ち状態）だけで修正案を出さない。「なぜそのスレッドがその状態なのか」を掘り root cause 特定後に修正案。
2. **全スレッドの状態を確認**: stall 解析は scheduler.txt の全 thread の status／pc／ra／wait を確認。status=5（Dormant）＝**死亡**（スケジューリング問題ではない）；Dormant があれば何が殺したか（missing-target か）を先に特定。status=0（Running）spin はその spin pc が何を待つか確認。
3. **missing-target を必ず確認**: main thread が missing-target に当たり dormant になった場合それは **R004 jump-in 欠落 wall**（scheduler／semaphore 問題ではない）。missing-target があれば **jump-in 単点登録を修正案の第一候補**。
4. **前提を証拠で検証**: 修正案の前提（preemption 失敗／wakeup 消失／interrupt 未配送等）が成り立つために必要な証拠を明示し証拠と照合。矛盾する証拠があればその修正案を出さない。
5. **反証を試みる**: 仮説を否定する証拠を積極的に探索。反証が見つかったら仮説を捨て root cause を再特定。
6. **不確かさを明言**: root cause 未特定なら「不確か」と明言し修正案を出さない。証拠を集める run／解析を先に行う。

**適用**: 以降のすべての stall／deadlock 解析に適用。**(B)/(A) 再評価＝反証により保留維持**: (A)「preemption 失敗」は「running alive＋高 prio ready 存在」を要するが thread1 は **Dormant（死亡）** で反証；(B)「interrupt 未配送／wakeup 消失」も正本が missing-target→dormant（jump-in wall）であるため反証。**jump-in 0x1fb090 単点サイクルは規則3に適合（missing-target 存在→jump-in 登録第一候補）のため継続**。以降の解析報告は root cause 特定過程（thread 状態／missing-target／前提検証／反証）を明示する。
- **r073 jump-in 0x1fb090 検証 PASSED（05:3x）**: canonical・target 400000・-SemaDiag。`reason=target-vblank vblank=400015`（**target 到達・stall なし**）・elapsed 1176.67s（~340 vblank/s・r070 ~329 並・性能低下なし）。**0x1fb090 missing-target=0**・**thread1 status=1（Ready・dormant 化なし）**・**全待ち変異再発なし**（run は target 完走）。到達 vblank 400015 > 326826。**jump-in 単点登録 0x1fb090 で main-wall 解消**。missing-target 総数 15031 はすべて graceful（0x1e1f00〜f20 等・非致命）。

## scratch／vendor 分岐対策（a）＋（b）（2026-12-07 05:5x）

- **(a) 登録ごとの vendor 同期（jump-in 単点サイクルの正式手順）**: 「検証通過後、vendor/unified へ同期」を単点サイクルに追加。以後登録1件ごとに vendor を最新化（マイルストーン待ち廃止）。追跡対象ソース（git 管理下）= scratch→vendor コピー＋repo コミット。生成物（`register_functions.cpp`／`generated/`／`ps2_recompiled_functions.*`）= gitignore のためコミット対象外だが scratch→vendor ディスクコピーし vendor ディスクツリーも最新保つ（同步をタスクへ記録）。third_party は同期対象外（由来＋SHA256 バイト同一検証済み 378/378）。
- **(b) 分岐チェックスクリプト**: `tools/analysis/check_scratch_vendor_divergence.py`（作成・実行可）。`scratch/vendor_unified/PS2Recomp` と `vendor/unified/PS2Recomp` を比較（`third_party`／`.git` 除外）、追跡ソース＋生成物（ディスク上）の差分ファイル一覧を出力。同期の前に毎回実行し結果を記録。exit 0＝分岐なし・1＝分岐あり。
- **0x1fb090 vendor 同期結果**: 同期前分岐＝**6 ファイル**（tracked: `ps2_log.h`／`ee_scheduler.h`／`EeScheduler.cpp`＋generated: `register_functions.cpp`／`generated/ps2_recompiled_functions_part_008.cpp`／`_part_010.cpp`）。同期: tracked 3 をコピー＋コミット（`b1284ef`）・generated 3 をディスクコピー。同期後分岐＝**0（解消確認）**。

## r074 residual stall repro（2026-12-07・最新 exe・0x1fb090 登録後）

- local 逐次・target 600000・`-SemaDiag`。exit:0・11分54秒。
- **stall 再現**: `reason=stall vblank=236826`（新停止点）・stall_samples=20・pc=0x123548。
- **シグネチャ（r071/r072 の全待ち/dormant とは別変異）**: `running_thread=0`・`ready_queues=none`・thread1 `status=1`(Ready) prio=0/1 だが ready queue に載せず未スケジュール・thread2/3/4 `status=2`(Waiting) が sema 4/9/10（count=0・waiters=1）待ち。
- missing-target 9757（0x1e1a70 等・graceful-return）。0x1fb090 は missing=0（登録有効・main-wall は解消済みのまま）。
- **root cause 未確定**: thread1 が Ready なのに `ready_queues=none` で未スケジュールになる機構を導く必要あり。r071/r072 とは別変異のため、次ステップで thread1 の ready queue 脱落／スケジュール不能を調査する。

## .114 relay 統合ツリー対応（2026-12-07 15:00）

- **同期リスト更新**: `background_build_remote.ps1` の同期対象に `scratch\vendor_unified`＋`vendor\unified` を追加、削除済み旧ツリー（`scratch\vendor`／`scratch\vendor_fps`／`scratch\vendor_review`）を除去。`$SyncVendorFps` スイッチ＋Conditional＋childArgs パススルーを整理除去（旧ツリー前提が不要になったため）。
- **統合プロファイル**: .114 `profiles.json` に `unified` プロファイル追加（計73件）。buildDir=`scratch\build\PS2Recomp_unified_dev_noltcg_ninja`・ソース=`scratch/vendor_unified/PS2Recomp`・workRoot=`C:\Build\HokutoConvert`・runCommand は統合 exe＋candidate env。既存 fps 系プロファイルは統合前の記録として残置。
- **SyncOnly 検証**: `vendor_unified`（861 ファイル／147MB）＋`vendor\unified`（339 ファイル／125MB）が .114 へ到達。`.114\...\scratch\vendor_unified\...\register_functions.cpp` と `vendor\unified\...\register_functions.cpp` の存在を実確認（True）。旧ツリーは .114 上に stale で残るが同期リスト外（次回から同期されず）。
- **relay 結合テスト**: `selftest-run-only` ジョブを .114 へ投入 → queued→accepted→run→**run exit 0**・milestone_exit=0。relay 機構の end-to-end 動作を確認。統合ツリーの本体ビルドは .114 上でのフルコンパイル（heavy・30分超）のためオンデマンド。
- 注: .114 の buildDir は同期除外（build）のためビルド時に .114 側で生成される。

## .114 stall 再現 job 投入＋展望3 ドラフト（2026-12-07 15:06）

- **r076_stall_repro_236826 を .114 へ投入**（unified プロファイル・r074 同条件: `PS2X_R013_TARGET_VBLANK=600000`・`PS2X_SEMA_DEADLOCK_DIAG=1`・no-limit・callback stack diag・state hash・heap guard 0・sched det）。jobs に投入確認（15:06:27）。build は .114 上でheavy（30分超）、完了は bg-build-notify 待ち。236826 の stall 再現／シグネチャ一致を確認後、厳格解析規則で根本原因解析し本タスクへ記録。
- unified プロファイル runCommand を r074 同条件へ更新（単一バックスラッシュ・no fps limit・sema deadlock diag）。
- **展望3 ドラフト作成**: `docs/ai/reference/outlook3-controller-mapping-draft.md`（ランチャー コントローラ マッピング UI・未確定・runner 待機中実装候補）。展望1 に引き続く展望3 の起点。

## Stage 2 厳格解析：r074 stall（236826）根因（2026-12-07 16:0x・6規則適用）

- **r077 結果（.114 実確認）**: **タイムアウト終了**（state=done・runDetail=timeout・runExit=124・exit=124・buildExit=0・30分）。run.log の state-hash は **vblank 45500 まで進行**（44900→45500 と増加＝stall ではなく進行中）→ **236826 未到達・stall 再現せず**・stall ダンプなし。r077 の 30分 timeout は 236826 到達に不足（r074 は 236826 まで到達）。
- **r074 stall（236826）scheduler.txt 実測**: `running_thread=0`・`ready_queues=none`。thread1 `status=1`(Ready) prio=0/1・wait=0(id=0)・suspend=0・wakeup=0・pc=0x1027a8。thread2 `status=2`(Waiting) prio=8/8 wait=sema4・thread3 `status=2` prio=4/4 wait=sema9・thread4 `status=2` prio=4/4 wait=sema10。sema4 count=0 max=255 waiters=1（sema9/10 も待ち）。
- **異常（第3の stall シグネチャ）**: thread1 が **Ready（status=1）なのに ready queue に入れず未スケジュール**（ready_queues=none・running_thread=0）→ scheduler がディスパッチしない → thread1 が signal する sema 4/9/10 が signal されず → thread2/3/4 が永久待ち＝デッドロック。r071/r072（thread1 Dormant status=5）とは別変異。
- **r077 との突き合わせ**: r077 は 45500 で timeout（236826 未到達）＝**再現証拠なし**。r074 の単一ダンプのみの解析。
- **missing-target 確認（規則3）**: r074 stall は jump-in missing-target self-jump spin ではなく **scheduler デッドロック**（thread1 Ready 未スケジュール）。missing-target 系統ではない。
- **前提検証（規則4）/反証（規則5）**: thread1 Ready 未スケジュールは (a) status=1 の stale／(b) ready queue 入れ損な scheduler バグ／(c) prio 0 のディスパッチ欠如 のいずれかだが、単一原因へは反証していない。
- **根因（規則1・6）**: **未特定**。thread1 が「Ready なのに ready queue に入れずディスパッチされない」機構が確定していない。r077 timeout は証拠を加えない。
- **必要な証拠**: (a) Ready thread1 が ready queue に入れずディスパッチされない理由の **scheduler 計装**（ready queue 状態・ディスパッチ選択ロジック・thread1 の enqueue 経路）、または (b) **成功再現**（236826 到達する run＋stall ダump。r077 は timeout 延長または target 低下で到達可能）。

## Stage 3 (a) scheduler 計装：カウンタ＋Ready-orphan 検出（2026-12-07 17:1x・実装）

- **指示の経緯**: 17:06 キュー指示（Stage 3a 先行・コントローラ中断）→ 17:10 force 訂正（Stage 3a 先行・検証簡素化）→ 17:1x **訂正の訂正：17:10 訂正は無効**。確定順序: コントローラ機器選択（完了済み・commit c9d33ad・サブエージェント完了）→ Stage 3 (a) scheduler 計測。検証要件は簡素化: **A/B フレームレート比較・10% 低下報告待ちは不要**。計測は単純カウンタで実装し進む。FPS は run の meta.txt vblank/sec で確認できれば十分。
- **実装（scratch/vendor_unified・EeScheduler）**:
  - **グローバルカウンタ（uint64・executor スレッドのみ・lock なし）**: enqueue / enqueue_front / remove / select_hit / select_miss / idle_no_ready / make_running / invocation_dispatch / make_dormant / block / make_ready_enq / make_ready_susp / sema_wake / orphan_passes。reset() でゼロクリア。
  - **GuestThread.lastReadyCycle**: 直近 enqueueReady 時の m_eeCycle（orphan 検出時に「いつ最終 enqueue されたか」の文脈を与える）。
  - **Ready-orphan 走査**: run() のアイドルパス（selectReady 空＋invocation 空）で status==Ready かつ m_readyQueues[currentPriority] に id が不在の thread を検出 → **invariant 違反**（r074 シグネチャそのもの）。one-shot capture `[ready-orphan:trigger]`（vblank・ee_cycle・thread・priority・suspend・wakeup・last_ready_cycle・invocation_depth・wait・pc/ra/sp）＋カウンタダンプ。
  - **カウンタダンプ `[sched-counters]`**: captureSemaDeadlockOnce 末尾・run() 終了時・orphan capture 時に stderr 出力。
  - **ゲート**: カウンタ増分は無条件（整数加算のみ・動作変化なし）。orphan 走査・capture・ダンプは既存 `PS2X_SEMA_DEADLOCK_DIAG=1`（sema_deadlock_diag_enabled）ゲート。新規 env なし。
- **狙い**: orphan capture が発火すれば「Ready なのに queue 不在」の実検出＋last_ready_cycle とカウンタ（enqueue vs remove の不均衡）で脱落経路（removeReady 系・changePriority・suspend/resume 等）を切り分け。発火しなければ invariant 維持＝r074 の ready_queues=none は別機構（snapshot タイミング等）を示す。
- **ビルド**: `background_build.ps1 start stage3a_counters_build`（ninja dev・pid=10824・log scratch/stage3a_counters_build.log）。完了は bg-build-notify 通知＋exe 更新日時で実確認後、stall 再現 run（-SemaDiag 付き・236826 到達 targets）へ進む。

### r079 結果（2026-12-07 18:06・exit:0・32分28秒・Stage 3(a) 計測データ取得）

- **run**: `-Line main -TargetVblank 600000 -SemaDiag -Diag`・**stall 非再現**（reason=target-vblank・vblank 600000 完走・elapsed 1944.93s → **308.5 vblank/s**・meta.txt vblank/sec で FPS 健全確認・A/B 不要の指示どおり）。dump 10 ファイル @18:06:32 実確認。
- **[sched-counters]（600000 vblank 一様）**: `enqueue=996445 enqueue_front=4 remove=0 select_hit=996446 select_miss=2283541 idle_no_ready=1281935 make_running=996446 invocation_dispatch=1001606 make_dormant=1001606 block=996441 make_ready_enq=996438 make_ready_susp=0 sema_wake=996165 orphan_passes=0`
- ** Healthy run での invariant 維持**: **orphan_passes=0**（idle パス 1,281,935 回で Ready-queue 脱落を 0 検出）・**remove=0**（Ready デキュー経路＝suspendThread(Ready)/changePriority(Ready)/makeDormant(Ready) が健康 run では一度も発火しない）。balance: select_hit=enqueue+1（reset() が main を queue 直挿入し enqueueReady 経由でないため整合）。
- **終端 scheduler.txt（健康）**: running_thread=0・ready_queues=none・thread1 **Waiting(sema5)** pc=0x1027a8・thread2/3/4 Waiting(sema4/9/10)。→ **r074 stall との差分は thread1 の sema5 待ちからの変位の有無**: r074 は thread1 **Ready(wait=0)**（makeReady 経由で wait クリア済み・pc も 0x1027a8_same）だが queue 不在。r079 終端は Waiting(sema5) のまま。
- **静的精査（全状態遷移経路）**: deleteThread（Dormant のみ）・startThread（Dormant→enqueue）・exitCurrent/terminateThread（makeDormant）・suspendThread（Ready→remove→Suspended）・resumeThread（Suspended→enqueue）・wakeupThread（Waiting+Sleep→makeReady）・changePriority（Ready→remove→prio 変更→再 enqueue）・rotateReadyQueue・releaseWait（Waiting→makeReady）・transferIfRequested/applyPendingPreemption/run 先占（Running→enqueue・currentThreadId=0）・**completeVSync/completeExternalWait も assertExecutor 付き**（cross-thread 変更経路なし）・readyQueueSummary は 128 queue 全走査で正しく "none" 判定。**executor スレッド単一所有の限り全経路が invariant（Ready ⟺ queue 在）を維持する。**
- **残る仮説**: (i) **executor 側 orphan バグ**（r080 の orphan スキャンが直接捕捉＝アイドルパス毎に走査済みのため検出可能）、(ii) **ダンプ側 race**: scheduler.txt は m_snapshot（publish 済みコピー・mutex）と readyQueueSummary（ライブ読み・無ロック）を別タイミングで混ぜるため、stale snapshot の Ready＋ライブ queue 空で「Ready なのに queue 不在」のアーティファクトになり得る、(iii) **executor の CV 無期限待ち**（m_deadlines 空＋timer なしの分岐）— ただし状態変更は全て executor 所有のため wake source は postEvent/deadline のみ。
- **次のステップ**: r080（同条件・pid=14032）実行中。stall 再現＋orphan capture 発火 → (i) 確定・機構特定。stall 再現＋capture 非発火 → (ii)/(iii) 側へ計装追加（snapshot/queue 整合または CV 待ち状態のログ）。非再現 → 再現 run 継続（stall は間欠・可変停止点: r064=12445/r069=81198/r070=288256/r071=324642/r072=326826/r074=236826）。

## relay 並行実行対応（.114・2026-12-07 18:4x・ユーザー指示「relay 自体を並行実行に対応させる」）

- **修正（job-runner.ps1・share バックアップ .bak-20261207-parallel 済み・ローカルコピー docs/ai/tmp/relay_parallel_20261207/）**:
  - ゲート: `Test-OtherBuildActive`（全他ジョブ直列化）を `Test-BuildDirConflict`（**同一実効 buildDir を共有するジョブとのみ競合**）へ置換。encoder ゲート（Amatsukaze）は維持。jobIsolation ジョブは unique ディレクトリのため互いに及ばない。
  - **profile オプション `jobIsolation: true`**: per-job build dir（`C:\Build\jobs\<slug>\build`）＋ per-job run dir（`...\run`・run の cwd）。profile の buildDir トークン（`\` 形と `/` 形）を configure/build/run コマンド内で per-job 絶対パスへ置換（`Resolve-JobCommand`）。非 isolation profile は legacy 動作そのまま（共有 buildDir・workRoot cwd・トークン置換なし）。
  - status に jobBuild/jobRun 追加。
- **profiles.json 追加3件（76件・バックアップ済み）**: `unified-parallel`（unified 克隆＋jobIsolation＋runTimeoutMinutes=90＋`PS2X_R013_DUMP_DIR=%CD%\dump`＋`PS2X_PCSX2GS_CACHE=%CD%\gs_cache`＋ISO 絶対パス）、`parallel-selftest`（隔離・ lightweight）、`selftest-legacy`（非隔離・legacy 経路検証用）。
- **検証（すべて PASS）**:
  - **並行**: ptest_par_a/b（parallel-selftest）同時投入 → build 18:46:39-44/45・run 44-54/45-55 で**時間重複**（旧ゲートなら B は A 完了 ~54s まで待った）。隔離確認（jobBuild/jobRun 別ディレクトリ）。
  - **legacy 直列維持**: ptest_leg_a/b（selftest-legacy・同一 buildDir）同時投入 → A 18:47:38-53 完了後、B が 18:48:39 開始（gate 待ち・poll 60s）。単独 legacy ジョブも従来通り動作（workDir=共有 workRoot）。
  - **トークン置換実検**: stall_par_a/b の build.log で `cmake -S scratch/vendor_unified/PS2Recomp -B C:\Build\jobs\stall_par_<x>\build` を確認（per-job 置換・両ジョブ並行 configure 18:49:17/18）。
- **投入**: stall_par_a/b（unified-parallel・2並行・各90分・target 600000・負荷=2 run の GPU/CPU 共有・並行そのものが負荷のため追加負荷プロセスなし）。build は per-job フル LTCG（30〜60分見込）→ run。回収は wake-up 保険（+3h）＋r082 通知時に状況確認。
- **ソース同期**: SyncOnly 済み（vendor_unified 10ファイル・vendor/unified 8ファイル・ISO 変更不要）。Stage3a 計装含む。

### relay runner-only 改修＋stall_par 停止・再投入（2026-12-07 19:0x・ユーザー指示）

- **ユーザー指示**: (1) 「リモートランナーはビルドする必要性がないはず、今すぐ停止」（ビルドが前提ではないはず→停止）→ stall_par_a/b を `stop`（state=stopped・cl/cmake/link/msbuild 残存なし確認・+3h wake-up キャンセル）。(2) 「ランナーだけを実行できるように改修」→ run-only 経路。(3) 「**ビルドはもし必要なら一度のみ、並行でやってはならない**」（ビルドが必要になる場合は単一・逐次のみ）。
- **profiles 変更（検証＋share 反映済み・77件）**:
  - `unified-parallel` **削除**（per-job 並行 build はルール違反のため）。
  - `unified-runner-only` **追加**: runOnly＋jobIsolation・build/configure 定義なし・exe/ISO 絶対パス・`PS2X_R013_DUMP_DIR=%CD%\dump`・`PS2X_PCSX2GS_CACHE=%CD%\gs_cache`・90分・target 600000・sema/callback/state diag・heap guard 0・sched det。**buildDir フィールドなし**（下記バグ修正）。
  - `unified-buildonly` **追加**: build のみ（runCommand なし）・共有 buildDir・非 isolation → 同一 buildDir の legacy ジョブと直列（gate 競合）。**必要時の単一・逐次 build 経路**。
- **バグ検出・修正**: 初回投入 stall_ro_a/b が即 runExit=1。原因 = `Resolve-JobCommand` のトークン置換が runCommand 内の**絶対 exe パス中の buildDir トークン**も置換し `C:\Build\HokutoConvert\C:\Build\jobs\<slug>\build\...` の garbage パス化（「パスが見つかりません」）。**修正**: unified-runner-only から buildDir フィールド削除（トークン空 → 置換なし・guard 既有）。validator に「runner-only の buildDir 必須不在」検査追加。
- **再投入**: stall_ro_a2/b2（unified-runner-only・2並行・90分・target 600000・負荷=2 run の GPU/CPU 共有）→ 両方 **state=running** 確認（run.log の exe パス正・raylib 初期化まで到達・19:06:33 開始）。
- **運用ルール**: buildonly ジョブと runner-only run の重複投入禁止（exe ファイルロック: run 中に link 失敗）。build が必要になったら単一・逐次で buildonly → 完了後に runner-only 並行。
- **注意**: 現行 .114 exe は r077 期（Stage3a 計装前）。本 run は stall 再現＋r013 ダンプ（scheduler.txt）のみ。[sched-counters]/[ready-orphan] は取得不可。計装付き exe で再 run する場合は buildonly を一度だけ実施。
- **回収**: wake-up 保険 1h55m（stall_ro_a2/b2・90分上限＋余裕）。r082（local・target 800000）は通知で回収。

### 単一ビルドへの切り替え（2026-12-07 19:0x・ユーザー確認「並行のビルドは禁止だが一度する必要があるのでは」）

- **判断**: 計装データ（[sched-counters]/[ready-orphan]）を .114 で取得するには exe の単一ビルドが必要。旧 exe run は stall 再現＋r013 ダンプのみ。ユーザー指示「ビルドはもし必要なら一度のみ、並行でやってはならない」に従い単一逐次ビルドへ切替。
- **実施**: stall_ro_a2/b2（旧 exe・開始 ~2分）を `stop`（exe ファイルロック回避・runner 残存なし確認・回収 wake-up キャンセル）→ **stall_build_1**（unified-buildonly・単一・共有 buildDir・state=building 確認 19:09）を `background_build_remote.ps1 -Detached`（background_build.ps1 start で包み turn 非保持・watcher 通知付き）で投入。
- **保険**: wake-up 19:59 JST（wku_24ffabbf5001uiyZBqfAxT2ez5）— ビルド完了実確認（status＋build.log 末尾＋exe 更新日時）→ 完了済みなら runner-only 2並行 **stall_ro_a3/b3**（unified-runner-only・90分・target 600000・計装exe）投入＋回収 wake-up。bg-build-notify が先に来れば冗長（二重処理しない）。
- **順序ルール（恒久）**: 必要時のビルドは単一・逐次のみ（並行禁止）。buildonly ジョブと runner-only run の重複投入禁止（exe ロック）。build → 完了確認 → runner-only 並行 の順を崩さない。
- **ビルド完了・run 再投入（2026-12-07 19:4x）**: stall_build_1 完了実確認（state=done・buildExit=0・19:45:29・**exe 19:45 更新 58,836,992 bytes**・LNK4088 /FORCE 警告は既有構成）。旧 exe 回収 wake-up はキャンセル。**stall_ro_a3/b3**（unified-runner-only・2並行・90分・target 600000・計装exe）投入 → 両方 **state=running** 確認（19:46・runner 初期化済み）。回収 wake-up 100分（計装データ: [sched-counters]/[ready-orphan]/[sema-deadlock]＋dump scheduler.txt）。

### .114 低速の真因と GS バックエンド設定修正（2026-12-07 19:5x・ユーザー指摘「ビルド時の設定を誤っているのでは」）

- **症状**: .114 run が **~25-26 vblank/s**（local ~308/s の 1/12）。r077 も同速度（30分/45500）。
- **真因**: **run 環境変数に `PS2X_GS_BACKEND` が無く、CPU（ソフトウェア）GS バックエンドへフォールバックしていた**。根拠: (1) `ps2_runtime.cpp:308-312` の `tryInitializePcsx2GsBackend` は `PS2X_GS_BACKEND=pcsx2/gpu` 必須（不在で return false）。(2) .114 run.log に `[pcsx2gs-open-diag]` 行**皆無**（DLL 未ロード。local r083 は initialize_start/load_library_done あり）。(3) local `unified_line_run.ps1` は GS_BACKEND=pcsx2＋DLL＋resources＋AUTHORITATIVE を明示設定、relay profile（unified 系統）は未設定。(4) **r076/r077 も同一欠落**＝CPU GS で実行されていた。
- **ソース/ビルドは正常**: .114 の `scratch/vendor_unified` に Stage3a 計装あり（dumpSchedulerCounters 実検）。`pcsx2gs.dll` 存在（2026-12-04・2,763,776 bytes）。resources 存在（RES_OK）。exe ビルドも正常（19:45・計装入り）。→ ユーザー仮説は結果的に正当（実行設定の誤り）だが、ソースコピー/ビルドではなく **run 環境変数の欠落**。
- **修正（検証＋share 反映済み）**: `unified-runner-only` runCommand に `PS2X_GS_BACKEND=pcsx2`・`PS2X_GS_AUTHORITATIVE=1`・`PS2X_PCSX2GS_DLL`（絶対）・`PS2X_PCSX2GS_RESOURCES`（絶対）・`PS2X_PCSX2GS_VSYNC=0` を追加。validator に必須検査追加。
- **停止・片付け**: stall_ro_a3/b3 をユーザー指示で即時停止（runner 残存なし確認）。回収 wake-up キャンセル。
- **未処理（要判断）**: `unified` profile（build＋run）の runCommand も同じ GS 環境欠落のまま（r076/r077 系統・未変更）。修正するかはユーザー判断待ち。
- **再投入準備完了**: 修正済み profile で runner-only 2並行（GPU GS 期待速度 ~300/s なら 600000 は 90分内到達可）。**再投入はユーザー指示待ち**（r083 local は無影響で継続中）。

## r080/r081 wall 探索結果（2026-12-07 18:5x・local）

- **r080**（target 600000・Stage3a 計装exe）: **stall 再現 @ vblank 575986**（exit:0・30分58秒・elapsed 1851.72s）。シグネチャ: running_thread=0・ready_queues=none・thread1 **status=1(Ready) wait=0** pc=0x1027a8・thread2/3/4 Waiting sema4/9/10（r074 と同型）。**[sched-counters]: orphan_passes=0・remove=0**（idle パス 1,230,612 回で Ready-orphan 検出ゼロ）→ **r074/r080 の「Ready なのに queue 不在」は executor 側 invariant 違反ではなくダンプ側アーティファクト（stale snapshot＋ライブ queue 読み）である可能性が強い**。
- **r081**（wall 探索 target 800000・60分制限指示）: **stall @ vblank 115579**（exit:0・6分32秒・elapsed 388.7s・missing-target 4518 graceful）。**新シグネチャ**: running_thread=**1**（thread1 Running pc=0x102788）・ready_queues=**q4(1)=[3]**（thread3 Ready かつ queue 在）・thread2 Waiting sema4・thread4 Waiting sema10・thread1 の debug context pc=ra=0x28a1b4（meta.txt）。orphan_passes=0・remove=0。→ **executor が thread1 の guest 関数内で帰還せずディスパッチループに戻らない（guest spin 仮説）と整合**。r074/r080（running_thread=0）とは別型。
- **stall 停止点の推移（可変）**: r064=12445・r069=81198・r070=288256・r071=324642・r072=326826・r074=236826・r080=575986・r081=115579。
- **厳格解析は保留**: ユーザー指示「ストール調査はまだやらない、並行調査可能にする作業終了後」→ 並行調査基盤は完成（relay 並行対応済み）。.114 stall_par_a/b のデータ取得後に厳格解析規則で機構解析する。
- **r082**（wall 探索 target 800000・同条件）起動済み（pid=19512）。jump-in 連続進行の次点。
- **r082 結果**（2026-12-07 19:28・exit:0・37分13秒）: **stall @ vblank 684212**（現在最深・elapsed 2227.61s・missing-target 27185 graceful）。**シグネチャ: thread1 Dormant（status=5）pc=0x21bd70**・ready_queues=none・running_thread=0・thread2/3/4 Waiting sema4/9/10 — **r071/r072 系統（第4変異確認）**。orphan_passes=0・remove=0（invariant 維持・r080/r081 と同じ）。stall 停止点推移更新: …r080=575986・r081=115579・**r082=684212**。
- **r083**（wall 探索 target **1000000**・684k〜1M 領域探索・~54分見込・60分制限内）起動済み。jump-in 連続進行中。
- **r083 結果**（2026-12-07 20:0x・exit:0・37分7秒）: **stall @ vblank 684300** — r082（684212）と**ほぼ同一**（pc=0x21bd70 同一・enqueue=1133923 同一・missing-target 27185 同一）→ **~684.2k wall は再現性高**（2/2 run）。
- **wall 機構確定（jump-in 系統）**: `[EeScheduler:missing-target] thread=1 pc=0x21bd70 branch_pc=0x280f30 ra=0x280f38` → `Game thread returned` → **thread1 Dormant** → sema 4/9/10 未 signal → thread2/3/4 永久待ち＝デッドロック。r082 と同一機構（同 pc・同 counters）。
- **単点サイクル実施（0x21bd70）**: harvest（r083・3候補: 0x21bd70 wall / 0x1f9190 graceful 系統延期 / 0x1e1a70 NOT_INSTRUCTION_BOUNDARY＋KI-20261204-25 禁止・除外）→ audit（NOT_REGISTERED 期待・range/symbol 違反 0）→ 単点 apply（`APPLIED: 2 generated edits, 1 register lines`: part_009 case L97716＋label L98314＋table [290650]=sub_0021BBA0 L40559）→ 増分ビルド `r084_jumpin_21bd70_build`（pid 18176）→ 検証 run r084（target 1000000）へ進む。恒久 candidate `tools/analysis/r004/candidates/r004_candidates_jumpin_21bd70.txt`・候補状態表＋再適用一覧更新済み。
- **r084 build 完了**（2026-12-07 20:11・exit:0・2分0秒）: exe `scratch/build/PS2Recomp_unified_dev_noltcg_ninja/ps2xRuntime/ps2EntryRunner.exe` 20:11:14 更新（58,762,240 bytes）・part_009.cpp.obj 20:10:34 / unity_0_cxx.cxx.obj 20:09:41（source 20:09:08 編集後・登録反映を確認）・ack 済み。**検証 run `r084_jumpin_verify_run` 起動**（20:13・pid 17528・`unified_line_run.ps1 -Line main -TargetVblank 1000000 -Diag -SemaDiag -DumpDir scratch/r084_jumpin_verify`・~54分見込・60分制限内）。判定: 0x21bd70 missing=0・thread1 非 Dormant・684300 超到達。
- **.114 stall 調査再投入**（2026-12-07 20:14・ユーザー指示）: GS fix 入り `unified-runner-only` で speed_probe（pid 4660・20:14:52）＋ stall_probe_b（pid 13976・20:18:22）の 2 並行。速度計測: `[pcsx2gs-open-diag]` あり（GPU GS 稼働）・実測 **304.2 vblank/s**（60s サンプル 45700→64000）＝ local ~308/s 同等・CPU fallback（~25/s）から回復。600000 は ~33 分で到達見込み（90分制限内）。回収は wakeup 保険（2h・wku_2503a5d49001BgwafNR7wp7oih）。
- **.114 結果**（21:0x 回収）: **stall_probe_b 完了**（reason=target-vblank・vblank=600000・elapsed 2018.03s ≈ 297/s・exit:0）＝ GPU GS での健康 run。**speed_probe は host 側 silent hang**（log 20:18:23 以降 frozen・vblank~65400・dump/watchdog 皆無・プロセス生存（PID 6272）→ 90分 timeout で kill 待ちだったが **stop 済み**）。stall_probe_c（旧 exe・単独）を投入。host hang は r013 ストール検知（host ループ内・DMA/GIF カウンタのみ）では検知不能＝watchdog 実装の根拠。
- **r084 検証 run 結果**（20:5x・exit:0・2分38秒）: **stall @ vblank=46831**（elapsed 154.46s）— 684.2k wall に未到達で 0x21bd70 検証は未決。state hash 比較（r083 と）: 100..46800 **DETERMINISTIC**（fields_first_diff={}）→ 分岐は 46800〜46831・0x21bd70 は未到達（missing-target 0・r083 の初出 ~64400）→ **登録は inert・ストールは 0x21bd70 と無関係**。tick_ring: thread1 が **0x28a1b4 で 1920 ticks freeze**（vblank 46815・running=1 相当）→ 離脱 → 短時間動作 → 全thread sema parking。scheduler.txt: thread1 Waiting(sema5, ra=0x297d98=sub_00297D80 内・func_1027A0=syscall 0x44 WaitSema 経由)・thread2/3/4 Waiting(sema4/9/10)・ready=none・running=0。**r081 と同じ 0x28a1b4 chokepoint**（sub_0028A190 内 jal func_123790 呼び出し点・table[403563] 登録済み jump-in 点）。func_123790 自体は短関数（flag 0x30B110 → func_11EE00 → clear → func_124290）＝freeze は inline 呼びチェーン内奥（generated code は jal チェーンを単一 host call で inline 実行・published debug pc は invocation entry に固定）。
- **ストール解析用診断実装**（2026-12-07 21:0x・r085b_semadump_build・exit:0・exe 21:14:42・58,776,064 bytes・observation-only）:
  - `ee_scheduler.h`/`EeScheduler.cpp`: GuestThread += waitEnterCycle/waitEnterVblank/waitCount（blockCurrent で記録）・EeSemaphore += lastSignalCycle/lastSignalVblank/lastSignalerThreadId/signalCount（signalSemaphore で記録）・SemaSignalEvent を file scope へ移設＋eeCycle 追加・EeKernelSnapshot += semaSignalRing（64 events・chronological）。
  - `ps2_runtime.cpp`: scheduler.txt に thread waitAge/ sema lastSignal/ **sema_signal_ring** 節追加・tick_ring に running thread id 追加・**vblank freeze 検知**（DMA/GIF カウンタ非依存・3×sample threshold・reason=vblank-stall）・**host loop watchdog thread**（heartbeat 10s stale → log + watchdog.txt 最小ダンプ・host hang 検知）。
  - 新解析スクリプト `tools/analysis/r013_stall_report.py`: dump 分類（HOST_HANG/DORMANT_WALL/READY_ORPHAN/SEMA_PARKED/SPIN_SUSPECT）+ ring freeze 検出 + log 突合 + --compare モード。r084/r085 dump で検証済み。
- **r085 検証 run**（target 1000000・新 exe・21:15）: **stall @ vblank=12445**（36.6s・最浅停止点・r064 と同点）— 新診断の初データ録。解析: **SEMA_PARKED 変異** — thread1 が **sema 6634**（新規作成・signalCount=0・未 signal 一回）に **WaitSema（syscall 0x44）で block**（sub_001037D8@0x103878・a0=$s0=6634・wait 直後に func_102770 cleanup 呼びの「完了待ち→破棄」パターン・waitAge=184 cycles）。block 前: **0x28a1b4 freeze 17 samples**（vblank 12430・running=1）→ 離脱 → **sema 9（signal_sema・cb_vars gp-7DA0=9）を 88 cycle 間隔で 14 連発**（count=32 蓄積・consumer 不在）→ sema 6634 block。thread2 は sema 4 で starve（last signal thread1 @12429）・thread4 は sema 10（pump_sema）starve（@12433）・thread3 は **Running**（syscall return stub 0x1027a8・ra=0x29dc90・sema 7 を 2 signal）。IOP は idle（全 service active=0・rpc_servers=7）・produce==consume=4（ring empty）。**r081/r084/r085 共通: 0x28a1b4 invocation freeze の直後に main thread が未 signal sema に block → worker starve → vblank 停止**。
- **r085b FPS 計測**（target 20000・新 exe・ユーザー指示「フレームレートに大きな影響ないことを確認」）: **完走**（reason=target-vblank・20005・elapsed 67.47s・exit:0・**12445 を通過** → r085 run1 のストールは attractor でなく lottery）。平均 296.5/s（boot 込み）・boot 調整 (~4s) で steady ~315/s。旧 exe band: r084 303.2/s・r079 308/s・.114 297-310/s。**新 exe band 296-340/s ＝ 旧 exe と同等以上 → フレームレートへの大きな影響なし**。診断は observation-only（store 数 ns／frame budget ~3.3ms の 6 桁下・host loop 每 iteration relaxed atomic 1・watchdog は 2s sleep）。full-range A/B は stall lottery で不可だが退行は否定。
- **r086 wall verify**（target 1000000・新 exe・21:31・exit:0・39.7s）: **stall @ vblank=12445** — r085 run1 と同点 → **12445 は新 exe の attractor（lottery 2/3: r085 stall・r085b は 12445 通過→20005 完走・r086 stall）**。r013_stall_report.py 解析: **変異B** — thread1 **Running** pc=0x102778 ra=0x103888（func_102770 = syscall 0x41 **DeleteSema** の jr $ra 点・sub_001037D8@0x103880 の WaitSema 帰還直後・waitAge=294736 cycles）・**sema 6634 は不在**（WaitSema 帰還済み）・thread3 Waiting sema9（count=0 waiters=1・last signal thread1 @12430）・thread2 sema4 / thread4 sema10 starve の **waitAge が r085 とほぼ同一**（80.2M/61.0M vs 80.3M/61.1M cycles・同一 freeze timeline）。tick_ring: **0x28a1b4 freeze ×12 @12430（running=1）** → **0x1ce35c freeze ×5 @12445（running=1・0x1ce35c ∈ sub_001CE2D0・record manager 領域・sub_001CE6D0 record pool 計算の直前）**。missing-target 0・heap allocFail 0。
- **12445 stall 共通機構（変異A=r085 / 変異B=r086）**: thread1（prio 0・main）が **0x28a1b4 invocation（sub_0028A190 → jal func_123790 チェーン）で freeze** → **record manager（sub_001CE2D0@0x1ce35c）** → **sub_001037D8 の完了待ちシーケンス（WaitSema($s0) → DeleteSema）** に入る → thread1 の pump signal 停止（sema4 last @12429・sema9 @12430・sema10 @12432・全て thread1 送信）→ worker（thread2 sema4 / thread3 sema9 / thread4 sema10 pump）starve → vblank 停止 @12445。**循環依存仮説**: thread1 は worker 側の完了 sema を待ち（r085: sema 6634・signalCount=0・IOP idle・完了イベントが未到着）、worker は thread1 の pump sema を待つ。r085b（通過例）との差分は sema9 consumer の状態（r085: count=32 蓄積 / r086: count=0 waiters=1）で、 lottery 要素は host タイミング。
- **.114 stall_probe_c 回収**（21:45・旧 exe・単独）: **完走** — reason=target-vblank・vblank=600000・elapsed 1918.41s ≈ **312.8/s**・exit:0（21:40:38）。**speed_probe の「silent hang」再解釈**: 旧 exe に watchdog / stall 検知が無い host は、guest stall と host hang を区別できない — log が vblank ~65400 で凍結し dump 無しという speed_probe の状態は **guest stall の抽選**である可能性がhost hang より高い（新 exe の vblank-stall 検知 + watchdog で識別可能）。**.114 probe 総合**: b 完走 @297/s・c 完走 @312.8/s・speed_probe ~65400 で停止 → .114 は旧 exe でおおむね健康（stall 抽選 1/3・local の 12445 attractor は local 側で顕著）。22:03 wakeup は不要となり cancel（early 回収）。
- **リクエスト完了機構の静的トレース確立**（generated コード読解・Ghidra 不要分）: **sub_001037D8 = 「リクエスト投稿＋完了待ち＋クリーンアップ」ヘルパ** — ① CreateSema(0x40, func_102760) → **$s0 = sema id**（emulator は id を $v0 で返す・Sync.cpp:360 が ee_sema_t を $sp struct から読み init は実質 0）② func_10E4E0(0) = index 計算（0x8CA00000 stride multu）③ func_10E690(handle, **callback=sub_00103A18**, sema) = リクエスト組み立て: slot entry{+4=$s1, +0xC=callback} → **func_10E2A8($s1, sema, 0xFE630, entry)** = slot 検証（handle=index<<10|10-bit check・64-byte entry・global manager **0x2C61C0**・+0x1C=現行 descriptor）＋ sema 登録 → **func_10DE50($s1)** = 同一 slot table の第二操作（enqueue/状態遷移）→ packed handle 返す ④ WaitSema($s0) ⑤ 成功時 DeleteSema($s0) → return 0（func_10E690 失敗時 0x103868 で DeleteSema クリーンアップ）。
- **callback sub_00103A18 = jal func_102790($a0=$a3) → syscall -0x43 = iSignalSema**（Dispatcher.cpp:168 `case -0x43: iSignalSema`・**実装済み**・SignalSema の IOP 側 variant）→ sync → ei → return 0。signalSemaphoreImpl は interruptSafe bool によらず `EeScheduler &ee = scheduler(...)` → **iSignalSema(-0x43) は WaitSema(0x44) と同一 EE sema space に signal**（space 不一致仮説は否定）。callback は**登録済 jump-in 点**（table[3716]=0x103a18 / table[3720]=0x103a28）— 未登録飛び先ではない。**[訂正]** 前回エントリの「-0x43 未実装→TODO log+ignore」は誤り（-0x43 は iSignalSema・実装済み）。「TODO 無し→callback 未呼出」の推論は無効 — ただし r085 sema 6634 signalCount=0 は**一度も signal されていない**ことの直接証拠。
- **diagnostic gap**: main-sema-diag の create-params は **id≤16 のみ記録** → sema 6634 は未記録（将来の計装で拡張か SignalSema/CreateSema 呼び出し site 計装を検討・observation-only）。
- **未確定**: slot table（0x2C61C0 manager）の **consumer 身元** — starved worker（thread2/3/4・sema4/9/10）か IOP（r085 は idle）か。worker が consumer なら循環依存成立（thread1 は完了待ち・worker は thread1 pump 待ち）。0x28a1b4 chain（sub_0028A190→func_123790）→ record manager（0x1ce35c/sub_001CE2D0）→ sub_001037D8 の接続は ring 順行から強く示唆されるが **call stack 未証明**。
- **createSemaphore id 割り当て**: `allocatePositiveId(m_nextSemaphoreId, ...)` = **sequential**（EeScheduler.cpp:1443）→ sema 6634 存在 = 6633 個作成済み → **完了 sema は id 範囲でゲート不可** → 計装は **caller ra ベース**（sub_001037D8 の CreateSema 呼出 ra=0x103828）が必要。
- **既存 sema diag のカバー範囲**: mainSemaDiagWatchId = **`id==4||9||10` のみ**（Sync.cpp:125）→ 完了 sema（6634 等）は**カバー外** → 新規 observation-only 計装（`PS2X_COMPLETION_SEMA_DIAG`・ra==0x103828 で生成された sema を追跡し create/signal/wait/delete を記録）が必要。
- **func_123790 チェーン = allocator/record cleanup**（リクエスト投稿ではない）: sub_00123790 = flag[0x30B110] 確認 → func_11EE00（pointer 検証/free・sltu 範囲チェック）→ flag clear → func_124290(0x30B114)（条件付き free: *[s0+0x20] 非 null なら func_11EE00・+0x20 clear）→ func_11EB30(0x30B110, 0x48)。0x28a1b4 freeze は cleanup/flush 処理。
- **consumer の手がかり**: func_10E2A8/func_10DE50 は func_10E690（producer）＋自己再入（0x10E3F8/0x10DF1C）から呼ばれる。0x2C61C0 読取はアクセッサ sub_0010DB08/DB58 のみ。**consumer の callback 呼出は間接（slot entry +0xC）で静的特定不可**。thread3（r085 ra=0x29dc90 / r086 ra=0x29db1c ∈ SignalSema cluster 0x2994-0x29DC）が consumer/processor の候補。
- **完了 sema 計装による実測確定**（r087_completion_sema_run・`PS2X_COMPLETION_SEMA_DIAG`・observation-only 計装 Sync.cpp 6 箇所・ra∈[0x1037d8,0x1038a0] で生成 sema を追跡）: 健全通過 run で **16,302 生命周期完全捕捉**（create→wait→signal→delete）。**signal 経路 100% 確定**: 全 16,302 signal が `ra=0x103a28`（= callback sub_00103A18 内 `jal func_102790` 帰還）+ `interruptSafe=1`（iSignalSema）+ **`thread=-1`**（EE guest thread 外コンテキスト）。**guest thread からの直接 SignalSema(0x42) は皆無**。create: ra=0x103828・init=0・max=1・thread=1 / wait: ra=0x103880・thread=1 / delete: ra=0x103888・thread=1。
- **signaler 結論**: 完了 sema $s0 の唯一 signaler = **callback sub_00103A18 → iSignalSema(-0x43)**、実行コンテキスト **thread=-1（EE guest thread 外 = 割り込み/IOP 側・callback 末尾の sync+ei が割り込みハンドラ特徴）**。**consumer は IOP/host 割り込み側であり EE worker ではない** → 従来の「循環依存（thread1 ↔ EE worker pump）」仮説は**訂正**: 完了待ち依存は thread1(EE) ↔ IOP 側。EE worker starvation（r085/r086・sema4/9/10）は thread1 block 併走症状（pump 停止）であって完了 sema の依存元ではない。
- **signal されなかった理由（stall/r085 sema 6634・signalCount=0）**: callback 未実行 → IOP/割り込み側が完了割込み raise せず。r085 IOP idle（全 service active=0・rpc_servers=7）→ リクエストが IOP に delivery されなかったか IOP が処理しなかったか。**より深い原因（IOP 側が完了を raise しない理由）は未確定 = 追跡項目**（IOP 側 slot delivery / RPC handler トレースが必要）。
- **計装 cap**: 65536 行上限が vblank ~29761 で枯渇（request レート ~1.5/vblank）→ 以降の stall 時 completion sema は未記録。r087 run は **12445 通過**（lottery 通過）・29761 時点も継続中（background・684300 wall=0x21bd70 検証に到達 or 46831 stall の可能性）。stall dump（scheduler.txt）は completion-sema cap とは無関係に書かれる。
- **dispatch 候補の検証（sub_0010DB08/DB58）= 外れ**: 0x28a1b4 freeze 関数 sub_0028A190 の内部（0x28A520/0x28A568）が呼ぶ sub_0010DB58 は **MMIO 0x10001000 = EE Timer2**（kEeTimerBases={0x10000000,0x10000800,0x10001000,0x10001800}・ps2_memory.cpp:165）+ slot manager 0x2C61C0 を読むが、本体は **packed 演算**（Timer2 count | (slot+1)<<16 をシフト結合 → func_10C9F0）で **device dispatch ではない**。consumer/dispatcher は sub_0010DB58 ではない。
- **「i」接頭辞の訂正**: iSignalSema の「i」= **interrupt-safe**（割り込みコンテキストから呼べる SignalSema・signalSemaphoreImpl の interruptSafe=true）。**IOP を意味しない**。callback sub_00103A18 は割り込み文脈（thread=-1・sync+ei）で走るが、**割込みの発生源（GS DMA 完了 / IOP RPC / デバイス）は未確定**。前回「consumer は IOP」は言い過ぎ — 正確には「thread=-1 の割り込み/ホスト側コンテキスト」。
- **r087 run 進捗**: **12445 通過**（健全・completion sema 16302 捕捉後 cap 枯渇）→ vblank 163500+ まで健全進行中（state-hash 出力・background 継続・684300 wall=0x21bd70 検証へ）。**一時的 missing-target スピン**: vblank ~116809 で thread1 が `0x1e1f10/0x1e1f20`（word=0x3e00008=`jr $ra`・未登録・ra=0x1d570c/0x1d575c）を `[missing-target:graceful-return]` flood — **sub_001D5720 の `0x1d5754: jalr $a0` 由来の未登録 stub spin**（既知候補 0x1e2150/0x1e2160・sub_001E20C0 と同系統・r004-dispatch-candidate-loop.md:249-250）。**脱出済み**（run は 163500 へ継続・恒久 blocker ではない）。
- **root cause 残 gap**: 完了割込みが stall 時 raise されない理由 **未確定**。consumer（callback 呼出側）は間接（slot entry +0xC・thread=-1 割り込み文脈）で静的特定困難。stall 時 DMA/GIF frozen（r085）→ request が GS DMA/レンダー転送なら完了=GS 割込みだが、GS raster 律速は lottery 説明できない（r085b/r087 は通過）。**要: 割込み発生源 / request 種別の特定**（consumer 側 or 割込み dispatch 側の計装、または IOP/GS 側深掘り）。
- **次回**: (1) r087 run 回収（wall 検証 or stall・background 通知待ち）。(2) 完了割込みの発生源特定 — request 種別（slot entry 内容 / GS DMA 関連か IOP RPC か）と割込み dispatch 経路の計装または深掘り。(3) root cause 確定後、改修要否を判断（改修案は指示あるまで出さない）。

## r087 stall dump 解析：完了割込みは stall 前まで発火済み・thread1 READY_ORPHAN が主機構（2026-12-07 22:2x・オフライン解析・新規 run なし）

**解析対象**: `scratch/runs/r087_completion_sema`（stall @319549・r013_stall_report.py 分類: **READY_ORPHAN + RING_FREEZE**）。

- **完了割込みは stall 前まで正常発火済み**: sema_signal_ring に **完了 sema（ID 177330→177339・vblank 毎 +1）が thread=-1（割込み文脈）で毎 vblank signal**（319529〜319547）。→ 完了割込み機構は動作済み・signaler=割込み文脈（thread=-1）を再確認（§完了 sema 計装 16302/16302 と整合）。
- **stall 時点（319549）で完了 sema サイクル停止**: ring 末尾は `sema5（signaler=-1）` のみ — 完了 sema（17734x）+ sema4/6/3 の signal 消滅。DMA/GIF frozen（dma=gif=174268・gs_write=0・vif=0）。host loop は tick 進行（21 samples ×120 ticks）だが vblank 不動・running_thread=0・pc=0x123548。
- **thread1（main・entry=0x100008）READY_ORPHAN**: status=1（Ready）だが ready_queues=none・running_thread=0・idle_no_ready=682927・waitAge=7057287（enterVblank=319547）。scheduler が thread1 を ready queue が見つからず実行不能 → main loop 停止。thread2/3/4 全員 Waiting（sema4/9/10・count=0・waiters=1）。
- **再枠組み**: r087 の stall は「完了割込みが raise されない」では**ない** — 完了割込みは stall 前まで毎 vblank 発火していた。**thread1（request 投稿元・完了 sema 計装の create/wait/delete 全て thread=1）が READY_ORPHAN → request 投稿停止 → 完了割込みも自然停止（副次効果）**。root cause は thread1 の停止であって完了割込み機構ではない。
- **Stage 3(a) artifact 仮説との関係**: thread1 READY_ORPHAN は r074/r080 と同一シグネチャ（Ready なのに未スケジュール）。Stage 3(a)（§r080）は orphan_passes=0（idle パス 1.2M 回で検出ゼロ）→「ダンプ側アーティファクト（stale snapshot＋ライブ queue 読み）である可能性が強い」と結論。r087 も orphan_passes=0・remove=0。→ thread1 の stall 時点の真 state/機構は**不確か**（dump は Ready-orphan 示すが stale snapshot artifact の可能性）。真の stall 機構（thread1 がなぜ request 投稿を停止したか）は未確定。
- **request 種別は dump から不可**: gp_watch request 変数全 0x0（gp788C scene_init/gp7888 status/gp78A0 timer16/gp78A4 mode）・req_ptr 398e78=0x2f9950。request 種別（GS DMA 関連か IOP RPC か）は dump から特定不可 → 計装必要。
- missing-target=15029: 0x1e1a70 ×6015（KI-20261204-25 禁止 gracefully-return）・0x1e1f10/0x1e1f20 ×4500（sub_001D5720 jalr spin 系統・脱出済み）。

**結論**: 完了割込みは stall 前まで発火済み（機構健全・signaler=割込み文脈確認）。stall の主機構は thread1 READY_ORPHAN（request 投稿停止 → 完了割込み停止は副次効果）。thread1 READY_ORPHAN は r074/r080 同一シグネチャで Stage 3(a) artifact 仮説が适用（orphan_passes=0）→ thread1 の真機構は不確か。

**次回（中断 — コントローラ実機テスト優先・ユーザー指示 2026-12-07 22:2x）**: 計装が必要: (a) completion sema cap 65536 の引き上げ/リング化（~29761 で枯渇・stall 時点未記録）→ stall 時点まで追跡。(b) request 種別/slot entry 内容の log（GS DMA 関連か IOP RPC か）。(c) thread1 READY_ORPHAN の真偽確定（executor 側 ready queue 状態 vs ダンプ snapshot タイミング）。ビルドは background_build.ps1・run は正典 unified_line_run.ps1 -Line main（-TargetVblank 1000000・-SemaDiag 等）・通知で回収。

## ラウンド2 フリーズ：missing-target 0x23f2e0 → makeDormant で main thread 殺菌（2026-12-07 23:2x・launcher_20261207_232506 回収・新規 failure mode）

**経緯**: ユーザー arcade モードプレイ（診断5項目すべて ON）。報告「ラウンド2に入るタイミングでフリーズ」＋「アーケードモードでコントローラ操作が敵側にも適用される」（敵側は別issue・§末）。capture `scratch/runs/launcher_20261207_232506`（r013 stall 検出 @vblank 9530・elapsed 161s・dump 10ファイル）。

**root cause（確定）**: main thread thread1（entry=0x100008）が pc=0x23f2e0 の missing-target で scheduler の makeDormant により殺された。
- 機構: sub_00280D00 内 0x280dcc の `JALR $v1`（間接関数ポインタ呼出・a0=record(s1=0x1e51440)・a1=-1）→ target **0x23f2e0**。dispatchGuestBranch が checkpointDue（ps2_runtime.cpp:1868）で false 返す（**guest-branch log なし**）→ native code が scheduler へ return → hasFunction(0x23f2e0)=false → missing-target（EeScheduler.cpp:743）。graceful-return は 0x23f2e0 の word=0x00A0102D(daddu) ≠ 0x03E00008(jr $ra) のため不适用 → 従来どおり **makeDormant**（EeScheduler.cpp:868）→ thread1 **Dormant(status=5)**。
- 0x23f2e0 = sub_0023D960（0x23d960-0x23f5d0）の**途中**・`daddu $v0,$a1,$zero`・未登録（register_functions は 0x23d960/0x23d970/0x23db10 等の entry を持つが 0x23f2e0 は無し）・case/label 共なし。
- 後続: thread1 Dormant → worker 2-4 が sema4/9/10（count=0・waiters=1）で永久待機 → DMA/GIF frozen（6240）→ host は tick 継続 → r013 stall 検出 vblank 9530 → dump → shutdown。
- timeline（tick_ring）: 健康最終 vblank 7024（pc=0x1cd090・dma=6203）→ **7143 以降 frozen**（pc=0x23f2e0・ra=0x280dd4・dma=6240・running=0）。ctx hash 0xf61c0344e5256bed(7000)→0x218f285e8b990b8a(7100以降 constant)。sp[32]=0x1cd550（sub_00280D00 の caller 0x1cd548 の戻り地址）で call chain 確認。
- **新規 failure mode**: r087 の READY_ORPHAN（thread1 Ready だが未スケジュール）とは別。今回は scheduler が thread1 を能動的に殺す。
- 同一 JALR（0x280dcc）は previously target 0x225440（jr $ra stub → graceful-return・無害・vblank 4045-4075 で31回）。ラウンド2 移行で v1 が 0x23f2e0 に変化した。

**0x23f2e0 = 既知 static candidate・今回が初の runtime 確認**:
- `scratch/r004_candidates_static_pointer*.txt`: `0x23f2e0 registered=False range=0x23D960-0x23F5D0 code_loc=True func_start=False case=False label=False verdict=REGISTER_BLOCK_ENTRY source=static_pointer_scan confirmed_by_runtime_target=False`。
- 本 freeze = confirmed_by_runtime_target=False の初 runtime 確認（優先順位: runtime 証拠が最強）。
- 修正方針: R004 process で 0x23f2e0 を block entry 登録（1件→増分ビルド→検証 run）。**留意**: case=False/label=False — case label 無しで dispatch が成立するか（mid-function entry の登録機構が対応するか）要確認。

**敵側入力（arcade モード）— root cause 特定・修正実装済み（2026-12-08・次section参照）**:
- 従来「padread は port=0 のみ（128回）」は**診断 cap artifact**（logRead 128行 cap＋グローバル m_lastBtns 変化追跡・read counter が vblank 2998 で 6171 に達し以降 log 停止）。ゲームが port 1 を読まない証拠ではない。
- **root cause（特定）**: `PSPadBackend::readState(port, slot, ...)`（ps2_pad.cpp:284）が port/slot を**無視** → `readController(...)`（port 引数なし）が全 port に同一の選択済みデバイス（DualSense Edge）を返す。ゲームは P1（port 0）と P2（port 1）の両方を読み → 両方同一コントローラ → **P2 が P1 入力ミラー**（arcade で敵側が AI ではなく pad 入力で動く）。
- ユーザー承認 **案A（port→controller マッピング）**: port 0→主デバイス・port 1→secondary（無ければ disconnected）。実装済み — 詳細は次section「入力ミラーリング修正」。

## ラウンド2 フリーズ修正（0x23f2e0 登録）＋入力ミラーリング修正（per-port pad）— 実装・ビルド検証（2026-12-08）

**経緯**: ユーザー実機プレイ（2026-12-07 23:xx arcade・診断5項目すべて ON）で2件報告: (1) ラウンド2移行フリーズ、(2) コントローラ入力が 1P・2P 両方に反映（敵側ミラー）。両方とも root cause 特定済み（前section）。ユーザーが修正を承認（freeze: 0x23f2e0 block entry 登録 / 入力: 案A port→controller マッピング）＋「のち問題なければ同期実施」と指示。

### freeze 修正: 0x23f2e0 block entry 登録（実装済み・runtime 検証はユーザープレイ待ち）

- **分類**: 未登録 target への遷移停止点（self-jump spin ではない）。実関数 sub_0023D960 の内部地点（先頭ワード 0x00A0102D `daddu $v0,$a1,$zero` ≠ `jr $ra`・graceful 非該当）/ `jalr $v1`（0x280dcc・間接関数ポインタ呼出・a0=record s1=0x1e51440・a1=-1）経由到達。
- **candidate**: `scratch/r004_candidates_0x23f2e0_single.txt`（1件・verdict=REGISTER_BLOCK_ENTRY・confirmed_by_runtime_target=True）。本 static candidate の初の runtime 確認（従来 False）。
- **apply**: dry-run（part_010 +2 edits / register +1 line / prototypes 0・他16 part は SKIP「no instruction comment」）→ `--apply`: `APPLIED: 2 generated edits, 1 register lines, 0 prototypes`。
  - `ps2_recompiled_functions_part_010.cpp`: `case 0x23f2e0u: goto label_23f2e0;`（L128625・sub_0023D960 switch 内）＋ `label_23f2e0:`（L136814・命令直前）。
  - `register_functions.cpp`: `g_ps2RecompiledFunctionTable[326838] = sub_0023D960_0x23d960; // 0x23f2e0`（L46487・index=(0x23f2e0-0x100008)/4=326838 ✓）。
  - 前section の留意「case=False/label=False — case label 無しで dispatch が成立するか」→ **解消**: apply ツールの標準 mid-function block entry 登録が case+label を挿入（同関数の既存 0x23db10/0x23d970 と同一機構）。
- **ビルド**: ninja dev LTO OFF 増分（`tools/analysis/r004/ninja_main_dev_noltcg.ps1 -Mode build -Target ps2EntryRunner`・background_process monitor）。exit:0・全7ステップエラーなし（ps2_pad.cpp / ps2_hid_pad_backend.cpp / ps2_runtime.lib / unity_0_cxx（register_functions）/ part_010 / link）。**exe 更新 58,779,648 bytes @ 2026-12-08 00:11:30**（修正前 58,778,624 bytes @ 2026-12-07 21:59:55・+1,024 bytes = freeze 修正＋入力修正込み）。
- **smoke run**（`PS2X_PAD_READ_DIAG=1`・local runner・25s cap・停止・競合インスタンスなし確認済み）: **boot 健全**（ELF entry 0x100008・IOP IRX 読込・HK_I.IDX/HK_B.BIN データ検索・raylib/windowed 初期化・crash/exception なし）。per-port pad backend 初期化: `[pad-hid] status=init initialized=1` → `status=select port=0 instance=0 vidpid=054C:0DF2 name="DualSense Edge Wireless Controller" source=fallback` → `status=poll port=0 ... btns=0xffff`・`[padread] vblank=0 port=0 slot=0 source=hid`。
- **未検証（ユーザープレイ必須）**: freeze 解消の確認にはラウンド2（freeze 点 vblank ~9530 / ~161s）到達が必要。smoke run は vblank=0（タイトル/データ読込）のみ到達・ラウンド2 未到達。**ユーザープレイ通し検証待ち**。

### 入力ミラーリング修正: per-port pad（案A・実装済み・実測待ち）

- **root cause（特定・前section参照）**: readState が port を無視 → readController が全 port に同一デバイスを返す → P2 が P1 ミラー。
- **修正（案A・port→controller マッピング・低リスク）**:
  - `ps2_hid_pad_backend.h` / `.cpp`: `readController` に `int port` 第1引数追加。backend struct を **per-port 状態**へ変更（`SDL_GameController *controllers[kPortCount=2]` / `int selectedInstanceByPort[2]` / `std::string selectionSourceByPort[2]`・旧単一 `controller`/`selectedInstance`/`selectionSource` 削除）。
  - 選択: **port 0** → VID:PID/INDEX/fallback（既存 Backlog 3 選択は不変）。**port ≥1** → port 0 のデバイスと異なる最初の game-controller instance（gameInstances を列挙順に走査・無ければ `selected=-1` → disconnected）。`selected` は毎呼び再計算 → 読取順序に関わらず exclusion 正しく動作。
  - `ps2_pad.cpp` readState: `port` を渡す。**port>0 で readController 失敗（該当コントローラ無し）のとき `source="disconnected"`（idle/disconnected・btns=0xFFFF）とし raylib gamepad/keyboard 経路へフォールスルーしない**（同経路は P1 と同一ホストデバイスを IsGamepadAvailable/IsGamepadButtonDown で読みミラーを再導入するため）。port 0 失敗時は raylib keyboard フォールバック維持（従来挙動）。
  - デストラクタは全 port ハンドルを close。防御的 port guard 追加（`port < 0 || port >= kPortCount` → identity="bad-port" return false）。
  - 設計境界: 「disconnected」報告は idle analog report（data[0]=0x01・btns=0xFFFF）。これでゲームが「P2 コントローラ無し」と判定し AI へ切り替えるかは未検証 — 敵が idle のまま AI にならない場合は接続信号（scePadGetState の port-open 基準判定 → コントローラ存在基準）の補強要。
- **ビルド**: 上記同一ビルド（exit:0・exe 58,779,648 bytes @ 00:11:30）。
- **smoke 検証**: per-port 選択動作確認（`status=select port=0 instance=0 ... source=fallback`・poll log の port=0）。**port 1 の挙動（1台構成で disconnected）は smoke 未観測** — ゲームはタイトルで port 0 のみ読込・P2 読込は 2P/arcade 実測 required。
- **未検証（ユーザー実測必須）**: (a) arcade 敵が AI へ戻る（P2 disconnected・ミラーなし）。(b) 2P モード入力ミラーなし（2台構成で port 1→secondary）。(c) 「disconnected」（idle 報告）で AI 判定が成立するか。

### 状態と次step

- 両修正: **実装＋ビルド成功（exe 58,779,648 bytes @ 00:11:30）＋smoke 検証済み（boot 健全 / port 0 pad 初始化動作確認）**。
- **ユーザー実測検証待ち**: (1) ラウンド2 freeze 解消（~vblank 9530+ へのプレイ通し）。(2) 入力ミラーリング解消（2P/arcade・敵 AI 復帰・P2 ミラーなし）。
- **同期待ち**: ユーザー確認後に scratch/vendor_unified → vendor/unified ＋ commit。同期前分岐チェック（`tools/analysis/check_scratch_vendor_divergence.py`）は前回 9 ファイル報告 → 今ラウンド変更（ps2_hid_pad_backend.h/.cpp・ps2_pad.cpp・part_010.cpp・register_functions.cpp 等）で増える見込み。
- r087 READY_ORPHAN 調査 / sema デッドロック（本体1/3）は中断維持（今ラウンド修正と無関係・0x23f2e0 は missing-target 系統の jump-in 登録）。
- 0x1e1a70 静的再投入は引き続き禁止（KI-20261204-25）。

## ユーザー実測フィードバック第2ラウンド（2026-12-08 00:2x）— IOP port routing 修正＋0x224ed0 登録（必殺技フリーズ）

**ユーザー実測結果（`scratch/runs/launcher_20261208_001910`・00:19 capture・exe 00:11:30 = EE per-port 修正版）**:
1. ラウンド切り替えフリーズ: **解消** ✓（0x23f2e0 登録有効）。
2. P2 入力: **依旧ミラー** ✗ — EE 側修正では不足。
3. 新規: **特定の必殺技後にフリーズ** — capture `pc=0x224ed0 ra=0x280f38`（vblank 10294・elapsed 174s・dma=gif=6841 凍結・gs_write=0）。

### P2 ミラー継続の root cause: IOP SIO2 port ハードコード（特定・修正実装済み）

- **EE 側修正は正しく作用的だがバイパスされた**: 新規 smoke run でゲームが EE scePadRead 経由 port 1 を読み `source=disconnected btns=0xffff` を取得することを確認（`[padread] vblank=0 port=1 slot=0 source=disconnected read=512`）→ EE 経路の port 1 は disconnect 済み。だがユーザー実測では P2 入力は継続 → **P2 入力は EE scePadRead(1) ではなく IOP SIO2 ポーリング経路（入力線作業: sio2man が SIO2 で pad を poll → RPC 配送 → EE）経由**。
- **root cause**: `iop_sio2.cpp` の `IopDualShock2::transfer` → `pollData()` が `m_host->readPadState(0u, ...)` と **port 0 ハードコード**。IOP SIO2 の pad ポーリングが port 1 poll に対し port 0 のコントローラを返答 → P2 が IOP 配送経由で P1 ミラー。`IopSio2` は `m_port`（`command & 1u`・line 323）を持つが `IopDualShock2` へ渡していなかった。
- **修正（実装済み・port  thru-put）**:
  - `iop_sio2.h`: `transfer(...)` に `uint32_t port` 第4引数追加。
  - `iop_sio2.cpp`: caller `m_pad.transfer(m_fifoIn, m_fifoOut, m_callerPc, m_port)`（L415）/ 定義 signature に port（L464）/ `pollData = [this, port]()`（L472）/ `readPadState(port, buttons, analogOut)`（L483・旧 `0u`）。
  - 挙動: port 0 poll → 主デバイス（不変・P1 正常）。port 1 poll → per-port readState（第2コントローラ無ければ disconnected/idle・ミラーなし）。
- **境界（未検証・要ユーザー実測）**: 修正後 port 1 は「connected だが idle」（有効 DS2 応答・`m_recv1 |= kRecvNoDevicesMissing` は無条件 line 410 のまま）。ゲームが P2 存在を recv1 の missing bit（0x2D000=port1 missing）で判定し、arcade 敵が AI ではなく idle（動かない）になる場合は **recv1 missing bit＋ホスト側 controller-presence クエリ（`hasPad(port)`）補強**が follow-up。

### 必殺技フリーズ修正: 0x224ed0 block entry 登録（実装済み・runtime 検証待ち）

- **分類**: 未登録 target への遷移停止点。`jalr $v0`（0x280f30・ra=0x280f38・a0=record 0x1e51440）→ **0x224ed0**（sub_00224BA0 の途中・先頭ワード 0xac800084 `sw $zero,0x84($a0)` ≠ `jr $ra` → graceful 非該当 → makeDormant）。
- **同一 caller 系統**: 同じ `jalr $v0`（0x280f30）が複数 target に到達: 0x1f9190 / 0x225100（両方 `jr $ra` stub → graceful・無害）/ **0x225210（§13 r039 停止点・未登録）** / **0x224ed0（今回）**。0x23f2e0（ラウンド2 freeze）は別 caller（0x280dcc `jalr $v1`）だが同一 record callback パターン。
- **candidate**: 0x224ed0 と 0x225210 は同一関数 range **0x224BA0-0x225490** の既知 static candidate（REGISTER_BLOCK_ENTRY・func_start=False・confirmed_by_runtime_target は従来 False・今回 0x224ed0 が本 capture で runtime 確認）。
- **apply**: 単件 `scratch/r004_candidates_0x224ed0_single.txt` → dry-run（part_010 +2 / register +1 / prototypes 0）→ `APPLIED: 2 generated edits, 1 register lines`。
  - `part_010.cpp`: `case 0x224ed0u: goto label_224ed0`（L21）＋ `label_224ed0:`（L1155・命令直前）。
  - `register_functions.cpp`: `g_ps2RecompiledFunctionTable[299954] = sub_00224BA0_0x224ba0; // 0x224ed0`（L42496・index=(0x224ed0-0x100008)/4=299954 ✓）。
- **「1件ずつ」ルール遵守**: 0x225210（§13・同一関数・r039 で runtime 確認済み）は**併せて登録しない**。ユーザーが 0x225210 freeze を踏ら next サイクルで登録。
- **ビルド**: ninja dev LTO OFF 増分・exit:0・23ステップ（ps2xIOP ライブラリ全再コンパイル＝iop_sio2.h ヘッダ変更波及＋unity_0＋part_010＋link）。**exe 更新 58,780,672 bytes @ 2026-12-08 00:30:18**（修正前 58,779,648 @ 00:11:30・+1,024 bytes）。
- **smoke run**: boot 健全（ELF/IOP/データ読込・crash なし）・`[pad-hid] status=select port=0` 正常・**`[padread] port=1 source=disconnected` 確認**（EE per-port 修正有効・ゲームが P2 を読んでいる証拠）。

### 状態（ユーザー実測待ち）

- **今ラウンド修正**: IOP port routing（P2 ミラー）＋ 0x224ed0 登録（必殺技フリーズ）— 両方実装＋ビルド成功＋smoke 検証済み。
- **ユーザー実測で確認したいこと**: (1) 必殺技後フリーズ解消。(2) P2 入力ミラーなし（arcade 敵 AI 復帰・2P は単体コントローラで idle）。(3) arcade 敵が idle のまま AI にならない場合 → recv1 missing bit 補強（上記境界参照）。(4) 0x225210 freeze 踏んだ場合 → 次サイクル登録。
- **同期待ち**: ユーザー確認後に scratch/vendor_unified → vendor/unified ＋ commit（分岐ファイル増: iop_sio2.h/.cpp・part_010.cpp・register_functions.cpp 等追加）。

### 追加: 0x224e50 登録（必殺技フリーズ第2停止点・2026-12-08 00:3x・ユーザー実測フィードバック第3ラウンド）

ユーザー実測（`scratch/runs/launcher_20261208_003306`）: **2P 入力解消 ✓** / 必殺技は依然フリーズするが**タイミングが後退** — 0x224ed0 登録でその stage を通過し、次の未登録点 **0x224e50**（sub_00224BA0 途中・`lw $a1,0x74($a0)`・`jalr $v0`@0x280f30・ra=0x280f38・vblank 4241・elapsed 71s）で makeDormant。同一 jalr $v0 系統で 0x1f9190/0x225100/0x224ec0（`jr $ra` stub・graceful・無害）も確認。

- **sub_00224BA0（0x224BA0-0x225490）は 21 候補クラスタ**: 必殺技が stage ごとに `jalr $v0` で複数の内部 handler 点を呼ぶ。`jr $ra` stub は graceful で無害；非 stub 点（0x224ed0→0x224e50→…）は未登録だと makeDormant でフリーズ。
- **0x224e50 登録（単件サイクル）**: `scratch/r004_candidates_0x224e50_single.txt`（confirmed_by_runtime_target=True・本 capture で runtime 確認）→ apply `APPLIED: 2 generated edits, 1 register lines`。part_010 `case 0x224e50u`（L21）/`label_224e50`（L973）＋ register `table[299922]=sub_00224BA0`（index=(0x224e50-0x100008)/4=299922 ✓）。
- **ビルド**: ninja 増分 exit:0（unity_0＋part_010＋link・4ステップ）。**exe 58,780,672 B @ 2026-12-08 00:37:57**（サイズ同一＝register テーブルは固定長配列・追加 case/label はアライメント内）。smoke: boot 健全（`[padread] port=1 source=disconnected` 確認・crash なし）。
- **ルール遵守**: 非 return-stub 候補は「1件ずつ」で単点登録（一括登録禁止・return-stub 例外は decision 2026-12-03 のみ）。必殺技が再フリーズ → capture が次停止点を特定 → 次サイクル登録。**0x225210**（§13・同一関数・r039 runtime 確認済み）は次既知候補だが文脈が異なる（attract mode ~170600）ため先回り登録しない。
- **状態**: 0x224e50 実装＋ビルド＋smoke 済。**ユーザー実測待ち**（必殺技が完走するか／次の停止点在哪か）。

## アーケード結末クラッシュ修正: sub_002C49F0 を game_overrides ネイティブハンドラへ（2026-12-08・ユーザー承認案A）

**経緯**: ユーザー実機 arcade プレイで結末（vblank ~55100）に到達し `Unimplemented PS2 stub called: sub_002C49F0`（$a0=0x0）でクラッシュ。sub_002C49F0 は TODO stub 8件のうち1つ（`docs/RECOMPATIBILITY.md` 除外リスト＝データ混入／関数境界誤認の疑い）。missing-target 24078件はすべて graceful（word 0x3e00008=`jr $ra`）で非致命。

**root cause（特定）**: sub_002C49F0（0x2c49f0）は PS2Recomp が TODO stub として生成（`ps2_recompiled_functions_part_016.cpp` L13721: `ctx->pc=$ra` ＋ `TODO_NAMED` で throw）。ELF をデコード（little-endian・0x2c4920=0x8c440004 でエンディアン検証・`docs/ai/tmp/disasm_todo.py`）すると純粋な配列アクセス関数：

```
0x2c49f0: sll   $v0, $a0, 1        ; $v0 = $a0*2
0x2c49f4: addu  $v1, $v0, $a0      ; $v1 = $a0*3
0x2c49f8: lui   $v0, 0x002f
0x2c49fc: sll   $v1, $v1, 2        ; $v1 = $a0*12
0x2c4a00: addiu $v0, $v0, 0xe110   ; $v0 = 0x002EE110
0x2c4a04: jr    $ra
0x2c4a08: addu  $v0, $v0, $v1      ; delay slot: $v0 = 0x002EE110 + $a0*12
```

すなわち `sub_002C49F0(index) -> 0x002EE110 + index*12`（12バイト stride のテーブル先頭ポインタ）。base 0x002EE110 は第1 PT_LOAD segment（0x100000..0x39b100・file_end 0x2fc380）内の **file-backed 初期化データ**（`docs/ai/tmp/check_2ee110_region.py` で検証）。caller（jal @0x2c4918／0x2c4980）は返り値の +0x4 word／+0x8 halfword を読み出し func_1444D0 へ渡す。ELF entry=0x100008（実測確認）。

**修正（ユーザー承認 案A: semantics 復元＋game_overrides ネイティブハンドラ・生成コード非編集）**:
- 新規 `src/lib/game_overrides_hokuto.cpp`: ネイティブハンドラ `hokuto_sub_002C49F0`（`$v0 = 0x002EE110 + $a0*12` を ADD32/SLL32＋SET_GPR_S32 で計算・`ctx->pc = $ra`）＋ `PS2_REGISTER_GAME_OVERRIDE("hokuto-slpm-666.60-sub002C49F0", "SLPM_666.60", 0u, 0u, applyHokutoOverrides)` → `runtime.replaceFunction(0x2c49f0, handler)`。elfName のみで照合（entry/crc32=0＝スキップ）。
- **生成 guest コード／ELF／IRX 非変更**（R004 dispatch candidate overlay 限定・静的候補一括 apply 禁止の制約を遵守）。game_overrides 機構（`applyMatching` @`ps2_runtime.cpp:1368`・loadELF 中で呼び出し・テーブルは静的初期化済み＝順序安全）を利用。
- **リンク保証**: `ps2_runtime` は STATIC（`--whole-archive` なし）のため、自己登録 static initializer のみの新規オブジェクトはリンカに drop される。`ps2_debug_panel.cpp` の前例に従い **ps2EntryRunner 実行ファイルへ直接 `target_sources` 追加**（＋`SKIP_UNITY_BUILD_INCLUSION TRUE`）して確定。
- `CMakeLists.txt`: 上記 target_sources ＋ set_source_files_properties を追加（debug UI ブロック後・無条件）。

**検証**:
- ビルド: ninja dev LTO OFF 増分（`tools/analysis/r004/ninja_main_dev_noltcg.ps1 -Mode build -Target ps2EntryRunner`・background_process monitor）。CMake 再実行 → `game_overrides_hokuto.cpp.obj` コンパイル → リンク。**exit:0**・**exe 58,782,720 B @ 2026-12-08 02:02:41**（修正前 58,782,208 B @ 01:09:06・+512 B）。
- boot probe（`PS2X_BOOT_PROBE=after-loadelf`・loadELF 後に clean exit）: ELF 読込 → `[game_overrides] applying 'hokuto-slpm-666.60-sub002C49F0'` → `[game_overrides:hokuto] sub_002C49F0 replaceFunction(0x2c49f0) -> ok` → `[game_overrides] applied 1 matching override(s).` → `ELF file loaded successfully. Entry point: 0x100008`。**override bind ＋ replaceFunction 成功を実確認**（raylib/audio 初期化も健全・crash なし）。

**状態 / Next**:
- **機構検証完了**（override 適用・ハンドラ bind・build 成功）。**アーケード結末クラッシュの解消はユーザープレイ検証待ち**（vblank ~55100 結末到達が必要・自動検証不可）。
- 残 TODO stub 7件（0x2c4be0／0x2c5a18／0x2c7d80／0x2ee290／0xeec88／0x2ef308／0x2ef348）は未実装。到達すれば同型のクラッシュの可能性（各自別解析・別途判断）。0x2c4be0／0x2c5a18 は sub_002C49F0 と異なり単純な accessor では無い（0x2c4be0: `lui $v0,0x8007`＋ポインタ walk 系）。
- 同期待ち: ユーザープレイ確認後に scratch/vendor_unified → vendor/unified ＋ commit（コントローラマップ変更も未コミット・累積）。push はブランチ `experiment/r010-callback-stack-isolation`。

## ストール調査再開: 計装 (a)(b)(c) 実装＋長期検証 run 投入（2026-12-08・ユーザー指示: 自律進行・判断待ち最小化）

**経緯**: ユーザー指示（2026-12-08）:「ストール調査と修正を自律的に実施。判断待ちを最小に」＋「各チェックポイントで同期と PUSH」。r087 READY_ORPHAN 調査（§r087・中断中）を再開。直前にバックログ同期（commit 147a702・controller map＋sub_002C49F0＋記録）を push 済み。

**特定したコード事実（計装設計の根拠）**:
- stall dump の scheduler.txt は 2 タイミング混在: thread status は `snapshot()`（m_snapshot の最終 publish）、`ready_queues=` は live `m_readyQueues` を lock なしで読む `readyQueueSummary()` → r087「snapshot Ready＋live queue empty」不一致の第一候補（Stage 3(a) artifact 仮説を支持）。
- orphan scan（run() idle path）は `currentPriority` が [0, kPriorityCount=128) 外なら `continue` → 無効 priority の Ready thread は **silent orphan**（selectReady も有効 priority のみ走査するため最後までスケジュールされず・カウントもされない）。
- publishSnapshot() は status/priority を取るが ready-queue membership は取らない。
- gp_watch は request 系グローバル（gp-788C/7888/78A0/78A4・req_ptr 398e70/74/78）を読むが参照先スロット内容从未ダンプ（rdram.bin 全ダンプはあるが slot layout 未知でオフライン判別不可だった）。

**計装（observation only・挙動変更なし）**:
- **(c) READY_ORPHAN 真偽確定**: `EeThreadSnapshot` に `inReadyQueue`＋`readyQueuePriority` 追加（publish 時点で membership を計算し capture → dump が同一タイミング一貫読みに）。orphan scan の invalid-priority 分岐を `++m_cntReadyOrphanInvalidPrio`＋one-shot capture へ変更（従来 continue）。`[sched-counters]` に `orphan_invalid_prio=`、scheduler.txt thread 行に `in_ready_queue=`/`ready_prio=` 追加。stall 時点の三分岐: Ready＋in_queue=0＋有効 prio → **真の orphan**（scheduler バグ）／invalid prio → **silent orphan**（priority 処理バグ）／Waiting → **完了待ちデッドロック**（sema の signalCount/lastSignal＋completion-sema log＋req_slot で request 特定）。
- **(a) completion-sema cap**: 固定 65536 → env `PS2X_COMPLETION_SEMA_CAP` 設定可（既定 65536）＋one-shot `CAP_REACHED` マーカー。r087 は ~29761 vblank で枯渇（2.2 events/vblank）・smoke 実測 4.2/vblank → 検証 run は 3000000（700k vblank をカバー）。
- **(b) request-type**: gp_watch に req_ptr（398e70/74/78）参照先 0x40 バイトのインライン hex ダンプ追加。
- `unified_line_run.ps1` に `-CompletionSemaDiag`／`-CompletionSemaCap N` スイッチ追加（正典 runner policy: 新条件は同一 script のスイッチ・off 時は env Remove でリーク防止）。

**ビルド＋smoke（検証済み）**:
- ビルド exit:0（bgp_251acf293001BloBfAwnyx0tsr・20ステップ: header 変更で 16 TU＋EeScheduler/ps2_runtime/Sync＋unity_0＋link）。C4819 警告は既存 em dash（ps2_runtime.cpp:1055 raylib コメント）由来で本編集と無関係（編集 4ファイルは ASCII クリーンをBytes scan で確認）。**exe 58,784,768 B @ 2026-12-08 03:04:11**（前 58,782,720 B @ 02:02:41・+2,048 B）。
- smoke（`r088_smoke`・target 600・`-SemaDiag -CompletionSemaDiag`・`reason=target-vblank` クリーン終了・crash なし）で計装全部位検証:
  - thread1 `status=1 in_ready_queue=1 ready_prio=1` の一方で live `ready_queues=none` — **snapshot vs live のタイミング乖離を dump 時点で再現**（target 到達直後の transient。一貫読み（in_ready_queue）の必要性を実証）。
  - `req_ptr 398e78=0x2f9950`（r087 と一致・pointer 安定）→ slot 内容 16 word インライン採取。398e70/74=0x0 → `(no slot)` 処理確認。
  - `[sched-counters] ... orphan_passes=0 orphan_invalid_prio=0`（健康時ゼロ）。
  - completion-sema 2552 events/607 vblank（~4.2/vblank）: create(ra=0x103828)→wait(ra=0x103880)→signal(thread=-1・interruptSafe=1・ra=0x103a28) — r087 の lifecycle 知見と一致。

**長期検証 run（投入済み・回収待ち）**:
- `background_build.ps1 start r088_stall_run`（pid=19924・wrapper log `scratch/r088_stall_run.log`・status `scratch/r088_stall_run.status`・2026-12-08 03:5x 投入）。
- 内部: `unified_line_run.ps1 -Line main -RunName r088_stall_instr_1 -SemaDiag -CompletionSemaDiag -CompletionSemaCap 3000000 -TargetVblank 700000`。
- runner log `scratch/runs/r088_stall_instr_1/r088_stall_instr_1.log`・dump 同ディレクトリ。
- target 700000 は既知 wall 領域（319549 r087・684212/684300 r082/r083）をカバー。stall 検出で dump＋終了（lottery・どの点で止まるか不明）、stall しなければ 700k で正常終了。bg-build-notify 通知＋保険 wakeup で回収。

**Next**: run 終了後 stall dump（scheduler.txt の三分岐フィールド＋gp_watch req_slot＋completion-sema log の stall 近傍）read → root cause 確定 → 修正 → 検証 → 記録 → 同期＋push。

## r088_stall_instr_1 結果: 700k stall 無し＋684k wall 修正検証＋orphan ゼロ（2026-12-08 03:40 回収）

**run 結果**（wrapper r088_stall_run・exit:0・elapsed 34分56秒・`reason=target-vblank` vblank=700018・クリーン終了・ack 済み）:
- **stall 無し**。既知 wall 領域すべて通過（12445 r085/r086・319549 r087・684212/684300 r082/r083）。
- **[sched-counters]（shutdown 時）**: enqueue=1160898・select_hit=1160899・select_miss=2663454・idle_no_ready=1495515・block=1160889・sema_wake=1160593・**orphan_passes=0・orphan_invalid_prio=0**（SEMA_DEADLOCK_DIAG 有効下有効 scan の full-run → orphan ゼロ。r087 の READY_ORPHAN signature 再発せず・真/silent orphan とも不在）。
- **missing-target total=16**（すべて 0x1e1a70・JALR@0x1d5754・graceful（target word 0x3e00008）・再投入禁止対象）vs r087 15029。**0x21bd70 hits=0** → 684k wall（0x21bd70）不発生。684212/684300 通過と合わせ **r084 登録が 684k wall を修正した概率高**（初検証・ユーザーゲームプレイでの確認は別）。0x1e1f10/f20 spin 系統（sub_001D5720・r087 では 4500 件）は今回不発生（ゲーム状態依存）。
- **CAP_REACHED 無し**（completion event ~1.2M／cap 3M・runner log 214MB・I/O 負荷 ~100KB/s で観測者効果は無視小）。
- **完了機構は full-run 健全**: sema_signal_ring が 700018 まで毎 vblank 正常サイクル（sema 5・completion sema 388685（+1/vblank）・4・6 from thread1・sema 3 from thread2）。dump 時点 thread1 は status=0（Running）pc=0x102778 ra=0x103888（DeleteSema ハットパス）・waitCount=771002・running_thread=1・ready_queues=none — **snapshot/live 一致（健康時乖離なし）**。
- **700k 健康参照**（将来の stall run 比較用・`scratch/runs/r088_stall_instr_1/`）: thread2 Waiting sema4（waitCount=382041＝DMA count と一致）・thread3 Waiting sema9（waitEnterVblank=699464・正常サイクル）・thread4 Waiting sema10（waitEnterVblank=684774・長期待ちは thread4 の定番 pattern: smoke でも vblank 69 から待機）IOP 健全（11 modules・13 threads・7 RPC servers・failed_version_replies=0）・**req_ptr 398e78=0x2f9950 安定・slot 内容は静的テーブル**（vblank 607 と 700018 で同一・0x2f9950 < file_end 0x2fc380 = file-backed 初期化データ → 動的 request 特定には限定的）・gp request 変数（788C/7888/78A0/78A4）は依然 all 0x0。
- tick_ring: 健康進行（vblank 699930→700006・dma/gif 増加・threads=4 固定）。main thread の pump loop ハットパスが pc=0x123530/0x123548 領域 — **r087 の thread1 pc=0x123548 と同一領域** → その pc 自体は病的でない・r087 の異常は Ready+queue 不在 state の方。

**解釈**: r085/r086/r087 の stall はすべて **freeze 登録前の exe**（0x23f2e0/0x224ed0/0x224e50 登録＋IOP port 修正前）で発生。現行 exe では同領域を stall ゼロ・orphan ゼロで通過。可能性: (1) lottery 分散（stall 確率がもともと低い）・(2) 初期修正（登録／IOP port）がゲームフロー／タイミングを変えて stall 条件を解消。区別不可 → **同 config の再 run で再現性を検証**。

**対応**: r088_stall_instr_2 投入済み（同 config: target 700000・cap 3000000・-SemaDiag + completion-sema・wrapper r088_stall_run2・pid 19224・2026-12-08 04:0x 投入）。stall → 三分岐で root cause 確定へ。stall 無し → 700k クリーン 2 連続となり、stochastic stall は「現行 build で非再現」として記録・報告（ユーザー実機プレイが受け入れ基準）。

## r088_stall_instr_2 結果: 一時的ポーズ捕獲（vblank 30025）— 自己回復・恒久 stall 系統ではない（2026-12-08 03:44 回収）

**run 結果**（wrapper r088_stall_run2・exit:0・elapsed 1分45秒・`reason=stall` vblank=30025・ack 済み）:
- stall 検出器は発火したが、分析上は **~0.3–0.5s の自己回復 one-time ポーズ** で r085/r086/r087 型の恒久 stall ではない:
  - **dump で thread1 が待機していた completion sema 16582 は同一 vblank 30025 内で lifecycle 完結**: create(ra=0x103828)→wait(ra=0x103880)→signal(thread=-1・interruptSafe=1・ra=0x103a28)→delete(ra=0x103888)。dump の `signalCount=0` は「signal 直前」の瞬間状態（waitAgeCycles=192）。
  - **dump 後（vblank 30052-30053）に sema 16609/16610 の完全完了サイクル**（completion-sema log 末尾）→ thread1 は停止していない。
  - vblank が 30025→30052+ にジャンプ（バックログ処理）: tick_ring 14 サンプル全員凍結（vblank=30025・pc=0x1cd128・dma=gif=16107・running=0）→ 凍結は検知恰好に終息。
  - snapshot は回復瞬間を捕捉: thread4 が vblank 30025 に sema9/7 signal（ring）→ thread3 Ready＋**in_ready_queue=1**（snapshot 一貫・live `ready_queues=none` は dequeue 瞬間の transient）＋ thread1 の 16582 signal 直前。
- **orphan_passes=0・orphan_invalid_prio=0・missing-target=0（run 全体・0x1e1a70 も不発生）**。
- IOP 健全（11 modules・13 threads・7 RPC servers・failed_version_replies=0）。tick_ring 凍結 pc=0x1cd128 = sub_001CD000 内（登録関数）。
- gp_watch: req_ptr 398e78=0x2f9950 安定・slot は静的テーブル（run1/smoke と同一内容）・gp request 変数依然 all 0x0・gp-78D4/D8(produce/consume)=0x4。

**結論**: **恒久 stall 系統は現行 exe で非再現**（2 run 連続: r088_1 700k クリーン・r088_2 一時的ポーズのみ・両方とも既知 stall 点 12445/319549 を通過）。検出器既定窓（20×120 ticks ≈ 0.26s・9133 ticks/s 実測）が一時的ポーズに誤発火 → **KI-20261208-36 記録**（非 blocker・ポーズ原因は未特定: ゲーム側シーン遷移/CD 読み込み or ホスト側一時的要因・ユーザー可視影響なし）。（※この「非再現」結論は次 section の run 3 恒久 stall 捕獲により superseded。）

**対応**: r088_stall_instr_3 投入済み（広い窓 `-StallSamples 60 -StallSampleTicks 300` ≈ 2s・wrapper r088_stall_run3・pid 5396・2026-12-08 04:0x）— 一時的ポーズで run が終わらず恒久 stall（>2s）は引き続き発火。判別基準: 恒久 = dump 後も完了フロー停止＋sema signalCount=0 永続；一時的 = dump 後完了フロー継続（vblank ジャンプ）。

## r088_stall_instr_3 結果: 恒久 stall 捕獲（vblank 457924）だが dump 喪失 — capture ハング＋EDEADLK 例外＋zombie（2026-12-08 回収・強化実装済み）

**run 経緯**（wrapper r088_stall_run3・03:47 投入・wide window 60×300・ack 済み）: guest stall → 検出器発火 → **dump capture ハング** → game thread EDEADLK 例外 → host loop ハング → watchdog が watchdog.txt のみ記述 → **zombie**（log 34 分以上無音・CPU ~17%）→ 手動 stop（exit:-1）。

**guest stall 特性（watchdog.txt）— 現行 exe での恒久 stall 系統初捕獲**:
- vblank=457924 凍結・**完了フロー 457922 で停止**（completion-sema log 末尾 id=254239 完結サイクル）。
- thread1 **status=0（Running）pc=0x293bd8** — sub_00293BA0 内（wrapper: func_1029E0(0)→func_100CA8(0,0)→func_1014E8(a0,a1)・0x293bd8 = func_1014E8 直後 epilogue・part_014:62696）。sema 待機でもなく request 投稿もしない → **guest 側 spin/デッドロック疑い**（worker が立てる flag を待ち、worker は thread1 が signal する sema を待ち — main-wall-sema-pump パターンそのもの）。
- thread2-4 Waiting（sema 4/9/10・定番 worker pattern）。dbgPc=0x297d98（sub_00297D80 内・run 1 tick_ring ハットパスと同一）。orphan/silent-orphan: 該当なし（thread1 は Running）。

**dump 喪失機構（新規 failure mode）**:
- dump ファイル全不在（meta.txt 等なし）→ ハング位置 = captureR013DumpFrame（live GS read: pcsx2gs::readLocal/saveVram/snapshot 同期 DLL 呼び出し）。s_r013HasFrame 未 primed（upload キャッシュ 771-781 は Observation run 全通で primed 実績なし — run1/2/smoke 全て frame_source=live read）。
- 同時刻に **game thread が "resource deadlock would occur: resource deadlock would occur"（EDEADLK 系）例外** → catch（ps2_runtime.cpp:4014）→ gameThreadFinished=1。runtime/IOP ソースに throw site 無し（broad grep ゼロ）→ ライブラリ/STL（MSVC self-join 等）or pcsx2gs DLL 内部。
- host loop はハング継続 → watchdog（observation only）は dump したがプロセス終始せず zombie。
- **KI-20261208-37 記録**（root cause 未特定・緩和済み）。

**強化（実装＋build＋smoke 検証済み）**:
- exe **58,785,792 B @ 2026-12-08 04:52:26**（+1,024 B・build exit:0・C4819 は既存 em dash のみ）。
- (1) **captureR013DumpFrame を frame.png snapshot 直前へ移動**（meta/scheduler/gp_watch/tick_ring/iop/rdram の後）→ live GS read ハングでも状態ファイル保全。meta.txt に post_capture 行追加。
- (2) **watchdog hard-exit**: one-shot dump 後 stale 追加 5 ラウンド（~10s）→ std::quick_exit(93)（デストラクタ実行せず）→ zombie 防止。
- smoke 1（target 600 回帰・r088_smoke_regress）: exit 0・全ファイル・post_capture frame_source=pcsx2-snapshot（live read black/short → 最終 fallback・snapshot_ok=1・frame.png 10874 B）。
- smoke 2（極小窓 2×10 stall 経路強制・r088_smoke_stallpath）: reason=stall 発火（vblank 133）・exit 0・全ファイル・capture 最後実行（log 順 meta→rdram→iop→gpu-read-local→snapshot）・post_capture frame=1 640x478 gs-read-local:display1・watchdog 誤発火なし。

**Next**: r088_stall_instr_4 投入済み（強化 exe・wide window 60×300・target 700000・cap 3000000・-SemaDiag + completion-sema・wrapper r088_stall_run4・pid 21336・04:5x）→ 恒久 stall を **full dump 付きで再捕獲**。stall なら thread1 spin の full-state 分析（gp_watch/ready queue/completion log 近傍/tick_ring）＋ EDEADLK 再発観察（強化後も出るか）。700k 到達なら非再現として記録。

## r088_stall_instr_4 結果: クリーン 700k（vblank 700018）— 強化 dump 検証成功・恒久 stall 非再現（stochastic）（2026-12-08 回収）

**run 結果**（wrapper r088_stall_run4・exit:0・elapsed 36分7秒・meta 2153.9s・`reason=target-vblank` vblank=700018・クリーン終了・通知受領＝ack 不要）:
- **stall 無し**。既知 wall 領域すべて通過（12445・319549・**457924＝run 3 の stall 点**・684212/684300）。
- **強化 dump 検証成功**: 全ファイル健全（meta/ee_context/scheduler/gp_watch/gs_registers/rdram.bin/iop_state/iop_ram.bin/tick_ring/frame.png **285,634 B 実 frame**）。`post_capture frame=1 frame_size=640x478 frame_source=gs-read-local:display1` — capture が最後（状態ファイル後）に実行され live GS read は今回成功（nonblack=259029・frame_bytes=1223680）。log 順 meta→rdram→iop→gpu-read-local→snapshot→capture→dump-return（強化の移動が機能）。
- **EDEADLK 例外なし**（0 occurrence）・watchdog なし・clean shutdown（`[run] exiting loop`）。
- **[sched-counters]**: orphan_passes=0・orphan_invalid_prio=0（scan 有効下 full-run で orphan ゼロ）。select_hit=1160923・block=1160914・sema_wake=1160617（完了機構健全）。CAP_REACHED なし（~1.2M events／cap 3M）。
- **thread 状態 == run 1 健康参照**: 全 4 thread Waiting（1→sema5 waitCount=771001≈run1 771002・2→sema4 waitCount=382041==dma・3→sema9 waitEnterVblank=699464・4→sema10 waitEnterVblank=684774）・running_thread=-1・ready_queues=none（run 終端 idle）。gp_watch: req_ptr 398e78=0x2f9950 安定・gp request 変数 all 0x0（run 1 と同一）。

**run 3 タイムライン明確化**（r088_stall_instr_3 log）: `dump-start reason=stall`（L1035632）→ `EDEADLK 例外`（L1035633）→ `watchdog gameThreadFinished=1`（L1035634）。stall 検出器は guest 凍結 ~2s 後に発火 → **guest 凍結が先行・EDEADLK は dump 中の帰結で原因ではない**。KI-20261208-37 の「EDEADLK throw site」は dump パス（captureR013DumpFrame live GS read）と凍結 game thread の相互作用に絞られる。

**結論**: **恒久 stall は stochastic（4 run 中 1 回捕獲）**: r088_1 クリーン 700k・r088_2 一時的ポーズ・r088_3 恒久 stall（dump 喪失）・r088_4 クリーン 700k。現行 exe は run 3 の stall 点（457924）を通過 → 固定 wall でなく状態依存。強化 dump は準備完了（stall 時状態ファイル保全）→ **full dump 付きで再捕獲し root cause 確定**。

**Next**: r088_stall_instr_5 投入済み（強化 exe・同 config: wide window 60×300・target 700000・cap 3000000・-SemaDiag + completion-sema・wrapper r088_stall_run5・pid 14852）→ stall: full dump 三分岐＋thread1 spin root cause；700k: 非再現（stall 率 ~25% → 2〜4 run で捕獲予想）。run 5 待ちの間は sub_00293BA0/func_1014E8 の静的解析で spin 仮説を構築。stall 線収束後は GGPO 設計へ（受け入れ基準はユーザー実機プレイ）。

## r088_stall_instr_5 結果: クリーン 700k（vblank 700018）— 強化 exe 連続 2 回クリーン・恒久 stall 非再現（stochastic 1/5）＋静的解析: sub_00293BA0 は straight-line wrapper（2026-12-08 回収）

**run 結果**（wrapper r088_stall_run5・exit:0・elapsed 36分28秒・meta 2183.42s・`reason=target-vblank` vblank=700018・クリーン終了・通知受領＝ack 不要）:
- **stall 無し**。既知 wall 領域すべて通過（12445・319549・457924・684212/684300）。
- **強化 dump 再検証**: 全ファイル健全（frame.png 227,721 B 実 frame）・`post_capture frame=1 frame_size=640x478 frame_source=gs-read-local:display1`。EDEADLK 例外なし（0）・watchdog なし・clean shutdown（`[run] exiting loop`）。
- **[sched-counters]**: orphan_passes=0・orphan_invalid_prio=0。select_hit=1160867・block=1160857・sema_wake=1160561（健全）。CAP_REACHED なし（~1.2M／cap 3M）。thread 状態 == run 1/4 健康参照（全 4 thread Waiting sema 4/5/9/10）。

**静的解析（sub_00293BA0 — run 3 の stall pc 0x293bd8）**: **straight-line wrapper**（0x293ba0-0x293bf0・**ループ無し**）:
```
s1=a0, s0=a1 → func_1029E0(0) → func_100CA8(0,0) → func_1014E8(s1,s0) → epilogue(ld ra/lq s1/lq s0/jr ra)
```
0x293bd8 = label_293bd8 = **epilogue（3 関数すべて return 済み）**。→ **thread1 は sub_00293BA0/func_1014E8 内部で spin していない**; spin/poll は **caller 側**（sub_00293BA0 を呼ぶループ）。run 3 記録の「guest 側 spin/デッドロック疑い（worker が立てる flag を待ち）」を **caller 側 poll ループ**へ refine（特定 caller＋poll 条件は run 6 dump＝stall 時点 thread1 pc/ra で確定待ち）。

**結論**: **恒久 stall は stochastic（5 run 中 1 回捕獲）**: r088_1 クリーン・r088_2 一時的ポーズ・r088_3 恒久 stall（dump 喪失）・r088_4 クリーン・r088_5 クリーン。強化 exe（run 4, 5）連続 2 回検証（full dump＋実 frame＋post_capture）。現行 exe は 457924（run 3 stall 点）通過 → 固定 wall でない。

**Next**: r088_stall_instr_6 投入済み（強化 exe・同 config: wide window 60×300・target 700000・cap 3000000・-SemaDiag + completion-sema・wrapper r088_stall_run6・pid 15100）→ stall: full dump で sub_00293BA0 の caller（spin ループ）＋root cause 確定（thread1 pc/ra）；clean: 探索継続（stall 率 ~20% → 2〜5 run で捕獲予想）。stall 線収束後は GGPO 設計へ（受け入れ基準はユーザー実機プレイ）。

## run 6 結果＋run 3 stall データ採掘: thread1 guest spin 領域確定（sub_00297D80/sub_00293BA0）— 完了ポンプ 457922 停止・thread2 sem4 餓死（2026-12-08）

**run 6 結果**（wrapper r088_stall_run6・exit:0・elapsed 35分54秒・`reason=target-vblank` vblank=700012・クリーン終了・通知受領＝ack 不要）: stall 無し。orphan_passes=0・orphan_invalid_prio=0・EDEADLK 0・watchdog なし・post_capture gs-read-local:display1（frame.png 実 frame）。**3 連続クリーン（run 4,5,6）→ 恒久 stall 6 run 中 1 捕獲（~17%）**。

**run 3 stall データ採掘（watchdog.txt＋completion-sema log 末尾 — 唯一の恒久 stall 捕獲・2026-12-08 回収）**:
- **完了ポンプは id=254239 @ vblank 457922 まで健全**: 厳密規則パターン（毎 2 vblank: create→wait→signal(thread=-1・interruptSafe=1)→delete・同一 vblank 内完結・ra=0x103828/0x103880/0x103a28/0x103888）→ **457922 以降 新規定なし**（flow 完全停止・劣化なし・abrupt）。
- **watchdog.txt（vblank 457924）**: thread1 Running・pc=0x293bd8（sub_00293BA0 epilogue）・**wait=0（sema 待ちでない）**・waitCount=504295。thread2 Waiting **sem4**（count=0・waiters=1・lastSignaler=**thread1**@457922・waitCount=**249836**）。thread3/4 Waiting sem9/sem10（waitAge 15.3B/68.5B サイクル — 通常アイドル worker）。**sem4 signalCount=249835**（=thread2 waitCount-1 → thread2 は thread1 の 249836 番目 signal 待ち）。**sem3 count=1**（未消費 signal）・waiters=0。
- **判定**: thread1 は sub_00297D80→sub_00293BA0 領域の guest コードを **実行中**（Running・sema 待ちでない）だが **ポンプ sema 作成も sem4 signal もしない** → thread2 が sem4 で餓死・ポンプ停止・vblank 凍結。**host_loop_stale = thread1 の guest 実行が host loop を占有**（spin または長処理）。
- **欠落**: spin ループの正確位置（単発 pc サンプルは epilogue のみ）。静的解析で caller=sub_00297D80（0x297d80-0x297e70・唯一 dispatch 呼叫 0x297DE0）は特定だが呼び出し部周辺は逐次処理でタイトループ未検出。**強化 dump（run 7〜）で stall 再捕獲し thread1 実在位置（pc/ra＋rdram.bin）を確定** 必要 — caller の gp 変数（-0x79AC=0x2FC6C4 等）は rdram.bin からオフライン検証可能。

**Next**: r088_stall_instr_7 投入済み（強化 exe・同 config: wide window 60×300・target 700000・cap 3000000・-SemaDiag + completion-sema・wrapper r088_stall_run7・pid 20904）→ stall: full dump で spin ループ特定（thread1 pc/ra＋rdram gp 変数）＋root cause；clean: 探索継続（stall 率 ~17%）。stall 線収束後は GGPO 設計へ（受け入れ基準はユーザー実機プレイ）。

## r088_stall_instr_7 結果: クリーン 700k（vblank 700008）— 4 連続クリーン・恒久 stall 1/7（~14%）（2026-12-08 回収）

**run 結果**（wrapper r088_stall_run7・exit:0・elapsed 35分18秒・`reason=target-vblank` vblank=700008・クリーン終了・通知受領＝ack 不要）: stall 無し。orphan_passes=0・orphan_invalid_prio=0・EDEADLK 0・watchdog なし・post_capture gs-read-local:display1（frame.png 実 frame）。**4 連続クリーン（run 4,5,6,7）→ 恒久 stall 1/7（~14%）**。

**健康定格との対比**: run 7 meta pc=0x297d98（thread1 が main pump 待機点 sub_00297D80 内＝健康時定格・run 4 ra=0x297d98／run 3 dbgPc=0x297d98 と同一）。run 3 stall は thread1 がこの待機点から逸脱して sub_00293BA0 内部（epilogue）で停止 → **定格（0x297d98 待機）と stall 状態（sub_00293BA0 内部）の対比が clearer に**。

**Next**: r088_stall_instr_8 投入済み（強化 exe・同 config・wrapper r088_stall_run8・pid 8188）→ stall: full dump で spin ループ特定＋root cause；clean: 探索継続（~14%）。**連続クリーンが累積したら決定論的捕獲（pc-history 計装: watchdog が stall 中 thread1 ctx->pc を反復サンプル）を再検討**。stall 線収束後は GGPO 設計へ（受け入れ基準はユーザー実機プレイ）。

## run 8 結果＋静的解析 call chain 確定＋.114 パラレル stall 再現投入（ストール再現：数を投げる・ユーザー指示 2026-12-08）

**run 8 結果**（wrapper r088_stall_run8・exit:0・elapsed 35分56秒・meta 2151.42s・`reason=target-vblank` vblank=700048・クリーン終了・通知受領＝ack 不要・ledger already-recorded）: stall 無し。post_capture frame=1 640x478 gs-read-local:display1（frame.png 271,460 B 実 frame）・EDEADLK 0・watchdog なし・clean shutdown。**5 連続クリーン（run 4,5,6,7,8）→ 恒久 stall 1/8（~12.5%）**。meta pc=0x1027a8 ra=0x297d98（thread1 main pump 待機点＝健康定格）。

**静的解析 call chain 確定（run 3 stall pc 0x293bd8 の caller 追跡・蓄積分を統合）**:
```
main pump loop（jal @0x123540 → sub_00297D80・return 0x123548・part_000.cpp:147884・唯一の呼叫 site）
  → sub_00297D80（0x297d80-0x297e70・straight-line・末尾 jal func_260D80 → ld ra → jr $ra @0x297e5c・内部ループ無し・待機 syscall @0x297d94→ra 0x297d98）
    → sub_00293BA0（0x293ba0-0x293bf0・straight-line wrapper・jal @0x293bb8 func_1029E0(0) / @0x293bc4 func_100CA8(0,0) / @0x293bd0 func_1014E8(s1,s0)・epilogue label_293bd8）
```
両 pump 関値いずれもループ無し → **spin 候補は外側 caller＝main loop（0x123540 領域）**。run 1 tick_ring ハットパス pc=0x123530/0x123548 と同一領域だがそれ自体は病的でない（r087 thread1 pc=0x123548 も同領域）。健康定格＝thread1 が sub_00297D80 待機点（pc/ra=0x297d98・run 4 ra／run 7 meta／run 3 dbgPc）、run 3 stall はここから逸脱して sub_00293BA0 epilogue（0x293bd8）。sub_00297D80 の gp 変数（-0x79AC=0x2FC6C4・-0x7940/-0x7920/-0x793C/-0x791C/-0x7914/-0x795C・call func_292D80/292D60/292D10/260D80）は rdram.bin からオフライン検証可能。→ **stall 再現 dump で main loop（0x123540 領域）の spin ループ＋thread1 実在 pc/ra を確定** necessity。

**.114 パラレル stall 再現（ユーザー指示「とにかく数で攻める」・現行リレー interface を記録＋コードから確認済み・想定投入ではない）**:
- **現行リレー interface（2026-12-07 パラレル対応・`\\192.168.2.114\Build\relay\job-runner.ps1` 実読）**: ゲートは encoder（Amatsukaze/x264/x265）＋ **build-dir conflict のみ**（全ジョブ直列化ではない・`Test-BuildDirConflict`）。`jobIsolation: true` ジョブは per-job build/run ディレクトリ（`C:\Build\jobs\<slug>\{build,run}`）使用・`Resolve-JobCommand` が buildDir トークンを置換・isolated ジョブ同士は競合せず**並行可能**（`if ($otherIsolated -or $ownIsolated) { continue }`）。`runOnly: true` は configure/build を飛ばし artifact 存在確認（`Test-RunOnlyArtifact`・workRoot 相対）後に run。**buildDir フィールドの不存在が必須**（トークン置換が runCommand の絶対 exe パスを garbage 化するため・validator「runner-only の buildDir 必須不在」検査済み・12-07 バグ修正）。`unified-parallel`（per-job 並行 build）はルール違反のため削除済み・現行は `unified-runner-only`（runOnly＋jobIsolation）＋`unified-buildonly`（単一逐次 build）。
- **前提（要再ビルド）**: .114 exe は 12-07 19:45 の Stage3a 版（58,836,992 B）で **(a)(b)(c) 計装＋dump hardening 欠落** → 強化 exe での再現には単一・逐次再ビルドが前提。buildonly ジョブと runner-only run の重複投入禁止（exe ファイルロック）。
- **profile 更新（`unified-runner-only`・ローカル stall 計装 config へ整合・`docs/ai/tmp/update_profile_stall_hunt.py`）**: target 600000→**700000**・**stall window 60×300**（`PS2X_R013_STALL_DUMP=1`/`STALL_SAMPLES=60`/`STALL_SAMPLE_TICKS=300`・KI-36 一時的ポーズ誤発火回避）・**completion-sema diag＋cap**（`PS2X_COMPLETION_SEMA_DIAG=1`/`COMPLETION_SEMA_CAP=3000000`・計装 (a)）追加・**`PS2X_CALLBACK_STACK_DIAG`/`PS2X_STATE_HASH` 除去**（ローカル stall run は -Diag 未設定・観測者効果・timing 同化のため）。GS backend pcsx2（絶対 DLL/resources）／`GS_AUTHORITATIVE=1`／`PCSX2GS_VSYNC=0`／heap guard 0／sched det／per-job dump（`%CD%\dump`）／gs_cache（`%CD%\gs_cache`）／ISO 絶対パスは維持。バックアップ `profiles.json.bak-20261208-stall-hunt`・validator **ALL_CHECKS_PASSED（77 profiles・runOnly/jobIsolation/buildDir 不在/timeout 90/全 env 検査）**。
- **投入（2026-12-08 08:0x JST）**:
  - **.114 ビルド** `r089_build_hardening`（profile `unified-buildonly`・自動同期込み（scratch/vendor_unified ほか）・(a)(b)(c)＋hardening 再ビルド・`background_build.ps1 start` で包み pid 19236・remote state=building 確認 08:09:55 JST・pid 8608・C4819 は既存 em dash のみ・ps2_runtime.cpp コンパイル済み→unity コード生成中）。
  - **ローカル run 9** `r088_stall_instr_9`（強化 exe・同 config: wide window 60×300・target 700000・cap 3000000・-SemaDiag + completion-sema・wrapper `r089_stall_run9`・pid 18716・起動確認済み optins=[SemaDiag,CompletionSemaDiag]）。
- **計画（build 完了確認後）**: .114 ビルド完了実確認（`scratch/r089_build_hardening.log` 末尾＋remote `.status` state=done/buildExit=0＋exe 更新日時/サイズが旧 58,836,992 B @12-07 19:45:24 から変化）後、**更新済み `unified-runner-only` で stall 再現 run を 3 並行投入**（slug `stall_par2_a/b/c`・`background_build_remote.ps1 -Detached` を `background_build.ps1 start` で包み turn 非保持・launcher 直呼び禁止）。並行数 3 は GTX 1660 Ti 負荷考慮の moderate 設定（前例 2 の増・native 640x448 で GPU 律速ではなく CPU/JIT 律速・stall run は早期終端のため clean run のみtimeout 90分に接近）。回収は bg-build-notify＋保険 wakeup（ビルド +50m・run 9 +55m・投入後 run +100m）。

**投入 run 数（集計・2026-12-08 08:1x 時点）**: ローカル run 9（実行中・結果待ち）＋ .114 ビルド r089_build_hardening（building・run は build 完了後に 3 並行投入予定）。run 8 はクリーン 700k（結果確定・5 連続クリーン）。

**Next**: .114 ビルド完了実確認 → **3 並行 stall 再現 run 投入**（stall_par2_a/b/c・強化 exe・stall 計装 config）→ 回収（bg-build-notify＋保険 wakeup）。stall 再現 run の dump（scheduler.txt thread1 三分岐 in_ready_queue/ready_prio＋gp_watch req_slot＋completion-sema log stall 近傍＋rdram.bin の sub_00297D80 gp 変数）で **main loop（0x123540 領域）の spin ループ特定＋root cause 確定**へ。ローカル run 9 と合算して stall を捕獲（~12.5%/run・並行で再現確率上げる）。stall 線収束後は GGPO 設計へ（受け入れ基準はユーザー実機プレイ）。連続クリーンがさらに累積したら決定論的捕獲（pc-history 計装）も選択肢として再検討。

## .104 GGPO 設計着手＋.114 stall ハント継続の分担（ユーザー指示 2026-12-08「再現待ちにこれ以上時間をかけない」）

**指示**: .104（メイン）は GGPO 設計へ移る（Phase 06・設計のみ・キューに入っていた GGPO 設計指示を開始）。.114 は stall 再現ハントを継続（パラレルで複数 run 投入・stall 時 dump 取得）。再現したら dump 解析→根因確定→改修を GGPO 設計と並行。改善案は記録だけして実装しない。

**GGPO 設計ドラフト作成（`docs/ai/reference/ggpo-rollback-design.md`・設計のみ・未実装）**:
- **Status**: ドラフト。**G3（決定論性5試験）未達・SaveState/LoadState API 不在・決定論 blocker 有効（KI-20261126-02）**。Phase 08 合格前に実装へ進まない（PROJECT_SPEC §11・NETWORK.md）。実装許可を意味しない。改善案は §10 に記録のみ。
- **範囲（6）**: ① GGPO セッション構築＋API 統合（C API・ggponet.h・`ggpo_start_session`＋必須6コールバック begin_game/advance_frame/load_game_state/save_game_state/free_buffer/on_event・毎フレーム `ggpo_add_local_input`→`ggpo_synchronize_inputs`（prediction limit 超過時非OKなら進行しない）→`ggpo_advance_frame`・SyncTest 決定論検証）② runner simulation ループ→advance_frame 対応（現行 `PS2Runtime::run()`→`EeScheduler::run()` host-clock 進行＋GS/vsync 別スレッドを headless fixed-step `step(frame_input)`＋GGPO セッション駆動へ・simulation/presentation 分離）③ 状態保存/復元（現行 SaveState 不在・保存対象＝guest RAM/CPU context/EE scheduler/RNG 状態（host static→保存へ）・IOP/VU1/DMA 要確定・non-game state 分離・単一 GameState 構造体・<1.67ms 速度要件・state hash カバーレッジ缺口）④ 入力（論理入力固定長・frame 番号紐付け・used inputs で step・frame delay・prediction limit→停止・演出 cancel・desync 検出）⑤ 決定論要件（G3 5試験 D1〜D5・現状 D2 不一致観測済み・blocker 充足＝壁時計5経路仮想化＋cycle ベース scheduler＋RNG 状態保存＋命令スカラー化＋FPU 実測＋upstream PR）⑥ ネットワーク（GGPO MIT・UDP/P2P・relay 分離・同期するもの/しないもの・セッションフロー・著作権境界）。
- **根拠**: 方式 B decision・R009・RECOMPATIBILITY §決定論性・KI-20261126-02・TEST_STRATEGY（5試験＋rollback R1〜R4）・NETWORK・BASIC_DESIGN §4.8/§9/§10・PROJECT_SPEC §9/§11/§16・GGPO DeveloperGuide（pond3r/ggpo・実 fetch 確認）。
- **未確定・要実測（§11 に記録）**: 保存対象の完全範囲（IOP/DMA/VU1/GS 進行）・浮動小数丸め一致・GGPO Windows/MSVC ビルド状態・入力遅延/予測上限パラメータ・原作入力仕様・guest dlmalloc stub 化と save/load 整合・advance_frame callback 規約。

**.114 stall ハント状態（本ターン時点）**:
- **ビルド `r089_build_hardening`**: 現在も `state=building`（投入 08:09:55 JST・~32分経過・pid 8608）。EeScheduler.h ヘッダー変更（inReadyQueue/readyQueuePriority 追加）による LTCG 再コンパイルで通常より長期。build.log 末尾「コード生成しています。」（unity_0_cxx.cxx＋ps2_recompiled_functions_part_009/010＋game_overrides_hokuto.cpp の codegen 中・~28分無音＝LTCG 大型 TU のsilent compile）。exe は 2,097,152 B（2MB）途中（link 未完了・SMB キャッシュ）。**3 並行 run（stall_par2_a/b.c）はビルド完了確認後に投入**（buildonly と runner-only の重複投入禁止＝exe ロック・予約: 保険 wakeup +50m／bg-build-notify）。
- **profile 更新済み**: `unified-runner-only` を stall 計装 config へ（target 700000・stall 60×300・completion-sema diag/cap 3M・state/callback diag 除去・validator PASS・bak-20261208-stall-hunt）— 前 section 記録。
- **ローカル run 9（`r088_stall_instr_9`・wrapper r089_stall_run9・pid 18716）**: 実行中（最終確認 vblank 424197・completion-sema 健全サイクル・meta 未生成・~36分 target）。保険 wakeup +55m／通知で回収。

**分担の現状**: .104 → GGPO 設計ドラフト完成（本記録・push）。.114 → stall ハントはビルド完了後に 3 並行 run 投入へ（予約・ブロックしない）。run 9 は実行中。stall 再現時の dump 解析（main loop 0x123540 領域の spin 特定）は再現後に着手。

**Next**: .114 ビルド完了実確認 → 3 並行 stall 再現 run 投入（stall_par2_a/b/c）→ 回収 → stall 再現 dump で main loop spin ループ特定＋root cause（GGPO 設計と並行）。run 9 回収。GGPO 設計はドラフト完了・実装はユーザー明示指示＋G3 合格待ち。

## run 9 クリーン＋.114 ビルド完了＋3 並行 stall 再現 run 投入（2026-12-08 08:4x）

**run 9 結果**（wrapper r089_stall_run9・exit:0・elapsed 37分12秒・meta 2227.38s・`reason=target-vblank` vblank=700022・クリーン終了・通知受領＋自己確認・ack already-recorded）: stall 無し。meta pc=0x297d98 ra=0x297d98（thread1 main pump 待機点＝健康定格）・post_capture frame=1 640x478 gs-read-local:display1（frame.png 278,525 B）・full dump 健全（scheduler/gp_watch/tick_ring/rdram.bin/iop）・`[run] exiting loop`。**6 連続クリーン（run 4,5,6,7,8,9）→ 恒久 stall 1/9（~11%）**。

**.114 ビルド完了**（r089_build_hardening・state=done・buildExit=0・exit:0・通知受領＋自己確認・ack already-recorded）: exe **58,859,008 B @ 2026-12-08 08:46:48 JST**（旧 58,836,992 B @12-07 19:45 から更新・(a)(b)(c)＋hardening 反映）。build.log「コード生成が終了しました」→ link（LNK4006/LNK4088 /FORCE は既有構成）→ `build exit: 0`。EeScheduler.h 変更に伴う LTCG 再コンパイルで ~37分（08:09→08:46）。

**3 並行 stall 再現 run 投入（.114・強化 exe・stall 計装 config）**:
- slug `stall_par2_a`（pid 10496）/ `stall_par2_b`（pid 13736）/ `stall_par2_c`（pid 15576）・profile `unified-runner-only`（更新済み: target 700000・stall 60×300・completion-sema diag/cap 3M・state/callback diag 除去・GS backend pcsx2・per-job dump `%CD%\dump`）・`background_build.ps1 start` で包み non-detached 投入（turn 非保持・build と同一 pattern）。
- **3 run とも remote `state=running`・buildExit=0 確認（08:48 JST）**。jobIsolation により per-job run dir（`C:\Build\jobs\<slug>\run`）＋dump dir 分離・並行可（build-dir conflict gate は isolated job 間スキップ・encoder gate のみ待避）。
- 負荷: GTX 1660 Ti・3 並行（native 640x448・CPU/JIT 律速・moderate・前例 2 の増）。clean run は ~40-80min 見込（並行 contention）、stall run は早期終端。
- 回収: bg-build-notify（各 run terminal）＋保険 wakeup +100m（wku_252e8d552001・due 01:28:40Z）。run.log は local mirror `scratch\relay_artifacts\<slug>\run.log` へ自動回収。**stall 再現時**は .114 dump dir（scheduler.txt/gp_watch.txt/meta.txt/rdram.bin）を回収し解析（thread1 三分岐 in_ready_queue/ready_prio＋gp_watch req_slot（398e78 参照先）＋completion-sema log stall 近傍＋rdram.bin の sub_00297D80 gp 変数 gp-0x79AC=0x2FC6C4 等）→ **main loop（0x123540 領域・jal→sub_00297D80）の spin ループ特定＋root cause 確定**へ。

**投入 run 数集計（2026-12-08 08:5x）**: ローカル run 9（クリーン・結果確定）＋ .114 3 並行（stall_par2_a/b/c・running・結果待ち）。stall ハント総数: run 1-9（local）＋ stall_par2_a/b/c（.114）。恒久 stall 1 捕獲（run 3・dump 喪失・強化 exe で再捕獲試行中）／ stochastic ~11-14%。

**Next**: .114 3 run 回収（通知／wakeup）→ stall 再現 dump で main loop（0x123540 領域）spin ループ特定＋root cause 確定（GGPO 設計と並行）→ 根因確定後改修（判断点は報告・symptom-avoidance 修正禁止・初期化順序変更禁止・heap 容量の根拠なき増量禁止）。GGPO 設計はドラフト完了・実装はユーザー明示指示＋G3 合格待ち。

## .114 stall 再現成功（stall_par2_a/b exit 93）＋dump 解析：main loop 特定・ready-orphan 否定（2026-12-08 09:0x）

**再現成功（.114 3 並行・強化 exe (a)(b)(c)＋hardening）**:
- **stall_par2_a**: exit 93・vblank=1804・meta elapsed 76.85s・`reason=stall`。**post_capture 無し**（live GS read が hang・hardening が dump 保存を優先して exception を飲み硬終了）。
- **stall_par2_b**: exit 93・vblank=1238。a と同一シグネチャ。
- **stall_par2_c**: 健全継続中（最終確認 vblank 114496・completion-sema サイクル正常・stall なし）。→ 再現率 **2/3**（stall は確率的・早期 vblank ~1200-1800 で発生・local の run 3（457924）と同機構の早期インスタンスとみなす）。
- log 共通手順: `[r013:dump-phase] rdram_done/iop_begin/iop_done` → `Error during program execution: resource deadlock would occur`（EDEADLK・live GS read）→ `[r013:watchdog] host-loop-stale rounds=5 approx_stale_s=10 gameThreadFinished=1 dbgPc=0x297d98 dbgRa=0x297d98` → `watchdog-dump-done dir=C:\Build\jobs\<slug>\run\dump` → `rounds=10 sustained after watchdog dump - hard exit 93`。**hard-exit 93 動作確認＝zombie 化せず状態ファイル完全保存（dump hardening の検証成功）**。

**dump 解析（`scratch/relay_artifacts/stall_par2_{a,b}/dump/`・text のみ回収済み・rdram.bin/iop_ram.bin は .114 残留）**:
- **thread1（main pump）三分岐＝ready-orphan 否定**: scheduler.txt（dump-phase・a: seq=25739・ee_cycle=8867199436）thread1 **status=1(Ready)・wait=0・in_ready_queue=1・ready_prio=1**・pc=0x1027a8 ra=0x297d98 sp=0x1feffd0 gp=0x304070 waitEnterVblank=1802 waitCount=2439。**r087/r080 の「Ready なのに queue 不在」懸念は計装 (c)（inReadyQueue/readyQueuePriority）で否定＝scheduler 不変式違反ではなく guest spin**。watchdog.txt（~10s 後・a: eeCycle=8867199492）thread1 status=0(Running) pc=0x293bd8 ra=0x293bd8 sp=0x1feffa0 wait=0。
- **thread2（DMA worker prio=8）餓死確認**: thread2 status=2(Waiting) wait=2(id=4)・**sema4 count=0 waiters=1 lastSignaler=1(thread1)@1802 signalCount=1088＝thread2 waitCount(1089)−1**（b: signalCount=805＝waitCount 806−1）。thread1 が sema4 を signal するのを停止 → thread2 餓死 → DMA/GIF 停止。
- **tick_ring（a）**: vblank 1260→1294→1330→**1804 で凍結**（loop=11400 以降 vblank=1804 一定・**dma=gif=1089 固定**・**pc=0x297d98 一定**・running=0）。pc=0x297d98 は meta dbgPc/dbgRa と一致。
- **thread3/4**: sema9/sema10 待ち（waitCount 5/4・waitAge 長居・通常 idle worker・stall 無関係）。sema3 count=1 未消費（lastSignaler=2）。
- **gp_watch（a）**: record_pool 2fc4c0=0xac88e0・dlmalloc 2c7ed8=0x0 top=0x2c81d8 top_size=0x0（host stub 化 guest dlmalloc・stall と無関係）cb_vars gp-7DA0(signal_sema)=0x9 gp-7D94(pump_sema)=0xa gp-7AA8(flag)=0x1 produce=consume=2・req_ptr 398e78=0x2f9950（slot 中身は静的テーブル 0x5b81e682 等→**計装 (b) の request type 同定は不可決**）。

**main loop 特定（静的解析・`ps2_recompiled_functions_part_000.cpp:147825-147945`）**:
- メインループは **0x123510..0x123570**・`0x123570: bnez $v0, 0x123510`（`part_000.cpp:147934-147944`・`branch_taken_0x123570=(GPR_U64(ctx,2)!=0)→goto label_123510`・`eeCheckpointDue()` で return 可）でループバック。
- ループ本体は 12 関数を直列 call: `func_298460`(0x123510)→`func_2920F0`(0x123518)→`func_2C0710`(0x123520)→`func_122F10`(0x123528)→`func_291F90`(0x123530)→`func_2984D0`(0x123538)→**`func_297D80`(pump・0x123540・jal→sub_00297D80・唯一の call site)**→`func_120150`(0x123548)→`func_123A30`(0x123550)→`func_142300`(0x123558)→`func_1235B0`(0x123560)→`func_1235E0`(0x123568)→`bnez $v0`。$v0 は直前 call（func_1235E0 等）の戻り値で loop 継続判定。
- **tight-spin 仮説**: stall 中 tick_ring pc=0x297d98（dbgPc 一致・凍結・running=0）。dbgPc が yield 時更新ならば **thread1 が yield せずメインループを tight spin**（scheduler へ戻らず vblank 進行停止・thread2 も走らず sema4 signal 停止）。一方 scheduler/watchdog の pc（0x1027a8 syscall / 0x293bd8 func_293BA0 epilogue）は別 instants の snapshot で矛盾・**単発 pc では stuck 点確定不可**（snapshot race）。

**未確定**: spin 中の **actual pc**（tick_ring は dbgPc のみ＝yield 点は凍結するが非yield spin 範囲は不明）＝**メインループ内のどの関数が非yield spin しているか未確定**。確定には **pc-history 計装**（watchdog で thread1 actual pc を連続サンプリング・spin ループの pc 範囲または単点 stuck を記録）が必要。rdram.bin の sub_00297D80 gp 変数（gp-0x79AC=0x2FC6C4 / -0x7940 / -0x7920 / -0x793C / -0x791C / -0x7914 / -0x795C）も未回収。

**Next**: pc-history 計装（thread1 actual pc 連続サンプリング）を scratch/vendor_unified に実装 → .114 再ビルド＋parallel 再 run で spin ループ（非yield 関数）確定 → root cause 確定 → 改修判断（symptom-avoidance 禁止・初期化順序変更禁止・heap 増量禁止・判断点は報告）。stall_par2_c 回収（健全なら clean 700k or 後段 stall）。rdram.bin 回収＋gp 変数解析も並行。GGPO 設計はドラフト完了・実装はユーザー明示指示＋G3 合格待ち。

## spin 診断計装実装（tick_ring executing/livePc）＋ context model 確定・tight-spin 仮説 strong 化（2026-12-08 09:1x）

**context model の確定（静的解析・`EeScheduler.cpp` / `ee_scheduler.h`）**:
- **m_debugPc は dispatch 時のみ更新**: `publishDebugContext(context)`（`EeScheduler.cpp:3306-3312`・m_debugPc/Ra/Sp/Gp store）は dispatch 時（`:669`・thread 実行直前）にのみ呼ばれる＝命令ごとではない。よって tick_ring pc（=m_debugPc・`:4699`）の凍結は「最後の dispatch 以後 re-publish 無し」を示すにすぎない。
- **live pc は currentContext()**: `R5900Context &context = running->activeContext()`（`:657`・**参照**）を `function(m_rdram, &context, &m_runtime)`（`:903`）へ渡す＝recompiled 関数が thread の activeContext を命令ごと更新。`currentContext()`（`:2221-2225`・public）は `&currentThread()->activeContext()`（live）を返す。**m_cpuContext は copy**（`copyMainContextToRuntime` `:3297-3304`・main context のコピー）で live でない。
- **isExecutingGuest()**: `m_guestExecuting` は `function(...)` 実行中のみ true（`:902` true → `:903` function → `:904` false）。dispatch 間／idle では false。
- **stall 検出は watchdog でなく host loop の no-progress ディテクタ**: dma/gif/gs/vif 無進歩 60 サンプルで `r013DumpState("stall")`（`:4717-4730`）。tick_ring は host loop 内記録（`:4690-4713`）で stall 中も loop counter 增加（**host loop は iteration 継続中**）。watchdog（`:4032`・別スレッド・heartbeat）は host loop 完全停止時のバックアップ。

**tight-spin 仮説の strong 化**: m_debugPc=0x297d98（func_297D80 待機帰還点）凍結＝最終 dispatch が thread1 の 0x297d98 帰還。以後 thread1 が `function(...)`（`:903`）内で **yield せず tight spin** → 関数が返回せず m_guestExecuting 真のまま固化 → 再 dispatch 無し → m_debugPc 凍結・vblank/DMA/GIF 無進歩。ready-orphan 否定済み（in_ready_queue=1）＋ thread1 は sema block ではない（Ready/Running・wait=0）ため **guest 側非yield spin が最有力**。ただし単発 snapshot（scheduler pc=0x1027a8 / watchdog pc=0x293bd8 の矛盾）では stuck 点（メインループ 0x123510..0x123570 内のどの関数）未確定。

**spin 診断計装を実装（scratch/vendor_unified・未ビルド・commit 保留）**: tick_ring（R013TickRecord）に 2 フィールド追加：
- `executing`（bool）= `m_eeScheduler->isExecutingGuest()`（`:4701`）。
- `livePc`（uint32_t）= `m_eeScheduler->currentContext()->pc`（`:4702-4703`・live activeContext pc）。
- 記録（`:4708-4713`・aggregate order 一致検証済み）＋ output（`:4643`・`executing=`/`livePc=0x`）＋ struct（`:4144-4150`・コメント付き）。
- **判別基準**: stall 中 `executing=1` かつ `livePc` が狭い範囲巡回 → guest tight-spin（livePc 範囲が非yield spin 関数を特定）。`executing=0`＋livePc 凍結 → blocked/idle。currentContext() の host loop 読取りは spin 中 m_currentThreadId/thread map 不変で安全（pc のみ race・32bit 読取りは diagnostic 許容）。
- 前 section「watchdog pc-history」案は不採用＝tick_ring への isExecutingGuest/livePc 追加が簡潔（host loop が stall 中も iteration するためサンプリング継続・currentContext() が live pc）。

**ビルド投入の前提（stall_par2_c 完了待ち）**: runner-only artifact は共有 exe `scratch\build\PS2Recomp_unified_dev_noltcg_ninja\ps2xRuntime\Release\ps2EntryRunner.exe`（.114 .status artifact 確認・a/b done）。stall_par2_c がこの exe で実行中のため **buildonly（共有 exe 再ビルド）と exe ファイルロック競合** → 完了後投入。stall_par2_c は旧 exe（diagnostic なし・vblank 478698＝68%・健全）で diagnostic 価値なし。

**Next**: stall_par2_c 完了確認 → **buildonly `r090_build_spin_diag` 投入**（unified-buildonly・scratch/vendor_unified 同期込み・計装反映・~37min LTCG）→ 完了実確認（exe 更新日時/サイズ＋build.log 末尾）後 **parallel 再現 run 投入**（stall_par3_a/b/c・unified-runner-only・計装 exe）→ tick_ring `executing`/`livePc` で **非yield spin 関数を特定** → root cause 確定 → 改修判断（symptom-avoidance 禁止・初期化順序変更禁止・heap 増量禁止・判断点は報告）。GGPO 設計はドラフト完了・実装はユーザー明示指示＋G3 合格待ち。

## stall_par3_b 再現＋spin 診断結果：非yield spin＝sceDmaSend stub（pc=0x293bd8）単点 stuck 確定（2026-12-08 10:1x）

**再現（stall_par3_a/b/c・.114・計装 exe (executing/livePc)・unified-runner-only）**:
- **stall_par3_a**: exit 1・run ディレクトリ空・exe 即時終了（出力なし・run.log 990 bytes＝コマンド行のみ）→ transient 起動失敗（b/c は同 exe で成功）→ 再投入候補（低優先・b で再現済み）。
- **stall_par3_b**: exit 93・**vblank=1196**・meta elapsed 59.9s・reason=stall・**post_capture あり（frame=0・hardening 有効）**・dump 完全保存。
- **stall_par3_c**: **clean 完了（exit 0・10:47:27・run.log 214,158,400 B）** — `Game thread returned. PC=0x1027a8 RA=0x297d98` で正常終了・**vblank 500000+ 到達**（line 1134746・completion-sema サイクル正常）・stall なし／EDEADLK なし／dump なし（target-vblank dump 非発生＝game thread が自然 return）→ **stall は確率的（ハードウォールでない）ことを確定**: par3_b は 1196 で stall、par3_c は 1196 を通過し 500000+ まで clean 実行。stall_hunt 集計（.114）: par2_a stall(1804)/par2_b stall(1238)/par2_c clean(478698)/par3_a 起動失敗(無効)/par3_b stall(1196)/par3_c clean(500000+) → 有効 5 run 中 stall 3（probabilistic・race 依存）。

**tick_ring executing/livePc 結果（stall_par3_b・dump `\\192.168.2.114\Build\jobs\stall_par3_b\run\dump\`・rdram.bin/iop_ram.bin 回収済み 32MB/2MB）**:
- **executing=1・livePc=0x293bd8 一定（全 60 サンプル loop=5100..23100・vblank=1196 凍結）**→ **非yield spin＝guest pc=0x293bd8 単点 stuck**（メインループ 0x123510..0x123570 巡回ではない＝stall_par2 の「tight-spin」仮説を**単点 stuck へ修正**・snapshot race は livePc 連続一定で解消）。
- debug context（m_debugPc・dispatch 時のみ更新）: pc=0x297d98 ra=0x297d98（pump 0x297D80 帰還点・凍結＝最終 dispatch 以後 re-publish 無し）tick_ring running=0 → watchdog running_thread=1。dma=gif=785 凍結・gsw=0・vif=0。
- watchdog.txt（dump +10s）: thread1 pc=0x293bd8 ra=0x293bd8 sp=0x1feffa0 status=0(Running) wait=0(id=0)・thread2/3/4 status=2(Waiting)。

**stuck 点の同定（0x293bd8・静的解析）**:
- **0x293bd8＝sub_00293BA0（0x293ba0-0x293bf0・part_014.cpp:62694-62809）の epilogue（`ld $ra,0x20($sp)` → `jr $ra`）＝`jal func_1014E8`（0x293BD0）の戻り点**。
- **func_1014E8＝sceDmaSend stub（sub_001014E8・part_000.cpp:1640-1646）**: `ctx->pc = $ra(0x293bd8); ps2_stubs::sceDmaSend(...)`→**pc=0x293bd8 は stub が sceDmaSend 呼び出し前に事前設定**。submitDmaSend は DMA.cpp:202-205（`setReturnS32(ctx, submitDmaSend(...,false))`）。
- **call chain**: メインループ 0x123540 → pump func_297D80（0x297d98 帰還・kernel call func_1027A0 @0x297D90）→ `jal func_293BA0` @0x297DE0（part_014.cpp:78287-78297）→ sub_00293BA0 → `jal func_1014E8`（sceDmaSend）@0x293BD0 → stub → sceDmaSend → submitDmaSend。
- **epilogue 未実行の証拠**: saved $ra slot [sp+0x20]=[0x1feffc0]=**0x297de8（intact・caller 戻り先）**・live $ra=0x293bd8（上書き無し）→ game thread は **epilogue 前・sceDmaSend stub 呼び出し内 block**。rdram stack scan [0x1feef00..0x1fffffff]（u64）: **0x293bd8 ゼロ件**（epilogue self-loop 否定）。

**thread2（DMA worker prio=8）餓死（stall_par2 裏付け・par3_b 同一シグネチャ）**: thread2 status=2(Waiting) wait=2(id=4)・sema4 count=0 waiters=1 lastSignaler=1(thread1)→ thread1 が sema4 signal 停止 → thread2 餓死 → DMA/GIF 停止。thread3/4 は sema9/sema10 待ち（通常 idle・無関係）。

**否定された仮説**:
- **jump-in 欠落 / 未登録 target**: func_1014E8（register_functions.cpp:71 table[1336]）・sub_00293BA0（:66758-66761 table[413414/413422/413425/413428]・**0x293bd8 も登録 entry**）登録済み・run.log に missing-target/jumpin/guest-branch ログゼロ（grep 確認）。
- **epilogue self-loop（$ra=0x293bd8 で自己 jr）**: saved ra intact（0x297de8）→ epilogue 実行なら `jr $ra`→0x297de8（pump）でループせず・stack 内 0x293bd8 ゼロ件→ 否定。
- **guest sema wait**: thread1 status=0(Running)・wait=0(id=0)→ sema block ではない。

**submitDmaSend は bounded・exact block 点未確定**: chain walk `while (tagsProcessed < kMaxChainTags=4096)`（ps2_memory.cpp:1458）・REFS stall break（:1566-1571）・processPendingTransfers chunk loops 終端（:2042-2285）・gifCopyCount 増分（:2067）は submitGifPacket（:2068）の**前**→ **凍結＝stuck transfer は GIF submit 未到達**。未読 callee: resolveDmaChannelBase（:1352）/ dmaStallBlocks（:1566）/ translateAddress（:1403）/ 入れ子 processPendingTransfers（writeIORegister :1628 autoProcessTransfers）→ processVIF0Data/1Data（:2130/:2188）→ GS backend（pcsx2gs）。**exact block primitive は WinDbg live debug（windbg-ps2recomp-crash-analysis.md 正典）または targeted 計装で要確定**。

**EDEADLK（KI-20261208-37・spin とは別または deadlock 検出終端）**: "Error during program execution: resource deadlock would occur" は dump 後（iop_done・run.log:3914）に出現・stall_par2 解析（本ファイル line 908）は「live GS read」に帰属・game thread（std::thread gameThread・scheduler->run()・:4001-4020）が std::system_error を throw して終了（gameThreadFinished=1・:4020）→ catch（:4014 `e.what()`）。**PS2Recomp source 内に明示的 EDEADLK throw 無し（grep: `#include <system_error>` :36 と main.cpp:108 terminate-handler catch のみ）→ C++ runtime/STL または deadlock 検出経路**。throw site 未確定。
- **refinement（2026-12-08 10:5x・静的再検討・par3_b 再検査）**: ① meta.txt が 6 行で **post_capture 無し** → monitor スレッドの captureR013DumpFrame（:4648）が :4650 に到達せず共同死（live GS read ハング・hardening 経路・par2_a 注記と整合）。② EDEADLK メッセージ位置＝run.log 末尾（dump 時刻 10:11:35 以降）・watchdog 時点（10:11:45）gameThreadFinished=1 → **解釈競合 2 通り**: (A) game thread が sceDmaSend stub 内で ~50 秒 native block の後 EDEADLK を throw（executing=1/livePc 一定＝real block・timeout 付き待機候補）／(B) game thread は早期（elapsed ~15s）に throw して死亡し m_guestExecuting が stuck（:902-904 が exception-safe でない → 全サンプル executing=1 は stale 値）、EDEADLK は monitor の dump 段 GS read throw。**両解釈とも次の一手は同一: 全スレッド throw site 捕捉（WinDbg/cdb first-chance `sxd` または msvc!_CxxThrowException break・.114 headless で cdb 実行可）** → 再現 run 1〜3 回（各 ~2-3 分・.114 hit 率 3/5）で一意化。

**.114 早期 stall（vblank ~1196-1804）**: stall_par2_a/b（1804/1238）と整合・local run（12445+）や旧 0x1e1a70 wall（98500）より早期。「.114 が早期 stall する理由」は未説明（line 907）。

**Root cause（現行置信度・确定ではない）**: .114 stall＝**DMA send 経路のデッドロック**。game thread（thread1・main pump）が vblank ~1196 で sub_00293BA0（pump 0x297D80 ← メインループ 0x123540）から sceDmaSend（func_1014E8）へ入り**単点 stuck**（livePc=0x293bd8・executing=1・epilogue 未到達）。thread1 が sema4 signal を停止 → thread2（DMA worker prio=8）餓死 → DMA/GIF 凍結。game thread は最終的に EDEADLK で終了。**spin 診断は非yield spin を sceDmaSend DMA stub として特定＝stall_par2 の「メインループ tight-spin」仮説を DMA send 経路内の具体単点 stuck へ refine**。submitDmaSend 内の exact block primitive は live debug 待ち。

**Next**: stall_par3_c 回収（健全→clean 700k or 後段 stall／stall→同一シグネチャ裏付け）→ **WinDbg live debug（または targeted 計装）で submitDmaSend 内 exact block 点を確定**（resolveDmaChannelBase / dmaStallBlocks / translateAddress / processVIF0Data/1Data→GS / EDEADLK throw site）→ root cause 確定 → 改修判断（symptom-avoidance 禁止・初期化順序変更禁止・heap 増量禁止・**DMA/runtime 大規模改修は禁止事項→判断点は報告しユーザー判断**）。stall_par3_a 再投入（transient 起動失敗）。GGPO 設計は完了済み（commit 3c44df7・push 済）→実装はユーザー明示指示＋G3 合格待ち。

## EDEADLK throw 機構確定＋診断計装コード作成（2026-12-08 11:2x）

**EDEADLK throw 機構の確定（実測・MSVC 14.44.35207＝BuildTools・本プロジェクトビルドと同一ツールセット）**:
- 二重メッセージ `"resource deadlock would occur: resource deadlock would occur"` は MSVC `std::system_error(errc, msg)` で msg が code の標準メッセージと同一のときの特徴的指紋（`docs/ai/tmp/eadlk_origin_test.cpp` 実測）。
- throw 源候補の実測結果: ① `std::thread::join()` self-join → 二重メッセージ一致（`<thread>:129-130` `_Throw_Cpp_error(_RESOURCE_DEADLK_WOULD_OCCUR)`）。② **`std::mutex::lock()` same-thread re-entry → 二重メッセージ一致**（`<mutex>:51-63` `_Mutex_base::lock()` → `_Mtx_lock` 失敗 → 同 throw・MSVC 14.44 は /O2 Release でも plain mutex re-entry を既定検出）。③ `std::recursive_mutex` re-entry → throw 無し（対照）。④ Win32 エラーコード 36 直呼び → 別メッセージ（不一致・否定）。
- **game thread の DMA 経路に join は存在しない**（join は shutdown のみ: ps2_runtime.cpp:4927/:4933・main.cpp:46/:90・gs_pcsx2_backend.cpp:146/:174）→ **mutex same-thread re-entry が最有力**。ただし静的解析で二重ロック候補は見つかっていない（g_dmaStubMutex/m_completedDmacMutex/Adapter m_mutex/m_eventMutex はすべて short-scoped・単一階層）→ runtime 捕捉で throw 点を特定する。
- **timeline 確定（stall_par3_b・run.log）**: job-runner は `cmd /c "(runCmd) >> run.log 2>&1"` 単一ハンドルで stdout/stderr をリダイレクト → ログ順序は信頼可能。par3_b は dump phase 完了（:3913 iop_done）後に EDEADLK（:3914）→ **解釈A（game thread は stall 中も生存・dump 開始後に throw）を支持**。std::cerr は非バッファ＋cout 明示 flush で順序保証。
- watchdog 説明: monitor は `captureR013DumpFrame`（live GS readLocal cv.wait・worker stuck）でハング → host-loop-stale rounds=5（10:11:45・gameThreadFinished=1）→ rounds=10 exit 93（10:11:55）。`[pcsx2gs-error]` ログ無し → GS worker は throw していない。
- **R1/R2 未解決**: R1=game thread が submitDmaSend チェーン内で native block（候補: `enqueueWork` の queue>64MB cv.wait・gs_pcsx2_backend.cpp:424-431・limit :27。last summary では queue_bytes=36.8MB）／R2=guest spin loop（dispatch 無し・ctx->pc 0x293bd8 凍結）。**判別器: game thread の CPU 時間（GetThreadTimes）— spin は CPU 消費（上昇）、block はしない（横ばい）**。

**否定された仮説（静的・par3_b 再検査）**: dispatchIrq の block（EeScheduler.cpp:2030-2063 は queueInvocation のみ・非 block）／m_eventMutex の dispatch 跨ぎ保持（全箇所 short-scoped・waitForEvent は unlock して return）／EeDispatcherTransfer を EDEADLK の源とみなす（空構造体・内部 catch :649/:683/:907）／GS worker throw（[pcsx2gs-error] 欠如）／dmaStallBlocks の spin（:1713-1735 bounded check）／self-join（game path に join 到達経路なし）。

**診断手法の検証（docs/ai/tmp・ローカル実測）**:
- **SEH `__try/__except` throw 捕捉は破棄**: filter が EXCEPTION_CONTINUE_SEARCH＋C++ throw＋外側 C++ catch → crash 0xC0000409（`seh_variants.cpp`）。EXCEPTION_EXECUTE_HANDLER は例外を飲み込み ExceptionAddress は throw site ではない。C2713 で `__try`+try/catch 同一関数も不可。
- **VECH（first-chance `AddVectoredExceptionHandler`）は有効**（`vech_throw_test.cpp` 実測）: e06d7363 を unwinding 前に捕捉・`CaptureStackBackTrace` は throw-site frame を含む（exe 範囲内）・C++ EH 挙動を破壊しない（empty-struct throw も正常 catch）。
- **suspended-thread `StackWalk64` は有効**（`stackwalk_test.cpp` 実測）: `SuspendThread`+`GetThreadContext(CONTEXT_FULL)`+StackWalk64（`SymInitialize`+`SymFunctionTableAccess64`/`SymGetModuleBase64` コールバック）→ exe+DLL フレーム正しく取得（block 中 worker スレッドで検証）。
- **ThreadNaming.h と windows.h は同一 TU 共存不可**（`tn_win_test.cpp` 実測: C2371 HMODULE 再定義 minwindef.h:251・C2556/C2373 GetProcAddress）→ 診断コードは別 TU 配置が必須。ps2_runtime.cpp は ThreadNaming.h を include（:11）のため windows.h 直接追加不可。

**診断計装コード（scratch/vendor_unified・作成済み・未検証・commit 保留）**:
- 新規 `include/runtime/ps2_stall_diag.h` + `src/lib/Kernel/ps2_stall_diag.cpp`（ps2_runtime 静的ライブラリ・Kernel glob 自動 pickup・CMakeLists 変更不要・ThreadNaming と別 TU で windows.h/dbghelp 競合回避）:
  - `installThrowSiteVech()`: first-chance VECH（idempotent）— e06d7363 ごとに thread_local `ThrowSiteRecord{frames[16],frameCount,recAddr,hits}` へ `CaptureStackBackTrace`。
  - `logLastThrowSite(where)`: 直近 throw の native stack を `[throw-site] where=... hits=... recAddr=0x... frame[i]=0x...` で cerr 出力。
  - `threadCpuMs(handle)`: `GetThreadTimes` の kernel+user 累計 ms（R1/R2 判別器）。
  - `captureAllThreadStacks(dumpDir)`: `CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD)`→各スレッド Suspend/GetThreadContext/StackWalk64（48 フレーム・モジュルベース+オフセット付き）→`all_thread_stacks.txt`→Resume。
- `src/lib/ps2_runtime.cpp`: ① `runtime/ps2_stall_diag.h` include（:11 後）。② gameThread 生成前に `installThrowSiteVech()`。③ game thread catch に `std::system_error` 句追加（code/category/vblank/dbgPc + logLastThrowSite）＋既存 2 catch に logLastThrowSite。④ `r013GameThreadHandle`（`gameThread.native_handle()`・Windows のみ）。⑤ R013TickRecord に `gameCpuMs` 追加＋monitor サンプルで `threadCpuMs` 取得＋tick_ring 出力に `gameCpuMs=`。⑥ `r013DumpState` 先頭（create_directories 直後・hang し得る captureR013DumpFrame より前）で `captureAllThreadStacks(r013DumpDir)`。
- `src/lib/Kernel/EeScheduler.cpp`: ① include 追加。② dispatch の `catch (const EeDispatcherTransfer &)` と `catch (...)` の間に `catch (const std::system_error &)` 追加（guestExecuting/m_running クリア・publishSnapshot・[ee-scheduler:system-error] code/category/what/thread/dbgPc + logLastThrowSite・**rethrow 維持**→game thread 側 catch へ伝播）。

**ビルド投入経路（確定）**: ローカル構文ゲート = `background_build.ps1 start par4_diag_local_build`（`tools/analysis/r004/ninja_main_dev_noltcg.ps1 -Mode build`・実行中）→ 成功後 **.114 `unified-buildonly`**（共有ビルドディレクトリ `C:\Build\HokutoConvert\scratch\build\PS2Recomp_unified_dev_noltcg_ninja` を /Zi /DEBUG:FULL /MAP で再ビルド・PDB/MAP 更新・jobIsolation なし＝shared dir）→ **`unified-runner-only` 1〜3 回**（stall 率 60%・vblank~1200-1800・各 ~2-3 分）→ 回収: `all_thread_stacks.txt`＋tick_ring（gameCpuMs）＋`[throw-site]`＋run.log＋`.114` shared dir の `ps2EntryRunner.map`（38MB・オフラインシンボライズ用・cdb 不使用）→ R1/R2 と throw 点を一意化 → root cause 確定 → 改修案をユーザー判断として報告。

## par4c stall 捕獲ループ（計装 exe・.114・2026-12-08 12:5x〜）

**前提（par4b_diag_build 完了・2026-12-08 12:54）**: exit 0・35分25秒・.114 共有 exe 58,863,616 B / map 38,494,624 B / pdb 175,681,536 B（12:54:44 更新）。**dump ハング修正の実確認済み**: .114 同期元 `ps2_stall_diag.cpp` は context-only captureAllThreadStacks（StackWalk64/dbghelp 除去・GetCurrentThreadId で現スレッド skip）＝ observe_baseline_2 で dump 完全保存（all_thread_stacks.txt 3169 B・frame.png 239168 B）を確認済み。Trade-off: call chain 喪失・RIP + gameCpuMs で R1/R2 判別は維持。

**par4c run series（unified-runner-only・各 run 投入 → ~100秒後に dump/run.log 判定 → stall なら harvest・clean なら relay stop + 再投入）**:
- **par4c_run1**: non-stalling — vblank 168,493 まで進行・dump 空・run.log 45MB・completion-sema サイクル正常（deadlock なし）→ ssh relay `stop par4c_run1` で停止（state=stopped 確認）→ ack（already-recorded）。
- **par4c_run2**: non-stalling — vblank 85,276・dump 0 ファイル・`[missing-target:graceful-return] target=0x1e1a70` 反復（KI-20261204-25 既知壁・graceful で継続・stall ではない）→ relay stop。
- **par4c_run3**: non-stalling — vblank 84,872・dump 0・stall/R013/deadlock/throw-site マーカー ゼロ（grep 確認・R013 は環境変数設定行のみ）→ relay stop。新規観察: vblank 65479 で `target=0x1f9190` missing-target（graceful・単発）、vblank 81214 以降 `target=0x1e1a70` が毎 vblank 級で反復（log 占有・graceful-return）。
- **par4c_run4**: non-stalling — vblank 48,022・dump 0・マーカー ゼロ（連続4回 clean）→ relay stop。
- **並行投入へ移行（run5-7）**: .114 の job-runner を inspected — **Parallel-relay gate（2026-12-07・job-runner.ps1:122-142）は「build-dir 競合時のみブロック」**（旧 global serialization は縮小済み）・`Test-HasActiveJob`（:81-105）は**未呼び出しのデッドコード**（grep: Test-EncoderActive のみ :66/:266 で呼ばれる）・`unified-runner-only` は `jobIsolation: true` + runCommand が `%CD%\dump`／`%CD%\gs_cache`（各 job dir 固有）+ exe 絶対パス参照 → **runner job の並行実行は gate 上許可・dump 競合なし**。投入時 .114 はアクティブ job ゼロを確認済み。**par4c_run5/6/7 を並行投入**（pid 3488/7420/10652）→ wall-clock あたり捕獲確率 3倍。並行による CPU 競合は timing 環境を変えるが、捕獲された dump は EDEADLK throw 点一意化に十分有用（stall_par3_b も並行下だった可能性）。clean run は vblank 速度低下で ~30分→ Longer になる見込み（90分 timeout 内）。

**確率評価**: par4b build で連続 4 clean（168k/85k/85k/48k・run4 は ~100秒時点で停止）。旧 stall_hunt 集計は有効 5 run 中 3 stall（par2_a/b・par3_b・vblank 1196-1804）→ 率 ~17-60%。連続 4 clean の生起確率は率 25% なら ~32%・17% なら ~48% で統計的に異常ではないが、par4b の変更（dump ハング修正は stall 経路のみ・VECH install は起動時1回・gameCpuMs サンプリングは monitor loop のみ）が stall 率に影響している証拠はないが未検証。clean run は target 700000 へ ~30 分运行するため、stall 窓（vblank ~1200-1800・投入後 ~5秒）通過直後 ~100秒で判定するサイクルを維持。並行 3 本投入で 1 サイクル 3 試行。

**relay stop 経路（実運用確認・3回）**: `ssh -i C:\Users\fujim\.ssh\kilo_build_relay -o BatchMode=yes fujim@192.168.2.114 "stop <slug>"` → .114 ssh-dispatch.ps1（Kilo key forced command）が relay verb を receive-build.ps1 へ → job-runner Stop-ProcessTree（taskkill /PID /T /F）。`background_build.ps1 stop` はローカル追跡プロセスのみ殺すため remote job には届かない。

## Root cause 確定: enqueueWork の m_mutex double-lock（par4c_run6 捕獲・2026-12-08 13:3x）

**捕獲**: par4c_run5/6/7 並行投入（run5 は並行起動時の file-lock artifact で failed — 「別のプロセスで使用されているため build.log にアクセスできません」・transient・stall ではない／run7 は clean 進行中 vblank 147,630・dump 0）→ **par4c_run6 が stall 捕獲**: `[r013:dump-start] reason=stall`・vblank=1238・meta elapsed 55.77s・dump 11 ファイル完全・`[ee-scheduler:system-error] code=36 thread=1 dbgPc=0x293bd8`・VECH `[throw-site]` hits=2692/2694 捕捉・watchdog host-loop-stale exit 93。harvest 済み: `scratch/runs/par4c_run6_stall/`（dump 一式 + run.log 505,684 B）。

**R1/R2 解決（par3_b の未解決を解消）= R1（native block）**:
- tick_ring: gameCpuMs **0x678（1656ms）で 60 サンプル全程横ばい**（loop 6300-24300・vblank 1238 凍結）→ spin でなく block（spin なら CPU 上昇）。
- all_thread_stacks.txt: **全 40 スレッド rip が system wait 関数**（0x7ff9337cd6d4 等の ntdll/kernelbase wait）→ exe code での spin ゼロ・全スレッド native block。
- executing=1 + livePc=0x293bd8 凍結 = m_guestExecuting stale（host block 中 dispatch 未帰還）+ guest pc は sceDmaSend stub 帰還点。par3_b と同一シグネチャ → **par3_b も本バグだった可能性高い**（当時は R1/R2 未解決・throw-site 計装なし）。

**throw 点の一意化（VECH frames → MAP シンボライズ・exe_base=0x7ff62a020000・docs/ai/tmp/par4c_run6_frames_symbolized.txt）**:
- dispatch capture（hits=2692・元 throw）の exe チェーン（外→内）: `sub_00293BA0`（guest・par3_b の stuck 関数と同一）→ `dispatchGuestBranch` → `sub_001014E8`（**sceDmaSend stub**・+0x1d 小デルタで確実）→ [DMA 処理: read32/processPendingTransfers/submitGifPacket] → `submitGif`（pcsx2gs）→ CRT（0x7ff91… モジュール）→ RaiseException（recAddr=0x7ff9310c5369）→ VECH。
- game-thread capture（hits=2694・rethrow）: `EeScheduler::run`（catch 内 rethrow・inlined）→ `PS2Runtime::run` → スレッドルート → rethrow 伝播を確認。
- large delta（_Xran/_Unchecked_erase/iDisableDmac/submitGif+0x12d 等）は nearest-public artifact（static/ラムダ未登録）だが、chain の形状は par3_b 予想（sceDmaSend → submitDmaSend → processPendingTransfers → submitGifPacket → GS backend）と一致。

**root cause = `gs_pcsx2_backend.cpp:432` の m_mutex double-lock**:
```
:424  if (m_queueBytesLimit != 0 && m_queueBytes.load() + needed > m_queueBytesLimit)  // queue > 64MB のみ
:426      lock.unlock();                                      // caller（submitGif :221 が lock 済み）の m_mutex 解放
:427      std::unique_lock<std::mutex> waitLock(m_mutex);    // waitLock が m_mutex 取得
:428      m_cv.wait(waitLock, pred);                         // 終了時 waitLock が m_mutex を再保有（cv.wait  semantics）
:432      lock = std::unique_lock<std::mutex>(m_mutex);      // ← waitLock が保持したまま再ロック = 同スレッド再入 → EDEADLK throw
```
- `kDefaultQueueBytesLimit = 64MB`（:27・`PS2X_PCSX2GS_QUEUE_BYTES` で override 可・par4c profile は未設定＝default）。**この分岐は GS queue が 64MB を超えた時のみ実行** → GS worker の処理遅延／大型 GIF packet に依存 = **race/timing 依存 → stochastic stall**（par4b build で run1-4 clean・run6 のみ捕獲と一致）。
- EDEADLK（code 36）は MSVC `std::mutex::lock()` same-thread re-entry の指紋（eadlk_origin_test.cpp 実測・line 987）。:432 の temporary unique_lock 構築が m_mutex を再ロック → _Mtx_lock 失敗 → `std::system_error(36, "resource deadlock would occur")` throw（二重メッセージ一致）。
- **因果チェーン**: queue >64MB → enqueueWork backpressure 分岐 → cv.wait block（**R1**・game thread native block ~55s・queue が Limit 以下になるまで）→ host loop 無進歩 → stall 検出 + dump（R1 捕捉）→ cv.wait predicate 成立 → return → **:432 double-lock → EDEADLK throw** → EeScheduler::dispatch catch（log）→ rethrow → game-thread catch（log・gameThreadFinished=1）→ watchdog host-loop-stale → exit 93。
- thread2（DMA worker）は sema4 待ち餓死（lastSignaler=1・signalCount=805・dma=gif=806 凍結）= game thread が sema4 signal 停止の帰結（par3_b line 965 と同一）。

**証拠品質**: code-level double-lock は**確定**（source 読取り・:427 waitLock が :432 まで生存し m_mutex 保持）。throw 点帰属は**strong inference**（chain + EDEADLK 指紋 + 実測実験 + 分岐の probabilistic 性）— live debug（WinDbg）未だが、**改修 + 再 run で stall 消滅すれば確定**。

**詳細設計作成済み（2026-12-08・`docs/ai/reference/gs-queue-backpressure-fix-design.md`）**: 設計検証で **stall は2つの独立欠陥の合成**と判明 — 両方とも修正が必要（片方では不完全）。
- **欠陥 B（double-lock・上記）**: `enqueueWork:432` が waitLock 保持中に m_mutex 再ロック → 同スレッド再入 → EDEADLK throw。**修正 B**: :425-433 を `m_cv.wait(lock, pred)` のみに置換（caller lock は submitGif:221 等で locked 済み = cv.wait precondition 充足・waitLock + 再ロック除去・本ファイル他 cv.wait :289/:319/:362/:404 と同パターン）。
- **欠陥 A（lost wakeup・新規検出）**: worker が GIF drain（`updateQueueBytes:488` で m_queueBytes 減算）後 `m_cv` を **notify しない**（process() の notify は Snapshot/Save/Read/error のみ・GIF case :678-691 は notify 無し・maybeLogSummary :801 も notify 無し）→ backpressure 待機者が queue が limit 以下に下がっても wake されず spurious wakeup まで block = **run6 の ~55s stall 主因**。**修正 A**: worker ループ :488 の後に `m_cv.notify_all()` 追加（drain 時に待機者 wake → predicate 再評価 → 進行）。
- **なぜ両方必要か**: B のみ → lost wakeup 残存で ~55s stall 残る（crash のみ消滅）。A のみ → promptly wake して :432 double-lock に即到達し crash が頻繁化（悪化）。A+B → promptly wake + 再入なし = 完全解決。
- 影響 caller 全 6（submitGif/vsync/reset/snapshot/save/read）precondition 確認済み・guest 状態不変（host-side concurrency のみ）・queue limit/process logic 不変 → 非退行。残存リスク（正当 backpressure block・run5 型 file-lock artifact・0x1e1a70 jump-in 壁）は設計書 §11。
- **禁止事項との整合**: symptom-avoidance でなく genuine bug fix（lost wakeup + double-lock=UB）。~8 行 targeted 修正（単ファイル）で「DMA/runtime 大規模改修」非該当・generated guest code 非該当（hand-written runtime）だが **実装はユーザー判断ゲート**。
- 検証計画（設計書 §8・承認後）: 両修正 → ローカル構文ゲート（ninja dev）→ .114 unified-buildonly → unified-runner-only 並行 3-5 run → crash 消滅（system-error/throw-site ゼロ）+ stall 消滅（clean 高 vblank・gameCpuMs 横ばい長期区間なし）+ 非退行（state hash）→ root cause 確定 → KI-20261208-37 クローズ候補。

## 実装＋検証進捗（2026-12-08・ユーザー実装承認 received）

**実装（§5 の両変更・scratch/vendor_unified のみ）**: `gs_pcsx2_backend.cpp` に修正 A（worker ループ :485 `updateQueueBytes(work);` 直後に `m_cv.notify_all();`）+ 修正 B（`enqueueWork` の unlock/waitLock/再ロック除去 → `m_cv.wait(lock, pred)` のみ）を適用。net -2 行（1263→1261）。queue limit/work 処理/初期化順序/heap 不変・コメント追加なし。読取り検証済み（:424-430 wait(lock)・:485-486 notify_all）。

**検証 step 1 ローカル構文ゲート PASS**: `ninja_main_dev_noltcg.ps1 -Mode build`（増分・dev LTO OFF）→ gs_pcsx2_backend.cpp.obj コンパイル（302,245 B @14:07:34）→ ps2_runtime.lib → ps2EntryRunner.exe リンク（58,789,888 B @14:07:41・実確認）→ エラーなし。**注**: script の BuildDir は `scratch/build/PS2Recomp_unified_dev_noltcg_ninja`（2026-12-07 に main_dev→unified_dev 変更・script :12）＝AGENTS.md 正典コマンドの `PS2Recomp_main_dev_noltcg_ninja` 記載は古い（AGENTS.md は write-protected・known-issues 側で記録予定・本タスクは続行）。

**検証 step 2 .114 unified-buildonly 完了（実確認）**: `gsfix_build` exit 0・14:44:28。exe 58,863,104 B / map 38,493,454 B / pdb 175,681,536 B（全 @14:44:27・プレースホルダ 2MB から実 exe へ更新）+ build.log `build exit: 0`（LNK4006/4088 は par4b と同一の既存警告）。通知 ack・保険 wakeup 取消。

**検証 step 3 進行中**: unified-runner-only 並行 5 run（gsfix_run1..5・pid 10312/20432/18060/4884/9964・14:4x 投入）全 state=running（run5 型 file-lock 失敗なし）。target 700000（profile 既定）・~30-35分見込み（並行・CPU 競合で vblank 減速可能性）。評価: crash 消滅（[ee-scheduler:system-error]/[throw-site]/EDEADLK ゼロ）+ stall 消滅（clean 高 vblank・reason=stall dump 非発生・gameCpuMs 横ばい長期区間なし）+ 旧 stall 窓通過（vblank>1800）。**backpressure 発火確認**: run.log の `[pcsx2gs-summary]` queue_bytes（64MB=67,108,864 Near/above で分岐発火の証・発火後 clean 完走 = fix の直接確認）。全 run で queue_bytes 高値なし = backpressure 経路未検証 → code fix + 非退行が証拠、targeted run（PS2X_PCSX2GS_QUEUE_BYTES 低下で発火強制・profile/env 要 override）はオプション強化。

**Next**: step 3 run 完了（~40分 wakeup）→ 上記評価 → **step 4 非退行**: `r011_state_hash_compare.py <known-good log> <fixed log>` で common vblank `DETERMINISTIC`・`fields_first_diff={}` → 全通過なら root cause 確定・task file「変更内容」更新 + decisions/ 記録 + KI-20261208-37 クローズ候補として報告（known-issue 更新/archive は報告に委ね・こちらでは行わない）。失敗・退行は範囲を広げず記録して報告し停止。.104 観測 run／状態検出は待機中並行進行（ローカル runner simultaneous 1・observe_circle_1 完了済みで local 空き）。GGPO 設計は完了済み（commit 3c44df7）→ 実装はユーザー明示指示 + G3 合格待ち。

## Step 3 評価結果（2026-12-08 15:3x-15:4x・gsfix_run1..5 全完了・全 5 run clean）

**全 run 完了（.114・unified-runner-only・target 700000）**: state=done・exit 0・runExit 0・crash マーカー（ee-scheduler:system-error/throw-site/EDEADLK/deadlock）ゼロ・`reason=stall` ゼロ・meta reason=target-vblank: run1 vblank 700010/3166s・run2 700032/3153s・run3 700030/3130s・run4 700140/3100s・run5 701225/2940s → **旧 stall 窓（>1800）通過・clean 完走・crash 消滅・stall 消滅**。

**backpressure 発火確認 = サンプト Points 未確認**: `[pcsx2gs-summary]`（1024 vblank ごと・計 683-684 行/run）の queue_bytes サンプル peak: run1-3 **67,038,288 B（64MB limit の 99.9%）**・run4 26,744,320・run5 2,108,288 → above-limit サンプルゼロ。enqueue 時点の block は log 残さず、サンプル間隔の真 peak は不明 → **発火の直接確認は不完全**。

**step 4 非退行（state hash）= 実施不能**: 全 5 run で hash_lines=0（unified-runner-only profile は PS2X_STATE_HASH 未設定）。pre-fix exe 成果物は gsfix_build で上書き済み → known-good の hash 付 log 不在。**代替証拠**: 修正 exe 上の auto-op 決定論ペア（系統B task・2026-12-08）— scenario 経路（AUTO_OP 未設定）は common vblank 50 点で `DETERMINISTIC`・`fields_first_diff={}` → 修正 exe の scenario 経路決定論は成立。closed-loop 経路は NON_DETERMINISTIC（press anchor 変動・系統B task 記録・ユーザー判断待ち）。

**targeted 発火実験（ローカル・env override のみ・コード変更なし）**:
- `gsfix_bp_target_1`（PS2X_PCSX2GS_QUEUE_BYTES=8MB・target 5000）: attract の queue サンプル peak 52,160 B → **発火せず**・clean（vblank 5012・8.4s）。
- `gsfix_bp_target_2`（16KB・target 5000）: **backpressure は発火したが EDEADLK throw ゼロ（fix B 有効）・一方 guest が vblank 143 で凍結** → stall 検出 + watchdog host-loop-stale → exit 93。summaries=0 のため queue 状態不明・**原因未診断**（dump: `scratch/runs/gsfix_bp_target_2/`）。rules により記録＋報告して停止・スコープ拡張なし。Open question: 凍結が想定スロットリング（limit が持続 drain 率未満）か、backpressure 待ち経路の残存欠陥（guest 駆動 presentation との循環待ち等）か。

**結論**: root cause（code-level double-lock + lost wakeup）は確定・fix 実装済み・5 run clean で crash/stall 消滅を確認。**残る検証ギャップ**: (1) backpressure 発火の直接確認（サンプル above-limit ゼロ）、(2) bp_target_2 の凍結原因。KI-20261208-37 はクローズ候補として報告（更新/archive はユーザーに委ねる）。詳細: `docs/ai/decisions/2026-12-08-gs-queue-backpressure-fix-verification.md`。

## Verification

- r032 案A/案B build+run（2026-12-05・経過 6分14秒）: `background_build.ps1 start main_wall_diag_1`（内部 = `tools/analysis/r004/main_wall_diag_build_run.ps1` → ninja 増分ビルド exit 0 → `PS2X_WALL_DIAG=1` → `tools/analysis/r004/main_run_capture_fullenv.ps1 -DumpDir scratch/r032_wall_diag`）→ exit:0・exe 17:37:56 更新（56,801,792 bytes）・dump 10 ファイル @17:43:50・ログ末尾 `[run] exiting loop`（完了判定は終了コード＋ログ末尾＋成果物日時で確認）。
- 非退行検証: `python tools/analysis/r011_state_hash_compare.py scratch/main_wall_gpu_fullenv_1_run.log scratch/main_wall_diag_1.log` → common vblank 100..191500（1915）`DETERMINISTIC` `fields_first_diff={}` → 診断 log 追加が guest 状態に影響なし・r031 との逸脱なし。

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）
