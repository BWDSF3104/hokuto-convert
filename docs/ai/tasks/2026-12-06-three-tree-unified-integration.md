# 3本-tree統合 scratch/vendor_unified（メイン線＋入力線の両再現ゲート）

**Status**: 完了
**Date**: 2026-12-06
**Next Action**: repo 着地完了（2026-12-07・commit 6be68ff・third_party バイト同一検証済み 378/378・検証 313 ファイル staged・build 健全性 OK・pointer check OK）。AGENTS.md 宣言更新済み。ユーザーの次の指示待ち（クローズ判断・観察項目の追及はいずれもユーザー判断）。

## 意図 / 背景

- `scratch/vendor`（クラッシュ/メイン線）・`scratch/vendor_fps`（入力線）・`scratch/vendor_main_f`（実績版）の3本-treeを新規統合ツリー `scratch/vendor_unified/PS2Recomp` へ統合し、以下を両立する:
  - メイン線再現: 正典 env run で 0x21b0c0 越えて 0x225210 付近（vblank ≈170,600）まで到達、`[gpu-authority]` あり fallback なし。
  - 入力線再現: シナリオ run で 60000 vblank 完走、missing-target ゼロ、対戦画面フレーム。
- 旧ツリー（vendor / vendor_fps / vendor_main_f）は保全コミット（`385e2fa` / `f8ccd61` / `396b24c`・共通祖先 `27333a1`）済みで、以後触らない。
- 判断根拠は共通祖先 27333a1 との3者 diff のみ（分岐マップ分類は撤回済み）。conflict ハンクは記録（タスク/KI/decision）と突き合わせてメイン線変更か入力線変更かを特定し、両立させる。片方を黙って捨てない。両立不能は保留一覧化して他を先に進める。
- GS 例外: gs_frontend.cpp / gs_pcsx2_backend.cpp / gs_cpu_backend.cpp / include/runtime/gs/gs_pcsx2_gs.h は.linesをまたいでバラ採用せず vendor_fps の組合せ基準（.114 で [gpu-authority] 実績）。ただし vendor 版の readLocal（ps2_runtime.cpp:3867 から実呼び出し・2026-12-05 GS 修復で確認）はクラッシュ線必須。
- 制約: 稼働中 Strata に触れない。CPU GS backend 禁止。報告はファイルごとに完了数/総数と証拠付き。
- 最終監査追加要件（2026-12-06 ユーザー指示・これが終わるまで統合は完了としない）: 3方向競合4ファイル（EeScheduler.cpp・Sync.cpp・ps2_runtime.cpp・register_functions.cpp）について vendor_main_f 版にだけある差分を抽出する。その差分が vendor 版へ未取り込みの実変更ならメイン線の変更として両立対象に含める。後の vendor 版に包含される旧状態の重複であれば、その旨を全ファイル由来表に記録する。理由: vendor_main_f は参照扱いだが競合4ファイルでは第3の版として実在し、「参照」で済ませるとメイン線側変更の取りこぼしを検出できない。

## 調査結果 / 変更内容

### フェーズ2 機械的採用（前セッション・検証済み）

- 統合ツリー作成: vendor コピー（478ファイル/126.9MB・HEAD `385e2fa`・git clean）。
- [010]（fps のみ変更）16ファイル + third_party 378ファイル + HID 新規2（ps2_hid_pad_backend.h/.cpp）を fps 版で反映。vendor 版が祖先と完全一致のため落水なし。
- CMakeLists.txt: fps 版採用（superset: gs_pcsx2_backend + HID + user32/gdi32）。ps2_runtime.h: vendor 版維持（superset）。ps2_log.h: union 解決（vendor 版 + `hid_pad_backend_enabled` 挿入・316行）。
- gs_cpu_backend.cpp: fps 版採用（vendor 固有35行は CPU ラスタライザ core＝GPU 権威のため fallback 扱い・報告事項）。
- GS 修復済みファイル群（gs_frontend.cpp / gs_pcsx2_backend.cpp / gs_pcsx2_gs.h）は vendor 版維持（実績版＋readLocal）。

### 診断コード両立原則（2026-12-06 14:05 ユーザー指示・以降の全マージに適用）

- 「両立」は機能コードにのみ適用。診断・ログ出力コード（[input-diag] 系、sema-diag、wall-diag、jumpin-discover、gpu readback diag 等）は:
  1. env ゲート必須・既定 OFF。ゲートなし常時出力の診断はゲート付きに直すか落とす。
  2. どちらかの線で削除済みで記録確認できる診断は復活させない（マージによる蘇生禁止）。
  3. 調査終了（目的達成）の診断は落とす。判断に迷うものは保留一覧へ回し、機能コードのマージを先に進める。
- 理由: 両線診断の単純 union によるログ肥大（180MB級 run ログ）・perf 汚染・キャプチャ上限流しの恒常化防止。

### 診断コード保留一覧（迷うもの・判断待ち）

| 診断 | 所在 | 現状 | 保留理由 |
|---|---|---|---|
| [input-diag:sema4-signal-rpc] | RPC.cpp | PS2X_SEMA_DIAG ゲート化済み（EE 側 sema4 診断と同一ノブに統一） | sema4 配送 leg 調査は入力線タスク「フェーズ1 完了」で目的達成済み。落とすか残すか判断待ち |
| [input-diag:sif_call_detail] / [sif_call_recv] / [sif_call_rpc] | RPC.cpp | PS2X_INPUT_DIAG ゲート化済み（Pad.cpp の inputDiagEnabled 慣習に統一・cap 維持） | 配送 leg 調査用。gate 再現 run の補助証拠にもなるため判断待ち |
| [r013:dump-phase] ×8 / [r013:dump-start] / [r013:dump-return] | ps2_runtime.cpp（fps 側） | R013 ダンプ発火時のみ出力（env トリガ装置内・dump あたり数行） | R013 採取装置は正典・現役（gate run の採取に使用）。落とさない判断で前進 |
| [run:pcsx2-shutdown-start/done]・[run:debug-shutdown-done]・[run:unload-texture-start] | ps2_runtime.cpp（fps 側・conflict 18） | ゲートなし（run あたり 4 行のライフサイクルマーカー） | vendor 側既存の [run:game-join-done]/[run:unload-texture-done]/[run:close-window-start] 等もゲートなしで同一慣習。ゲート化すると不整合になるため fps 側採用を維持。全 [run:*] の扱い判断はユーザー一任 |

### 復活禁止の適用（記録済み削除の確認）

- `[gpu-authority-fallback]` printf（ps2_runtime.cpp・fps/m 側に存在）: vendor は 2026-12-04 で削除済み（`decisions/2026-12-04-main-f-lightweight-fps-log-removal.md`「backend 初期化失敗時の [gpu-authority-fallback] ログを削除」）→ 蘇生せず vendor 側（空 else）採用。fallback 観測は修復済み gs_pcsx2_backend の [pcsx2gs-fallback]（実績版復元済み・ exe 文字列確認済）が担当。
- `[perf]`/PS2X_PERF_LOG ブロック（anc 由来・m/f 保持）: vendor は同日 decision で削除済み → 復活せず削除維持。3way マージでも fps 側が無変更だったため clean delete として自動適用され、merged への混入なし（PS2X_PERF_LOG=0 確認済み）。input 線の launch_local_hid_interactive.ps1 の PS2X_PERF_LOG=1 は統合ツリーでは no-op になる（gate 条件には不要）。

### ps2_pad.cpp（完了・2026-12-06）

- 3方向マージ（blob 抽出・LF 正規化後 `git merge-file`）: conflict 3ハンク（include・readState 本体・readState 末尾）。CRLF/LF 混在による全ファイル conflict は回避（blob 単位でマージ）。
- 解決: 3ハンクとも fps 側採用。解決版は fps blob と byte 一致（`git diff --no-index` exit 0・hash `d628c953`）。
- vendor 側2変更の subsumed 証拠（黙って捨てていない）:
  1. `PS2X_PAD_FORCE_KEYBOARD`（KI-20261128-17 実装1・2026-12-02-review-closeout 項目7）→ fps 版 `m_forceKeyboard(ps2_log::pad_force_keyboard_enabled())`（ps2_pad.cpp:92）が同一ノブを HID 経路（:302）と keyboard 経路（:324）で尊重。
  2. `[padread]` 診断（KI-20261128-17 実装2・`PS2X_PAD_READ_DIAG`）→ fps 版 `logRead`（ps2_pad.cpp:229-256）が同一ノブ・同一トリガ（変化時 or 256回に1回）でより丰富的出力（vblank/port/slot/source/pressed/controllers）。差分は cap 128行と RUNTIME_LOG 化のみで、これは入力線の記録済み設計（2026-12-04-input-line-controller-114.md:99「[padread] は変化時記録 cap 128」）。
- 依存確認: 統合ツリーの ps2_pad.h = fps 版（blob `cb180e34` 一致）・ps2_log.h に pad_read_diag_enabled(:140)/pad_force_keyboard_enabled(:150)/hid_pad_backend_enabled(:194) 在・HID 実装2ファイル在・Stubs/Pad.cpp は vendor 無変更（anc==v）のため fps 版採用で落水なし。
- 反映: 統合ツリーへ fps 版を CRLF で書き込み（blob hash `d628c953` 一致確認済み）。

### RPC.cpp（完了・2026-12-06・ゲート修正込み）

- blob 3way マージ（LF 正規化後）: conflict 1 ハンク（signalRpcCompletionSema）。
- 解決: 両方採用 — fps の `[input-diag:sema4-signal-rpc]`（semaId==4 時）+ vendor の `[main-rpc-sema-diag]` rpc-signal-before/after 診断系（PS2X_MAIN_SEMA_DIAG ゲート・id 4/9/10 watch・cap 512）+ signal 呼び 1 本（vendor の `signalSemaphore(id, interruptSafe)` が fps の `signalSemaphore(semaId, ...)` を包含・id==semaId 同値）。fps 側の sif_call_detail/recv/rpc 3 ブロックは conflict 外で clean 採用。
- 検証: diff(merged vs v)=+49（fps 側插入と一致）/ diff(merged vs f)=+73/-1（vendor 側変更と一致）→ 両方落水なし。ビルド `unified_rpc_build_1` exit:0。
- ゲート修正（診断原則 14:05 版・`unified_rpc_gate_build_1` で検証）: fps 側の 4 診断は元々ゲートなしだったため、`inputDiagRpcEnabled()`（PS2X_INPUT_DIAG）/`sema4DiagRpcEnabled()`（PS2X_SEMA_DIAG）ヘルパを追加してゲート化（既定 OFF）。保留一覧参照。

### Sync.cpp（完了・2026-12-06）

- blob 3way マージ: conflict 2 ハンク。
- conflict 1（include）: union（vendor `<array>/<cstdlib>/<cstring>` + fps `<iostream>`・cstdlib 重複は 1 本）。
- conflict 2（signalSemaphoreImpl）: vendor 側採用（main-sema-diag signal-before/after + wall-diag-b sema9 + `signalSemaphore(id, interruptSafe)`）。fps 側の同ハンクは素の `signalSemaphore(semaId, ...)` 呼びのみで、fps の実質追加（`[input-diag:sema4-signal-ee]`・PS2X_SEMA_DIAG ゲート）は conflict 外で clean 採用済み。両診断の両立。
- 検証: diff(merged vs v)=+9（fps 側 include+sema4 ブロック）/ diff(merged vs f)=+325/-13（vendor 側進化）→ 落水なし。ビルド `unified_sync_build_1` exit:0。

### EeScheduler.cpp + ee_scheduler.h（完了・2026-12-06）

- ee_scheduler.h: [101]（anc==fps・vendor のみ変更: `<string>`/`readyQueueSummary()`/`logPriorityDiagIfNeeded()` 追加）→ vendor 版維持（fps cpp 追加は header 新要素に非依存・統合ツリーで確認済）。
- EeScheduler.cpp blob 3way マージ: conflict 4 ハンク。
  1. helper 群: schedulerDeterministicEnabled（v/f 同一内容・1 回定義に統合）+ r011StateRamChunksEnabled（fps・PS2X_STATE_RAM_CHUNKS ゲート）+ mainPriorityDiag×3（vendor・PS2X_MAIN_PRIORITY_DIAG 系ゲート）を全部入りで再構成。
  2. ramChunkHashes 収集ブロック（fps・[r011:state-parts] ram_N チャンク出力の機能側）: fps 採用。
  3. state-parts 終端行: fps 採用（vendor 側 `ram=0x..+dec+endl` を fps 側がチャンク出力付きで包含・チャンク空なら同一出力）。
  4. conflict 外 clean 採用: fps の `EeScheduler::signalSemaphore` 内 `[input-diag:sema4-signal]`（PS2X_SEMA_DIAG ゲート）。
- 検証: diff(merged vs v)=+39/-6（fps 側追加・-6 は conflict4 の vendor 側 ram 行が fps 包含版に置換）/ diff(merged vs f)=+171/-5（vendor 側進化）。ビルド `unified_eesched_build_1` exit:0（C4819 警告は vendor 既存の日本語コメント由来・許容）。

### ps2_runtime.cpp（マージ解決済み・ビルド待ち・2026-12-06）

- blob 3way マージ: conflict 18 ハンク。解決内訳:
  - includes: union（`<filesystem>/<fstream>/<system_error>/<vector>`）。
  - GSDisplayImageTeeBackend class（fps・164 行）: 採用。機能コード（display image tee キャプチャ装置・PS2X_GPU_DISPLAY_IMAGE_TEE ゲートで実体化・実体化ブロックは conflict 外 clean 採用済み）。
  - `[gpu-authority-fallback]` printf（fps）: 不採用（復活禁止・記録済み削除）。vendor 側空 else。
  - R013 コメントブロック: vendor 側詳細版採用（fps は移植メモ短縮版・コメントのみ）。
  - captureR013DumpFrame（vendor 253 行・readLocal candidate 採取＋saveVram snapshot＋pcsx2gs::snapshot）: 採用。fps の `[r013:dump-start]` log を前に挿入して両立。
  - meta.txt frame 行: vendor の frame_source/snapshot_ok 拡張 + fps の `[r013:dump-phase] meta_begin/meta_done` を両立。
  - ready_queues 行（vendor・readyQueueSummary）: 採用（fps 側は無し）。
  - gp_watch.txt cb_vars/gp-7DA0/7D94/7D98/7AA8/78D4/78D8/78E0/78EC 行（vendor・2026-12-05 wall 診断）: 採用。
  - `[r013:dump-phase]` rdram/iop/snapshot マーカー（fps×6）: 採用（R013 装置内・保留一覧参照）。
  - `else if (!r013SnapshotAttempted && pcsx2gs::active())`（vendor）: 採用（captureR013DumpFrame の二重 snapshot ガード・fps 側は guard 無し旧形）。
  - ダump 終端ログ（fps・snapshot_done/capture+\n/dump-return）: 採用（vendor 側は `\n` 無しの 1 行のみで fps が包含）。
  - `m_padBackend.setCurrentVblank(curVblank)`（fps）: 採用。ps2_runtime.h の m_padBackend（3  tree 共同 538 行目）と ps2_pad.h（fps 版・統合ツリー採用済）の setCurrentVblank(:30) で成立確認。[padread] vblank 字段の機能的供給（診断本体は PS2X_PAD_READ_DIAG ゲート）。
  - shutdown シーケンスログ（fps×4・ライフサイクルマーカー）: 採用（保留一覧・判断記録参照）。
- 検証: markers=0 / PS2X_PERF_LOG=0・[perf]=0・gpu-authority-fallback=0（復活なし）/ captureR013DumpFrame=2・readyQueueSummary=1・cb_vars=1・r013FrameSource=6（vendor 側在）/ GSDisplayImageTeeBackend=3・dump-phase=8・setCurrentVblank=1・system_error=1（fps 側在）。

### register_functions.cpp + 生成コード（完了・2026-12-06・和集合照合 PASS）

- 登録一覧抽出（blob 正規表現照合）: vendor 72,927 行 / vendor_fps 72,920 行 / 共通地址の index+target 差分（targetDiff）= 0。
- 差分: fps 独自 2 行 = `0x1e0e80`→[230302]・`0x1e0e90`→[230306]（両方 sub_001E0DF0_0x1e0df0 行き・入力線 jump-in）。vendor 独自 9 行 = 0x1e1bc0 / 0x1facc0 / 0x1fad40 / 0x2165f0 / **0x21b0c0（メイン線 wall 登録）** / 0x237f80 / 0x237f90 / 0x259500 / 0x25aca0。
- 統合ツリー register_functions.cpp: vendor 版（blob 4ccb9971 一致確認）に fps 独自 2 行を fps と同一位置（230296 と 230310 の間）で挿入 → 72,929 行 = 和集合。機械照合: v/f 全行について unified 側に index+target 完全一致・missing/mismatch=0。
- 生成コード（generated parts・gitignore 対象・未追跡）: vendor と fps で差分があるのは part_007〜012 の 6 ファイルのみ。case 集合比較で内訳を全て説明:
  - part_007: fps 独自 case 0x1e0e80/0x1e0e90（+label）→ 統合 part_007（vendor 版・hash d433517f 一致確認済）へ switch 冒頭 2 行と label 2 行を fps と同一位置で挿入。検証: uniq case 2409→2411・0x1e0e80/e90/ea0/1bc0 全在・label_1e0e80/e90 追加 2 行。
  - part_007: vendor 独自 case 0x1e1bc0（fps に無し）→ vendor 版維持（和集合に含む）。
  - part_007: fps 側に 0x1e1a70 の `jr $ra` 静的ブロックが存在（vendor 側に無し）→ **採用しない**。KI-20261204-25「0x1e1a70 静的再投入禁止」に従い vendor 側（非投入）を維持。fps 側は禁止前の旧状態。
  - part_008: onlyV=0x1facc0/0x1fad40（vendor 独自登録・維持）。他ハンク（0x1f8490/0x1fa1e0/0x1f8c40 の位置移動・sub_001FAFF0 の case 列並べ替え）は集合一致の純粋な並び順ドリフト（case 集合比較で確認）→ 対応不要。
  - part_009/010/011/012: onlyV のみ（0x2165f0+0x21b0c0 / 0x237f80+f90 / 0x259500 / 0x25aca0）→ vendor 版維持。part_011 の 0x2403d0 は位置移動のみ（集合一致）。
  - 結論: 統合ツリーの生成コードは「vendor parts + part_007 への 0x1e0e80/e90 case/label 2 組挿入」で和集合を完全カバー。fps parts の全面採用は禁止（0x1e1a70 蘇生と vendor 独自登録の落水を起こす）。
- ビルド検証: `unified_regfn_build_1`（pid 9596・log scratch\unified_regfn_build_1.log）。wrapper は status 文件を書かずに終了した（異常終了ではなく wrapper 側の記録欠落）が、ninja 直接実行で `ninja: no work to do` / exit 0 を確認 → ビルド状態は完全。exe 58,584,064 bytes @2026-12-06 23:15:02（前回 58,561,536 @23:01:04 から更新）。
- 登録の最新性確認: vendor_fps 作業ツリーは clean（status 空）・register_functions.cpp worktree==HEAD（711f3fc3）→ 抽出に用いた regfn.f はフェーズ1完了 run（input_sio2jump_4・2026-12-06 23:0x JST・jump-in 3件 0x1e0ea0/e90/e80 着地）を含む最新状態。統合ツリーの和集合にも 3件すべて在（regfn 230302/230306/230310 + part_007 case/label 3件）。なお 0x1e0ea0 は当初 apply がメイン vendor へ着地した経緯あり（task 2026-12-04-input-line-controller-114.md「取り違え修正」）で vendor 側にも存在 → 和集合照合で重複なしを確認。

### P4 起動設定正典スクリプト（作成済み・run 検証中）

- `tools/analysis/r004/unified_line_run.ps1`（正典・新設）: -Line input|main・-DumpDir・-TargetVblank・-BuildDir・-DryRun のみ引数化。profiles.json への追加/削除なし。
  - input: .114 profile `fps-dev-noltcg-ninja-input-padflow-diag`（input_sio2jump_4・フェーズ1完了 run）を鏡像 — scenario START:75 ×100..59800/300 間隔（200 件）・INPUT_DIAG/PAD_READ_DIAG/PERF_LOG/GS_STATS/R004_DIAG_STOP=1・STALL_SAMPLE_TICKS=1・TARGET_VBLANK=60000。
  - main: `main_run_capture_fullenv.ps1`（正典 GPU fullenv・DIAG_STOP なし）+ `main_wall_progress_long_build_run.ps1` の TARGET_VBLANK=1000000 を鏡像 — STALL_DUMP=1/20 サンプル/120 tick 安全網。
  - 両線共通: GPU authoritative 5 変数 + candidate runner 正典基盤（CALLBACK_STACK_DIAG/GUEST_HEAP_GUARD=0/SCHED_DETERMINISTIC/STATE_HASH=100）+ PCSX2GS_RESOURCES は統合ツリー third_party へ差し替え（存在確認済）。
  - PS2X_PERF_LOG は統合ツリーで no-op（[perf] 削除済み・input profile 忠実性のため env のみ維持）— スクリプトコメントに記録。
- dry-run 両 line 成功（dump/target/exe パス解決確認・ELF/pcsx2gs.dll/resources 存在確認済）。

### 最終監査 run（最終ゲート・進行記録）

- 入力線再現: `unified_input_run_1`（pid 13792・start 2026-12-06 23:3x JST・log scratch\unified_input_run_1.log・dump scratch\r054_unified_input_60000）。**ゲート3件 PASS（2026-12-06 23:41 JST・exit:0・elapsed 6分12秒）**:
  - 60000 vblank 完走: `[r013:capture] reason=target-vblank vblank=60000 elapsed_s=368.401`（+ fps 側 `[r013:dump-start]`/`[r013:dump-return]` で conflict 解決のランタイム動作確認）。
  - missing-target ゼロ: `[guest-branch:missing-target]` 0 件（1,380,573 行中）。
  - 対戦画面 frame.png: `scratch\r054_unified_input_60000\frame.png`（539,873 bytes）に CHALLENGER vs CHALLENGER・timer 74・KENSHIRO vs RAOH・体力/BOOST/AURA 表示 = フェーズ1完了 run（input_sio2jump_4・task 2026-12-04-input-line-controller-114.md:625）と同一画面。
  - 補足証拠: dump 10 ファイル完備（rdram.bin 32MB・iop_ram.bin 2MB・meta/gp_watch/scheduler/tick_ring 等）・`[padread]` 128 行（cap 到達＝入力流通）・`[r011:state-hash]` 600 サンプル・heap summary allocFailCount=0・正常終了（[run] exiting loop）。
  - ログ 180,704,414 bytes（1,380,573 行）: 内訳 input-diag 608,219 行（ds2_poll 系・PS2X_INPUT_DIAG ゲート）+ gpu-authority-summary 535,519 行（32 trx ごと・実績版 gs_frontend の設計頻度・repair 検証 run の 37,760 行と整合: 1,207,296/32≈37,731）+ padread 128 + state-hash 600。**fps ベースライン input_sio2jump_4 の run.log（180,650,238 bytes）と同規模** → マージ由来の肥大なし（両 diagnostica は env ゲート・profile 由来）。
- メイン線再現（heavy・停止済み）: `unified_main_run_1`（pid 20308・23:48:03 起動・23:59 頃ユーザー指示で `background_build.ps1 stop` 停止・killed=4・runner 残留なし）。観察: GS backend は GPU 権威で有効（[pcsx2gs-open] 成功・[gpu-authority-summary] total=463,776 trxdir 増加・fallback/error 0 行・runner CPU 7%＝待ち状態）だが進行約 12〜25 vblank/s と入力線 run（163/s）の 1/10 前後。ユーザー指摘「CPU GS に見える」→ ユーザー側訂正: backend は CPU ではない（初期化シーケンス・authority サマリ継続・fallback 0 行を根拠）。遅さの主因は壁線フル装備の計測（r011 state-hash 100 vblank ごと・callback-stack 診断・r004 dispatch トレース）と仮説 → light run で再確認。
- メイン線再現（lean・停止済み）: `unified_main_lean_1`（pid 10128・start 2026-12-07 00:0x JST・5分17秒でユーザー指示停止・log scratch\unified_main_lean_1.log・dump scratch\r056_unified_main_lean_1・gpu-authority total=766,912・authority-summary 23,966 行＝readback 診断 ON の確認済み）。速度は heavy と同程度（遅い）。設定: `unified_line_run.ps1 -Line main -Lean`（正典スクリプトへ -Lean/-Diag 引数を追加: 連続 state-hash/callback-stack は既定 OFF・-Diag 明示時のみ・r004 dispatch トレース系ノブは main で設定しない・TARGET_VBLANK 既定 200000・stall 検測安全網 20/120・GS 権威 env 維持）。採取方針（ユーザー指示・jump-in 用正典設定の既定とも）: 予測停止地点（0x225210・≈170,600）近傍の采取のみを目的とし、run 中は連続サンプリング無効・停止地点の終端 dump（target/stall 採取）に任せる（近傍のみ有効化する env は既存にないため）。ゲート: 0x21b0c0 越えて ≈170,600 到達・missing-target ゼロ・[gpu-authority] あり・fallback なし。冒頭 GS 証拠: [pcsx2gs-open-diag] 初期化シーケンス（log 51〜62 行・DLL ロード/API 取得完了）確認済み。
### 速度/早期終端の切り分け（probe A/B・2026-12-07・readback 主因を除外）

背景: 無入力のメイン線 run が遅い（heavy 約20 vblank/秒・lean 同程度 vs 入力線 run 163/秒・vendor exe 実績 307/秒）。ユーザー側実測: 1 vblank あたり EE サイクル数は入力線 run と完全に同一（4,915,299）→ guest 仕事量・スケジューラは同一、差はホスト実行速度のみ。候補の筆頭は `PS2X_GPU_READBACK_DIAG` 伴う readback 同期 → 単一変数で切り分け。

- probe A（`unified_probe_a_1`・readback **ON**・lean・target 10000・dump scratch\probe_a_readback1）: exit:0・wall 47秒（00:11:34→00:12:21）・`[run] window close requested` → `[run:game-join-start] Game thread returned. PC=0x122f88 RA=0x261410` → `[run:game-join-done]`・`[r013:capture]` なし・dump 不在・stall 行なし。10000 vblank 未達で終端。
- probe B（`unified_probe_b`・readback **OFF**（`-ReadbackDiag:$false` で env removal）・lean・target 10000・dump scratch\r054_unified_main_probeB_10000）: exit:0・wall 142秒（00:17:58→00:20:20）・`[pcsx2gs-summary] gif_calls=1209 gif_bytes=372236048 vsyncs=2048 resets=1` → **約14.4 vblank/秒**・同じく `[run] window close requested` → `Game thread returned. PC=0x297d98 RA=0x293bd8`・capture なし・dump 空・stall 行なし。
- probe B の GPU 権威証拠（ユーザー指示どおり）: `[pcsx2-gs] GPU: NVIDIA GeForce RTX 3090 (setting: auto)`（66行）+ `[pcsx2gs-open] child=... size=640x448 ...`（69行）+ `[pcsx2gs-open-diag]` 初期化シーケンス完走・クリーンシャットダウン・fallback/error 0 行。
- **判定（ユーザー基準「B も同程度 → 主因は別」）**: B 約14.4/秒 ≈ ON条件（heavy 約20/秒・lean 同程度）→ **readback 診断は速度低下の主因ではない**。切り分けをここで停止（変数を次々に変えない）。
- window close の起点（未解決）: 両 probe とも `[run] window close requested, breaking out of loop`（ps2_runtime.cpp:4622 `WindowShouldClose()`）で終端。ソース全体（ps2xRuntime/src）に `SetWindowShouldClose` 呼び出しなし（grep 0件）→ **window close は外部由来**（runner 内部の stall/target/stop ロジックではない: stall 安全網は非発火〔stall 行なし・dump 空〕、target 未達、requestStop 経路でもない）。`Game thread returned` は終端後の Join 消息であり早期終端の指標ではない（成功 run でも出力: 入力線 log 1380547 行・capture 直後）。
- 未解決2点: (1) 無入力 run の window close の起点（外部由来の内容: 誰/何が window を閉じたか）。(2) 無入力時の速度低下（14〜20/秒 vs 入力線 163/秒 vs vendor exe 307/秒）。入力線 run（scenario あり）は 163/秒で 60000 完走しており、遅さと早期終端はいずれも「無入力」経路に限定して現れる。
- fps 側 control run（2026-12-07 00:2x JST 起動・結果は追記）: `fps_ctrl_noinput`（pid 11808・log scratch\fps_ctrl_noinput.log・dump scratch\r057_fps_ctrl_noinput）。`unified_line_run.ps1 -Line main -Lean -TargetVblank 10000 -ReadbackDiag:$false -BuildDir scratch/build/PS2Recomp_fps_dev_noltcg_ninja` — run B と同一環境で fps tree exe（58,551,808 B @2026-12-06 20:02:24・vendor_fps f8ccd61 ビルド）を実行。早期終端/低速が統合ツリー固有か外部由来か（fps exe でも同じく window close するか）を判定する control。

### 2026-12-07 速度原因の特定（メイン線低速 = HID バックエンドの read ごと open/close churn・hid_fix 済み・現行 exe 実測）

指示: メイン線低速（~20/sec vs 入力線 ~163/sec・候補 (1) EE ディスパッチ経路ホストコスト / (2) 無入力 IOP ポンプ負荷）を計測で特定。ゲート検証方法の変更・メイン線実装は行わない。

**実測（現行 exe・src_english ビルド・メイン線既定 env・計測ハーネス `docs/ai/tmp/perf_probe_main.ps1`）:**
- 5K span: 644-684/sec（2 run・8.0s・5174-5479 vblank）
- 20K span: 334.8/sec（60.0s・20093 vblank）
- 80K span: 342.6/sec（234.1s・80191 vblank）→ 定常速度は平坦・継続的減速なし
- 入力線 20K（scenario）: 272.6/sec（74.0s・20179 vblank）→ **メイン線が入力線より速い（歴史的 8 倍差は反転・消滅）**
- watch-stack+r010 診断 ON（旧条件相当）: 663/sec（8.0s・5312 vblank・4608+651 行発火＝旧 run と同量）→ **Phase 4 診断で速度は変わらない**

**CPU 内訳（80K run・250ms per-thread サンプリング）:**
- 合計 1.44 コア。GameThread（EE+IOP）68.8% = 2.893 ms/vblank。GS worker 18.4% = 0.775 ms/vblank。他 ~12.8%。
- 初期→定常の減速（644→342/sec）は GameThread 1.389→2.893 ms/vblank（2.1 倍）が主。IOP は不変。
- IOP 命令数/vblank: 5,588-5,655（main 5K/20K/80K）・5,647（input 20K）・5,742（旧 input 60K）→ **全 run・全フェーズで平坦**（IOP はほぼアイドル・ファストパス）。

**特定された原因:**
- `ps2_pad.cpp:296-306`: scenario 設定時は HID バックエンドを完全スキップ（source=scenario）。無入力時は**全 guest パッド読みで `PSPadHidBackend::readController` を呼ぶ**。
- hid_fix（r058・1:27 ビルド）前の `readController` は read ごとに `SDL_GameControllerOpen/Close`（RawInput 登録 churn）+ SDL イベントポンプなし。フィックスコメントが旧挙動を明示（`ps2_hid_pad_backend.cpp:159-163`「btns stuck at 0xffff のフィックス」・`:202-205`「Per-read open/close churns RawInput registration」）。
- 旧入力線が scenario で HID をバイパスしていたため 163/sec だった → **歴史的 8 倍差（main 20 vs input 163）は scenario-vs-HID 経路の差のアーティファクト**。EE ディスパッチの一般コストでも IOP ポンプでもなかった。
- hid_fix 後（persistent handle + SDL_PollEvent ポンプ + SDL_GameControllerUpdate）: メイン線 342-684/sec。

**候補の裁定:**
- (2) IOP ポンプ負荷: **棄却**（命令数/vblank ~5.6K 平坦・IOP サイクルは構造的に EE/8）。
- (1) EE ディスパッチ経路ホストコスト: 過去の原因は**パッド読み RPC 終端の HID バックエンド read ごと open/close churn**（候補 (1) の具体例）。現行 exe の一般 EE 経路コストは正常 — GameThread の計算量はactual guest work 追従（初期→定常 2.1 倍増は GIF bytes/vblank 155KB→550KB の増加と整合）。固定的なオーバーロード pathology の証拠なし。
- Phase 4 診断（watch-stack/r010/sif_bind）: 直接 A/B で**棄却**（ON で 663/sec・旧 run と同量発火でも速度不変）。[gs:*/readback/state-hash/GS 負荷: 既存除外と整合（diag_off_verify は [gs:*] ON のまま 554/sec）。

**前提の訂正:**
- 「1 vblank サイクル数 4,915,299 両線同一」は**合成請求のアーティファクト**（タイマー駆動: dispatch 8 cycle/transfer・checkpoint 32 cycle/後方エッジ・idle fast-forward to deadline・`EeScheduler.cpp:861-927,2800-2838`）。cycles/vblank は構造的にゲームの vblank 間隔設定値に等しく、実ワークの同一性を証明しない。実ワークはフェーズで変化する（GameThread ms/vblank 1.39→2.89・GIF bytes/vblank 155→550KB・dma/vblank 0.52→0.55）。

**window close（未解決点 1）:**
- 現行 exe run 6/6 で**再発なし**（5K×3・20K×2・80K×1・234s 長時間含む・全 run target 到達クリーン終端）。旧 exe（pre-fix 統合 + fps control・fps_ctrl_noinput も ~1024-2048 vsync で window close・≤30/sec）は全て早期終端。
- HID churn 時代（SDL イベントポンプ欠如 / RawInput 登録 churn）との関連の可能性 — **未実証**。観察として維持。

**ゲートへの示唆:**
- フル span メイン線 run は定常 ~342/sec 見込み: 200K ≈ 10 分・1M ≈ 50 分。**速度はゲートの障害ではなくなった**（ゲート検証方法の変更なし・実施はユーザー判断）。

**証拠:**
- `scratch/main_speed_5k_b_log.txt`・`main_speed_20k_log.txt`・`main_speed_80k_log.txt`・`input_speed_20k_log.txt`・`diag_on_probe.log`・`aggressive_off_verify.log`
- `scratch/main_speed_5k_b_cpu.csv`・`main_speed_20k_cpu.csv`・`main_speed_80k_cpu.csv`（per-thread サンプリング）
- `scratch/r060_main_speed_5k_b|iop_state.txt` 等の dump（iop_state/meta）・`scratch/r060_diag_on_probe/meta.txt`
- 旧 run: `scratch/unified_main_run_1.log`（20.2/sec・r010 687 行・watch 4608 行・[gs:*] 337 行）・`unified_input_run_1.log`（163/sec・180MB・r010 515 行・watch 4608 行）・`fps_ctrl_noinput.log`（window close・~≤30/sec）

### 全ファイル由来表（最終監査要件・2026-12-06・機械照合）

照合方法: 統合ツリー tracked 314 ファイルを `git ls-tree -r HEAD` 3 突合（vendor `385e2fa` / vendor_fps `f8ccd61` / 祖先 `27333a1`）＋作業ツリー変更 23 ファイルは working-tree hash-object で同照合。untracked はファイルハッシュ直接比較。

| 由来 | 件数 | 内容 |
|---|---|---|
| vendor 版（HEAD 385e2fa と一致） | 291 | 無変更 tracked 全数。内訳重点: GS 修復3ファイル（gs_frontend.cpp・gs_pcsx2_backend.cpp・gs_pcsx2_gs.h＝実績版＋readLocal）・ps2_runtime.h（vendor superset）・ee_scheduler.h（vendor のみ変更）・ps2_memory.cpp（vendor 側 gpu-readback 削除維持）ほか |
| vendor_fps 版（HEAD f8ccd61 と一致） | 17 | 機械的採用: ps2_pad.cpp・ps2_pad.h・Pad.cpp・SIF.cpp・CMakeLists.txt・ps2_iop_host.cpp/.h・gs_cpu_backend.cpp・iop_host.h・iop_cpu.cpp・iop_memory.cpp/.h・iop_sio2.cpp/.h・iop_emulator.cpp・iop_rpc.cpp・iop_module_manager.cpp |
| 文書化済みマージ結果 | 6 | ps2_log.h（union: vendor 版＋hid_pad_backend_enabled）/ EeScheduler.cpp（4 ハンク・上記記録）/ RPC.cpp（1 ハンク両立＋ゲート修正4箇所）/ Sync.cpp（2 ハンク両立）/ ps2_runtime.cpp（18 ハンク・上記記録）/ register_functions.cpp（vendor 版＋fps 独自 2 行挿入＝和集合 72,929 行） |
| fps 新規（untracked・hash 一致） | 2 | ps2_hid_pad_backend.h（855ae6d7）/ ps2_hid_pad_backend.cpp（d057bb39）— vendor_fps と完全一致 |
| third_party（untracked・hash 一致） | 378 | vendor_fps と全数一致（mismatch=0） |
| 生成コード（untracked） | 17 | vendor 版コピー 16 + part_007 のみ文書化済みマージ結果（case 0x1e0e80/e90 + label 2 組挿入・0x1e1a70 不採用（KI-20261204-25 禁止）・vendor 独自 case/label 全維持）。vendor との hash 差分は part_007 のみを確認 |

- どれにも一致しないファイル: **なし**。全ファイルが上記 4 分類のいずれかで説明済み。
- 注意: 統合ツリー HEAD は 385e2fa（vendor スナップショット）。上記の fps 版 17・マージ 6・untracked 群はすべて作業ツリー変更（未コミット）。

### vendor_main_f 監査（追加要件・2026-12-06・抽出完了）

競合4ファイルについて vendor 版にだけある差分（v→m）を抽出・分類した。結論: **main_f 独自の新しいメイン線変更はゼロ**。すべて旧状態（vendor が進化・削除した前の形）または f 共有内容。

| ファイル | v→m | 分類 |
|---|---|---|
| register_functions.cpp | -2/+0 | m は v の内容と一致し、v にある 2 行（0x1e0ea0・0x21b0c0 の登録）を欠くだけ = 旧状態。m 独自追加ゼロ。v が superset |
| EeScheduler.cpp | -28/+0 | m は v に包含され、v の graceful-return Body 2 ブロック（2026-12-05 承認・task main-wall）を欠くだけ = 旧状態。m 独自追加ゼロ |
| Sync.cpp | +37/-192 | m の +37 は旧版 main-sema-diag 反復（gp-7DA0/7D94/7D98 観測は v 側にも存在・v は id-slot/cap/summary/watch/from-vblank 進化版で supersede）。m 独自の新機能なし |
| ps2_runtime.cpp | +136/-477 | m の +136 = [perf] ブロック（anc 由来保持・v は記録済み削除）・無効化済み `if(false&&)` r010:rpc-target 旧ブロック（v の env ゲート PS2X_MAIN_RPC_TARGET_DIAG 版が supersede）・kMaxR010MgrReports=4（v は 24 に進化）・[gpu-authority-fallback] printf（f 共有・v は記録済み削除）。m 独自の新機能なし |

- 由来表記録: 上記 4 ファイルの vendor_main_f 側差分は「後の vendor 版に包含される旧状態の重複（または記録済み削除対象）」として全ファイル由来表に記録する。
- vendor_main_f は 2026-12-04 16:13 停止・F 統合前/本体2 前スナップショットで以後調査未使用（ユーザー指示 2026-12-06）— 監査結論と整合。

### 文書同期（2026-12-06・旧ツリー作業参照の vendor_unified 統一）

方針: 現行・運用文書における**作業場所参照**を `scratch/vendor_unified/PS2Recomp` へ統一。歴史的記録は「履歴文書は書き換えない」により保持。後継なしツリー（vendor_review/probe/old_vendor）は現状維持＋flag。宣言は AGENTS.md＋current-task に明記（current-task は task_manager 経由）。

**変更済み（作業参照 → vendor_unified）:**
- `AGENTS.md`: 宣言追加（現行ツリーは vendor_unified のみ・旧ツリーは削除済み・履歴言及は当時の記録）＋作業参照5箇所（必須住所 System.cpp パス／dispatch・GS 作業場所／FPS 統合前提／Snapshot 編集元／正典 harvest コマンド パス）。
- `docs/ai/current-task.tsv`＋本タスクファイル: task_manager 経由で Status/Next Action 更新＋宣言明記。
- `docs/ai/rules/r004-snapshot-canonical-source-rule.md`: 編集元・作業参照（scratch/vendor/ → scratch/vendor_unified/・replaceAll＋推奨コマンド注記）。
- `docs/ai/rules/ps2recomp-scratch-and-diagnostics.md`: PS2Recomp 置き場・patch 再生成コマンド・診断コード作業参照（3箇所・replaceAll）。
- `docs/ai/reference/guest-heap-allocator-layout.md`: 移植側実装住所・診断コード置き場（2箇所・replaceAll）。
- `docs/ai/reference/r004-dispatch-candidate-loop.md`: 作業指示行433（「source 編集は vendor_unified scratch で行う」）。
- `tools/` 54ファイル・82置換（vendor/vendor_fps の PS2Recomp 既定作業パス → vendor_unified・git diff 82ins/82del の 1:1・日本語 docstring 保持確認済）:
  - `tools/analysis/crash/prepare_pdb_release_build.ps1`
  - `tools/analysis/r004/`（18）: main_run_baseline/capture/capture_fullenv/fastforward/jumpin_discover_fullenv/lowlog_wall/sema_wait_diag .ps1・ninja_main_dev_noltcg(.∕_configure).ps1・r014_run_capture_fullenv_target65000.ps1・jumpin_gap_enum/jumpin_return_stub_candidates/jumpin_return_stub_count .py・r004_candidate_evidence_annotator/r004_candidate_isolation_apply/r004_dispatch_region_candidate_ranker .py・register_diff_main_to_fps_preflight_audit/register_table_diff_main_to_fps .py
  - `tools/analysis/r006/function_callees.py`・`tools/analysis/hk_stub_audit.py`・`tools/analysis/ps2recomp_patch_sync.py`
  - `tools/r004/`（5）: audit_register_symbols・r004_filter_applied_candidates・r004_revert_dispatch_entries・r004_static_dispatch_candidates・snapshot_runner_sources .py
  - `tools/r004/pipeline/`（27）: r004_apply_dispatch_entries(_v2)/apply_request_stub_cluster/candidate_evidence_annotator_20261130/check_scene_handler_registration/combine_generated_parts/count_unregistered_prologues/dump_jump_table/estimate_candidate_gap/external_review_plan_audit/extract_current_function_targets_multi/extract_function_targets/extract_generated_chunk_targets/extract_skip_function_targets/handler_candidate_classification_20261130/handler_table_registration_gap/insert_gen_diag(∕2∕3)/map_144710_targets/prepare_handler_table_plan/prepare_next_registration_snippets/prepare_scene_handler_snippets/replace_asset_wrapper_stubs/replace_cache_stub/replace_request_stub_cluster/verify_case_scope .py
  - 補助スクリプト: `docs/ai/tmp/sync_tools_paths.ps1`（使い捨て・7日 archive 対象）

**歴史的記録として保持（書き換えない）:**
- `docs/ai/reference/ps2-performance-baseline.md`: past 実測・run ログ・FPS 分離/rebase 履歴。
- `docs/ai/reference/r004-dispatch-candidate-loop.md`: 過去 candidate 編集記録（399-405/513）＋vendor_review 参照（477/483/520・クローズ系統）。
- `docs/ai/backlog.md`: 歴史的/ stale 項目（R004 candidate loop 記録・FPS v3 クローズ [x]・FPS pure-unset/DriveReview stale [ ]）。
- `docs/ai/memory-bank-guide.md`: ルール方向の概要（一般言及「vendor scratch → main snapshot」）＋decision 記述（59-60・歴史的）。
- 各 active タスクファイルの過去記録（入力線「vendor_fps へ着地」・main-wall・parallel-crash・review-closeout 等）。
- `docs/ai/decisions/*`・完了済みタスクファイル・KI 本文（履歴文書・同期対象外）。

**flag（後継なし／要検討・機械同期していない）:**
- `tools/analysis/ps2recomp_patch_sync.py` の `--probe scratch/vendor_probe/*`: 後継なし・現状維持。
- review 系統スクリプト（ninja_review_dev_noltcg(.∕_configure).ps1・r004_regen_dispatch_table_from_bodies.py・r004_apply_grouped_review_generated.py）の vendor_review/old_vendor 参照: クローズ済み系統・現状維持＋flag（旧ツリー削除と同時に無効化）。
- `tools/analysis/r004/candidates/*.txt` の `gen=` 行: 歴史的 candidate 記録（スクリプトでない・同期対象外）・保持。
- `register_table_diff_main_to_fps.py`: docstring の vendor_fps 言及＋main/fps 両既定の vendor_unified 統一により no-op 化（rebase 完了済みの歴史的スクリプト）・flag。
- `docs/ai/reference/ps2recomp-scratch-environment.md`: 再構成ガイド（git clone → scratch/vendor/PS2Recomp・cmake -S・patch・test cwd）。機械同期は clone コマンドが既存 vendor_unified を指す有害指示になるため不実施・**再構成要（要検討）**。
- `docs/ai/reference/input-controller-104-test-procedure.md`: vendor_fps＋PS2Recomp_fps_dev_noltcg_ninja build ツリーを参照する .104 実機テスト手順。入力線は決着済み・**現役なら vendor_unified/統合 build 向け再構成要（要検討）**。

### 旧ツリー削除（2026-12-07・ユーザー指示・完了）

文書同期完了の確認後、ユーザー指示により旧ツリーを削除した。削除は正典 `kilo-safe-rmdir`（Windows ゴミ箱へ・復元可能）を使用し、`Remove-Item -Recurse` 等は不使用。

**削除対象（8件・すべてゴミ箱へ送信確認）:**
- `scratch/vendor`
- `scratch/vendor_fps`
- `scratch/vendor_main_f`
- `scratch/vendor_review`
- `scratch/vendor_probe`
- `scratch/old_vendor`
- `scratch/vendor_fps_before_full_rebase_generated`
- `vendor`（プロジェクト直下）

**保持:**
- `scratch/vendor_unified`（現行ツリー）— 削除後も存続を確認。
- 上記以外のすべて（`scratch/build` 等のビルド成果物・`docs`・`tools`・プロジェクト直下の保護領域 `.git`/`.kilo`/`AGENTS.md`）。

**事前確認（docs/ai/tmp/old_tree_precheck.ps1）:**
- 8件すべて「存在・ディレクトリ・`.git`/`.kilo` なし」→ 保護領域を含まず安全に削除可能。
- 正典 `kilo-safe-rmdir` / `kilo-safe-remove` は PATH に在ることを確認。

**削除後検証:**
- 8件すべて `Test-Path` = False（MISSING）。
- `scratch/vendor_unified` exists = True。
- プロジェクト直下の `.git` / `.kilo` / `AGENTS.md` は無傷。
- 復元は Windows ゴミ箱から可能。

### 2026-12-07 診断インベントリ（フェーズ4: メイン側ランナーの余計な処理除去・既定ゼロ有効）

ユーザー指示: 正典スクリプト・runtime とも既定ではどの目的の計測も有効化せず、目的別に独立 opt-in。計測コードは除去せず opt-in 基本。「決着済み」として扱ってよいのは決定論（state-hash）と GS 権威（readback）のみ。

**線引き原則**: guest 挙動を変える処理のみ機能（対象外）= EeScheduler dispatch/harvest・jump-in 登録・本体2 graceful handling（missing-target）・GS GPU backend 転送・IOP/SIO2/RPC 通信・停止地点での単発 R013 dump + frame.png 採取。それ以外は計測 → 既定 OFF / opt-in。

**今回ゲート化（ゲートなし → env opt-in）:**
- `[watch:write-stack-range]`（ps2_runtime.h `ps2TraceGuestWrite`）→ `PS2X_WATCH_STACK_DIAG`。実測 4608 行/run。pure tracing（rdram void）で挙動不変。
- r010 dispatch 系統（ps2_runtime.cpp `dispatchGuestBranch`: detach/walk `0x1CDD40`/`0x1CE6D0`・init/register/pump/mgr/rec-init `0x29B640` 他・dl-trace `0x119CB8-0x11A3A0`・heap `0x11F570` 他）→ `PS2X_R010_DIAG`。
- `[input-diag:sif_bind_rpc]`（SIF.cpp `sceSifBindRpc`）→ `PS2X_INPUT_DIAG`。実測 5 行。
- `[gpu-authority-summary]`/`[gpu-raw-tap]`: runtime は `PS2X_GPU_READBACK_DIAG` ゲート済みだが正典スクリプトが既定 ON → 既定 OFF（`-ReadbackDiag` opt-in）。GS 権威決着済み。
- input 線計測（INPUT_DIAG/PAD_READ_DIAG/GS_STATS/R004_DIAG_STOP/STALL_SAMPLE_TICKS）: スクリプトが input 線で常時設定 → `-Diag` 配下。

正典スクリプト `unified_line_run.ps1` 新スイッチ: `-R010Diag`・`-WatchStackDiag`。readback は `-ReadbackDiag` 既定 OFF。

**既にゲート済み（既定 OFF を確認・無変更）:** 決定論（`PS2X_STATE_HASH` interval 0・`PS2X_SCHED_DETERMINISTIC`）／ジャンプイン（`PS2X_R004_DIAG_STOP`・`PS2X_CALLBACK_STACK_DIAG`）／セマフォ（`PS2X_SEMA_DIAG`・main-sema）／その他（`PS2X_WATCH_CALL_DIAG`・`PS2X_MAIN_RPC_TARGET_DIAG`〔run 未発火〕・`PS2X_BOOT_PROBE`・heap-watermark）。

**維持（理由あり）:** `[guest-branch:missing-target]`（機能 gate 証拠・ゼロ件照合）／`[r013:*]` dump（機能採取装置）／main 線 stall 安全網（`R013_STALL_DUMP`・ハング防止・メモリ内サンプリングで周期ログなし）／`[pad-hid]`（HID 証拠・launcher 依存）／`[pcsx2gs-*]`（GS 権威証拠）／`[particle-edges]`（DLL バナー 1 行）／`[run:*]`（ライフサイクル・ユーザー一任）。

**判断待ち（保留一覧へ）:** `[gs:*]`（gs_frontend.cpp・`AGRESSIVE_LOGS=1` ビルドフラグ・cap ~337 行の GS frontend デバッグ）— 除去リスト外・ビルドフラグ制御。AGRESSIVE_LOGS を止めるか維持かはユーザー一任。既存保留一覧 4 件（sema4-signal-rpc・sif_call_detail/recv/rpc・r013:dump-phase・run:pcsx2-shutdown）も判断待ちのまま。

**決着済み:** 決定論（state-hash・R011 決定）／GS 権威（readback）。いずれも既定 OFF・opt-in（`-Diag` / `-ReadbackDiag`）。

### 2026-12-07 判断4件の実施（ユーザー决定・[gs:*] 既定 OFF 含む）

ユーザー判断（2026-12-07）:
1. `[gs:*]`（AGRESSIVE_LOGS）: **既定 OFF**。コードと有効化手段は保持し、調査時に明示有効化。
2. stall 周期サンプリング: **現状維持**（既定有効の hang 検出安全網・opt-in 化しない・他の作業を制限しない）。
3. 保留一覧4件（sema4-signal-rpc・sif_call 系・r013:dump-phase・run:pcsx2-shutdown）: **opt-in のまま変更なし**。
4. タスク Status: **変更しない・クローズしない**。

**#1 実装（完了）:**
- `ps2_log.h` に `aggressive_logs_enabled()`（`PS2X_AGRESSIVE_LOGS` env・既定 OFF・lambda static パターン）を追加。
- `PS2_IF_AGRESSIVE_LOGS(code)` マクロを `do { if (ps2_log::aggressive_logs_enabled()) { code; } } while (0)` に変更（1箇所修正で全 aggressive ログが opt-in）。
- 全40利用箇所の静的確認: すべて観測専用（std::cerr/std::cout/RUNTIME_LOG＋デバッグカウンタのみ・guest 状態不変）。機能コードはマクロブロック外。
- `unified_line_run.ps1` に `-AggressiveLogs` スイッチ追加（`PS2X_AGRESSIVE_LOGS=1`）。

**ソース日本語禁止ルールの適用（2026-12-07 ユーザー指示）:**
- `aggressive_off` ビルドで C4819 警告39件（ps2_log.h 等へ日本語コメント写入が起因）→ 該当コメントをすべて英語化（ps2_log.h・ps2_runtime.cpp 600/3920-3925・EeScheduler.cpp 17-19・unified_line_run.ps1 全体）。
- 検証: `ps2xRuntime/src`・`include`・`unified_line_run.ps1` で日本語文字（漢字/平仮名/片仮名）0件。third_party（pcsx2gs_ref・中国語コメント・非 compiled）は対象外。
- ルールは global AGENTS.md「## 言語」に記載済み（ソースコードに日本語を書いてはならない・ドキュメントと報告のみ日本語）。

**ビルド運用ルールの記録（2026-12-07 ユーザー指示）:** プロジェクト AGENTS.md「重要事項」に「ビルドの完了を同期で待たない」（background_build.ps1 start → 通知待ち → state/elapsed/ログパス → exe 更新時刻・サイズ＋ログ末尾で実確認 → ack）を追記済み。

### repo 取り込み（最終着地）準備（2026-12-07・ゲート合格待ち・実施未）

ユーザー指示: メイン線ゲート（200K vblank・`main_gate_200k`・pid 14148・log `scratch/main_gate_200k.log`・dump `scratch/r061_main_gate_200k`）の並行して、統合ツリーをプロジェクト repo へ取り込む（最終着地）内容と手順を整理する。取り込み実施はゲート合格後。

**現状（確認済み事実）:**
- root repo ブランチ: `experiment/r010-callback-stack-isolation`（main より 1099 commit 先進・main は experiment に完全収-contained・origin 両方存在）。未 push 1件（add1934・本セッション docs）。staged バッチ 21ファイル（前セッションの docs/tools 記録）が index に残留。
- root `.gitignore`: `scratch/` ignore（統合ツリーは未追跡）。`vendor/**/{build,.git}` + `vendor/**/ps2xRuntime/src/runner/generated/` + `register_functions.cpp` + `ps2_recompiled_functions.cpp` ignore（生成物排除は設計済み）。
- 旧ツリー: `vendor/crash`（309ファイル）+ `vendor/fps`（309ファイル）はディスク上削除済み（旧ツリー削除タスク完了）が **git では未ステージ/未コミット**。`vendor/unified` は未存在。
- 統合ツリー: `scratch/vendor_unified/PS2Recomp` は独立 git repo（HEAD `385e2fa` vendor スナップショット・tracked 314）。作業ツリー: M 24 + ?? 3（`ps2_hid_pad_backend.h/.cpp`・`third_party/`）。
- `register_functions.cpp`（6MB・union マージ済み）は統合 repo では tracked だが root repo では ignore 済み → 着地コミットに含めない。`ps2_recompiled_functions.cpp` は 79B スタブ（両 repo で ignore/未追跡）。生成 part 17は `src/runner/generated/`（両 repo ignore）。
- `third_party/`（378ファイル・pcsx2gs_ref 等）は**旧ツリーでも root repo で未追跡**（crash/fps とも third_party 0件）→ 先行例どおり local のみ。
- `main.cpp` は `src/` 配下（ignore された `src/runner/` の外）→ force-add 不要。
- サイズ: ソース（build/.git/third_party/generated 除く）317ファイル / 21.2MB。最大: `sce_symbol_database_data.h` 11.8MB・vita `.suprx` 1.9/1.3MB・フォント 854/327KB — 旧ツリーで同カテゴリ tracked 実績あり（LFS 不要）。

**取り込む内容（コミット対象）:**
- 新規 `vendor/unified/PS2Recomp/`: 統合 repo tracked 314 − `register_functions.cpp`（root ignore で除外）+ hid バックエンド 2ファイル（新規 add）≒ **315ファイル**。M 24 の作業ツリー変更（fps 版 17 + マージ 6 等）は新しい内容で反映。
- 除外（root `.gitignore` が自動処理）: `register_functions.cpp`・`ps2_recompiled_functions.cpp`・`generated/`・`build/`・`.git`。
- 除外（先行例）: `third_party/` — scratch ツリーのみに残る。
- 削除: `vendor/crash` + `vendor/fps`（618ファイル・ディスク上は削除済み・ステージのみ未実施）。
- 文書: AGENTS.md「現行ソースツリー」宣言の更新（着地後: `vendor/unified` = 正典ソーススナップショット・`scratch/vendor_unified` = build/edit 作業ツリー・同期方向 scratch→vendor）。

**手順（ゲート合格後・未実施）:**
1. 前セッション staged バッチ（21ファイル）を先行コミットして index を整理（推奨: 着地コミットと分離）。
2. `robocopy scratch\vendor_unified\PS2Recomp vendor\unified\PS2Recomp /E /XD .git third_party build`（robocopy exit 0-7 = 成功・$LASTEXITCODE 注意）。生成物/register_functions/stub は root ignore が自動除外（コピー自体は也不要だが残ってもコミットされない）。
3. `git add vendor/unified` + `git add -u vendor/crash vendor/fps`（削除ステージ）+（採用時）root `.gitignore` へ `vendor/**/third_party/` 追記。
4. 検証: `git ls-tree -r vendor/unified` 件数 ≒ 315・`generated|third_party|register_functions` の ls-tree ヒット 0・scratch ツリー build 無影響（増分 ninja 簡易確認または skip）・`python tools/analysis/agents_pointer_check.py`。
5. コミット（prefix 英語・説明日本語: 例 `feat: 統合ツリーを vendor/unified として repo へ取り込み（旧 crash/fps ツリー削除）`）。push は experiment ブランチで自己判断可。
6. 着地後文書同期: AGENTS.md 宣言・本タスク Status・current-task.tsv。

**判断点（ゲート後・ユーザー）:**
- コミットブランチ: 現行 `experiment/r010-callback-stack-isolation`（推奨）か `main`（1099 commit 乖離・main への同期は別途判断）。
- root `.gitignore` へ `vendor/**/third_party/` 追記するか（推奨: 追記・誤コミット防止。旧ツリーは未設定だった）。
- 統合 repo の `.git`（vendor 履歴 `385e2fa` 系譜）の扱い: scratch 内に残す（scratch/ ignore・参照記録）推奨。保全用 bundle/patch 出力は任意。
- 別案（非推奨・記録のみ）: scratch ツリーを repo の主ツリーへ昇格（build/生成物/third_party が ignore 規則と衝突しやすく、旧ツリー先行例と不一致）。

**リスク・注意:**
- repo 単体では runner ビルド不可（register_functions 6MB + 生成 part 17 + third_party 非同梱）→ fresh clone では scratch ツリーからの再生成/コピーが必要。旧ツリーと同じ situation（先行例として文書化で対応）。
- 行末: root repo は LF→CRLF warning 既知（core.autocrlf 系）→ テキスト文件的正規化はコミット時に無害だが、取り込み diff に行末変化が混ざり得る点に注意。

## Verification

### 2026-12-07 フェーズ4/5 検証（診断インベントリ・既定ゼロ有効）

**ビルド（統合ツリー増分）:**
- `background_build.ps1 start unified_diag_off`（`ninja_main_dev_noltcg.ps1 -Mode build -BuildDir scratch/build/PS2Recomp_unified_dev_noltcg_ninja -Parallel 8`・vcvars64 経由 `cmake --build --target ps2EntryRunner`）。
- 結果: exit:0・[52/53] `ps2EntryRunner.exe` リンク。exe 更新: 01:27:34/58584064 → 02:29:30/58721280。
- r010 detach/walk（0x1CDD40/0x1CE6D0）+ heap（0x11F570 他）ブロックの静的確認: 両とも observation-only（rdram 読み取り＋std::cerr・guest 状態不変・コメント「No behaviour change」）。ゲート化は挙動不変。

**検証 run（新既定・診断 OFF）:**
- `unified_line_run.ps1 -Line main -TargetVblank 5000 -DumpDir scratch/r059_diag_off_verify`（`line=main lean=False diag=False`・readback 既定 OFF を確認）。
- 結果: target-vblank 到達 `vblank=5522`（target 5000）・elapsed 9.97s・`[r013:dump-start/capture/dump-return] reason=target-vblank`。
- dump 成果物完全生成: `frame.png`(303398)・`rdram.bin`(32MB)・`iop_ram.bin`(2MB)・`ee_context.txt`/`scheduler.txt`/`tick_ring.txt`/`gp_watch.txt`/`gs_registers.txt`/`iop_state.txt`/`meta.txt`。
- クリーンシャットダウン: `[run] exiting loop`・exit:0。早期終端（window close）は此の run では発生せず target 到達で終端。

**診断行照合（`scratch/diag_off_verify.log`・662 行）:**
- ゲート済み診断: **0 件**（`[watch:write-stack-range]` / `[r010:*]` / `[input-diag:sif_bind_rpc]` / `[gpu-authority-summary]` / `[gpu-raw-tap]` いずれも不在）。ゲート化成功。
- 維持診断（想定通り・理由付き）: `[gs:*]` 337（AGRESSIVE_LOGS・判断待ち）・`[pad-hid]` 9・`[pcsx2gs-*]` 35・`[run:*]` 12・`[r013:*]` 12・`[particle-edges]` 1・`guest-branch:missing-target` 0。

**結論:** フェーズ4/5 目標達成 — 既定ゼロ有効（目的別独立 opt-in）＋ run 挙動健全（target 到達・dump 完全・クリーン終端）。観測のみのゲート化のため guest 挙動不変。残る診断行は `[gs:*]`（AGRESSIVE_LOGS ビルドフラグ）のみで、止めるかはユーザー判断待ち。→ **判断#1 で解消（下記・[gs:*] 既定 OFF 検証済み）**。

### 2026-12-07 判断#1 検証（[gs:*] 既定 OFF・完了）

**ビルド `src_english`（コメント英語化後クリーン増分）:**
- exit:0・[57/58] リンク・C4819 警告 **0 件**（英語化で解消）。exe 更新: 08:29:49/58720768。ログ `scratch/src_english.log`。

**検証 run（判断#1 照合）:**
- `unified_line_run.ps1 -Line main -TargetVblank 5000 -DumpDir scratch/r059_aggressive_off_verify`（`-AggressiveLogs` 指定なし＝既定 OFF）。
- 結果: target-vblank 到達 `vblank=5479`（target 5000）・elapsed 8.0s・`[r013:dump-start/capture/dump-return] reason=target-vblank`・`[run] exiting loop`・exit:0。
- dump 完全生成: `frame.png`(283270)・`rdram.bin`(32MB)・`iop_ram.bin`(2MB)・`ee_context.txt`/`scheduler.txt`/`tick_ring.txt`/`gp_watch.txt`/`gs_registers.txt`/`iop_state.txt`/`meta.txt`。
- **`[gs:*]` = 0 件**（判断前の diag_off_verify run では 337 件）。opt-in 有効化手段（`-AggressiveLogs` → `PS2X_AGRESSIVE_LOGS=1`）は保持。
- ゲート済み診断 0 件維持（`[watch:write-stack-range]`/`[r010:*]`/`[input-diag]` 不在）。
- 維持マーカー（想定通り・ログ300行）: `[pcsx2gs-*]` 35・`[run:*]` 12・`[pad-hid]` 9・`[particle-edges]` 1・`guest-branch:missing-target` 0。

**結論:** 判断#1 完了。既定 run で `[gs:*]` を含む全常時診断がゼロになり、維持マーカー（機能・ライフサイクル・GS 権威・HID 証拠）と target 到達・dump 完全・クリーン終端を確認。判断#2/#3/#4 は変更不要（現状維持）。

### 2026-12-07 メイン線ゲート・フル span run（main_gate_200k）検証

**完了実確認（exit:0 単独でなく併査）:**
- `background_build.ps1` 通知: state=exit:0・elapsed 9分10秒・log `scratch/main_gate_200k.log`（1,060,898 B・09:19:40）。status ファイルは完了後削除（正常）。
- log 末尾: `[r013:capture] reason=target-vblank` → `Game thread returned. PC=0x292040` → `[run:main-loop-exit]` → クリーン shutdown。**window close なし・stall なし**。
- dump `scratch/r061_main_gate_200k/` 10ファイル完全（09:19:40）: `frame.png`(570,038)・`rdram.bin`(32MB)・`iop_ram.bin`(2MB)・`meta.txt`・`ee_context.txt`・`scheduler.txt`・`tick_ring.txt`・`gp_watch.txt`・`gs_registers.txt`・`iop_state.txt`。

**到達 vblank・速度:**
- `meta.txt`: vblank=200,237（target 200,000 到達）/ elapsed_s=548.029 → **平均 365.4/sec**。旧凍結点 ~170,600 を超過。
- 旧 wall（0x225210 sema deadlock・~170,600）は**未-hit**（graceful handling が通過を許した）。
- tick_ring: dma 83,547→109,007（~0.54/vblank）・gif 同等・threads=4 — 進行は健全（dead spin ではない）。
- IOP: emulator_instructions=1,119,161,898 → **5,589 命令/vblank**（全 run 平坦確認）。

**frame.png 視覚確認:** タイトル画面完全描画（「北斗の拳 審判の双蒼星 拳豪列伝」ロゴ・PRESS START BUTTON・©表示）。黒画面・崩れなし。無入力のためタイトル状態での着地は妥当。

**missing-target（本 run が 0x1e1xxx 領域に初到達・新規観測）:**
- hard `[guest-branch:missing-target]`: **16 件** — 15× target=0x1e1a70（source=0x1d5754・ra=0x1d575c）・1× target=0x1f9190（source=0x280f30）。
- graceful `[missing-target:graceful-return]`（cap なし・実イベント数・`EeScheduler.cpp:641`）: **9,010 件** —
  - 0x1e1a70: 3,000（vblank 81,214..186,065）
  - 0x1e1f10: 3,000（vblank 98,404..117,234）
  - 0x1e1f20: 3,000（vblank 98,404..117,234）
  - 0x214820: 5・0x1f9190: 2・0x1e1f00: 2・0x1f8e30: 1
- 全 graceful 行 `word=0x03E00008`（`jr $ra` return stub）→ body 2 の graceful handling が設計どおり作動（thread 生存・ゲーム進行維持）。
- **0x1e1a70 は静的再投入禁止候補（KI-20261204-25）** → 登録せず graceful handling に残すのがルールどおり。0x1e1f00/f10/f20 は隣接未登録。
- 短 span run（5K〜80K）は 0x1e1xxx 領域に未到達のため missing-target 0 件だった — 本 run が領域初到達。

**結論:** フル span 到達（200,237）・クリーン終端・dump 完全・title 描画健全・IOP 平坦。速度は障害ならず（365/sec・9分10秒）。missing-target は 0x1e1xxx return stub 領域で graceful handling 継続（hard 16 + graceful 9,010・禁止候補 0x1e1a70 含む）— ゲート合否の解釈はユーザー判断。repo 取り込み（最終着地）は本ゲート結果の判断後。

### 2026-12-07 repo 着地実施（vendor/unified 取り込み・完了）

ユーザー指示（ゲート承認済み・missing-target graceful 継続を合格とみなす）: 取り込み実施。決定: ブランチは現行 `experiment/r010-callback-stack-isolation` のまま（main へ統合しない）・root `.gitignore` へ `vendor/**/third_party/` 追記・統合 repo の `.git`（385e2fa 系）は scratch 内残置（bundle 不要）。追加条件: **third_party は一切未改変（由来とバイト同一）が着地条件**。scratch ツリーの repo 主ツリーへの昇格は行わない。

**third_party 検証（着地前・合格）:**
- 由来記録: `S:\Documents\Kilo_Commons\reference\PS2Recomp-Fixer\third_party\src\pcsx2gs`（staging 記録: 本タスク参照元 `2026-12-04-gpu-gs-authoritative-backend-candidate-f.md:35`・378 files / 13.57 MiB）。
- `docs/ai/tmp/third_party_verify.ps1`（SHA256 逐ファイル比較・read-only）: working 378 / origin 378・mismatch 0・両側欠落 0 → **BYTE_IDENTICAL**。

**実施手順（ユーザー指示どおり）:**
1. 前セッション staged バッチ（22 ファイル）を先行コミット（index 整理・着地コミットと分離）。
2. `robocopy scratch\vendor_unified\PS2Recomp vendor\unified\PS2Recomp /E /XD .git third_party build`（exit 1 = 成功・119.82 MB）。
3. root `.gitignore` へ `vendor/**/third_party/` 追記・`git add vendor/unified`・`git add -u vendor/crash vendor/fps`（削除ステージ: 312 D + 306 rename = 618 全量）。
4. 検証: staged `vendor/unified` = **313 ファイル**（tracked 314 − `register_functions.cpp`（ignore 設計）− フォント 2（root `external/` ルール除外・旧ツリーも未追跡の先行例）+ HID バックエンド 2）・`generated|third_party|register_functions` の staged ヒット 0・vendor/unified の untracked 0・scratch build 健全性: ninja no-op exit 0（exe 不変 08:29:49/58720768）・`agents_pointer_check.py` OK（28 checked）。
   - **付随修正**: `ninja_main_dev_noltcg.ps1` の既定 `BuildDir` が旧ディレクトリ `PS2Recomp_main_dev_noltcg_ninja`（CMake cache が削除済み `scratch/vendor` を指し再生成時に失敗）だった → 既定を `PS2Recomp_unified_dev_noltcg_ninja` へ修正・コメント英語更新。
5. 着地コミット **`6be68ff`**（feat: 統合ツリーを vendor/unified として repo へ取り込み（旧 crash/fps ツリー削除））。
6. 文書更新: AGENTS.md「現行ソースツリー」宣言（repo 正典スナップショット = vendor/unified・作業ツリー = scratch/vendor_unified・同期方向 scratch→vendor）・本節・current-task.tsv。

**留意:** repo 単体では runner ビルド不可（生成物 + third_party 非同梱・旧ツリーと同じ situation）。fresh clone 時は scratch ツリーからの再生成または ISO からの再生成が必要。

### 2026-12-07 クローズ時検証（旧ディレクトリ参照スキャン・フォントコミット）

- 旧ディレクトリ参照スキャン（`vendor/crash`・`vendor/fps`・`vendor_fps`・`vendor_main_f`・`scratch/vendor`（`_` 除く））: tools/・runner_config/・runner_sources/・.kilo/・docs/ai/reference・docs/ai/rules・AGENTS.md・README.md（622 ファイル）で **live な実運用参照なし**。残存ヒットはすべて: (a) 歴史記録（backlog ledger・task file・decisions・memory-bank-guide 索引）、(b) `tools/analysis/r004/candidates/*.txt`・`runner_config/harvest/*.txt` の write-only provenance ヘッダ（`gen=` 行は出力専用メタデータで読み戻し消費なし）、(c) 廃止済み diff ツール（`register_table_diff_main_to_fps.py` 等 — 旧 main-vs-fps 差分が目的のツール）と `main_body2_verify_build_run.ps1` のコメント（実呼び出しは相対ツール経路で機能影響なし）。
- フォント: `ps2xStudio/external/Font/Font_1.ttf`（874,708 B）+ `Font_2.ttf`（335,068 B）≈ 1.18MB を small と判断し force-add コミット（root `external/` ignore ルールはゲームデータ除外の目的どおり維持）。

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）
