# G3 P2-a SaveState/LoadState API＋reset 機構実装

**Status**: 完了
**Date**: 2026-12-08
**Next Action**: host-state probe 実装済み（PS2X_DETERMINISM_RAM_DIFF boot/post-run inventory・p2a_hoststate_build ビルド中・-Parallel 4）。build 完了後 D1（2〜3 iter・target 100）実行で +5 蓄積源を特定→reset 対象に追加→drift 0 確認→D4・D2 regression。

## 意図 / 背景

ユーザー指示（2026-12-08）: P1-a（scheduler host-clock 撤去）は延期（決定論経路 `PS2X_SCHED_DETERMINISTIC=1` は既存・D2 逐次＋競合とも DETERMINISTIC 実測済み・hostDeadline の guest 漏れ未確認のため再開判断は保留）。**P2-a（SaveState/LoadState API＋reset 機構）を先に実施する**。目的: D1（同一プロセス内 3 回）と D4（保存→復元 100 回）が実施可能になること。根拠: G3 調査記録（commit `2cb2abe`）と ggpo-rollback-design §5.1／§12.1（save-scope）・§12.3（reset 機構）。

範囲外（今回）: P1-a（延期）・P1-b・P1-c・P2-b。GGPO 実装禁止・v1.1 per-vblank フックなし。メインセッション自身で実装（サブエージェント委任なし）。ランナーは .104 で同時 1 本・並列測定は .114（.104 は runner 非実行）。

## 調査結果 / 変更内容

### 実装方針（ggpo-rollback-design §5.4 単一 GameState・§12.3 reset）

- **保存対象 = state-hash が計測する決定論状態＋RNG**（ram/ctx/sched/heapEnd + parts・`g_newlibRandNext`）。§12.5「ハッシュ対象＝保存対象一致」に整合。IOP／GS レジスタ／DMA queue／VU 内部の完全保存は後続（§12.1 残項目・desync 検出で検証）。
- **std::function コールバック（thread wait completion／resume・invocation onComplete）は保存しない**。決定論的 event 選択は cycle 基準（`deadlineCycle <= m_eeCycle`）で hostDeadline 非依存。D1 は `EeScheduler::reset()` で scheduler を再構築するためコールバックは再生成される。D4 は保存状態の損失なさを検証（再実行なし）。mid-run 保存→復元→再実行（GGPO ロールバック再実行）はコールバック直列化が必要で後続。
- **reset 機構（§12.3 path b）**: `captureInitialState()`（loadELF 後の状態を `saveState` で快照）→ `determinismReset()`（`loadState` で復元＋resetIop/vu/stub reset）。scheduler は呼び出し側が `EeScheduler::reset()` で再構築。

### 変更ファイル（`scratch/vendor_unified/PS2Recomp/ps2xRuntime`）

- `src/lib/Kernel/Stubs/LibC.cpp` / `.h`: `ps2_stubs::getRandState()` / `setRandState()`（`g_newlibRandNext` の save/restore アクセスcharter・external linkage）。
- `include/ps2_runtime.h`: 保存用スナップショット構造体（`EeInvocationStateSnapshot` / `EeThreadStateSnapshot` / `EeSemaStateSnapshot` / `EeEvflagStateSnapshot` / `EeAlarmStateSnapshot` / `EeIrqStateSnapshot` / `EeDeadlineStateSnapshot` / `EeSchedulerStateSnapshot` / `EeTimerStateSnapshot` / `TlbEntryStateSnapshot` / `GuestHeapBlockStateSnapshot` / `GameState` / `DeterminismFingerprint`）＋ `PS2Runtime::saveState` / `loadState` / `captureInitialState` / `determinismReset` / `runDeterminismTest` 宣言＋`m_initialState` / `m_initialStateCaptured` メンバー。
- `include/runtime/ee_scheduler.h`: `EeScheduler::saveState` / `loadState` / `setTargetVSyncTick` / `computeStateHashFingerprint` 宣言＋`m_targetVSyncTick` メンバー。
- `src/lib/Kernel/EeScheduler.cpp`: `saveState` / `loadState`（scheduler data state・callbacks 除く）・`computeStateHashFingerprint`（[r011:state-hash] の ram/ctx/sched を on-demand 再現）・VBlankStart の target-vblank 停止（`m_targetVSyncTick != 0 && m_vsyncTick >= m_targetVSyncTick` で requestStop・既定 0 で通常 run 非影響）。
- `src/lib/ps2_runtime.cpp`: `saveState` / `loadState`（memory・GS/VIF/DMA レジスタ・EE タイマ・TLB・RNG・CPU context・guest heap・scheduler）・`captureInitialState` / `determinismReset`・`runDeterminismTest`（D1/D4 ドライバ・simulation-only boot）。`Kernel/Stubs/LibC.h` include 追加。
- `src/main.cpp`: `PS2X_DETERMINISM_TEST` ゲートのテストモードフック（D1: 3 回・target 600／D4: 100 回・target 100。`PS2X_DETERMINISM_ITERATIONS` / `PS2X_DETERMINISM_TARGET_VBLANK` で上書き可）。未設定なら通常 `run()`（既存動作不変）。

### テストモード設計

- **D1**: `runDeterminismTest("D1", 3, 600)`。各 iteration:（i>0 なら `determinismReset()`）→ `EeScheduler::reset` → `setTargetVSyncTick(600)` → `run()` → fingerprint。全 iteration を初回と比較（一致で PASS）。
- **D4**: `runDeterminismTest("D4", 100, 100)`。同ループ（100 iteration・target 100）。各 iteration を初回（reference）と比較・drift カウント（0 で PASS）。RNG・タイマ・カウンタ漏れを fingerprint（ram/ctx/sched）＋rng 一致で検出。
- 検証は simulation-only（GS presentation／host loop なし）。scheduler を直接駆動。fingerprint は [r011:state-hash] と同算法（ram 32MB FNV-1a・ctx・sched）。

### 制約・後続

- mid-run 保存→復元→**再実行**（GGPO ロールバック）は std::function コールバック直列化が必要（後続）。現行 D4 は保存状態の損失なさ検証＋reset 再現性。
- IOP／GS レジスタ／DMA queue／VU 内部状態の完全保存・state-hash 拡張（§12.5）は後続。現行は hash 計測状態＋RNG の保存／復元。
- `hostDeadline` は保存／復元しない（決定論選択は cycle 基準・load 時は now 起点）。

### D1 drift 調査（2026-12-09）

- D1 実測 `verdict=FAIL drift=1`: iter=2/3 が iter=1 比で RAM 9 bytes 乖離。BSS カウンタ 5 値（0x360184/0x3601d4/0x3601fc/0x360224/0x3873c4）が iteration ごとに +5 蓄積（1..5 → 6..10 → 11..15）。`0x1f10200..03` は `0x01010101` → `0x00000000`。ctx/sched/rng/eeCycle/vblank は一致 → guest が host 状態から読む値の乖離。
- RAM 復元忠実性を確認: pre-run probe（6 アドレス）が iter=1（boot）／iter=2（reset 後）とも全 0x0 → `determinismReset`/`loadState` は正常。drift は snapshot 外の host 状態が run 中に書く値に由来。
- **修正済み**: `EeScheduler::reset()` が `m_invocationStackTops`（`(thread<<32)|depth` キー・`ee_scheduler.h:559`）を clear していなかった → `clear()` 追加で post-run `callbackTop` が全 iteration `0x1fd8000` に一致。ただし 9 bytes RAM drift は残存（原因は別）。
- ELF 逆アセンブルによる writer 特定は attempts 行き詰まり（capstone 5.0.9・`docs/ai/tmp/find_xref_360184.py`: entry 領域が標準 MIPS32 でデコード不可・target アドレスへのデータ参照なし）→ 断念（ユーザー指示 2026-12-09: disassembly による writer 特定は進めない）。
- **host-state probe 実装**（ユーザー指示 2026-12-09）: `PS2X_DETERMINISM_RAM_DIFF` ゲートで `runDeterminismTest` が boot＋各 post-run に inventory 出力: PS2Memory（`seenGifCopy`/`dmaStart`/`gifCopy`/`gsWrite`/`vifWrite`/`vu0Gen`/`vu1Gen`/`toIpuTag`）・IPU（`busy`/`outBytes`/cmd/ctrl/bp/top レジスタ）・pad（新 public `PSPadBackend::diagState()`: readCount/lastBtns/hidEnabled/hidBackend）・GIF/VU callbacks（gifPacket/gifArbiter/vu1Mscal/vu1Mscnt）。
- 変更ファイル（additive）: `include/runtime/ps2_pad.h`（+DiagState/diagState 宣言）・`src/lib/ps2_pad.cpp`（+diagState 実装）・`src/lib/ps2_runtime.cpp`（+dumpHostState lambda・boot/post-run 呼び出し）。
- build: p2a_hoststate_build（background・-Parallel 4）。初回 -Parallel 8 は generated part 4 件で cl.exe OOM（エラー文本なし FAILED）→ part_003 単体再検証で clean 確認 → parallel 4 で再実行。

### host-state probe 結果と SIF ID 仮説の棄却（2026-12-09）

- probe 実測（D1・3 iter・target 100）: 蓄積する host 状態は **dmaStart 1→2→3・gifCopy 1→2→3・pad readCount 150→300→450・seenGifCopy 0→1** のみ。IPU（busy=0/outBytes=0/regs 0）・gsWrite/vifWrite=0・vu0/vu1Gen=1・toIpuTag=0・lastBtns=0xffff 一定・callbacks 安定。
- PS2Memory counter（dmaStart/gifCopy/gsWrite/vifWrite）の読み出し箇所は ps2_runtime.cpp の R013 stall dump（meta.txt 書込み・read-only）のみ → guest-visible 経路なし。accessor 直接使用なし。
- **SIF transfer ID 仮説**: `sceSifSetDma` が `allocateSifDmaTransferId()`（単調増加 global・reset 対象外）を guest に返す（SIF.cpp:772）→ `resetSifState()` で `g_nextSifDmaTransferId = 1u` に reset する修正実施（build 検証済み）。**だが drift は完全不変（6..10 / 11..15）→ slots は SIF ID でない。仮説棄却**（修正自体は hygiene として維持: ID は guest-visible で reset 時に-boot 値へ戻すのが正しい）。
- **bisect（1 iter・target 1/10/50/100）**: slots は **vblank ≤10 の早期 boot initialization で per-run 1 回だけ書込み**（target=1: 全 0・target≥10: 1..5 + 0x1f10200=0x01010101 で以降安定）。heapEnd=0x1fcb180/heapBlocks=3 は target≥10 で一致。→ guest が boot 時に読む host 状態が run index 依存。
- generated code に slots のアドレス定数なし（ポインタ経由計算）→ 静的検索不可（disassembly 断念と整合）。
- **slot-write watch 実装**: `ps2TraceGuestWrite`（ps2_runtime.h・全 guest store の observation-only フック・WRITE8/16/32/64/128 網羅）に `PS2X_DETERMINISM_RAM_DIFF` ゲートの slots watch 追加（6 アドレス・pc/ra/sp/value 記録・上限 512 行）。build p2a_slotwatch_build 完了後 D1 実行で writer PC を特定 → 当該 guest function の host 由来入力へ遡る。

### slot-write watch 結果と range-write watch（2026-12-09）

- slot-write watch 実測（D1・3 iter）: guest store として検出されたのは **各 iter とも guest boot code の zero-clear のみ**（pc=0x100160・`sq $zero, 0x0($v0)`・WRITE128・valueLo=0x0・ra=0/sp=0）。5 領域 0x360180/0x3601D0/0x3601F0/0x360220/0x3873C0（slot は各領域 +4）を 1 回ずつ zero clear。
- **値 1..5 の書込みは guest store 経路を通らない** → host copy 経路（dmaStart/gifCopy/readCount の probe 結果は read-only 確認済み・R013 のみ）。host 側 range write の trace フック `ps2TraceGuestRangeWrite` は no-op TODO だった（ps2_runtime.h）→ **slot-range watch を実装**（同一 6 アドレス・overlap 時 op/pc/ra 記録・RAM_DIFF ゲート）。対象経路: LibC memcpy/memset/memclr/memmove・FileIO fioRead/fioGetstat・System syscallCopy・IopHost writeGuest/zeroGuest・GS sceGsExecStoreImage・SIF IOP-to-EE DMA。
- ps2_memory.cpp の未追跡 main-RAM write 経路の除外判断: SPR DMA（1691・content=guest scratchpad＝決定論・scratchpad も save/restore 対象）・serviceIpuDma（2011・IPU 非活性/toIpuTag=0）・GIF 経路（guest→GS のみ・RAM 書込みなし）→ 計装スキップ（非決定 content を生み得ない）。
- gifCopy=1/run は `sceGsExecStoreImage`（ps2_memory.cpp:2562・guest RAM 読出し→GS upload・RAM への書込みなし・seenGifCopy=true を設定）と確認。
- build: p2a_rangewatch_build（background・-Parallel 4・header 変更のため PCH rebuild 込み）。完了後 D1 実行で range-write の op/pc を特定する。

### 根本原因特定: RPC client ID（g_rpc_next_id）と修正（2026-12-09）

- range-write watch 結果: slots（0x36xxxx）への range write は **ゼロ**（rpcCopyToRdram 記録なし）。検出されたのは (1) 巨大 memset（pc=0x11eb70・dest=0x8cb140・size=0x24117248・fill=0※0x11eb64 の `daddu $a1,$zero,$zero` で確認・0x1f10200 のみカバー・slots は範囲外）・(2) `rpcZeroRdram`（RPC receive buffer 0x1f10200+0x128 の zero・1 回のみ）のみ。
- **根本原因**: `SifBindRpc`（RPC.cpp:376）が `client->hdr.rpc_id = g_rpc_next_id++` を **guest RAM の client 構造体へ書込み**（clientPtr=guest アドレス・16B 領域の +4 が slot アドレスと一致）。`g_rpc_next_id`（Helpers/State.h:215・初期 1）の reset は `SifInitRpc` 内の `!g_rpc_initialized` ガード（RPC.cpp:319-334）内のみ。**host 側の `g_rpc_initialized` は determinismReset でリセットされない**ため、iter2 以降の guest boot の SifInitRpc が no-op となり ID が蓄積し続ける。ゲームは boot ごとに RPC client 5 件を bind → ID 1..5 → 6..10 → 11..15 で drift と完全一致。
- **修正（実装済み・build p2a_rpcreset_build 中）**:
  - `ps2_syscalls.h`: `void resetRpcState();` 宣言追加。
  - `RPC.cpp`: `resetRpcState()` 実装（g_rpc_mutex 下で servers/clients clear・next_id=1・packet/server index=0・active_queue=0・debug seq/history 初期化・**g_rpc_initialized=false**（guest の boot SifInitRpc が fresh-boot 動作を繰り返すように））。
  - `ps2_runtime.cpp` `determinismReset()`: `resetIop()` の後に `ps2_syscalls::resetRpcState()` 追加。
- 併記: GGPO mid-run save/restore では RPC state の snapshot/restore が必要（P2-a 範囲外・後続）。`g_sif_rpc_debug_next_seq` は RPC.cpp:327 で既に reset 対象（debug 用・guest 非 visibility だが resetRpcState に含む）。
- 未解決の副次 drift: `0x1f10200`（iter1=0x01010101 → iter2/3=0）。rpcZeroRdram（RPC receive buffer zero）と巨大 memset（fill=0）の競合が候補。RPC state 修正で RPC 挙動が iteration 間で一致すれば同時に解消される見込み。残存する場合次段階で調査。
- KSEG0/KSEG1 ミラー書込みの可能性は watch の raw アドレス比較で見逃しになる既知の限界として記録（今回 slots は RPC 書込みで説明可能・mirror 仮説は不要但与謝）。PS2IopTransport には単調増加カウンタなし（header 検証済み・reset は resetIop() 呼出のみ）。

## Verification

### build

- ninja（scratch/build/PS2Recomp_unified_dev_noltcg_ninja・-Parallel 4・LTO OFF dev）: exit 0・exe 57,892,352 B @ 2026-12-09 02:16:16（p2a_rpcreset_build・elapsed 11分46秒・ログ末尾 link 確認・exe mtime/size 実確認）。
- 注: 初回 -Parallel 8 は generated part 4 件で cl.exe OOM（エラー文本なし FAILED）→ part_003 単体（-j 1）で clean 確認 → -Parallel 4 で解消。

### D1（同一プロセス 3 iteration・target 600）

- `pwsh -NoProfile -File docs/ai/tmp/p2a_determinism_verify.ps1 -RamDiff`（env: PS2X_DETERMINISM_TEST=D1・ITERATIONS=3・TARGET_VBLANK=600・SCHED_DETERMINISTIC=1・GUEST_HEAP_GUARD=0・RAM_DIFF=1）
- 結果: `verdict=PASS iterations=3 target_vblank=600 drift=0`・elapsed ~41秒（log: scratch/p2a_verify/d1.log）
- 修正前後比較（target 100・RAM_DIFF）: RPC reset 修正前は drift=2・diffBytes=9（BSS slot 5値 +5/iter・0x1f10200）。修正後 `ram-diff: diffBytes=0` ×2・全 iteration ram=0x3a1f300ee7ee1cc0 一致（log: scratch/p2a_rpcreset_d1.log）。

### D4（save→restore 100 回・target 100）

- 同スクリプト D4 節: `verdict=PASS iterations=100 target_vblank=100 drift=0`・elapsed ~10秒・iteration 2..100 全て match=1（99/99）・diffBytes=0（log: scratch/p2a_verify/d4.log）

### D2 regression（プロセス間決定論・3 run）

- `pwsh -NoProfile -File docs/ai/tmp/d2_baseline.ps1`（unified_line_run -Line main -Diag -TargetVblank 1000 ×3 = d2_a/b/c + tools/analysis/r011_state_hash_compare.py）
- 結果: a vs b・b vs c とも `verdict=DETERMINISTIC fields_first_diff={}`・19 field 同一・common_vblanks=11・vblank=100 の ram hash は D1/D4 参照と一致（0x3a1f300ee7ee1cc0）・log: scratch/runs/d2_{a,b,c}/（各 run ~40秒・d2_a.log timestamp 基準）

### snapshot / audit（r004-snapshot-canonical-source-rule 準拠）

- `python tools/r004/snapshot_runner_sources.py`: snapshotted_files=598・total 100.01 MB・picked_scripts=3
- `python tools/analysis/agents_pointer_check.py`: checked=32・result=OK
- `python tools/r004/test_audit_register_symbols.py`: AUDIT_SELFTEST_PASS
- `python tools/r004/audit_register_symbols.py --candidate runner_config/harvest/r004_candidates_diag49_50_applied.txt`: verdict=PASS・total_problems=0

### 残した diagnostic（env ゲート・通常 run 非影響）

- host-state probe（boot/post-run inventory）・post-run slot dump・slot-write watch（ps2TraceGuestWrite）・slot-range watch（ps2TraceGuestRangeWrite・旧 no-op TODO 置換）: 全て PS2X_DETERMINISM_RAM_DIFF ゲート。今後の drift 調査に流用可能として保持。

### 後続（本タスク範囲外）

- RPC state の snapshot/restore（GGPO mid-run 保存→復元→再実行に必要・resetRpcState は determinismReset 専用）。
- IOP／GS レジスタ／DMA queue／VU 内部状態の完全保存・state-hash 拡張（§12.5）・D3/D5（headless step 不在・実施不能）。

## 完了時 Memory Bank 操作

- [x] `current-task.tsv` の参照行を削除（`task_manager end` 実施済み・2026-12-09）
- [x] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）→ 該当なし（本タスクは既存 KI を解決しない。新規 KI-20261209-39 は snapshot スクリプト競合で未解決・open 維持）
- [x] `backlog.md` の完了項目を削除（該当する場合）→ 該当なし（P2-a 関連の backlog 項目なし）
