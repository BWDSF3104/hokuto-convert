# ランチャー GGPO モード実装（オンライン対戦/ローカル切替 + GGPO 設定 + GGPO モード起動）

**Status**: 完了
**Date**: 2026-12-09
**Next Action**: （完了・次アクションなし）後続候補 = backlog P2 3 件（delta save 実装 / MC save coverage 拡張 / オンライン stage remote 接続）+ 引き継ぎ文書 `2026-12-09-launcher-ggpo-mode-handoff.md`

## 意図 / 背景

ユーザー指示（2026-12-09・実装開始承認）: GGPO 統合（Phase 09・Stage 0-4・commit ec2ca88/e831ccc/a9dc84f/70a3170）に続き、ランチャーへ GGPO モードを実装する。
1. **GGPO モード / ローカルプレイ切替**: ランチャーにオンライン対戦（GGPO）とローカルプレイの切り替えを追加。GGPO モード選択時にセッション設定（frame-delay・セッション設定）をランチャーから指定可能にする。Stage 3 の frame-delay ランチャー変数（`Settings.ggpoFrameDelay` + `PS2X_GGPO_FRAME_DELAY`）と整合。
2. **GGPO モードでの起動**: GGPO モード選択時、ランナーを GGPO セッション（synctest／session）で起動。設計書 §12/§13/§14 の駆動ループ（runner 側 Stage 3 実装済み: `synchronize_input → step → ggpo_advance_frame`）に従う。
3. **補足（同日・実測追加）**: 実用に耐える速度かの実測 — (a) GGPO モード 60fps 維持（frame rate 実測）・(b) rollback オーバーヘッド（save/load/step 時間・DELTA save ~551-1041µs の 1.67ms 予算内的収まり・rollback 再シミュレーションのフレーム時間収まり）・(c) 入力遅延（frame-delay 2 の実用上の問題なしか）。実用に耐えない場合はボトルネック特定。結果記録・コミット・push。

**制約**: ユーザー外出中 → 検証は自動化（ビルド + launcher CLI `--selftest`/`--launch` + runner ログ確認）。手動 GUI 確認は前提にしない。ユーザー戻時に GUI から試せる状態にする。
**範囲外**: オンライン対戦の実用化（シグナリング/マッチング/接続待ちゲート）・パッケージ化・presentation 層（§13.1・GGPO モードは現状 headless）。jump-in 保留・P1-a 延期維持。

## 調査結果 / 変更内容

### launcher 構造調査（2026-12-09）

- **UI**: `src/launcher/main.cpp`（1146 行・native Win32 dialog・raylib ではない）。グループ: Display（y4-100）/ Performance（y104-208）/ Controller（y212-288）/ Diagnostics（y292-444）+ Launch/Save ボタン（y452）+ Controller Mapping（y488）。クライアント 352x536。控制 ID 1001-1016 使用済み。
- **CLI モード（自動検証用・既存）**: `--selftest`（ini 読込 → ApplyEnv → PrintEnv → 終了）・`--launch`（ini 読込 → ApplyEnv → LaunchGame → 即終了・runner は非同期起動）・`--capture-selftest`。GUI 無しの自動検証経路として `--selftest`/`--launch` を使用。
- **ini**: `launcher.ini`（exe 同階層・flat key=value・`#` コメント）。LoadIni/SaveIni（main.cpp:63/105）。既存キーに ggpo 系なし → 新キーは欠時 default で後方互換。既存 ini にユーザー設定あり（res_index=23・diag 群・**テスト前に docs/ai/tmp/launcher_ini_backup_20261209.ini へバックアップ済み・テスト後復元**）。
- **ApplyEnv**（launcher_win32.cpp:220）: runner 環境変数組立。Stage 3 で `PS2X_GGPO_FRAME_DELAY` 済み（:256-260・clamp >=0）。PrintEnv（:306）のキーリストに GGPO 系未追加。
- **LaunchGame**（:322）: runner 起動 + stdout/stderr を `scratch/runs/launcher_<stamp>/runner.log` へリダイレクト + `PS2X_R013_DUMP_DIR` 設定。GGPO モードの runner 出力（[ggpo] 行・checksum・timing）はここにcaptured される → 自動検証可能。
- **runner 側 GGPO 契約（Stage 3 実装済み）**: `PS2X_GGPO_MODE=synctest|session`（unset → 従来 run()）/ `PS2X_GGPO_FRAME_DELAY`（session のみ使用・synctest は 0）/ `PS2X_GGPO_TARGET_FRAMES`（既定 300）/ `PS2X_GGPO_PORT`（session・既定 25500）。**前提: `PS2X_SCHED_DETERMINISTIC=1` 必須**（step precondition §14.2・未設定なら step error+false）。smoke test 検証済み env コンボ = sched=1 + `PS2X_GUEST_HEAP_GUARD=0`。

### 設計（確定）

**Settings 追加（launcher_win32.h）**:
- `std::string ggpoMode = "local"` — local | synctest | session（local = 従来リアルタイム・GGPO 系 env 全て unset）
- `int ggpoPort = 25500`（session UDP port）
- `int ggpoTargetFrames = 300`（駆動ループ frame 予算）
- `ggpoFrameDelay`（既存・コメント更新: GUI コントロール + ini 永続化を本タスクで実装）

**ApplyEnv（launcher_win32.cpp）**: `ggpoActive = (mode == synctest || session)` のとき:
- `PS2X_GGPO_MODE` = mode（local なら unset）
- `PS2X_SCHED_DETERMINISTIC` = "1"（GGPO 時のみ・local は unset = 非影響）
- `PS2X_GUEST_HEAP_GUARD` = "0"（GGPO 時のみ・smoke 検証済みコンボ）
- `PS2X_GGPO_TARGET_FRAMES`（GGPO 時のみ・clamp >=1）
- `PS2X_GGPO_PORT`（session のみ）
- `PS2X_GGPO_FRAME_DELAY` は既存維持（session が使用・synctest は runner 側 0）
- PrintEnv キーリストに GGPO 6 変数追加。

**GUI（main.cpp）**: 「GGPO / Online」グループを Controller（y292 開始・h=104）と Diagnostics（y400 へシフト・h=152・ends y552）の間に挿入。
- Row1: Mode combo（Local play (normal) / GGPO synctest (verify) / GGPO session (online)）→ local/synctest/session
- Row2: Frame delay edit + Port edit（横並び・hint 付き）
- Row3: Target frames edit + hint
- Launch/Save y560・Controller Mapping y596・クライアント 352x630。
- 控制 ID: kIdGgpoModeCombo=1017 / kIdGgpoFrameDelayEdit=1018 / kIdGgpoPortEdit=1019 / kIdGgpoTargetFramesEdit=1020。
- ReadControls: 4 コントロール読込 + 検証（frame delay 0-16・port 1-65535・target frames 1-1000000・エラー時 err メッセージ）。
- LoadIni/SaveIni: `ggpo_mode` / `ggpo_frame_delay` / `ggpo_port` / `ggpo_target_frames`。
- Mode combo 選択時 status feedback（headless 注記含む）。

**パフォーマンス計測（runner・補足対応）**:
- `ggpo_session.{h,cpp}`:OpTiming 集計（save/load/step・count/min/avg/max µs）+ `printTimingSummary()`。onSaveGameState（saveState+checksum）・onLoadGameState（loadState）・advanceOneFrame/onAdvanceFrame（step）を steady_clock 計測。
- runner main.cpp GGPO ブロック: 毎ループ迭代（pumpNetwork+advanceOneFrame）wall-time 収集 → ループ末 summary（frames/total/min/avg/max/p95/p99 µs + fps_equiv=1e6/avg）。GGPO モードは検証モードのため常時出力（env-gate 不要・2-3 行のノイズ）。
- 計測 run: synctest 300 frame（timing summary 取得）。
- 判定基準: 60fps = avg frame ≤ 16,667µs（synctest は 2 重実行のため session 換算は avg/2 で概算・mode 注記付き）。rollback 予算: save ≤ 1.67ms（§13.4/§14.1・full saveState は ~3.3ms gap 既知 → delta save §14.1-A は設計のみ未実装のため GGPO save は full saveState = budget 超過見込み・実測で確定・超過時はボトルネック記録）。入力遅延: frame delay 2 = 33ms @60fps（格闘ゲーム標準 2-4 frame 範囲・analysis 記録）。
- **計測場所**: local runner（GGPO sim loop throughput・GS raster を伴わない headless 計測。FPS 調査 .114 規則は presentation FPS 線のもので save-timing §14.1 は .104 local 実測の先行例あり・ユーザーが本タスクで実測を明示指示）。

### 検証計画（自動・ユーザー不在）

1. launcher + runner ビルド（ninja・exit 0 + exe 実確認）。
2. `--selftest`（GGPO ini）: env dump に PS2X_GGPO_MODE=synctest + PS2X_SCHED_DETERMINISTIC=1 等を確認 → ini 復元。
3. `--launch`（GGPO ini・synctest 30 frame）: `scratch/runs/launcher_<stamp>/runner.log` に [ggpo] 行 + checksum 一致 + timing summary を確認。
4. local regression（ggpo_mode=local/unset ini）: `--selftest` で PS2X_GGPO_MODE=(unset) = 従来動作確認。
5. 計測 run（synctest 300 frame・timing summary）→ 60fps/rollback/入力遅延判定 → task file 記録。
6. GUI レイアウト: 座標計算による解析検証（オーバーlap/クリップなし・クライアントサイズ）。
7. launcher.ini をバックアップ（ユーザー設定）へ復元 → 最終 commit/push。

### 実装記録（2026-12-09・scratch ツリー・ビルド検証中）

**launcher（3ファイル）**:
- `launcher_win32.h`: Settings に `ggpoMode`（"local" 既定）/ `ggpoPort`（25500）/ `ggpoTargetFrames`（300）追加・ggpoFrameDelay コメント更新（GUI コントロール + ini 永続化を本タスクで実装）。
- `launcher_win32.cpp`: ApplyEnv に GGPO モードブロック追加 — `ggpoActive`（synctest|session）時 `PS2X_GGPO_MODE` / `PS2X_SCHED_DETERMINISTIC=1` / `PS2X_GUEST_HEAP_GUARD=0` / `PS2X_GGPO_TARGET_FRAMES`（clamp >=1）/ `PS2X_GGPO_PORT`（session のみ）設定・local 時全 unset（= GGPO 導入前動作を維持）。PrintEnv キーリストに GGPO 6 変数追加。
- `main.cpp`: 控制 ID kIdGgpo* 1017-1020・GuiState HWND 4・LoadIni/SaveIni キー（ggpo_mode/ggpo_frame_delay/ggpo_port/ggpo_target_frames・欠時 default = 後方互換）・PopulateGgpoModeCombo（Local play / GGPO synctest / GGPO session）・WM_CREATE に「GGPO / Online」グループ挿入（y292-396: Mode combo + Frame delay/Port 横並び + Target frames）Diagnostics y400-552 / ボタン y560・596 / クライアント 352x644 へシフト・ReadControls 検証（delay 0-16 / port 1-65535 / frames 1-1000000・err メッセージ）・WM_COMMAND モード選択時 status feedback（headless 注記）。

**runner timing 計測（3ファイル・補足実測対応）**:
- `ggpo_session.h`: `OpTiming` struct（count/totalUs/minUs/maxUs/avgUs）+ `_saveTiming`/`_loadTiming`/`_stepTiming` メンバ + `printTimingSummary()` 宣言。
- `ggpo_session.cpp`: `<chrono>` + `ggpoElapsedUs` helper・onSaveGameState（saveState+checksum 全体）・onLoadGameState（loadState）・advanceOneFrame および onAdvanceFrame（step）を steady_clock 計測・printTimingSummary 実装（実装版 + stub no-op）。
- `main.cpp`（runner）: `<chrono>`/`<vector>` include（PS2X_GGPO_AVAILABLE 内）・GGPO ループ毎迭代（pumpNetwork+advanceOneFrame・rollback 再実行込み）wall-time 収集 → ループ末 `[ggpo:timing] loop` summary（frames/total_s/min/avg/max/p95/p99 µs/fps_equiv・60fps budget=16667µs 注記・synctest 2重実行注記）+ `ggpo.printTimingSummary()` 呼び出し（shutdown 前）。GGPO モードは検証モードのため常時出力（env-gate なし）。

## Verification（2026-12-09・自動・ユーザー不在）

**ビルド**（`ggpo_launcher_build`・ninja dev LTO OFF）: exit:0（39s）— `ps2EntryRunner.exe` 60,132,352B @17:57:27（+3,584B timing コード）/ `hokuto_launcher.exe` 1,914,880B @17:57:39（+4,608B GGPO UI）。ログ error/FAILED/warning なし。

**Phase 1 GGPO selftest（env 組立）**: PASS — `PS2X_GGPO_MODE=synctest` / `PS2X_SCHED_DETERMINISTIC=1` / `PS2X_GUEST_HEAP_GUARD=0` / `PS2X_GGPO_TARGET_FRAMES=5` / `PS2X_GGPO_PORT` unset（synctest）。

**Phase 2 local selftest（regression）**: PASS — GGPO 系 env 全 unset（`PS2X_GGPO_FRAME_DELAY=2` は常時設定だが runner は MODE unset 時無視 = GGPO 導入前動作維持）。

**Phase 3 --launch synctest 30f**: PASS — 全 checksum 一致 + `[ggpo:timing]`（loop avg 59,531µs / save n=61 avg 17,418µs / load n=30 avg 3,665µs / step n=60 avg 4,744µs）。

**Phase 4 --launch synctest 300f（計測 run）**: FAIL・frame 198 乖離 → **KI-20261209-40**（MC ホスト状態 save coverage gap: `g_mcCommandPending`/`g_mcLastCmd`/`g_mcLastResult` 等が GameState 未カバー → loadState(197) 後 replay frame 198 の `sceMcSync` が `hadPending=false` → 戻り値 -1≠1 → guest RAM 乖離 → `RaiseSyncError` → `DebugBreak` 死）。frame 197 まで全 match（`launcher_20261209_175849`）。**未修正**（save coverage 拡張 = P2-b 類別 major 作業・スコープ外・known-issues + backlog 記録）。

**代替計測**（`docs/ai/tmp/ggpo_launcher_measure.ps1`）:
- **synctest 150f**（`launcher_20261209_181755`）: PASS・全 150 frame 一致（198 gap 未満）。`loop frames=150 total_s=7.77 min/avg/max=39,684/51,829/234,071 p95/p99=65,594/177,619 fps_equiv=19.29` / `save n=301 avg=17,587µs` / `load n=150 avg=3,891µs` / `step n=300 avg=2,949µs`。
- **session 60f solo**（`launcher_20261209_181804`）: FAIL・rc=6 → **KI-20261209-41**（GGPO P2P `CheckInitialSync` は peer UDP イベントのみでトリガー → solo セッションは `_synchronizing` 固定 → 初回 `add_local_input` が `GGPO_ERRORCODE_NOT_SYNCHRONIZED`(6)）。session 起動成功・§7.4 停止挙動は正しい（推測入力で進捗せず停止）。remote player 接続 = オンライン stage（スコープ外）→ session 経路の計測は solo 不可。

**GUI レイアウト解析（座標計算）**: PASS — クライアント 352x644（main.cpp:1238）。グループ重複なし: Display 4-100 / Performance 104-208 / Controller 212-288 / GGPO 292-396 / Diagnostics 400-552（4px 間隔）。ボタン Launch/Save 560-590 / Controller Mapping 596-622 / ステータスバー 622-644。全コントロール x≤336<352。GGPO 内部: Mode combo y312 / Frame delay 340-364 / Port 368-392 / Target frames 368-392（グループ 396 内・横方向重複なし: port x60-120・target label x132-220・target edit x220-280）。combo h=300 は既存パターン（resCombo/controllerCombo 同・CBS_DROPDOWNLIST の nHeight は展開リスト高のみ影響・縮小時はフォント決定）。

**ini 復元**: PASS — `launcher.ini` SHA256 = バックアップ（`F952146557CBA68085AA33DF5CE0D90274995904AD0611E9CE7B06EEE354094F`・ユーザー設定 res_index=23 等復元済み）。

**ゴール2 判定（実用速度）**:
- **60fps**: synctest 経路（2 重実行 + 全検証）avg 51.8ms（fps_equiv 19.3）— 60fps 不可（検証モードでありオンライン経路ではない）。session 経路 = save(saveState+rdram hash・parts hash 無し)+step/フレーム: 上限 ≤20.5ms（synctest save 17.6ms 上限 + step 2.9ms）→ **60fps 未確定（上限が 16.7ms 予算超過）**。session 固有の正確値は solo 計測不可（KI-41）のため未計測。
- **rollback オーバーヘッド（ボトルネック特定）**: **full save 17.6ms（synctest 実測・parts hash 込み）>> 1.67ms 予算（約 10.5 倍超過）= ボトルネック**。delta save（§14.1-A・設計のみ未実装・D4 実測 551-1,041µs）は予算内 → **60fps の前提条件**。再シミュレーション: step 2.9ms × k + load 3.9ms・frame-delay 2 → ≤2 フレーム rollback ≈ 9.7ms < 16.7ms → **フレーム時間に収まる** ✓。
- **入力遅延**: frame-delay 2 = 33ms @60fps — 格闘ゲーム標準 2-4 frame 範囲 → **実用上問題なし**（analysis・ネットワーク遅延加算はオンライン stage 次第）。
- **判定**: **現行 full save 構成では 60fps オンラインの実用保証に不十分**（ボトルネック = full saveState+checksum 17.6ms）。前提 = delta save 実装（§14.1-A）+ オンライン stage の peer 接続後 session 経路実測。加え MC save coverage gap（KI-40）により MC 操作跨ぎ rollback は unsafe → lossless rollback 未完全（オンラインの別 major 前提）。

## 完了時 Memory Bank 操作

- [x] `current-task.tsv` の参照行を削除（task_manager end・参照行削除済み＝net zero）
- [x] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）— N/A（新 KI は未解決: KI-20261209-40/41 は現役）
- [x] `backlog.md` の完了項目を削除（該当する場合）— N/A（未完了項目を P2 3 件追加: MC save coverage / delta save / オンライン stage remote 接続）
