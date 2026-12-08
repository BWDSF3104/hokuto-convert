# GGPO ギャップ解消設計（save 速度最適化・step API・state-hash カバレッジ）

**Status**: 完了
**Date**: 2026-12-09
**Next Action**: 3 ギャップの解消設計→設計書 §14 記録→commit/push

## 意図 / 背景

ユーザー決定（2026-12-09）: GGPO 前提タスク（`2026-12-09-ggpo-predesign-verify.md`・§13 記録）で見つかった 3 ギャップの**解消設計**を進める。正式実装は結果を見て一緒に決めるため、今回の範囲は設計のみ。

### 対象3ギャップ（§13 発見・設計書 §14 に記録）

1. **save 速度**: warm save ≈3.3ms が budget 1.67ms（1フレームの10%）を超過（§13.4）。incremental／page 単位 hash／dirty-page tracking／RAM diff save 案を見込み効果＋実装規模つきで設計。
2. **step API 不在**: deterministic な単一フレーム step の API を §13.2 要件6件をもとに設計。mid-run save→restore→再 run（D3 相当）に必要な callback 直列化＋transient 整合の扱いも含める。
3. **state-hash カバレッジ**: 保存 ⊃ ハッシュ（§13.3）。不足項目（scratchpad/iopRam/gsVram/GS レジスタ/VIF/DMA/タイマ/TLB/ioReg 等）を特定し、hash 対象＝save 対象となるよう設計。

### 範囲外（実施しない）

- 上記3件の正式実装・GGPO 正式実装は禁止。設計のみ。
- P1-a 延期維持（実装しない）。P1-b・P1-c・P2-b 範囲外。
- v1.1 per-vblank フック実施しない。PCSX2 原作入力実測不要。
- サブエージェント委任なし（メインセッション自身）。ランナー .104 同時1本・並列測定 .114（本次は実行不要 — 設計のみ・計測は §13.4 既存値使用）。

### 前提（既存記録）

- 設計書の正典: `docs/ai/reference/ggpo-rollback-design.md`（§13 前提監査・§12.1 save-scope・§12.5 hash 拡張設計・§12.7 advance_frame 規約・§7.1/§7.2 論理入力）。
- code grounding: `scratch/vendor_unified/PS2Recomp`（upstream pin `ccc1655`＋P2-a 追加）実読。

## 調査結果 / 変更内容

**設計記録の正典: 設計書 §14（14.1 save 最適化・14.2 step API・14.3 hash カバレッジ）**。要点と grounding:

- **14.1 save 最適化**: コスト構造 = 38.1MB コピー（rdram 32MB+iopRam 2MB+gsVram 4MB+VU 40KB+小項目・ps2_runtime.cpp:5179-5257）≈ 11.5GB/s single-thread。**書き込み chokepoint 発見**: 生成コード全 RAM 書き込みが `Ps2FastWrite8/16/32/64/128`（ps2_runtime_macros.h:495/549-551/585-651・`ps2TraceGuestWrite` は全 write で呼ばれ済み :241-286）→ **dirty-page bitmap 挿入可行**（8192 ページ・1-8KB bitmap）。案6つ（A rdram dirty tracking=本命／B マルチスレッド chunk コピー=fallback／C バッファプール／D save-hash 分離／E base+diff／F ページ単位増分ハッシュ）を**見込み効果×実装規模**で記録。stage 推奨: Stage 0（C+D・極小）→ Stage 1（A+iopRam/gsVram 等 always-full ≈0.7-1.0ms・budget 内には dirty ≲13MB/frame）→ Stage 2（E+F）。dirty pages/frame 実測分布は実装前 prototype 計測項目として記録。
- **14.2 step API**: `step(FrameInput)` 形状＋実装基盤4点 grounding — (1) deterministic mode は cycle-only イベント処理（EeScheduler.cpp:3159-3169・**wall-clock 待ちなし → P1-a 以前でも step 可**）、(2) `setTargetVSyncTick`＋停止判定（:3282）で target まで run、(3) run() 再入性は実装ゲート（D1 は reset+run 毎 iteration :5528-5530・必要なら `runToVblank` 内部 API）、(4) 入力注入は auto-op 先行例（readState 優先 injection＞auto-op＞realtime）。**callback 直列化**: 不変条件「simulation 影響 callback は stateless `[this]` binding か guest アドレス」— 現行 inventory: VU1 mscal/mscnt=`[this]` lambda（ps2_runtime.cpp:985/:1003・整合 ✓）・GIF packet=test-only 登録・gsVSyncCallback=guest アドレス保存済み・DebugUi=presentation 側。**GifArbiter 内部状態未保存**→ transient 要件。**transient 整合**: GameState 拡張（pendingGif/Vif0/Vif1・completedDmacCauses・path3Masked・vif1PendingPath2・stalledDrainChannel・GifArbiter）capture/restore へ loadState clear-only（:5325-5339）を変更。D3/D5 検証設計も記録（実装後・SyncTest 前提）。
- **14.3 hash カバレッジ**: **X-macro 単一網羅源**（`PS2_GAME_STATE_FIELDS`）で GameState 定義・saveState・hash の構造的一致を設計（乖離防止）。追加項目15種をサイズ×方式つきで記録（scratchpad/iopRam chunk/gsVram chunk（GS スレッド所有 race 注記）/GS・VIF・DMA レジスタ/EE タイマ/TLB/ioRegisters（**ソート必須**）/VU code+data/codeRegions/heap blocks/thread 全 context 拡張/rng 周期 hash 追加/scheduler 残部確認）。配置: `PS2Runtime::computeSaveStatePartsHash()` 新設 or EeScheduler 拡張（m_runtime 参照先行 :2900）→ `[r011:state-parts]` 出力拡張＋比較ツール更新。fingerprint は診断サブセット維持・per-save checksum は optional 遅延。コスト +~20%（診断間隔実行）。検証設計: X-macro 静的保証＋項目別感度テスト＋D2 full coverage。

**変更ファイル**: `docs/ai/reference/ggpo-rollback-design.md`（§14 新規・§13 からの cross-reference）／本タスクファイル。**ソース変更なし**（設計のみ・実装禁止遵守）。

## Verification

- 設計のみタスク（コード変更なし・ビルド/run 不要）。
- `python tools/analysis/agents_pointer_check.py` — **result=OK**（checked=32・archive_bound_refs=0）。
- 設計書 §14 セクション構造（14.1/14.2/14.3）と grounding 引用（file:line）の存在確認 — rg で §14 ヘッダ＋grounding 行を確認済み。
- 範囲遵守: ソースファイル未変更（git status で docs 2 ファイル＋tsv のみ確認・commit）。

## 完了時 Memory Bank 操作

- [x] `current-task.tsv` の参照行を削除（`task_manager end` で削除済み・commit 対象外）
- [x] 解決した `known-issues/` ファイルの archive — 該当なし（新規 KI なし・設計記録は §14）
- [x] `backlog.md` の完了項目削除 — 該当なし（設計タスク・backlog 項目をクローズしない）
