# P2b subsystem save/restore + GGPO integration (D3 resolution + rollback)

**Status**: 完了（P2-b・D3 解消）
**Date**: 2026-12-09
**Next Action**: P2-b 完了・検証済み・記録済み: D3 PASS drift=0（3 trials bit 一致 ramHash A=B=0xd3f6462ddd7199f5）+ D1/D2/D4/STEP/DELTA 退行なし（D2 DETERMINISTIC ×2・DELTA complete=1 delta_avg 1041.83µs）+ commit d902331 push 済み + 設計書 §14.4/decisions/task file 記録済み。完了条件（D3 PASS + D1/D2/D4 + rollback 動作検証 + 記録 + commit/push）充足。後続フェーズ（本タスク完了条件外・別 major作業）: GGPO 統合 Phase 09 — frame-delay 2（§12.4・ggpo_set_frame_delay）rollback オンライン対戦・R1-R4 desync 試験・GGPO ライブラリ（pond3r/ggpo・MIT）導入。P2-b 依存（lossless rollback のサブシステム巻き戻し基盤）は解消済み → Phase 09 は user のスコープ確認 + GGPO 導入設計後に別途開始。

### Stage 3 実装 + ビルド + 検証結果 2026-12-09 14:40 頃 JST

**実装（全15コンポーネント + 組込・完了）**:
- `ps2xIOP/include/ps2x/iop/iop_state.h`（新規・37 POD 構造体・自己完結・detail 型非参照・map はソート済み vector で確定論的）。
- capture/restore 追加: memory stack（IopMemoryCard/IopDualShock2/IopSio2/IopSpu2/IopMemory）+ small（IopKernel/IopTimrman/IopIntrman/IopRpcBridge/IopIoman/IopImportRegistry）+ 集約（IopCdvd pImpl・IopModuleManager・IopEmulator・IopSubsystem）。除外: activeCpu（導出・nullptr）/m_decodedStubs（forgetDecodedStubs 無効化）/m_iopRam span（IopMemory が m_ram を in-place 復元 → エイリアス維持）/カード m_file（restore 時 reopen・flush のみ）/診断系（m_hwWriterPc・m_callerPc・lastError・spu2Output）/routes（restore 後 rebuildRoutes）/core services（mcserv/dbcman/libsd 状態なし）。
- PS2Runtime 組込: `ps2_runtime.h` に `#include iop_state.h` + GameState `ps2x::iop::IopStateSnapshot iopState{}`（iopRam デッドバッファ註釈更新）+ `X(iopState)` + `ps2_runtime.cpp` saveStateRemainder（`m_iopSubsystem->captureState`・null guard）/restoreStateExceptRdram（`restoreState`・null guard）。parts hash への IOP 追加は当面見送り（D3 エンドツーエンドが検証ゲート・6-8MB ハッシュは save budget 圧迫）。
- coverage check **PASS**（46 fields −3 output = 43 = X-macro 43）。

**ビルド**: 1本目 `p2b_stage3_build`（pid=3304）即失敗 exit:1（9秒）— `IopGuestCallbackSnapshot` に `argument` 欠落（ScheduledGuestCallback は {function,gp,argument} 3 fields・スナップショットは 2 fields のみ → C2440/C2039）。修正（argument field 追加）→ 2本目 `p2b_stage3b_build`（pid=16144・Parallel 4）**exit:0・14分46秒・exe 14:37:33 / 60,118,528 bytes**（ビルド前 13:45:26 / 60,043,264 から +75KB）実確認・エラーゼロ。旧ビルドは通知受信済み → ack 不要（訂正後規則）。

**D3 検証結果（drift=0 ならず・だが重要な進歩）**:
- **BSS 乖離解消**: Stage 3 前は firstDiff=0x35fcfc・diffBytes=20・chunks {0x1fd0000=14, 0x350000=4, 0x360000=2}（BSS +60 フレームロックカウンタ + callback stack 0x4000 シフト）。Stage 3 後は firstDiff=0x1fd7f10・**diffBytes=14・chunk 0x1fd0000 のみ**（BSS 0x350000/0x360000 消滅）。→ **IOP 巻き戻しが BSS フレームロックカウンタ乖離を修復**（IOP time = totalCycles/eeCycleCarry の復元が効いた）。
- **ctx/sched/eeCycle/rng は A 完全一致**（ctx=0x1fac5b24c3b52bf3・sched=0x5f7383215e0bbeb3・eeCycle=0xc15cff3c・rng=0x1・A/B 同一）→ guest 実行（CPU/scheduler）は収束。乖離は rdram 上の過定 invocation stack データのみ。
- **残乖離パターン**: B の 0x1fd7f21-23 = 0x89 0x54 0x60 = A の 0x1fdbf21-23（同一データが **0x4000 = kInvocationStackSize 低く配置**）。B は A にないデータを 0x1fd7f10/f30/f40 に保持 + 0x1fdbf21 に別データ（0xb8 af 57）。→ B の invocation stack が A より 1 block（0x4000）深い = B が余分な 0x4000 を 1 block 予約（cache miss または depth 差異）。
- **Stage 3 前と同一**（callback stack 14 bytes は不変・IOP スナップショットは BSS のみ修復）→ 独立した EE 側問題。
- 予約三要素は全て保存/復元済み確認: m_asyncCallbackStackTop（saveState :5331 / restoreState :5467 / heap parts hash :5808）・invocationStackTops cache（EeScheduler saveState :748-754 / loadState :955-959）・owner->invocations（saveState :615-622 / loadState :837-845・EeThreadStateSnapshot.invocations :419）。invocationStackTop()（:2496）: depth=owner->invocations.size()・key=(threadId<<32|depth)・cache miss で reserveAsyncCallbackStack(0x4000)。

**未解明**: なぜ B の再実行が A の 600→660 と異なり 1 block 深く予約するのか。三要素は復元済み + ctx/sched 一致なので、候補は (a) IOP→EE SIF/RPC callback の timing/回数差が EE invocation を 1 個多く予約、(b) depth 計算の cache key 衝突、(c) transient で guest 非影響（ctx/sched 一致が裏付け）→ D3 の full-rdram ゲートが過Strict の可能性。診断は `PS2X_CALLBACK_STACK_DIAG=1` D3 実行 + A/B ログ突き合いで決定。

→ **解決: 下方「D3 callback stack 乖離 根本原因特定 + 修正」節（実バグ: invocation thread 未保存）。**

### D3 callback stack 乖離 根本原因特定 + 修正 2026-12-09 14:55 頃 JST

**probe（`docs/ai/tmp/ggpo_d3_diag.ps1`・D3 iterations=1・`PS2X_CALLBACK_STACK_DIAG=1`・決定論 env・exit:0・log `scratch/ggpo_gap_d3_diag.log`）**:
- **Branch A**（0→660 連続）: invocation stack 予約は **2つのみ** — thread=1（GsCallback・sp=0x1fdfff0・block [0x1fdc000,0x1fe0000)）+ thread=-1（Interrupt・sp=0x1fdbff0・block [0x1fd8000,0x1fdc000)）。以降は両 stack を invocation-reuse で 660 まで使用。**thread=-2 は存在しない**。
- **Branch B**: determinismReset（:956-957・exclude [0x1fe0000,0x1ff0000)・top=0x1fe0000・thread setup sp=0x1ff0000）後の予約は **3つ** — thread=1（:959-960・0x1fdfff0）+ thread=-1（:1006-1007・0x1fdbff0）+ **thread=-2（:1011-1012・sp=0x1fd7ff0・block [0x1fd4000,0x1fd8000)）**。thread=-2 予約は再実行（step6）終盤（~vblank 660・sceCdSearchFile HK_B.BIN 直後・ramdiff 直前）。
- **ramdiff sample**: 0x1fd7f10-42 は A=0x0 / B にデータ（82/07・89/54/60・c0/61/2c・84/da/10・~0x10 間隔 3-byte エントリ）= **thread=-2 block 内**。0x1fdbf21-23 は A=89 54 60 / B=b8 af 57 = thread=-1 block 内。

**根本原因（実バグ・コード読解で確定）**: `EeScheduler::saveState` の thread 保存ループ（EeScheduler.cpp:552-557）が `if (id < 0) continue;` で **invocation dispatcher thread を除外**していた。連鎖:
1. 600 時点 m_threads = {thread=0(main), thread=1(GS), thread=-1(invocation)}・m_nextInvocationThreadId=-2（thread=-1 採番後）。
2. saveState は thread=0,1 のみ保存（thread=-1 skip）。
3. loadState は `m_threads.clear()`（:790）後 in.threads（=thread=0,1）のみ復元 → **thread=-1 消失**（m_nextInvocationThreadId=-2 は :765 で別途復元）。
4. 再実行（step6・600→660）で callback 発火 → `acquireInvocationThread`（:2960-2976・dormant id<0 を reuse、無ければ `dispatcher.id = m_nextInvocationThreadId--` で採番）が dormant id<0 を見つけず **thread=-2 を新規採番**（-2→-3）。
5. thread=-2 callback → `invocationStackTop()`（:2496）の cache key `(thread=-2<<32)|0` が **miss**（cache には 600 時点の (thread=-1,0)→0x1fdbff0 と (thread=1,0)→0x1fdfff0 のみ）→ `reserveAsyncCallbackStack(0x4000)` で新 stack 予約（0x1fd7ff0・top が 1 block 下へ）→ frame data を 0x1fd7f10-42 へ書き込み。
6. thread=-1 の stack（0x1fdbff0）は step6 で未使用 → 600 状態で stale のまま。
7. Branch A（連続実行）は thread=-1 を使い続ける → frame data は 0x1fdbf10-42。
→ 乖離: B は thread=-2 data（0x1fd7f10-42・A=0）+ thread=-1 stale data（0x1fdbf21・600 状態）を持ち、A は thread=-1 fresh data（0x1fdbf21・660 状態）を持つ。**同一 callback frame の純粋な位置乖離** — Interrupt frame の値「89 54 60」（guest context 依存）が A の thread=-1 stack（0x1fdbf21）と B の thread=-2 stack（0x1fd7f21）の両方に同一値で存在。ctx/sched/eeCycle/rng 一致（thread=-2 callback は host 側 bookkeeping・guest 可見状態に非影響）。

**修正**: saveState の skip（:554-557）を削除（invocation thread も保存・P2b コメント追加）。loadState の復元（:790-848）は generic（id filter 無し・status/invocations/context 等を全部位復元）→ 変更不要。修正後: rewind が thread=-1（Dormant・invocations empty）を復元 → 再実行の `acquireInvocationThread` が dormant thread=-1 を見つけ **reuse**（cache hit (thread=-1,0)→0x1fdbff0・新予約なし）→ frame data が A と同一位置 0x1fdbf10-42 → 乖離解消・**D3 drift=0 期待**。

**限界（既存・D3 では無影響）**: `invocation.onComplete`（std::function）はシリアライズされない（loadState :844 註・通常 thread の invocations :615-622 も同様）→ checkpoint 時点で invocation thread が **invocation 途中**（Running・invocations 非空）の場合、復元で onComplete 喪失。ただし D3 checkpoint（vblank 600）は invocation thread が Dormant（Interrupt は即完了）→ 保存する invocation 無し → 無影響。invocation 途中の checkpoint に対するthis 限界は既存（通常 thread も同様）で、本修正は悪化させない。

**ビルド**: 増分ビルド `p2b_invoc_thread_build`（pid=7684・`ninja_main_dev_noltcg.ps1 -Mode build -Parallel 4`）**exit:0・27秒・exe 15:00:42 / 60,118,528 bytes**（EeScheduler.cpp.obj 再コンパイル + ps2_runtime.lib + ps2EntryRunner.exe 再リンク・build 前と size 同一だが mtime 更新 + ログが obj 新規コンパイルを示す = 修正反映・微小分岐削除はアライメントで総サイズ不変）。bg-build-notify 通知到着済み + 処理済み → ack 不要（訂正後規則）。

**検証結果（2026-12-09 15:0x JST・全 PASS）**:
- **D3: verdict=PASS drift=0** — 3 trials 全 match=1・diffBytes=0・divergingChunks=0・ramHash A=B=`0xd3f6462ddd7199f5`（bit 一致）。standalone（`ggpo_gap_d3_verify.ps1`→`scratch/ggpo_gap_d3_verify.log`）+ suite（`ggpo_gap_verify.ps1`→`scratch/ggpo_gap_d3.log`）両方で確認。**14 bytes 乖離解消 = invocation thread 保存修正が奏功**（再実行が thread=-1 + cached stack を reuse → Branch A と bit 一致）。**D3 解消（drift=3→0）= P2-b 核心目標達成**。
- **退行なし（full suite `ggpo_gap_verify.ps1` 全 PASS）**: DELTA（verdict=PASS complete=1 delta_avg_us=1041.83・save budget ~1.67ms=1670µs 内。Stage 2 時 658.74µs からの増は Stage 3 IOP スナップショット 37 POD + invocation thread 保存の状態追加によるもの・budget 内）/ D3（drift=0）/ STEP（verdict=PASS trials=3 drift=0）/ D1（verdict=PASS iterations=3 target_vblank=600 drift=0）/ D4（verdict=PASS iterations=100 target_vblank=100 drift=0）/ D2（d2_a vs b + d2_b vs c 両方 verdict=DETERMINISTIC fields_first_diff={}・全 30 フィールド一致・parts_savevucode 含む）/ OVERHEAD（dirty_off=0.747s dirty_on=0.759s ratio=1.0164・dirty tracking ~1.6% 許容）。

**結論**: invocation dispatcher thread（id<0）の save/restore 欠落が D3 残乖離 14 bytes の唯一の原因だった。修正（saveState skip 削除）で D3 bit 一致（drift=0） reached、D1/D2/D4/STEP/DELTA 退行なし。**P2-b（サブシステム巻き戻しによる D3 解消）の検証ゲート完全通過**。次工程: scratch→vendor 同期 + commit/push（Stage 2 VU + D3 driver 修正 + Stage 3 IOP + invocation thread 修正のすべて）。

## 意図 / 背景

ユーザー決定（2026-12-09 11:55）: GGPO 実装を進める（P2-b を含む）。以前の g3 タスクの「P1-b/P1-c/P2-b 範囲外・GGPO 実装禁止」は superseded（current-task.tsv 行17・g3 タスクファイル更新済み）。

**目的**:
1. **P2-b**: サブシステム save/restore を実装し loadState がホストサブシステム状態を巻き戻せるようにして D3（mid-run save→restore→再実行一致）を解消。D3 は現状 FAIL（drift=3）: Branch B の resume run（600→660）がサブシステム（IOP CPU/scheduler・VU interpreter 内部・RPC/SIF ホスト・audio）を N+K 状態まで前進させるが、loadState は captured 状態（rdram/CPU/transient）のみ復元しサブシステムを巻き戻せない → 再実行が 60 フレーム先行状態から始まる → ram/ctx/sched 乖離（eeCycle 同一＝状態内容の乖離・タイミングではない）。設計書 §13.3 ギャップ表・§14.4:771。
2. **GGPO 統合**: frame-delay 2（§12.4）の rollback オンライン対戦。P2-b 依存（lossless rollback にサブシステム巻き戻しが必須）。

**段階進めの根拠**: 調査で IOP 部分は ps2xIOP 全体の完全エミュレータ状態 save/restore（IopEmulator::Impl = CPU/kernel/memory/CDVD/RPC/SPU2/SIO2 + HLE import 10モジュール + module manager・数週間規模 possibility）と判明。RPC/SIF/audio は単純（グローバル/POD・State.h/SIF.cpp/Audio.cpp）、VU は中程度（VU1State + パイプライン）。よって RPC/SIF/audio → VU → IOP（必要時）の順に進め、各段階で D3 を実行し完全 IOP 作業が実際に必要か経験的に判定する。

**完了条件**: D3 PASS + D1/D2/D4 determinism 維持 + rollback 動作検証 + 設計書/タスクファイル記録 + commit/push。

## 調査結果 / 変更内容

### Stage 1（RPC/SIF/audio）実装 2026-12-09

**変更ファイル（scratch/vendor_unified/PS2Recomp）**:
- `ps2xRuntime/include/runtime/ps2_subsystem_state.h`（新規）: `ps2_subsystem_state` namespace に POD ミラー構造体（RpcServerSnapshot/RpcClientSnapshot/RpcHostSnapshot、SifCmdHandlerSnapshot/SifHostSnapshot、AudioVoiceSnapshot/AudioBlockSnapshot/AudioStubSnapshot）+ `ps2_syscalls::captureRpcHostState/restoreRpcHostState`、`ps2_stubs::captureSifHostState/restoreSifHostState`、`ps2_stubs::captureAudioStubState/restoreAudioStubState` 宣言。デバッグ専用状態（SifRpcDebugEvent = `const char* op` 含む、SIF reg ログカウンタ）は意図的に除外。
- `Kernel/Syscalls/RPC.cpp`: capture/restore 定義（`resetRpcState` 直後・`ps2_syscalls` 内）。`g_rpc_mutex` 下で g_rpc_servers/clients（map コピー）+ nextId/packetIndex/serverIndex/activeQueue/initialized。
- `Kernel/Stubs/SIF.cpp`: capture/restore 定義（`resetSifState` 直後・`ps2_stubs` 内）。`g_sifDmaTransferMutex`（nextDmaTransferId）+ `g_sifCmdStateMutex`（regs/sregs/cmdHandlers/cmdBuffer/sysCmdBuffer/cmdInitialized）を resetSifState と同じ分割でロック。
- `Kernel/Stubs/Audio.cpp`: capture/restore 定義（`resetAudioStubState` 直後・`ps2_stubs` 内）。`g_audio_stub_mutex` 下で initialized + voiceTransfers[2] + blockTransfers[2] 要素コピー。
- `include/ps2_runtime.h`: `runtime/ps2_subsystem_state.h` include、GameState に `rpc`/`sif`/`audio` フィールド、`PS2_GAME_STATE_FIELDS` に `X(rpc) X(sif) X(audio)`、`SaveStatePartsHash` に `subsystem` 成分追加。
- `src/lib/ps2_runtime.cpp`: `saveStateRemainder` で captureRpcHostState/captureSifHostState/captureAudioStubState、`restoreStateExceptRdram` で restoreRpcHostState/restoreSifHostState/restoreAudioStubState、`computeSaveStatePartsHash` に subsystem 成分（map はソートキー順ハッシュ・audio は POD FNV）+ aggregate への fold、`[r011:state-parts]` に `saveSub=` 追加（EeScheduler.cpp）。
- `tools/analysis/r011_state_hash_compare.py`: `parts_savesub` の解釈ヒント追加。

**設計判断**:
- スナップショット型を独立ヘッダに置いた理由: ps2_runtime.h は ps2_syscalls.h/ps2_stubs.h/State.h を included しておらず（循環依存リスク）、GameState がコピー可能で stayed よリ POD ミラーが必要。capture/restore 定義は所有サブシステム TU に置き、匿名 namespace のグローバルへ non-qualified lookup で到達（3 ファイルとも匿名 namespace は reset 関数の手前で閉じてあり、capture/restore は直接 `ps2_syscalls`/`ps2_stubs` 直下 = 外部リンケージ確認済み）。
- parts hash: `[r011:state-hash]` の sched= は parts hash を fold しないため D1/D4 ハッシュ値は不変。`save=`（aggregate）のみ変化。DELTA は rdram dirty ページベースで不変想定。
- coverage check: `ggpo_hash_coverage_check.py` PASS（43 fields − 3 output = 40 = X-macro 40）。

**Build**: `p2b_stage1_build`（pid=18700、2026-12-09 11:42 頃開始、ログ `scratch/p2b_stage1_build.log`）。ps2_runtime.h 変更のためフルリビルド見込み（~13分）。ビルド前 exe: 2026-12-09 10:47:54 / 59,993,600 bytes。

**次の検証（ビルド完了後）**: D3（drift 減少＝PASS 判定）→ D1/D2/D4 維持確認 → DELTA（dirty_pages/delta_avg 不変確認）→ 新ベースライン記録 → scratch→vendor 同期 + commit/push。

### Stage 2（VU interpreter）実装 2026-12-09 13:08 頃 JST

**Stage 1 commit**: 61d2955（11 files +434/−8・push 済み）。

**変更ファイル**:
- `ps2xRuntime/include/runtime/ps2_vu1.h`: VU1Interpreter に public ネスト `StateSnapshot` 追加（VU1State + flagPipeline[8] / fdiv / efu[2] / storePipeline[8] / vfWrite[16] / viWrite[8] / accWrite[8] + xgkick（64KB packet 含む）+ vf/vi/accReady + vf/vi/accLatestWrite + cycle / nextWriteSequence / efuResourceReady / workingClip / currentUpperInstruction / viBranchBackup* / pendingHaltD/T / stopRequested）+ `captureState`/`restoreState` 宣言。
- `src/lib/vu/ps2_vu1_core.cpp`: captureState（`out = StateSnapshot{}` ゼロiniti 先読み → padding=0 → raw-byte ハッシュ決定論保証）/ restoreState（フィールド復元 + `m_decodedCodeCacheValid=false` + 作業ポインタ nullptr）実装（reset() の直後）。
- `include/ps2_runtime.h`: GameState に `vu0Interpreter`/`vu1Interpreter` + X-macro。
- `src/lib/ps2_runtime.cpp`: saveStateRemainder で capture・restoreStateExceptRdram で restore・`vuAndCode` parts hash に raw byte fold（captureState のゼロiniti により padding 安全）。

**除外と根拠**:
- `m_decodedCodeCache`（2048 pair）: VU code memory の pure function → 保存せず restore 時 invalidation（`getDecodedInstructionPairForPc` が `!m_decodedCodeCacheValid` で `rebuildDecodedCodeCache` → :1561-1567 確認済み）。
- `m_activeVuData/Size/Gs/Memory`: run() が毎回セットする作業ポインタ → restore 時 nullptr。
- `m_unit`: 不変。

**設計根拠**: `resume()`（ps2_vu1_core.cpp:1611）はパイプラインをクリアせず継続（maxCycles budget 超過からの再開）→ save 点のパイプライン状態は faithfully 保存が必須。`execute()`（:1587）は fresh start（resetScheduler + 状態リセット）。reset()/resetScheduler()（:67-102）のクリア対象を snapshot 範囲に反映。

**Stage 1 検証結果（反映済み）**: D1/D2/D4/STEP/DELTA PASS・D3 仍 FAIL drift=3（B 側ハッシュ baseline 完全一致 → RPC/SIF/audio 非乖離源）。

**Build**: `p2b_stage2_build`（pid=20444、~13:08 JST 開始・フルリビルド ~13分・ビルド前 exe 12:54:48 / 60,011,008 bytes）。coverage check PASS（45−3=42）。

**検証計画（ビルド完了後）**: D3 再検証（VU が乖離源なら PASS 期待）→ 仍 FAIL なら IOP / mpeg stub を診断（mpeg は `MpegStubState` = playbackByMpeg map + `unique_ptr<MpegFfmpegDecoder>` decoder 内部 → フル save/restore は重め・まずセグメントでの活動診断）。D1/D2/D4/DELTA 退行確認 → 記録 → 同期 + commit/push。

### Stage 2 検証結果 + D3 ドライババグ修正 2026-12-09 13:16-13:22 JST

**Stage 2 検証（p2b_stage2_build exit:0・12分28秒・exe 13:16:35 / 60,037,632 bytes 実確認）**: D1/D2/D4/STEP/DELTA 全 PASS（DELTA delta_avg 658.74µs・VU snapshot の capture オーバーヘッド込み）・D2 DETERMINISTIC ×2（parts_savevucode 含む・VU interpreter state ハッシュ決定論確認）。**D3 仍 FAIL drift=3 — B 側ハッシュが Stage 1/ベースラインと完全一致**（ram=0xe8d7e2028a452bec ctx=0xf6ad14956aa9752c sched=0xc4e84d0ae09bc82b）。RPC/SIF/audio + VU の巻き戻しはいずれも再実行結果に影響なし → 乖離源はドライバ側または未保存状態（IOP/mpeg 等）。

**根本原因の特定（コード読解）**: D3 ドライバ Branch B が `loadState(midState)` の直後に `m_eeScheduler->reset(rdram, ctx)` を呼んでいた（ps2_runtime.cpp:6063）。`EeScheduler::reset()`（EeScheduler.cpp:424-514）は **boot への完全再構築**（threads/semas/evflags/alarms/handlers 全クリア・eeCycle=0・vsyncTick=0・EE timers reset・GS vsync tick 0・pcsx2gs reset・main thread のみ構築）→ loadState が復元した scheduler@600 が消え、再実行が「boot scheduler + 600 状態メモリで 0→660 実行」になる。セグメント再現（600→660）ではないため guest thread 群を失い必ず乖離。B 側ハッシュが全ビルドで不変だった理由（ドライバコードは不変・サブシステム巻き戻しは boot wipe にMASK されていた）。

**副次発見（reset 削除に伴う整合性要件）**: `m_invocationStackTops` キャッシュ（(threadId<<32|depth) → 予約 SP・invocationStackTop() :2475-2524）は loadState でクリアも復元もされない。reset() のコメント（:482-486）が警告どおり stale cache → callbacks が異なる SP で実行 → guest RAM 書き乖離。async callback stack allocator（reserveAsyncCallbackStack :3421-）は m_asyncCallbackStackTop/Floor を使用しGameState で保存済みのため、cache だけ @600 状態への復元が必要。

**修正（Stage 2.5・build `p2b_d3driver_build` pid=17948・~13:35 JST 完了見込み）**:
1. `EeSchedulerStateSnapshot` に `invocationStackTops`（vector<pair<uint64_t,uint32_t>>）追加（ps2_runtime.h・<utility> include 追加）。
2. `EeScheduler::saveState`: キャッシュ capture（キー順ソート・map 順非決定論回避）。`loadState`: キャッシュ復元（clear + emplace）。
3. D3 ドライバ Branch B: loadState 後の `m_eeScheduler->reset()` 削除 + 根拠コメント（loadState は scheduler データ完全復元・std::function コールバックは呼び出し箇所 guard 済み（:1189/:1225）・cycle-based イベント選択で安全）。
4. 確認済み: gs vsyncTick は GSRegisters 経由 copyGsRegisters（:5178）で save/restore 済み・EE timers は loadState 復元済み・pcsx2gs バックエンド状態は D3 fingerprint（ramHash=rdram のみ :953-959）に影響なし・callback call sites は guard 済み。

**修正後の期待**: D3 Branch B = scheduler@600 完全復元 + キャッシュ@600 → 600→660 セグメント再現 → A と一致（drift=0）すれば PASS。仍 FAIL なら残る未保存状態（IOP emulator・mpeg stub・pad バックエンド）を診断対象に絞る。

### D3 ドライバ修正検証 + ram 乖離診断 2026-12-09 13:37-13:45 JST

**driver 修正の効果（p2b_d3driver_build exit:0・12分21秒・exe 13:37:19 / 60,041,216 bytes 実確認）**: D3 B 側ハッシュが変化した — **ctx/sched が A と完全一致**（ctx=0x1fac5b24c3b52bf3・sched=0x5f7383215e0bbeb3・eeCycle=0xc15cff3c・rng=0x1）。scheduler 復元 + invocationStackTops キャッシュ復元が効いた = guest 実行（GPR/PC 進化・thread/sema/evflag/ready queue）は忠実になった。

**残乖離: ram のみ**（A: 0xd3f6462ddd7199f5 vs B: 0x4ecb7d4c290ca191・verdict FAIL drift=3 = 3 trials 全 mismatch）。ctx 一致 = guest store は同一 → 乖離は **host 側 rdram 書き込み**（未保存状態依存）に絞れる。

**ログ調査（D3 run log）**: IOP は活動中 — IRX 読込 sio2man/sio2d（pad）・dbcman・libsd（IOP 側オーディオ・"SDR driver version 4.0.1"）・CDVD（sceCdSearchFile）。pad-hid: 実コントローラ接続（DualSense Edge・btns=0xffff 静止値 → 安定・D1/D4 PASS が裏付け・乖離源ではなさそう）。reserveAsyncCallbackStack（:3421-3504）は rdram 書き込みなし（pure bookkeeping）確認。

**診断実装（build `p2b_ramdiff_build` pid=8084・増分ビルド ~3分・ビルド前 exe 13:37:19 / 60,041,216 bytes）**: D3 ドライバに一時診断追加 — Branch A の rdram@660 を保持し、Branch B 再実行後に byte-diff（firstDiff offset + 64KB chunk histogram top16）を `[determinism:D3-ramdiff]` 出力。乖離領域の住所から host writer（IOP SIF DMA / mpeg / 其他）を特定する。

### Stage 3（IOP フル状態スナップショット）設計 2026-12-09 13:50 頃 JST

**診断結果（p2b_ramdiff_build 検証済み・exe 13:41:19）**: ram 乖離は **20 bytes に局化** — firstDiff=0x35fcfc・chunk 内訳 0x1fd0000=14 / 0x350000=4 / 0x360000=2。byte パターン: ①BSS（0x35fcfc 等 6 bytes）A=0x76-0x78 vs B=0xb2-0xb4 = **全バイト B=A+0x3C（60=K フレーム）** → フレームロック host カウンタが B で +60 進行。②callback stack（0x1fd7f21 等 14 bytes）同一データが A=0x1fdbf21 / B=0x1fd7f21 = **正確に 0x4000（kInvocationStackSize）シフト** → invocation 予約順の差。ctx/sched は A 完全一致（guest 実行は忠実）→ 乖離は **host 側 rdram 書き込み（IOP 由来）に限定**。

**根本原因**: IOP エミュレータ状態が save/restore 対象に無い。IOP は EE cycle にロックされ進行するため（advanceIopEeCycles）、B 再実行で IOP が +60 frame 先行 → IOP 駆動の SIF DMA / RPC 応答 / DMA 割込み / guest callback のデータ・タイミングが乖離 → guest が IOP 由来値を rdram（BSS + callback stack）に保存。ctx は再収束するが rdram は残る。mpeg 非活動（FMV なし）→ 除外。pad 静止値（D1/D4 PASS）→ 除外。

**設計正典**: `docs/ai/decisions/2026-12-09-p2b-stage3-iop-state-snapshot.md`（状態インベントリ・アーキテクチャ・除外・リスク）。要点:
- **実体の IOP RAM = `IopMemory::m_ram`（2MB）**。`PS2Memory::iop_ram` はデッドバッファ（emul 書き込み経路ゼロ・save/load/hash のみ触る）→ GameState.iopRam は常にゼロを保存（無効）。
- スナップショット対象（状態あり）: IopMemory（ram/owned/scratch/hardware/allocations/interrupt regs/dmaStarts/sio2/spu2）・IopSio2（+2×カード image・DualShock2）・IopSpu2（cores/voices/globals/m_ram 2MB）・IopKernel（threads/cpu/semas/evflags）・IopTimrman・IopIntrman・IopRpcBridge・IopCdvd::Impl（drive + ISO ツリー）・IopImportRegistry（libraries）・IopIoman・IopModuleManager・IopEmulator scalars（totalCycles/spu2Cycle/eeCycleCarry/pending queues/modules）。
- 状態なし（対象外）: IopDmacman/Vblank/Sysmem/Sysclib/Stdio/Heaplib/Loadcore/CpuCore・libsd/dbcman services。
- 保存しない（導出/診断/ホスト）: routes（restore 後 rebuild）・m_decodedStubs（forgetDecodedStubs 無効化）・activeCpu（導出）・診断ログ系・std::function handlers（guard 済み）・PS2Memory::iop_ram。
- アーキテクチャ: ①`ps2xIOP/include/ps2x/iop/iop_state.h`（新規 public・namespace ps2x::iop・POD ミラー自己完結）②IopEmulator::captureState/restoreState ③IopSubsystem::captureState/restoreState（emulator+moduleManager+mcserv・routes rebuild）④PS2Runtime: GameState.iopState + X-macro + saveStateRemainder/restoreStateExceptRdram + parts hash fold。
- サイズ: ~6-8MB 典型（ram 2MB+owned 2MB+spu2 ram 2MB+カード lazy）。save 時間 +~0.1ms（budget 1.67ms 内）。

**実装順序**: ①iop_state.h → ②IopEmulator capture/restore → ③IopSubsystem → ④PS2Runtime 組込 → ⑤ビルド + D3 検証（drift=0 期待）→ D1/D2/D4/DELTA 退行確認 → 記録 → 同期 + commit。

## Verification

### Stage 1 検証 2026-12-09 12:55-12:58 JST（p2b_stage1_build exit:0・13分3秒・exe 12:54:48 / 60,011,008 bytes 実確認）

| 検査 | 結果 | 備考 |
|---|---|---|
| D1 (3×600) | **PASS** drift=0 | ハッシュ baseline と同一 |
| D2 (3 process×1000) | **DETERMINISTIC** ×2 | 新 `parts_savesub` 含む全成分一致 |
| D3 (3×600→660) | **FAIL** drift=3 | **B 側ハッシュが baseline（Stage 1 前）と完全一致**（A/B 両側・eeCycle 0xc15cff3c） |
| D4 (100×100) | **PASS** drift=0 | |
| STEP (3×100) | **PASS** drift=0 | |
| DELTA | **PASS** complete=1 divergent=0 dirty_pages=370 | delta_avg 565.36µs（baseline 597.97µs・noise 範囲） |
| coverage check | **PASS** | 43−3=40 = X-macro 40 |
| OVERHEAD | ratio 1.0239 | dirty tracking 2%・健全 |

**D3 未解消の解釈**: Branch B は loadState 後、GameState に無いサブシステム（VU interpreter・IOP emulator・mpeg stub）を 660 状態のまま再実行する。RPC/SIF/audio の巻き戻しは B 側ハッシュを変えなかった = 600-660 セグメント（MADRUSH 戦闘）では these subsystems が乖離源ではない（非活動 or 600/660 で等価）。**乖離源は VU および/または IOP（+mpeg stub 候補）**。

**Stage 2 へ**: VU state（VU1State レジスタ + interpreter パイプライン + m_vu0 確認）の save/restore 実装 → D3 再検証。仍 NG なら IOP/mpeg へ。GGPO rollback 的にも VU state は必須（VU1 madrush 使用確認済み #393）。

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）
