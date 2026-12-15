# 設定ファイル化（ユーザー向け設定のファイル化: 環境変数棚卸し/分類、設定ファイル、優先順位、起動時ログ、フォールバック）

**Status**: 完了
**Date**: 2026-12-15
**Next Action**: 完了（2026-12-15・実装＋検証＋commit）。outer `7c0bd80`／A ネスト `2605a82`・B/C byte 同期（CMakeLists B stale＝charselect/state_dump SKIP 欠落も解消）。検証: compile PASS＋loopback smoke drift0/rate1.0＋feature 端到端（width=1280 from file→runner Screen 1280x448）＋env>file 優先確認。[nat] は当初「NAT 未実装」で除外したが理由は事実誤りで訂正・5key 追加済（`tasks/2026-12-15-config-nat-section-fix.md`・`decisions/2026-12-15-config-nat-section-added.md`）。次タスク: perf-investigation（.104 local・4項目・run 直列・dedicated build）。

## 意図 / 背景

ユーザーが設定ファイル化を依頼（2026-12-15 承認）。**順序: 進行中の item2（速度改善検証）の区切り後・性能調査の前。build 検証は止めない**（ユーザー 07:10）。
背景・理想: 現在ユーザー向け設定ファイルは `runner_config/controller_map.ini` のみで、それ以外は環境変数 約55種類（ポート、frame delay、キャラ選択遅延、NATサーバ、相手先、seat 等）。配布パッケージ自体はもっと後だが、設定ファイル化は実機確認・外部接続テストでも効くため先行。

**条件（ユーザー 2026-12-15）**: 調査・計測用ビルドは dedicated 出力（判定 exe 上書き禁止・計測用変更を判定用へ混入させない）／変更前現状態コミット保全＋対象のみ明示ステージ＋差分が必要分のみ／commit+push 同時・ソース絶対含める（除外はゲームデータ＋ビルド生成物のみ）／Strata 停止しない／使用中へテスト生成しない／判定 Release LTCG・dev exe 性能比較禁止／**既定挙動が変わらないこと（checksum 一致・drift 0）を検証**／対象外: 実機コントローラ・配布パッケージ・35GBコピー・NAT外部テスト。

## 調査結果 / 変更内容

### 準備（読み取り中心・2026-12-15）: 環境変数棚卸し＋分類＋設定ファイル方式（変更なし）

**棚卸し方法**: `getenv` grep（ps2xRuntime/src＋ggpo_nat.cpp・140+ matches・distinct env ~70-120 〔診断 variant 含む〕。ユーザー表記 ~55種は概算）。完全な distinct 数は実装時に確定。

**ユーザー向け（→設定ファイル）~30件**（すべて PS2X_ 前置）:
- **[session] セッション/対戦**: GGPO_MODE（オンラインモード）・GGPO_PEER（相手先）・GGPO_SEAT（seat）・GGPO_PORT（ポート）・GGPO_FRAME_DELAY（frame delay）・GGPO_TARGET_FRAMES・GGPO_ONLINE_TARGET_FRAMES・GGPO_CONNECT_TIMEOUT_MS（接続timeout）・PEER_WAIT_SLEEP_MS（peer待機sleep）・ONLINE_SESSION_AT（セッション開始frame）・ONLINE_NAV（ナビゲーション）
- **[charselect] キャラ選択同期**: ONLINE_CHARSELECT_SYNC・ONLINE_CHARSELECT_PORT・ONLINE_CHARSELECT_PEER・ONLINE_CHARSELECT_DELAY（キャラ選択遅延）
- **[nat] NAT超え**: GGPO_NAT（モード Off/Punch/Relay/Auto）・GGPO_NAT_SERVER（NATサーバ）・GGPO_ROOM（room）・GGPO_PUNCH_TIMEOUT_MS・GGPO_NAT_RESOLVE_TIMEOUT_MS
- **[input] 入力/コントala**: ONLINE_LOCAL_INPUT（hid/script）・PAD_CONTROLLER_VID_PID・PAD_CONTROLLER_INDEX・CONTROLLER_MAP（既にファイル化済・env 上書き）
- **[display] 表示/窓**: DISPLAY_MODE・DISPLAY_WIDTH・DISPLAY_HEIGHT・WINDOW_X・WINDOW_Y・HOST_TARGET_FPS（host FPS cap）
- **[graphics] GS 描画**: PCSX2GS_SCALE（アップスケール）・PCSX2GS_VSYNC・PCSX2GS_STRETCH

**曖昧（dev/検証維持を推奨・実装時確定）**: GS_THREADS・GS_ASYNC・WALL_WATCHDOG_MS・PCSX2GS_DLL/RESOURCES/CACHE/OPTIONS（パス/option）・GGPO_DELTA（既定ON）・AUTO_OP。推奨理由: 内部チューニング/診断で一般ユーザーに不要→設定ファイルへ入れない。user が求めれば追加。

**dev/検証専用（設定ファイル不入・記録）~40+件**: 分類＝診断（`*_DIAG`: MAIN_SEMA/SEMA/COMPLETION_SEMA/MAIN_RPC_TARGET/MAIN_PRIORITY/WALL/GPU_READBACK/R010/R013_*）・観測/計装（GS_STATS・FRAME_HISTO/PROF/TIMING*・SAVE_TIMING・ONLINE_*_LOG・ONLINE_OBS_*・GGPO_DEBUG/SEAT_LOG/PHASE_TIMING・SLOT_TRACE・ONLINE_LOOP_TIMING/TICK_US）・テスト入力（ONLINE_INPUT*・GGPO_TEST_INPUT*・INPUT_SCENARIO*）・状態/rollback/決定論（STATE_REWIND_*/DUMP_*/LOAD_*・DETERMINISM_*・STATE_HASH*）・トレース（RDRAM_WRITE_TRACE*・RDRAM_DIRTY）・内部トグル（SCHED_DETERMINISTIC・GS_BACKEND・GS_AUTHORITATIVE・GUEST_HEAP_GUARD・GUEST_VIRTUAL_CLOCK・BOOT_PROBE・R004_DIAG_STOP・DUMMY_PAUSE_MS・AUDIO_CAPTURE・CONTROLLER_MAP_DUMP・CONN_BADGE_DUMP・GPU_DISPLAY_IMAGE_TEE*・PCSX2GS_OPEN_DIAG・INPUT_DIAG）。

**設定ファイル方式（計画・実装は item2 区切り後）**:
- 形式: **INI（controller_map.ini と揃える）**。理由: 既存ユーザー設定との一貫性＋runner に INI 読込前例（controller_map・起動時読込）がある＋人間可読・編集が単純（KEY = VALUE＋section＋# コメント）。新形式（JSON/TOML）は導入しない。
- file: `runner_config/settings.ini`（controller_map.ini 隣）。section: [session]/[charselect]/[nat]/[input]/[display]/[graphics]。
- key: user フレンドリー名（peer/seat/port/frame_delay/nat_server 等）→ code 内で PS2X_ env へマッピング。推奨はフレンドリー名（ユーザー可読性・理由: 設定ファイルはユーザー向けのため）。
- 優先順位: **環境変数 > 設定ファイル > 既定値**（ユーザー提示・controller_map の既存「env PS2X_CONTROLLER_MAP overrides」と整合）。明記する。
- 既定値: **現在の既定挙動と一致**（env 未設定時の挙動＝現行既定）。ユーザー要件。
- 起動時ログ: 起動時に有効設定＋出所（env/config/default）をログ出力（要件3・確認可能に）。
- フォールバック: 設定ファイル欠落/破損→既定値で起動；誤った値→理由をログ＋既定値へ倒す（要件5）。
- dev/検証 env: 設定ファイルへ入れない（上分類・記録）。

**controller_map.ini 現況**: INI（[gamepad]・KEY = VALUE・# コメント・「起動時読込・env PS2X_CONTROLLER_MAP 上書き」）＝設定ファイル＋優先順位（env>file）の前例。

**parse モデル確定（controller_map.cpp:166 ParseControllerMapFile・準備で読取）**: `getline`＋Trim＋コメント除外（`#`/`;`）＋section `[...]` 検証＋`KEY = VALUE`＋値カンマトークン検証；任一エラー→`DefaultsParseError`（既定値へ倒し＋source=`defaults (parse error in …: 理由)`）。file open 失敗→`defaults (cannot open file: …)`。成功時 source=`file:<path>`。**settings.ini 設計判断（推奨・実装時確定・user 異議なければ推奨で進行）**:
- (a) **フォールバック粒度**: controller_map は all-or-nothing（任一エラー→ファイル全体が既定値）。settings.ini は **key 単位フォールバック推奨**（誤/未知 key→その key のみ既定値＋理由ログ、他 key は保持）。理由:  usability（1 誤値で全設定消失を回避）＋要件5「誤った値は理由をログへ出して既定値へ倒す」の key 単位解釈に整合。
- (b) **優先順位は key 単位 env 上書き**（key ごとに env > file > 既定）。controller_map は env をファイルパス上書きに使う方式で異なるため、settings.ini は key 単位 env 上書き機構を新設必要性。
- (c) **複数 section**（[session]/[charselect]/[nat]/[input]/[display]/[graphics]）: parser が section+key を設定フィールドへマッピング（controller_map は [gamepad] 単一の拡張）。
- (d) **起動時ログ**: key 単位（または summary）で有効値＋出所（env/file/default）をログ（要件3・確認可能に）。
- (e) 静的シングルトン `EffectiveSettings()`（controller_map `EffectiveControllerMap()` と同pattern・起動時1回読込）＋`DefaultConfigPath()`＋`LoadSettings(envPath, status)`。

### 次工程（実装・item2 区切り後・性能調査の前）
item2（速度改善検証）区切り → 設定ファイル実装（ユーザー向け ~30 env → settings.ini＋INI parser＋優先順位 env>config>default＋起動時有効設定ログ＋破損/誤値フォールバック＋dev-only 除外）→ **既定挙動不変検証（checksum 一致・drift 0・Release LTCG 判定）** → commit/push → その後 性能調査（perf-investigation）。

## Verification

- **compile**: dev ninja 増分 PASS（exit 0・elapsed 51s・`ps2_settings.cpp`＋`main.cpp`(unity) コンパイル＋`ps2EntryRunner.exe` リンク・成果物 2026-12-15 17:25:31・60354560 B）。unity 衝突回避のため `ps2_settings.cpp` に SKIP_UNITY_BUILD_INCLUSION（匿名 namespace helper）。
- **既定挙動不変**: loopback smoke mode d（dev exe・config 変更入り）`RESULT: PASS (drift=0 rate=1.0000 common=196)`・両 seat entry=6505・entry-gate checksum MATCH（同一ハッシュ）・missing_wait=0。settings.ini 全 key コメント＝no-op → 既定 run は構造的に挙動不変。
- **feature 端到端**: active key `width=1280`（launcher 不設定）→ `[settings] display.width = 1280 (from file)` → runner `Screen size: 1280 x 448`（file→`_putenv_s`→getenv→消費 を実確認）。env>file 優先も確認（`window_x` は launcher が env 設定のため skip＝already in env）。
- 検証後 settings.ini は全コメント（no-op 既定）へ revert 済。
- 詳細: `docs/ai/decisions/2026-12-15-config-file-settings-ini.md`。

## 完了時 Memory Bank 操作

- [x] `current-task.tsv` の参照行を削除（`task_manager end` が削除・stage 済）
- [x] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv` — 該当なし（本タスクで解決した known-issue なし）
- [x] `backlog.md` の完了項目を削除 — 該当なし（本タスクで完了した backlog 項目なし）
