# GGPO ギャップ解消実装（save 最適化 Stage 0→1・step API・hash カバレッジ）

**Status**: 完了
**Date**: 2026-12-09
**Next Action**: grounding 読み→Stage 0→1 実装→step/hash 実装→ビルド→検証→記録/commit

## 意図 / 背景

ユーザー決定（2026-12-09・明示的実装開始指示）: GGPO ギャップ解消の設計（`2026-12-09-ggpo-gap-design.md`・設計書 §14）をもとに実装を進める。**Stage 0→Stage 1 の順**。正式実装（GGPO 本体等）は別判断。

### 実施3件（設計書 §14 準拠）

1. **save 速度最適化（Stage 0→Stage 1）**: Stage 0 = C バッファプール（cold 7.1ms 解消）＋ D save-hash 分離。Stage 1 = A rdram dirty tracking（本命）＋ iopRam/gsVram 等 always-full。目標: save warm ≈0.7-1.0ms・budget 1.67ms 以内。実測して budget 内を確認し設計書へ記録。
2. **step API**: §13.2 要件6件＋§14.2 設計に従い deterministic 単一フレーム step 実装。mid-run save→restore→再 run（D3 相当）に必要な callback 直列化＋transient 整合も含む。実装後 step の deterministic 動作を検証。
3. **state-hash ギャップ解消**: §14.3 設計従い hash 不足項目を追加（X-macro 単一網羅源・hash 対象＝save 対象一致）。実装後 hash が save 範囲を覆うことを確認。

### 検証と記録（ユーザー指示）

- 各実装完了後、検証（実測・テスト）→ 結果を設計書へ記録。
- 完了後 commit・push。
- **D1/D2/D4 determinism 維持を確認**（regression 報告）。

### 範囲外（実施しない）

- GGPO 本体実装禁止。P1-a 延期維持。P1-b/P1-c/P2-b 範囲外。
- jump-in 調査・実装は保留（今回は実施しない）。
- v1.1 per-vblank フック実施しない。PCSX2 原作入力実測不要。
- サブエージェント委任なし（メインセッション自身）。ランナー .104 同時1本・並列測定 .114。

### 前提（既存記録）

- 設計正典: `docs/ai/reference/ggpo-rollback-design.md` §13（前提監査）/§14（解消設計）。
- 計装先行例: `PS2X_SAVE_TIMING`（§13.4 実測・commit bfaed2c）— cold save 7091µs/warm≈3.3ms・load≈3.75ms。
- code grounding: `scratch/vendor_unified/PS2Recomp`（upstream pin ccc1655＋P2-a 追加）— Ps2FastWrite*（macros.h:495/549-551/585-651）・schedulerDeterministicEnabled（EeScheduler.cpp:44）・target stop requestStop（:3282）・pad auto-op 先行例（ps2_pad.cpp:343）・transient  members（ps2_memory.h:421-476）・GifArbiter queue（ps2_gif_arbiter.h:40）。

## 調査結果 / 変更内容

実装記録の正典: 設計書 **§14.4**（2026-12-09・実装指示 received）。要点:

- **Stage 0（C＋D）**: `acquireSaveBuffer()`/`preallocateSaveBuffers()`（rotating depth 2・lazy pre-reserve → cold 7.1ms 解消）＋ save-path は pure copy 維持（`computeSaveStatePartsHash` は独立・save 路径外）＋ `PS2X_SAVE_TIMING` 計測ブロックはプール経由に切替。
- **Stage 1（A＋always-full）**: dirty bitmap `g_ps2RdramDirtyBitmap`（8KB・1B/4KB ページ・`PS2X_RDRAM_DIRTY=0` kill switch）— marking 挿入点: `Ps2FastWrite8/16/32/64/128`（生成コード全 RAM 書込・wrap は head/tail 2 range）＋ `serviceIpuDma`（:2011）＋ `EeScheduler::writeGuestU32`（:3600）＋ vsyncTick memcpy（:3300）＋ `PS2IopHostAdapter::writeGuest/zeroGuest`（:165/:181）。GIF copy path は rdram 読み取りのみ（marking 不要・確認済み）。boot/ELF load は baseline reset で除外。`saveStateDelta`/`loadStateDelta`（ページリスト＋always-full remainder・`saveStateRemainder`/`restoreStateExceptRdram` 共有で full/delta 乖離防止）＋ `resetRdramDirtyTracking`/`rdramDirtyPageCount`。
- **step API**: `PS2Runtime::step(FrameInput{frameNumber,buttons})` — deterministic mode 必須→pad 注入→`setTargetVSyncTick(vsync+1)`→`run()`→**`clearStopRequest()`**（run() は target stop で requestStop する＝再入不可だったため simple flag clear で resume）→advance 判定 return。scheduler API 追加: `vsyncTick()`/`clearStopRequest()`/`deterministicEnabled()`。pad 注入: `setInjectedMask`＋readState 最優先分岐（injected＞auto-op＞scenario＞hid＞keyboard・auto-op v1 priority-chain 拡張）。
- **transient 整合**: GameState 拡張（pendingGif/Vif0/Vif1・completedDmacCauses mutex・path3Masked/Fifo・vif1PendingPath2・stalledDrainChannel・gifArbiterQueue）＋ `captureTransientState`/`restoreTransientState`（saveState capture・loadState **restore**＝旧 clear-only 置換・initial capture は empty restore で旧動作内包）＋ GifArbiter `queue()`/`setQueue()` accessor（m_processFn は snapshot 外＝callback 不変条件構造化）。
- **hash 拡張**: X-macro `PS2_GAME_STATE_FIELDS`（37 state fields・delta output 3 除外）＋ `tools/analysis/ggpo_hash_coverage_check.py`（**PASS: 40−3=37**）＋ `computeSaveStatePartsHash`（memBlocks/memRegs/vuAndCode/heap/transient/rng/aggregate・ioRegisters ソート済み・TLB field-wise・GS/VIF/DMA raw＝uniform layout static_assert 済み）＋ EeScheduler parts 拡張（`tctx` thread 別 full context・`sextra` sequences/IRQ handler ソート順/vsync アドレス/GS callback・state-parts 行 save=/tctx=/sextra=/saveIopGs=/saveMemRegs=/saveVuCode=/saveHeap=/saveTr=/rng= 追加・**state-hash 行に rng= 追加**）＋ `r011_state_hash_compare.py` 更新（rng optional capture＋新フィールド解釈）。
- **検証 driver**: `runGapTest`（D3=checkpoint save→resume→restore→re-run ≡ direct・STEP=step ループ ≡ 単発 run・DELTA=累積 delta 再構築 hash 一致＝marking 完全性＋speed rhythm min/avg/max＋budget 1667µs 判定）＋ main.cpp kind defaults（D3/STEP=3・DELTA=10・env override 従来）。
- **既知残留事項**（§14.4 に文書化）: RPC/SIF rdram 書込 marking 外（boot 時中心・DELTA baseline でカバー・production note）／gsVram GS スレッド所有（hash は frame 境界診断のみ・race 文書化）／hash↔X-macro 同期は review（coverage script は struct↔list）／run() 再入性は clearStopRequest で対応（runToVBlank 不要と確認）。

**変更ファイル**（scratch/vendor_unified・commit 時 vendor/unified 同期＋runner_sources snapshot）: `include/ps2_runtime.h`（GameState 拡張・X-macro・SaveStatePartsHash・FrameInput・API・pool メンバ・helper 宣言）／`src/lib/ps2_runtime.cpp`（helpers・saveState/loadState 分割・transient capture/restore・delta save/load・pool・step・computeSaveStatePartsHash・runGapTest・gap branch・timing プール化）／`include/runtime/ps2_memory.h`＋`src/lib/ps2_memory.cpp`（bitmap 定義・extern・helper・serviceIpuDma marking）／`include/ps2_runtime_macros.h`（5 write 関数 marking）／`include/runtime/ee_scheduler.h`＋`src/lib/Kernel/EeScheduler.cpp`（step API・marking 2・parts 拡張）／`include/runtime/ps2_pad.h`＋`src/lib/ps2_pad.cpp`（注入）／`include/runtime/gs/ps2_gif_arbiter.h`（queue accessor）／`src/lib/ps2_iop_host.cpp`（marking 2）／`src/main.cpp`（kind defaults）／`tools/analysis/ggpo_hash_coverage_check.py`（新規）＋`tools/analysis/r011_state_hash_compare.py`（更新）／`docs/ai/reference/ggpo-rollback-design.md`（§14.4）／本タスクファイル。

### build2 検証中間状態と増分修正（2026-12-09）

- **build2 結果**（exit:0・exe 59,987,456 B @ 09:04:42・検証スクリプト `docs/ai/tmp/ggpo_gap_verify.ps1`・ログ `scratch/ggpo_gap_*.log`）: STEP **PASS**（3 trial・drift=0・step≡run・hashes = D1 参照値）／D1 **PASS**・D4 **PASS**・D2 **DETERMINISTIC** ×2（新フィールド含む・fields_first_diff={}）／overhead A/B ratio 0.98（marking コスト ≈0）／DELTA speed **budget 内**（delta_save avg 671µs ≤ 1667µs・dirty 364KB/frame・full_save avg 2847µs）だが **completeness FAIL**（dirty_pages=190/778KB・live rdram hash ≠ recon）／D3 **FAIL**（drift=3・Branch B は 3 trial とも同一 `ram=0xe8d7e2028a452bec` だが ≠ Branch A）／TIMING（pool）: cycle1 cold 6.6ms・warm save avg 3169µs・load avg 3315µs。
- **DELTA completeness FAIL の未 marking 経路を特定・修正**: `PS2Memory::write8/16/32/64/128` の rdram 分岐（direct store／storeScalar・mark は store の**後**に配置＝inRange throw で marking が skip され境界外 marking 防止）＋ scratchpad→rdram DMA copy（:1711・markModified 隣）。storeScalar 呼び出しは rdram 3 箇所（:986/:1052/:1109）のみ＝呼び出し側で網羅。IPU.cpp は NULL check のみ・Support.h は読み取り専用・fifoData/IPU 入力/tag memcpy = ホババッファ（rdram 無関係）を確認済み。
- **loadState/loadStateDelta re-baseline**: rdram 復元後に `resetRdramDirtyTracking()` 追加（restore は write chokepoint をバイパス → baseline = 復元後状態・次 delta は復元以降の変更をカバー）。
- **pool pre-touch 修正**: `preallocateSaveBuffers` を reserve→**resize** へ（reserve は size 0 のままページ未コミット＝memset pre-touch が空振り・cycle1 cold 6.5ms は first-touch のページコミット成本。resize は事前コミット＋ゼロ填充 → 後続 assign はインプレースコピー）。
- **D3 診断強化**: D3 出力に Branch A（fpA）の ram/ctx/sched/eeCycle を並記（ diverge コンポーネントの特定用）。D3 FAIL 仮説（優先順位）: GameState 外のホブシステム状態（IOP CPU/scheduler・VU interpreter 内部・RPC/SIF ホスト・audio スタブ = §13.3 既知 save gap）— determinismReset はこれらをリセットするが mid-run loadState はしない。
- **build3**: 増分（.cpp のみ・ps2_memory.cpp＋ps2_runtime.cpp・ヘッダ変更なし）→ `ggpo_gap_impl_build3`（pid 1784・log `scratch/ggpo_gap_impl_build3.log`・開始 09:13 JST・ビルド前 exe 59,987,456 B @ 09:04:42）。完了は bg-build-notify で受領 → DELTA/D3/timing 再実行。

## Verification

**コマンドと結果**（2026-12-09・build9・`.104` local・正典記録: 設計書 **§14.4**）:

- ビルド: `tools/analysis/r004/ninja_main_dev_noltcg.ps1 -Mode build -Parallel 4`（増分・Support.h 変更で Stubs 22 ターゲット再ビルド）→ exit:0 / 46秒 / exe `scratch/build/PS2Recomp_unified_dev_noltcg_ninja/ps2xRuntime/ps2EntryRunner.exe`。
- 検証: `docs/ai/tmp/ggpo_gap_verify.ps1`（全 8 セクション逐次・runner 1 本）→ exit:0 / 2分46秒 / ログ `scratch/ggpo_gap_*.log`。

| テスト | 結果 | 主要値 |
|---|---|---|
| DELTA（§14.1 save 最適化） | **PASS** | complete=1 / divergent_pages=0 / dirty_pages=369（1.5MB）/ delta_avg=551.66µs ≤ 1667µs |
| STEP（§14.2 step API） | **PASS** | 3 trial / drift=0 / step≡run / hashes=D1 参照値 |
| hash coverage（§14.3） | **PASS** | coverage script 37=40−3 / D2 DETERMINISTIC ×2 / 新フィールド全一致 |
| D1（determinism） | **PASS** | 3×600 / drift=0 |
| D4（captured 状態 lossless） | **PASS** | 100×100 / drift=0 / **transient 整合検証済み** |
| TIMING（§14.1-C pool） | pre-touch 有効 | cycle1 2730µs（旧 6576µs）/ warm save avg 3015µs / load avg 2969µs |
| Overhead A/B | ratio 0.9871 | marking コスト ≈0 |
| D3（mid-run rollback） | **FAIL（残留・P2-b）** | drift=3 / サブシステム save gap（§13.3）/ transient 整合は D4 で実証 |

- **production バグ修正**: libc stub（memset/memcpy/memclr/memmove/strcpy/strncpy/strcat/strncat/fread）＋ writeGuestBytes バイトループ ＋ guest heap（guestCalloc/guestRealloc）＋ syscall 層（Copy/fioRead/writeGuestKernelWord/OSD）＋ PS2Memory writeN×5 ＋ setVSyncFlag が marking 外 → 場面遷移 `memset(heap, 0xFF, 約1.5MB)` が漏れ（169 ページ diverge・0x538000-0x76f000）→ marking 20 箇所超適用後 divergent=0。**delta save の libc 書き込み脱落（rollback 破損）を修正。**
- **D3 残留**: resume run（600→660）がサブシステム（IOP/VU/RPC/SIF/audio）を前進 → loadState が巻き戻せない → 再実行乖離（eeCycle 同一＝状態内容乖離）。P2-b（サブシステム save/restore）スコープ — 実装指示により範囲外。transient 整合は D4 PASS で lossless 実証済み。
- **determinism 回帰: なし**（D1/D2/D4/STEP 全 PASS・marking は観測のみで hash 不変）。

## 完了時 Memory Bank 操作

- [x] `current-task.tsv` の参照行を削除 — `task_manager end` で完了済み（2026-12-09・Status 完了マーク同時）。
- [x] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合） — 該当なし（本タスクは解決済み KI なし。libc stub marking 漏れは新規発見の production バグで tracked KI ではない）。
- [x] `backlog.md` の完了項目を削除（該当する場合） — 該当なし（backlog に本タスクの完了項目なし）。
