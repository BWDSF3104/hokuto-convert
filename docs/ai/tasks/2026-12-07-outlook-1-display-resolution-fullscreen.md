# 展望1: 表示の解像度選択＋フルスクリーン／ボーダレス（設計ドラフト）

**Status**: **確定（ユーザー確認済み 2026-12-07）・runner 側実装＋検証済み** — runner 側 display 参数化（`PS2X_DISPLAY_MODE`/`_WIDTH`/`_HEIGHT` env＋子 window AR 適合＋borderless＋exclusive option 付与）実装・検証完了（§検証結果 参照）。**ランチャー UI は未構築**（確定した「実装形」・展望1/2/3 共通基盤・ユーザー判断待ち: 今構築 vs 展望3 とまとめる）。ユーザー指示 20261207-1112「確定後、ランナー待機中に実装」（旧 20261207-1058「全シリーズ完了後」を置き換え）。
**確定済み方針**: 実装形 = ゲーム起動前のランチャー設定（ユーザー決定 2026-12-07・`2026-12-04-input-line-controller-114.md` 展望項）。解像度選択肢 = **ディスプレイの対応解像度を動的取得して一覧化**（ユーザー決定 2026-12-07・固定リストにしない）。**画面比率 = 原作維持（640×448・10:7）**（ユーザー注意点 2026-12-07: 現状はまだ画面比率を原作維持 — stretch せず、レターボックス／pillarbox で比率を保つ）。
**関連**: 展望2（純2Dの高解像度化 — 内部解像度／アップスケーリング系・別途ドラフト）、展望3（コントローラマッピング — ランチャー設定）、R008 高解像度改造分析（`tasks/archive/2026-11-26-r008-hd-patch-analysis.md`・歴史的）、`decisions/2026-12-03-gpu-gs-feasibility-and-backend-switch.md`（gs_options profile）、研究フェーズタスク line 34（内部解像度 640×448 既定・「内部座標系固定」と「可視領域変化」の分離原則）。

## 現状（実測事実・2026-12-07 コード調査・統合ツリー `scratch/vendor_unified/PS2Recomp`）

### 表示スタック（runner → GS）

| 層 | 現状 | 根拠 |
|---|---|---|
| ホスト window | raylib `InitWindow(640, 448)`・`FLAG_WINDOW_RESIZABLE` 設定済み | `ps2_runtime.cpp:58-59`（HOST_WINDOW_WIDTH=FB_WIDTH=640・HOST_WINDOW_HEIGHT=DEFAULT_DISPLAY_HEIGHT=448）・`:986-987` |
| GS 子 window | pcsx2gs バックエンドが host 内 `WS_CHILD` 子 window を作成・サイズ **640×448 ハードコード**（env 上書きなし） | `gs_pcsx2_backend.cpp:655-668`・`ps2_runtime.cpp:281-282`（`params.width=FB_WIDTH`・`params.height=DEFAULT_DISPLAY_HEIGHT`） |
| 提示 | pcsx2gs アクティブ時: DLL の DX11 swap chain が子 window へ提示（swap chain サイズ = 子 window クライアント矩形）。非アクティブ時: raylib がレターボックス中央倍率で描画（presentWidth/Height 既定 640×448） | `GSDevice11.cpp:868-870`・`ps2_runtime.cpp:4591-4624` |
| 内部解像度 | ゲーム frame buffer 640×448（FB_HEIGHT=512・表示領域 448）。PCSX2 GS の `GSConfig.UpscaleMultiplier`（内部解像度倍率）は DLL 内に存在。[DoD] ssaa（dod.ini・_supersampling_）は **DoD ホスト側設定で本ツリーにローダーなし**（コメント言及のみ・Bridge.cpp:129,134） | `ps2_runtime.cpp:49-51`・`GSRendererHW.cpp:86`・Bridge.cpp:127-135 |

### 既存の表示系オプション（DLL [DoD] アダプタ・`PS2X_PCSX2GS_OPTIONS` の "key=value;..." 文字列で渡す・`Bridge.cpp:86-237` ApplyOptions）

**既存（そのまま使える）:**
- `exclusive_fullscreen=1` — DXGI exclusive fullscreen（デスクトップ現モード・`HostStubs.cpp:402-449`・`GSDevice11.cpp:844-907`）。fullscreen モード選択設定は `GSDevice.cpp:276 GetRequestedExclusiveFullscreenMode`（"EmuCore/GS"/"FullscreenMode" 読み・host 提供経路は実装時調査）。
- `adapter=<DXGI 名>` — GPU 選択（「written by the launcher（画面設定 → ）」コメントあり・DoD ランチャーの前例が DLL に刻まれている、`Bridge.cpp:202-206`）。
- 画質系: `present_filter`（LinearPresent 0-2）・`native_scaling`（0-4）・`bilinear_upscale`（0-2）・`fxaa`/`fxaa_quality`・`widescreen`・`cas`/`cas_sharpness`・`shadeboost` 群（brightness/contrast/saturation/gamma）・`tv_shader`・`dithering`・`blending`・`half_pixel_offset`・`round_sprite`/`align_sprite`/`merge_sprite`・`tc_offset_x/y`・`autoflush`。
- `texture_dir`（HD テクスチャ pack・replacement 読込）— 展望2 の資産。

**欠落（本項で新規実装が必要）:**
- **ボーダレス window モード** — exclusive fullscreen のみ。borderless 経路なし。
- **表示 window サイズの env/設定** — 子 window・host window とも 640×448 ハードコード。
- （独断だが関連注記）`dod.ini` ローダーなし — ssaa/supersampling は本ツリーで未結線（展望2 の open question にも記載）。

## 設計

### ランチャー（展望1/2/3 共通基盤・概略）

- **形**: ゲーム起動前のランチャー（ユーザー決定）。実装開始時の候補: (a) ネイティブ C++ 小型 UI（Win32 dialog または raylib — 解像度／ウィンドウモード／[展望2] 内部スケール／[展望3] マッピングを1画面）、(b) 設定ファイル（ini）のみ＋マッピング用 UI 単独。**推奨 (a)**（展望3 のマッピングが対話 UI を要求するため）。
- **設定永続化**: `launcher.ini`（exe 隣またはユーザーディレクトリ）— ランチャーが書き、起動時に env へ展開して runner を起動。
- **設定の流れ**: ランチャー UI → ini 保存 → 「ゲーム起動」で env 組立 → `ps2EntryRunner.exe` 起動:
  - `PS2X_DISPLAY_WIDTH` / `PS2X_DISPLAY_HEIGHT`（**新規**・提示 window サイズ。既定 = 現行定数 640×448 → 後方互換）
  - `PS2X_DISPLAY_MODE`（**新規**・`windowed` / `borderless` / `exclusive`。既定 `windowed`）
  - `PS2X_PCSX2GS_OPTIONS`（**既存**・DLL key を "key=value;..." 組立: `exclusive_fullscreen`/`adapter`/`present_filter` 等）
  - 既存 `PS2X_PCSX2GS_SCALE`/`_VSYNC`/`_DLL`/`_RESOURCES`/`_CACHE` は据え置き（ランチャーが既定値を管理）。

### 解像度選択（項目1 スコープ = 提示／window 解像度）

- **選択肢（launcher 設定・動的一覧化）**: **固定リストにしない** — ランチャーがディスプレイの対応解像度を**動的に取得して一覧化**する（ユーザー決定 2026-12-07・一般的なゲームと同じ形）。ゲームネイティブ由来の項目（native 640×448・整数倍 2x/3x 等）は一覧の先頭に推奨項目として加える（AR／レターボックス扱いは以下の実装どおり）。**取得方法（Win32 EnumDisplaySettings／DXGI 等）・重複排除とリフレッシュレートのフィルタリング・マルチモニタ対応は実装時調査項目。**
- **実装（runner 側・未来）**:
  1. `PS2X_DISPLAY_WIDTH/HEIGHT` 読み → host `InitWindow` と GS 子 window `params.width/height` を参数化（ハードコード置換・既定は現行定数で後方互換）。
  2. **アスペクト比（制約: 原作比率維持）**: ゲーム AR 640×448（10:7）— **解像度選択・表示モードの変更後も原作比率を維持する**（ユーザー注意点 2026-12-07）。stretch（引き伸ばし）は行わない。DLL 経路は子 window クライアント矩形がそのまま提示サイズ — 子 window をゲーム AR に保ち、host window を選択サイズ＋黑帯（**レターボックス／pillarbox で比率保持**）で構成。raylib 非アクティブ経路は既存の中央レターボックス倍率（`ps2_runtime.cpp:4606-4619`）がそのまま機能。DLL `widescreen=1`（stretch）は本制約下では**有効化しない**（現状は原作比率維持）。
  3. **内部解像度（アップスケーリング）は項目1 スコープ外** → 展望2 ドラフト（`UpscaleMultiplier`/ssaa 結線/`native_scaling`/`present_filter`/HD pack）。項目1 は提示 window 解像度のみ。
- **不変条件**: guest 側 frame buffer（640×448）は不変 — 提示層のみの変更。state hash / dump / guest 実行は不変のはず（r013 minimal present の「提示は観測非関与」実績が根拠）。実装時は state-hash 同一性で検証。

### フルスクリーン／ボーダレス（項目1 スコープ）

- `windowed`: 現行動作（host window + GS 子 window）。
- `borderless`（**新規実装**）: デスクトップ解像度の枠なし window（フォーカス追従・alt-tab 円滑・exclusive 切り替え遅延なし・DPI/マルチモニタで実用）。
  - 実装候補: (a) **runner 側 Win32**（`GetWindowHandle()` → `WS_POPUP` 化＋デスクトップ矩形 `SetWindowPos`＋子 window サイズ追従）— DLL 非変更・raylib host の style 調整のみ。**推奨**。(b) DLL 側 borderless モード追加（swap chain 経路）— DoD アダプタは exclusive のみ・変更面大。
  - 検証: DPI awareness（マルチモニタ・スケーリング 100/125/150%）、フォーカス／キーボード／_gamepad_ 入力、解像度変更タイミング（**起動時のみ**を推奨・実行中トグルは後段）。
- `exclusive`: DLL 既存機序（`exclusive_fullscreen=1`＋デスクトップ現モード）。launcher が options 文字列で渡す。注意: 切り替え遅延・alt-tab 挙動・`FullscreenMode` 設定の host 提供経路（実装時調査）。マルチモニタ時は `HostStubs.cpp` の `DesktopFullscreenMode`（monitor 選択）の挙動確認。
- **モニタ選択**: マルチモニタ時 — borderless は対象 monitor（launcher 設定 or 現在値）、exclusive はデスクトップモードの monitor。実装時判断（open question）。

### 境界・非目標

- **内部解像度の高解像度化（純2D の鮮度向上）= 展望2**（別ドラフト: `UpscaleMultiplier`/ssaa 結線・HD テクスチャ pack（`texture_dir` 機序既存）・R008 の 640×480 可視領域拡大と「内部座標系固定・可視領域変化分離」原則）。
- ゲーム側解像度／可視領域の変更（R008 型）は項目1 に含めない（guest 座標系不変・提示層のみ）。
- FPS / rate: 提示変更は guest 状態に触れない（r013 minimal present の実績）。
- 本ドラフトは設計のみ。**実装は本項目が確定（ユーザー確認済み）後、ランナー（長時間 run）の待機中に進める**（ユーザー指示 20261207-1112・旧 20261207-1058「全シリーズ完了後」を置き換え）。確定後は検証（screenshot／ログ・state-hash 同一性・guest 実行不変・FPS 実測）を行い記録・報告する。

## Open questions（実装開始時に決定）

1. ランチャーの形: ネイティブ exe UI（推奨）vs ini のみ＋マッピング単独 UI。
2. borderless 実装側: runner Win32（推奨）vs DLL。
3. exclusive fullscreen のモニタ選択: launcher 設定 vs デスクトップ既定。
4. ~~stretch vs レターボックス~~ — **解決済み（ユーザー注意点 2026-12-07）**: 現状は原作比率維持 — stretch せず、レターボックス／pillarbox で比率を保つ（`widescreen=1` は有効化しない）。
5. 実行中の表示切替（ゲーム中フルスクリーン切替キー）vs 起動時設定のみ — 起動時のみ先行を推奨。
6. dod.ini ssaa 機序: 移植 vs `GSConfig.UpscaleMultiplier` 直接結線 vs 見送り（展望2 関連）。
7. ~~解像度選択肢の固定リスト vs 任意入力~~ — **解決済み（ユーザー決定 2026-12-07）**: 固定リストにせず、ディスプレイの対応解像度を動的取得して一覧化する。取得方法（Win32 EnumDisplaySettings／DXGI 等）は実装時調査。

## ドラフト成果物（実装開始時・今は行わない）

- runner: `PS2X_DISPLAY_WIDTH/HEIGHT`/`PS2X_DISPLAY_MODE` の env 読み＋window サイズ参数化＋borderless Win32 調整＋子 window サイズ追従。
- launcher: 設定 UI（解像度／window モード／[展望2] 内部スケール／[展望3] マッピング）＋`launcher.ini`＋env 組立＋起動。
- 検証: 3 モード × 解像度選択肢の screenshot／ログ（`[pcsx2gs-open] size=...` 欄の値確認）・state-hash 同一性（提示非関与の証明）・guest 実行不変（dump 同等）・FPS 実測（提示負荷の観測）。

## 検証結果（2026-12-07・runner 側・検証済み）

実装: `scratch/vendor_unified/PS2Recomp`（`ps2_runtime.cpp` display env 読み＋AR 適合子 window＋borderless＋exclusive option／`gs_pcsx2_backend.cpp` 子 window x,y／`gs_pcsx2_gs.h` InitParams x,y）。ビルド `outlook1_display_build` exit:0・exe 58,723,840 bytes。正典ランナー `-DisplayMode/-DisplayWidth/-DisplayHeight` 引数追加（指定時のみ env 設定・後方互換）。

| run | mode | host | child-rect（AR 適合・中央） | 完走 | FPS |
|---|---|---|---|---|---|
| `outlook1_verify_default` | windowed | 640x448 | 640x448@0,0（native・後方互換） | vblank 20500・64s | ~320/s |
| `outlook1_verify_1280` | windowed | 1280x720 | 1029x720@125,0（10:7・pillarbox） | vblank 20189・58s | ~348/s |
| `outlook1_verify_borderless2` | borderless | 3840x2160（4K デスクトップ） | 3086x2160@377,0（10:7・pillarbox） | vblank 20034・58s | ~343/s |
| `outlook1_verify_default2` | windowed | 640x448 | 640x448@0,0（回帰） | vblank 20900・64s | ~327/s |

- **state-hash 同一性（表示は guest に非関与）**: default vs 1280 vs borderless vs borderless2 vs default2 すべて **DETERMINISTIC**（全フィールド一致・first_diff 空）。
- **guest 実行不変（コード変更またぎ）**: r063（旧 exe・表示変更前）vs default（新 exe）**DETERMINISTIC**（common 206・全一致）。
- **AR 維持**: 子 window は全ケース 10:7（640x448・1029x720・3086x2160）— stretch なし・レターボックス／pillarbox（`widescreen=1` 非有効化確認）。
- **borderless バグ修正**: 初回 `GetCurrentMonitor()` を InitWindow 前に呼んだため raylib 未初期化で 0 を返し 640x448 へ fallback していた。InitWindow 後クエリ＋`SetWindowSize`/`SetWindowPosition` でデスクトップ矩形へリサイズするよう修正（borderless2 host=3840x2160 を確認）。
- **FPS**: 320-348/s・run 間 Comparable（表示変更による顕著な性能低下なし）。
- **exclusive**: 自動 run には不含（ディスプレイを乗っ取るため）。既存 DLL 機序（`exclusive_fullscreen=1` option 付与）の結線は済・手動／対話検証推奨。
- **視覚レイアウト（pillarbox 帯）**: sizing はログ（child-rect）で確認。frame.png は guest フレームバッファ キャプチャ（window レイアウトを含まない）— 帯の見た目は対話／window screenshot での確認要。

## ランチャー v1（構築済み）と GUI 実機描画確認（成就）（2026-12-07）

- **ランチャー v1 構築済み**: `src/launcher/`（TU 分離: `main.cpp` = raylib+rlImGui UI のみ／`launcher_win32.cpp`+`.h` = Win32 のみ・raylib と windows.h 同包を回避）＋ CMake `hokuto_launcher` ターゲット（＋`/FORCE:MULTIPLE`）。UI = 解像度動的一般＋window モード＋FPS Limit（既定 60）＋VSync（既定オフ）＋Launch/Save＋`launcher.ini`。CLI `--selftest`／`--launch` 検証済み（解像度 157 件動的一般・env 組立正確）。コミット `dfaf51c`（push 済み）。
- **GUI 実機描画確認＝成就**: GLFW window を `AttachThreadInput`（foreground lock 回避）で最前面化＋ランチャーコンソールを画面外移動のうえ、タスクスケジューラ `MuragonScreenCapture`（非表示 pwsh・全面・`C:\Users\fujim\kilo_screen\screen_full.jpg`）を発火して捕獲。全面スクリーンショットで ImGui window "Display & Performance" の描画を確認: 解像度コンボ（3840x2160 60Hz）／Window Mode（Windowed）／FPS Limit（60）／VSync（オフ）／Launch Game・Save ボタン。
- **以前の未成就原因**: キャプチャ領域が他の画面内容（孤児化 launcher コンソール・Kilo ステータス window）に繰り返し遮蔽され、`SetForegroundWindow` 単独では GLFW を手前へ出せなかった。孤児プロセス（`hokuto_launcher` 10488/15408）停止＋`AttachThreadInput` 最前面化＋全面タスクキャプチャで確認。
- **状態**: GUI 実機描画＝**成就**。ランチャー v1 はコミット・push 済み（`dfaf51c`）；本記録更新は後続コミット。
- **後続: native Win32 dialog へ作り直し（ユーザー決定 2026-12-07 04:04）**: 現 raylib+ImGui 版の見た目は不評（デフォルト debug 風・ユーザーに分かりにくい）。ユーザー決定によりランチャー UI を **native Win32 dialog** へ作り直す。**設計・作業は今行わない**；**メイン側調査のランナー待機中**に実施する（20261207-1112「ランナー待機中に実装」と同窓）。作り直し完了までは現 raylib+ImGui 版を据え置き。
- **画面設計の制約（ユーザー追記 2026-12-07 04:05）**: 画面設計時は **ui スキル**（`ui-ux-pro-max` 等）を使用し、**モダンかつ低負荷**な設計とする。
- **native Win32 dialog 実装完了（2026-12-07 06:2x・新進め方「まず実装→改善案」）**: raylib+ImGui 版を **native Win32 dialog** へ置き換え。`main.cpp` を native Win32 ウィンドウ＋標準コントロール（解像度コンボ／window モードコンボ／FPS edit／VSync チェック／Launch・Save ボタン・`SendMessage` の `CB_*`/`BM_*`）へ rewrite。raylib/rlImGui/imgui 依存を除去し CMake `hokuto_launcher` を `user32 comctl32` へ（`/FORCE:MULTIPLE` 除去＝raylib クラッシュ解消）。`--selftest` 検証済み（157 解像度列挙・env 組立・ini・exit 0）。ビルド成功（`hokuto_launcher.exe`・C4312 警告のみ）。
- **改善案（記録のみ・実装しない・ユーザー一括指示待ち 2026-12-07 06:30）**: 以下は記録だけで行い、実装はしない。ユーザーがあとでまとめて指示する。① HMENU キャストは済（INT_PTR）。残る真の改善案: (2) 真の `DialogBox` テンプレート化。(3) 解像度コンボ 157 件のグループ化／フィルタ。(4) アイコン／ブランド。(5) FPS edit 検証メッセージ（検証は済・メッセージ改善余地）。(6) 保存／起動フィードバック拡充（ステータスバーは済）。(7) outlook3 コントローラマッピング統合。(8) ダーク／システムテーマ追従。(9) ウィンドウサイズ自動調整／位置記憶。