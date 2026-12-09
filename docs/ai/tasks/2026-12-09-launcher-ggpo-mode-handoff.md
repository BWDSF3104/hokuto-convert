# 引き継ぎ: ランチャー GGPO モード実装 + 実用速度実測 + delta save 判定（2026-12-09・完了）

**対象**: 新セッションへの引き継ぎ（ユーザー区切り指示: ランチャー GGPO モード・実測判定・delta save 判定 全完了 + コミット/push 済み）
**前提タスク**: `docs/ai/tasks/2026-12-09-launcher-ggpo-mode.md`（完了）+ `docs/ai/tasks/2026-12-09-delta-save-ggpo-integration.md`（完了・ユーザー決定 (B)・task_manager end 済み）
**コミット**: `3526f65`（ランチャー GGPO モード）/ `b0ea647`（delta save 記録）/ 決定記録コミット（本更新）・branch `experiment/r010-callback-stack-isolation`
**前段**: GGPO 統合 Phase 09 Stage 0-4 完了済み（`docs/ai/tasks/2026-12-09-ggpo-integration.md`・commit ec2ca88/e831ccc/a9dc84f/70a3170）

## 現状（完了項目）

### ゴール1: ランチャー GGPO モード（実装済み・検証済み・コミット済み）

- **GUI「GGPO / Online」グループ**（`src/launcher/main.cpp` WM_CREATE・y292-396・クライアント 352x644）: Mode combo（Local play / GGPO synctest / GGPO session）+ Frame delay + Port + Target frames。控制 ID 1017-1020。ini キー `ggpo_mode`/`ggpo_frame_delay`/`ggpo_port`/`ggpo_target_frames`（欠時 default = 後方互換）。
- **ApplyEnv**（`launcher_win32.cpp`）: synctest/session → `PS2X_GGPO_MODE` + `PS2X_SCHED_DETERMINISTIC=1` + `PS2X_GUEST_HEAP_GUARD=0` + `PS2X_GGPO_TARGET_FRAMES`（+ session のみ `PS2X_GGPO_PORT`）。local → 全 unset（= GGPO 導入前動作維持）。`PS2X_GGPO_FRAME_DELAY` は常時設定（session が使用・synctest は runner 側 0）。
- **runner timing 計測**: `ggpo_session.{h,cpp}` OpTiming（save/load/step min/avg/max µs）+ runner `main.cpp` ループ summary（`[ggpo:timing] loop … fps_equiv`・60fps budget=16667µs 注記）。
- **CLI（自動検証経路）**: `--selftest`（env dump）/ `--launch`（runner 非同期起動・ログ → `scratch/runs/launcher_<stamp>/runner.log`）。
- **検証**: Phase 1-3 PASS（env 組立 / local regression / synctest 30f checksum 全一致）+ GUI レイアウト解析 PASS + ini 復元 PASS（SHA256 一致）。

### ゴール2: 実用速度実測 + 判定（記録・コミット済み）

- **synctest 150f 実測**（`launcher_20261209_181755`・全 150 frame checksum 一致）: loop avg 51.8ms（fps_equiv 19.3・2 重実行検証モード）/ save avg 17.6ms（n=301・parts hash 込み）/ load avg 3.9ms（n=150）/ step avg 2.9ms（n=300）。
- **判定**:
  - **60fps**: 現行 full save 構成では実用保証に**不十分**。session 経路上限 ≤20.5ms（> 16.7ms 予算）— session 固有値は solo 計測不可（KI-41）のため上限 + コンポーネント解析ベース。
  - **ボトルネック特定**: full saveState+checksum 17.6ms >> 1.67ms 予算（約 10.5 倍）= ボトルネック。**delta save（§14.1-A）が 60fps 前提条件** → delta save タスクで解消判定（下記 §delta save）。
  - **再シミュレーション**: ≤2 フレーム rollback ≈ 9.7ms < 16.7ms → フレーム時間に収まる ✓。
  - **入力遅延**: frame-delay 2 = 33ms @60fps（格闘ゲーム標準 2-4 frame 範囲）→ 実用上問題なし ✓。
- **synctest 300f（当初計測 run）は frame 198 で乖離**（KI-40）→ 150f 代替計測で判定。

### delta save: 判定完了・ユーザー決定 (B)（完了・コミット済み）

タスク: `docs/ai/tasks/2026-12-09-delta-save-ggpo-integration.md`（完了・task_manager end 済み）。

- **delta save プリミティブ（§14.1-A/C/D）は完成 + 検証済み**: dirty-page tracking・`saveStateDelta`/`loadStateDelta`・バッファプール・save/hash 分離（Stage 0-1・commit 群）。**GGPO パス（`onSaveGameState`/`onLoadGameState`）への統合のみ未実施**（現行 full save + 同期 checksum）。
- **決定論再検証（2026-12-09・新規 run）全 PASS**（コミット `b0ea647`・ログ `scratch/delta_reverify_*.log`・スクリプト `docs/ai/tmp/delta_determinism_reverify.ps1`）:
  - DELTA 完全性: complete=1・divergent_pages=0・live==recon=`0xd2954ef982bfb723`（marking 漏れなし = delta 復元 == full 復元 → 決定論破壊なし）・delta_save avg **1036.52µs** ≤ budget 1667µs。
  - D1/D3/D4 drift=0・D2 DETERMINISTIC ×2。
- **60fps 判定（コンポーネント解析）**: **session モード 60fps は delta save + hash 遅延で達成可能**（session フレーム ≈ step 2.9ms + delta save ~1.0ms ≈ 4-7ms < 16.7ms・10% rule 充足）。synctest では 60fps 直接検証不可（2 重実行 + 同期 checksum・上限 ~31fps）。session solo 不可（KI-41・peer 必須）。
- **ユーザー決定 (B)（2026-12-09）**: 判定提示で本タスク完了。**§14.1-E base chain 統合（GGPO パスへの delta save 組み込み）はオンライン stage（session を peer 付き実測できる時点）へ延期**。理由: synctest で 60fps 検証不能・base chain は「大」高リスク・実測はオンライン stage 後。延期分の作業内容と検証条件は設計書 **§14.5**（`docs/ai/reference/ggpo-rollback-design.md`）に恒久記録済み。

## 既知問題 / ブロッカー（新 KI・現役）

- **KI-20261209-40**: synctest frame 198 乖離 — MC ホスト状態（`g_mcCommandPending`/`g_mcLastCmd`/`g_mcLastResult`/`g_mcFiles` カーソル/`g_mcPorts`）が GameState save/restore 未カバー → MC 操作跨ぎ rollback が unsafe → **lossless rollback 未完全**。P2-b 類別 major 作業（backlog P2・ユーザー判断）。
- **KI-20261209-41**: GGPO session モード solo は synchronizing 状態から抜けられない（`add_local_input rc=6` NOT_SYNCHRONIZED）— GGPO P2P `CheckInitialSync` は peer UDP イベントのみでトリガー（local-only だと呼ばれない・ライブラリのトリガー欠如）。remote player 接続 = オンライン stage（backlog P2・ユーザー判断）。**ユーザーが session モードを solo で試すと frame 0 で rc=6**（ログ `[ggpo] add_local_input failed rc=6` が診断の窓・synctest は影響なし）。

## 後続候補（ユーザー判断・未着手）

1. **GUI 試行**（ユーザー戻時）: ランチャー「GGPO / Online」→ Mode=GGPO synctest → Launch Game → headless 検証（ログ `scratch/runs/launcher_<stamp>/`）。session モードは peer 必須（solo は rc=6・KI-41）。presentation 層（§13.1）は後続 stage。
2. **MC save coverage 拡張**（KI-40）: lossless rollback 前提（backlog P2・P2-b 類 major 作業）。
3. **オンライン stage**（remote player 接続 + signaling/マッチング + presentation 層）: 実用オンライン対戦（backlog P2・ユーザーのスコープ確認要）。**§14.1-E base chain 統合（delta save の GGPO パス組み込み）はここに延期済み**（ユーザー決定 (B)・作業内容 = 設計書 §14.5）。session 経路の 60fps 実測（コンポーネント判定の最終確認）も peer 接続後。

## 主要ポインタ

- 設計正典: `docs/ai/reference/ggpo-rollback-design.md`（§12.4 frame-delay 2 / §13.1 sim/presentation 分離 / §13.6 launcher 変数 / §14.1 save 最適化（delta save 551-1,041µs・budget 1.67ms）/ §14.2 step 前提 / **§14.5 GGPO 統合判定と延期決定 (B)**）
- タスク: `docs/ai/tasks/2026-12-09-launcher-ggpo-mode.md`（完了）/ `docs/ai/tasks/2026-12-09-delta-save-ggpo-integration.md`（完了・決定 (B)・base chain 延期分の作業記録あり）
- 前段タスク: `docs/ai/tasks/2026-12-09-ggpo-integration.md`（Stage 0-4 完了）
- 計測/検証スクリプト: `docs/ai/tmp/ggpo_launcher_verify.ps1`（Phase 1-4）/ `ggpo_launcher_measure.ps1`（synctest 150f + session solo）/ `delta_determinism_reverify.ps1`（DELTA/D1/D3/D4/D2 再検証）— gitignore 対象・7 日 archive 対象
- 計測 run: `scratch/runs/launcher_20261209_175849`（300f・frame 198 乖離）/ `_181755`（150f PASS・timing）/ `_181804`（session solo rc=6）
- 決定論再検証ログ: `scratch/delta_reverify_*.log`（2026-12-09・全 PASS）
- ビルド: `scratch/build/PS2Recomp_unified_dev_noltcg_ninja/ps2xRuntime/`（runner + launcher exe・GGPO.dll staged・ninja dev LTO OFF）
- launcher.ini ユーザー設定バックアップ: `docs/ai/tmp/launcher_ini_backup_20261209.ini`（復元済み・SHA256 一致検証済み）
- ソース synced 状態: scratch（編集元）→ vendor/unified（正典）6 ファイル同期済み・divergence 0（delta save タスクは記録のみのためコード変更なし）
