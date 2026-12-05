# リモートタスク報告：通信処理本体の完了条件解析の引き継ぎと残件実施

**Date**: 2026-12-05
**Task**: `docs/ai/tasks/2026-12-05-hokuto-comm-analysis-handover.md`（受領元: remote-tasks/2026-12-05-hokuto-comm-analysis-handover.md・受領コミット `94366ee`）
**Project**: HokutoConvert（`S:\Documents\Kilo_Commons\HokutoConvert`）
**Branch**: `experiment/r010-callback-stack-isolation`
**Task Status**: 完了（`task_manager end` 済み・current-task.tsv 参照行削除済み）

## 完了した件数／総数

**5／件中 5 件 — すべて完了。**

| # | 実施内容 | 結果 |
|---|---|---|
| 1 | §35-1 gp-0x78DC の active writer 特定 | 完了：setter 不在・active path はデッドコード |
| 2 | §35-2 0x364510 の writer 特定 | 完了：host GetOtherData の IOP→EE コピー・最終 writer は IOP 側 producer |
| 3 | §35-3 RPC consume 0x18 / request 0x11 ↔ IOP handler 0x00056734 の dispatch 接続確定 + mapping | 完了：rpcNum 同一値・mapping statusIndex {1,5,9,11} |
| 4 | 入力線の次手 (a)：pad2 socket open / libpad 初期化観測点 + Stage 0 run | 完了：観測点追加・target-vblank 8000 で初期化未開始を確認 |
| 5 | ヒープ案B の正式採用記録 | 完了：decisions §17 追記・定数不変 |

記録物：主タスクファイル `docs/ai/tasks/2026-12-02-review-closeout-mainline-capture.md` に **その35** を追記（Status/Next Action 更新済み）、`docs/ai/current-task.tsv` は task_manager 経由で更新（主タスク・入力線・r010 の3行）、known-issue `KI-20261205-32` 新規作成。

## 実施内容

### 1〜3. §35 通信完了条件静的解析（静的解析のみ・新規 run/build/dump なし）

reuse: `scratch/r018_stall_dump_main_fullenv_2165f0`（apply_2165f0_fullenv_run 終端 wall・vblank=166348・pc=0x1e1a70・dma/gif=53310）、`scratch/r024_main_no_diag_wall_1`（退行 run 終端・vblank=12430・pc=0x28a1b4）、`scratch/status_gate_fields_r024.txt`（再取得なし）。引き継ぎ確定事項（§34 以降・未記録分）は前提として取り込み、再調査していない。

- **35-1 gp-0x78DC（0x2FC794）**: generated コードの網羅検索（gp 相対 decimal・絶対・FAST_WRITE32 形）で直接アクセスは read `0x29DB1C` と clear `0x29DBF4` の2のみ。**non-zero を立てる writer は存在しない**（host 側 guest RAM 書き込み経路・IOP DMA も含む）。active table `0x365230` への書き込み元なし（r018/r024 とも全ゼロ）。handshake sema gp-0x7D9C(id11)/gp-0x7D7C(id8) は sub_0029B640 でのみ作成・active path でのみ signal、EE 側 WaitSema 不在。host `g_rpc_active_queue`（RPC.cpp）は host 内部の t_SifRpcDataQueue チェーン先頭で gp-0x78DC と**無関係**（登録 queue は 0x35FC0 のみ）。→ sub_0029DAF0 の active 入口 path（0x29DB2C-0x29DC0C）は到達不能デッドコード。RPC 完了は consume path でのみ進行。§29 仮説と整合。
- **35-2 0x364510**: generated 側は read のみ（part_014.cpp:107627 / 0x29d9fc）。**writer = host `sceSifGetOtherData`（Kernel/Stubs/SIF.cpp:383）の IOP→EE コピー**：source=gp-0x78CC=0x1C7F40（IOP RAM・有効）、dest=0x364490・size=132 → 0x364510 = source offset 0x80。最終 writer は IOP 0x1C7F40+0x80 を埋める IOP 側 producer（RPC handler 0x00056734 の背後のゲーム IOP モジュール）。flag 分岐は**§28 記述の精密化**：GetOtherData は 0x364510 の値に関わらず両分岐とも呼ばれ（0 側は memcpy(0x364540←0x364490)+36 entry gate clear 後に fall through）、flag が選ぶのは local 再処理の有無のみ。dump とも 0x364510=0 → 最終コピー時の IOP source[0x80]=0。
- **35-3 dispatch 接続**: `func_106830` = `ps2_syscalls::sceSifCallRpc` 直呼び stub（part_000.cpp:25705）。consume path（sub_0029DAF0・0x29DCA4-0x29DCD8）と request pump RPC 尾部（sub_0029D7D0・0x29d8b0-0x29d988）はともに entry offset0 を rpcNum として `$a1` 経由で渡す（client=0x3873C0 は lui/addiu で構成）。host 側は `$a1`→`RpcRequest.function=rpcNum`→`IopRpcBridge::handleRpc`（sid=0x1010101）→`executeGuestFunction(0x00056734, rpcNum, buffer=0x98940, sendSize, 0, gp)`→**IOP handler 0x00056734 の第 1 引数（$a0）= rpcNum**。よって**引き継ぎの重要な未確定点を解消：consume command 0x18 と host RpcRequest.function=rpcNum=0x18 は同一値**（ゲーム側 queue 値だけではない）。runtime evidence（r018 wall）：request entry 16件すべて offset4=1（消費マークは RPC 尾部之后の 0x29d97c に書き込み）→ 全 request が rpcNum 0x11 で dispatch 完了。RPC consume queue drained（produce=consume=0x31=49）。最終 RPC=0x1A（client->command と server rpc_number 一致）。**mapping**：request entry offsetC=statusIndex-1、消費済み 16 entry は statusIndex {1,5,9,11} 由来（handler 0x27EA00=si9/11・bc=02、0x27F5D0=si1/5・bc=03）。gate 値は §34 activation 設計と整合（bc=03: idx01-08+13、bc=02: idx09-12、bc=01: idx14-27=sub_0027F1F0 の14回、idx28-36 ゼロ）。
- **wall 性格の修正（副次確定事項）**: 引き継ぎ「デモ再生後に通信処理の完了待ちで停止」は成立しない。r018 wall は main thread（thread1・prio 0/1）が `jalr $a0`（0x1d5754・block 0x1d5720-0x1d5770・record manager 文脈）で**未登録の return stub 0x1e1a70**（word=0x3e00008=`jr $ra`・後続 nop・実関数 prologue は 0x1e1a80）にジャンプ → `[guest-branch:missing-target]` + `[EeScheduler:missing-target]` → EeScheduler.cpp:738 `makeDormant` で **thread1 殺伤（Dormant・status=5・wait=0）** → runnable thread 無しで `run()` return → EE 凍結（vblank=98500 以降 ram/ctx hash 固定）→ R013 stall detector 発火。thread2/3/4 は空 sema（4/9/10）への Waiting で正しく idle、通信 queue は全 drained。**0x1e1a70 は退行歴のある既知候補**：KI-20261204-25（単点適用→検証 run が vblank>12400 で分岐・terminal 0x28a1b4 vblank=12430 dma/gif=6324（=r024 dump）→**取り消し済み・再投入禁止**）+ decision 2026-12-04（0x28a1b4 は semaphore wait 系と分類完了）。退行原因候補は scheduler 優先度反転（terminal で main status=0 Running prio1・thread3 status=1 Ready prio4・`hasReadyAtOrAbovePriority` は [0..currentPriority] のみ参照）。
- **副次発見（KI-20261205-32）**: host RPC 固定プール（packet 0x1F00000 / server 0x1F10000 / TLS 0x1F20000 / bootmode 0x1F30000・State.h:245-260）がすべてゲーム arena [0x8CB140, 0x1FCB140) 内。r018 wall で server descriptor 0x1F10200（slot 4）の sid/func/buf 等がゲームデータで上書き済み（r024 wall では無傷→実行中発生）。dispatch への実影響なし（host 側 g_rpc_clients/g_rpc_servers + IOP bridge m_servers を使用・Suppress policy 不正 func を遮断）。潜在リスクとして known-issue 記録。

### 4. 入力線の次手 (a)：pad2 socket open / libpad 初期化観測点 + Stage 0 run

- 観測点追加（`scratch/vendor_fps/PS2Recomp/ps2xRuntime/src/lib/Kernel/Stubs/Pad.cpp`・main 線不変）: `scePadInit`/`scePadInit2` に `[input-diag:pad_init]`/`[input-diag:pad_init2]`（slot 8・`PS2X_INPUT_DIAG` ゲート・既存観測点と同 style）。既存の `pad_port_open`(:658)/`pad2_socket_open`(:900・scePad2CreateSocket 内)/`pad2_read`(:977)/IOP `padman`/`xpadman` module load（iop_module_manager.cpp・key フィルタ padman/xpadman）は Stage 0 時点から存在し、前回スキャン用語（`Pad2` 大文字・`libpad` 等）で取りこぼしていたため全タグ再スキャンした。
- remote run: `fps_input_stage0_padinit_1` / profile `fps-dev-noltcg-ninja-input-stage0-baseline` / `-SyncVendorFps -Detached`（.114）。build `exit:0`・2分15秒・`[1/4] Building CXX object ... Pad.cpp.obj` で観測点変更の反映確認。run `exit:0`・`reason=target-vblank vblank=8000 elapsed_s=181.857`・`Game thread returned. PC=0x297d98 RA=0x293bd8`・dump `scratch\r029_input_stage0_baseline_8000`（remote）。ntfy「.114 input stage0 pad_init run 開始」Priority 3 送信済み。
- 結果（`scratch/relay_artifacts/fps_input_stage0_padinit_1/run.log` 941,113 bytes @ 11:55:38）: `pad_init`/`pad_init2`/`pad_port_open`/`pad2_socket_open`/`pad2_read`/`input-diag:module`/`padman`/`xpadman` = **すべて 0 件**。sio2 内訳 = ctrl_start 32 / command_start 64 / process 64 / cmd_write 32 / irq_queue 32（baseline_4 と同一）。`PS2X_INPUT_DIAG=1` は sio2 発火で確認。vblank=8000 state-hash `ram=0x907cc4b09490ad21` が baseline_4/scenario_4 と一致（観測点追加は guest state を不変）。
- **結論**: target-vblank 8000 時点で libpad/padman 初期化は**未開始**（IOP module 未ロード・scePadInit 未呼び出し・port/socket/read とも 0）。パッド関連の唯一の activity は SIO2 ハードレベルのコマンドポーリング（command 0x42・port 0/1）で padman 経由ではない。結果は `docs/ai/tasks/2026-12-04-input-line-controller-114.md` に記録済み。target-vblank 延長は本タスク範囲外（ユーザー判断待ち）。

### 5. ヒープ案B の正式採用記録

- `docs/ai/decisions/2026-11-27-r010-malloc-stub-guest-heap-ceiling.md` に **§17 案B の正式採用（2026-12-05）** を追記、ヘッダ Status を「案B 正式採用済み」へ更新。
- **G1 恒久定数は不変**（正典は本決定ファイル・数値変更なし）: `kGuestHeapHardLimit=0x02000000`（ps2_runtime.cpp:95）・`kAsyncCallbackStackFloorLimit=0x01F00000`（ps2_runtime.cpp:96）・`kDefaultGuestHeapEnd=0x02000000`（System.cpp:575,615）。
- 採用範囲：案B 単独（heap 上限 0x2000000 + callback floor 0x1F00000 分離）。案A（スタブ解除）は run37/run38 の失敗により不採用、案C（guest コード変更）は禁止事項により不採用。guard の常時有効化判断（§13 保留項）は未決のまま。
- 根拠：run36/run40/run42 の実測（0x1700040→0x8cb140・alloc-fail 0・heap-guard 0・余裕 0x34e80/0xce80）+ 最新 heap-callback-summary（本タスクの padinit run・target 8000：`heapEnd=0x1fcb180 heapLimit=0x2000000 callbackFloor=0x1f00000 callbackTop=0x1fd8000 minGap=0x10e80 worstGap=0xce80 allocFailCount=0 guard=off`）で同一余裕値を維持。
- `current-task.tsv` r010 行：「正式採用判断」残 elim → 採用済みへ更新（margin 恒久転記は残課題として維持）。

## 制約遵守

- §35 分は静的解析のみ（新規 run/build/dump なし）。`scratch/status_gate_fields_r024.txt` 再利用・再取得なし。
- 実施4 の remote run は本項目が要求する Stage 0 run（target-vblank 8000・.114 リモート・detached・ターン非保持）。§35 の静的解析制約の対象外。
- `docs/ai/current-task.tsv` は task_manager 経由でのみ更新（直接編集なし）。
- 変更前保全コミット `94366ee`（受領登録）実施済み。
- スコープ外の実装変更は変更案として主タスクファイルその35 に記録のみ（実施は別タスク）：wall 解決（0x1e1a70 再投入禁止・sema4/10 signal 経路 + pump/record manager lifecycle 診断 + scheduler 優先度反転確認）、プールレイアウト変更、target-vblank 延長。
- 検証免除条該当（変更は docs/ai/ のみ・scratch 観測点はコミット対象外）。

## 変更ファイル・コミット

- `94366ee` chore: リモートタスク受領登録（変更前保全）
- `19d81a4` docs: §35 通信完了条件静的解析・heap 案B 正式採用・入力線 pad_init 追跡を記録
  - `docs/ai/tasks/2026-12-02-review-closeout-mainline-capture.md`（その35 追記 + Status/Next Action）
  - `docs/ai/decisions/2026-11-27-r010-malloc-stub-guest-heap-ceiling.md`（§17 + Status）
  - `docs/ai/known-issues/KI-20261205-32-rpc-fixed-pools-overlap-game-arena.md`（新規）
  - `docs/ai/tasks/2026-12-04-input-line-controller-114.md`（実施4 記録 + Status/Next Action）
  - `docs/ai/tasks/2026-11-27-r010-heap-dlmalloc-ghidra.md`（Status/Next Action・task_manager）
  - `docs/ai/current-task.tsv`（task_manager 経由）
- 本報告コミット + `docs/ai/tasks/2026-12-05-hokuto-comm-analysis-handover.md`（task_manager end・Status 完了 + tsv 行削除）
- scratch 側（コミット外）: `scratch/vendor_fps/.../Pad.cpp` 観測点追加、`scratch/relay_artifacts/fps_input_stage0_padinit_1/run.log`、`scratch/detached/fps_input_stage0_padinit_1.*.log`、`scratch/r018_current_wall_inspect.txt`、`docs/ai/tmp/` 検査スクリプト（gitignore 対象）

## 残課題（本タスク範囲外・記録のみ）

1. wall 解決：0x1e1a70 再投入禁止（KI-20261204-25）。sema4/10 signal 経路 + pump/record manager lifecycle 診断 + scheduler 優先度反転確認（decision 2026-12-04・別タスク）。
2. RPC 固定プール重複：KI-20261205-32（修正は別タスク・レイアウト変更は別検証要）。
3. 入力線：target-vblank 12430 延長の単点変更案はユーザー判断待ち。
4. r010：diag104 以降の heap-callback-summary margin 恒久転記。