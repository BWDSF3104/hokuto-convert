# GGPO 前提の設計・検証・実測（5項目＋frame-delay 更新）

**Status**: 完了
**Date**: 2026-12-09
**Next Action**: 設計書把握→項目1〜5 順に設計・検証・実測→記録/commit/push

## 意図 / 背景

ユーザー決定（2026-12-09）: GGPO 前提の設計・検証・実測を自律的に進める。正式実装は結果を見て一緒に決めるため、**今回の範囲は設計・検証・実測のみ**。

### 実施5項目（正式実装には入らない）

1. **simulation/presentation 分離の設計と検証**: 決定論的シミュレーション（カウンタ駆動）と 60fps 表示ペーシングの分離を設計。シミュレーションの待ちを presentation 側へ移し、待ち時間が game state に影響しないことを検証。設計書へ記録・実装しない。
2. **save/load/step の単独検証**: P2-a で SaveState/LoadState＋reset 完了済み。単一フレーム step（deterministic な1フレーム進め）が単独で検証できるか確認。step 不在なら設計として必要要件を記録・実装しない。
3. **state-hash の完全性確認**: 現行 state-hash の含む/含まない項目を確認（IOP state・GS registers・DMA queue・host statics（`g_newlibRandNext` 等）・DLmalloc host state・alarm host deadline・VU state など）。hash 対象と save 対象の一致を確認し、不足を設計書へ記録。
4. **save 速度の実測**: Save が1フレーム時間の10%以内（60Hz で約1.67ms）に収まるか実測。full 32MB RAM コピー＋hash が超過する場合、incremental／page 単位 hash／dirty-page tracking などの最適化案を設計として記録・実装しない。
5. **PS2Recomp の決定論バグ修正（設計・検証）**: 設計書に挙がっている vector 命令の誤り・VU セマンティクス（`PSLLH/PSRLH/PSRAH`・`PADDUH/PSUBUH`・`PABSW/PABSH`・`PSLLVW/PSRLVW/PSRAVW`・`PROT3W`・VU0 macro-mode `VRNEXT/VRGET/VRINIT/VRXOR` R-register・VU1 interpreter vf0 timing など）の現状正誤を確認。修正が必要なものは修正方針を設計として記録。実装は結果を見て一緒に決定。

### 同時実施

- GGPO 設計書 §12.4 の frame-delay 初期値を 1→2 へ更新。frame-delay が変数としてランチャーから変更できることも設計書へ記録。

### 範囲外（実施しない）

- GGPO 正式実装禁止。設計・検証・実測のみ。
- P1-a は延期のまま（実装しない）。P1-b・P1-c・P2-b は範囲外。
- v1.1 per-vblank フックは実施しない。PCSX2 による原作入力挙動の実測は不要。
- 主線の実装はメインセッション自身（サブエージェント委任なし）。
- ランナーは .104 で同時1本。並列測定は .114。

### 前提（既存記録）

- P2-a 完了（2026-12-09・commit 28678e5）: D1 3×600 PASS drift=0・D4 100×100 PASS drift=0・D2 DETERMINISTIC。SaveState/LoadState＋determinismReset＋runDeterminismTest 実装済み。根本原因修正＝RPC client ID（`g_rpc_next_id`）reset。
- G3: D3/D5 は「実施不能（P2-b 要）」で維持（クローズしない・GGPO 実装判断と一緒に再考）。
- 設計書の正典: `docs/ai/reference/ggpo-rollback-design.md`（§4.2 simulation/presentation 分離・§12.1 save-scope・§12.4 frame-delay・§12.5 hash 拡張）。

## 調査結果 / 変更内容

設計記録の正典: `docs/ai/reference/ggpo-rollback-design.md` **§13**（項目1〜5 すべて）＋ **§12.4 更新**（frame delay 初期値 1→2・launcher 変数・§11 cross-reference 同期）。以下は要点。

- **項目1（simulation/presentation 分離）→ §13.1**: 目標設計（headless 固定ステップ `step(frame_input)`＋presentation 層 defer/drop＋GGPO ループ §12.7 規約・待ちは全て presentation 側）を記録。**待ちが state に影響しない検証は既存証拠で充足**: (1) contention D2（.114・3 runner 並列・loop_tick 1920〜6600 = pacing 3.4 倍変動 → 全ペア DETERMINISTIC）、(2) D1 simulation-only と D2 フル run の vblank=100 ram hash 完全一致（0x3a1f300ee7ee1cc0・D2×3/D1/D4）、(3) D4 100 サイクル drift=0。依存: P1-a（host clock 除去・延期）。実装しない。
- **項目2（単一 frame step）→ §13.2**: **step API は不在**（`run()`＋`setTargetVSyncTick` のみ）。boot からの frame 粒度再現（D1 target=1/100）と boot 時 save→load→再 run（D4）は検証済み。**mid-run 任意 frame の save→restore→再 run（D3 相当）は未検証**（API は公開済みで技術的に可能だが callback 直列化＋transient state 整合が前提・D3 延期理由）。必要要件 6 件を記録（step API・frame 入力注入・callback 直列化・transient 処理・hostDeadline cycle-based 化=P1-a・GS 分離保証）。実装しない。
- **項目3（state-hash 完全性）→ §13.3**: ハッシュ 3 層（周期 state-hash / 周期 state-parts / DeterminismFingerprint）と保存対象（GameState・saveState:5175・EeScheduler::saveState:522）のカバレッジ表を作成。**結論: (1) 保存 ⊃ ハッシュ** — scratchpad/iopRam/gsVram/GS レジスタ/VIF/DMA レジスタ/EE タイマ/TLB/ioRegisters/VU code/heap blocks は保存されるがハッシュ未対象 → **silent desync リスク**（RAM 分岐として間接・遅延検出）。(2) §12.1 必須だが保存欠: IOP CPU/scheduler・VU1 interpreter 内部・DMA queue/packet 内部・RPC host 状態（P2-a で reset 対応済）・transient transfer（clear のみ）・hostDeadline（P1-a 依存）・presentation カウンタ（未実装）。(3) rng は周期 hash 不入 → D2 プロセス間比較が未カバー（fingerprint のみ）。(4) §12.5 原則「ハッシュ＝保存一致」は不満足 → GGPO 実装前提として §12.5 拡張実装要。
- **項目4（save 速度実測）→ §13.4**: `PS2X_SAVE_TIMING=<n>` env-gate 計測を `runDeterminismTest` に追加（boot/captureInitialState 後・ Observation のみ・無効時ゼロ影響）。**実測（.104・boot 状態・50 サイクル）: cold save=7.09ms/load=3.55ms・warm save avg≈3.3ms（min 2.64）/load avg≈3.75ms（min 2.64）→ 1 frame budget 1.67ms を 2〜4 倍超過。最適化設計が必須**（dirty page tracking・ページ単位増分ハッシュ・バッファプール・保存/ハッシュ分離 — §13.4 に記録・実装しない）。副作用なし確認: 計測ループ後 D1 fingerprint 参照値と完全一致・verdict=PASS drift=0。
- **項目5（決定論バグ監査）→ §13.5**: 全 7 系統のバグはコード上に存在（#434 PSLLH/PSRLH/PSRAH raw sa・#397 PADDUH/PSUBUH wrap・#397 PABSW/PABSH rs 読み＋clamp 欠・#397 PSLLVW 系 全 word shift・#435 PROT3W 全 4 word rotate・#439 VU0 macro placeholder・#393 VU1 vf0 timing）— **北斗生成コードはいずれも未使用**（grep 確認）→ critical path 外。**#393 VU1 vf0 のみ potentially 影響する runtime バグ**（microcode vf0-discard idiom 経由・impact 未検証）。cfc2/ctc2 `$vi20`（R レジスタ）は raw GPR store で PCSX2 風マスク無し → potential 差異・未検証。修正方針: upstream PR＋SHA pin・translation 修正は再生成必須・runtime 修正は再生成不要・per-instruction テスト。実装は結果確認後にユーザーと共同判断。
- **§12.4 更新（同時実施）**: frame delay **初期値=2**（ユーザー決定 2026-12-09・断裂優先・旧初期=1 は supersede）＋**launcher から変更可能な変数**として記録（セッション起動パラメータ／設定・ハードコードしない・実行中変更は新規セッション経由）。調整実測プロトコル（実装後 0/1/2）は有効のまま。

**変更ファイル**: `docs/ai/reference/ggpo-rollback-design.md`（§12.4 更新・§11 参照同期・§13 新規）／`ps2xRuntime/src/lib/ps2_runtime.cpp`（save-timing 計測・scratch→vendor/unified 同期＋runner_sources snapshot）／本タスクファイル。

## Verification

- ビルド: `ggpo_predesign_savetiming_build`（ninja incremental・`-Parallel 4`）**exit:0**・exe 57,893,376 B @ 2026-12-09 08:08:43（+1KB = 計測ブロック）・C4819 は既存コードページ警告（797/3671 行・本次編集と無関係）→ ack 済み。
- 実測 run: `scratch/ggpo_predesign_savetiming.log`（D1 target=100 iter=1 + `PS2X_SAVE_TIMING=50`・exit=0）— save-timing 行（cold 7091/3548µs・warm save 2637/3405/7091・load 2639/3747/4636µs）＋ D1 fingerprint 参照一致（ram=0x3a1f300ee7ee1cc0・ctx=0x53945e9e9c337bf・sched=0x38bd68d38b7ab17a・rng=0x1）＋ **verdict=PASS drift=0**（計測の無副作用確認）。
- 決定論パス非影響: 計測ブロックは env-gate（未設定時ゼロ影響）・D1/D2/D4 経路変更なし。
- snapshot/audit: `snapshot_runner_sources.py` snapshotted_files=663（picked_scripts=3・pipeline _merge 保全）／`agents_pointer_check.py` result=OK（checked=32）／audit selftest AUDIT_SELFTEST_PASS／`audit_register_symbols.py --candidate runner_config/harvest/r004_candidates_diag49_50_applied.txt` verdict=PASS（candidate_count=76・total_problems=0）。

## 完了時 Memory Bank 操作

- [x] `current-task.tsv` の参照行を削除（`task_manager end` で削除・commit 対象外）
- [x] 解決した `known-issues/` ファイルの archive — 該当なし（新規 KI なし・バグ監査結果は設計書 §13.5 に記録・既存 KI-20261126-02 にmirror 済み）
- [x] `backlog.md` の完了項目削除 — 該当なし（本タスクは設計・検証・実測のみ・backlog 項目をクローズしない）
