# コントローラ広域対応＋ランチャーUI — 現状調査（未実装・設計前調査）

状態: **現状調査（本次は調査記録のみ・ソース変更なし・実装ゲート待ち）**
作成: 2026-12-16（ユーザー指示 21:51・.114 judge build 待ち並行作業・候補1）
関連: `docs/ai/reference/seat-auto-negotiation-design.md`（seat AUTO・並行調査）

## 調査対象（ユーザー指示 2026-12-16 21:51・候補1）

- アケコン等汎用 DInput デバイス対応（SDL Joystick 経路等）、XInput モード確認。
- ランチャー: 接続デバイス一覧選択、ボタン割当UI（controller_map.ini 編集）、同一ボタン複数割当、検出デバイスに適した自動マッピング。
- キーボードもランチャーから使えるようにする（入力デバイス選択にキーボードを含める、キー割当UI編集・保存、コントローラとの併用）。

## 現状の_input アーキテクチャ（調査結果・2026-12-16）

### 1. コントローラ経路 = SDL_GameController（主経路）

- HID バックエンド: `src/lib/ps2_hid_pad_backend.cpp`（`PSPadHidBackend`）。SDL_GameController API（`SDL_IsGameController` → `SDL_GameControllerOpen` → `GetAxis`/`GetButton`）。
- binding 表: `include/runtime/ps2_sdl_bindings.h`（`kSdlBindings`・runner HID backend と launcher pad capture で共有）。SDL-free の `ps2_controller_map.h` とは別層。
- VID:PID pin: `PS2X_PAD_CONTROLLER_VID_PID`（例 054C:0DF2 = DualSense Edge・`online_seat_launch.ps1:54`・`Launcher.cs` `_tbPadVidPid`）。指定時その device、未指定時最初の controller（`launcher_pad_capture.cpp:90-122`）。
- launcher 側 pad capture: `src/launcher/launcher_pad_capture.cpp`（`PS2X_LAUNCHER_PAD_CAPTURE`・SDL_GameController キャッシュ・`BindingActive`）。

### 2. キーボード／gamepad fallback = raylib 経路

- `src/lib/ps2_pad.cpp` readState 優先順位: **injected > auto-op > scenario > hid > keyboard**（:163・:379-453）。
- keyboard 経路: `source == "keyboard"` 時 `IsGamepadAvailable(kGamepad)` + raylib gamepad/keyboard path（:448-453）。`PS2X_PAD_FORCE_KEYBOARD`（`ps2_log.h:188-194`）で keyboard 強制。
- online local input（`PS2X_ONLINE_LOCAL_INPUT=hid`）は readState 優先鏈を bypass し SDL GameController を直接読（`ps2_pad.cpp:161-165`・seat1→port0/P1・seat2→port1/P2）。

### 3. controller_map.ini（複数割当は対応済・UI なし）

- 形式: `[GAMEPAD]` section のみ・key = PS2 button 名・value = **comma-separated host input token 列**（`ps2_controller_map.cpp:166-252`）。
- **同一ボタン複数割当（OR）は ini で対応済**: `map.bindings[button] = tokens`（vector・:247）。`-`/空 = unbound。
- path: `runner_config/controller_map.ini`（既定・`DefaultConfigPath`:317-320）・env `PS2X_CONTROLLER_MAP` で上書き（`EffectiveControllerMap`:353-363）。
- 保存: `SaveControllerMapFile`（:254-・C++ 側に存在）。既定: `DefaultControllerMap`（組込み・:139-）。

### 4. デバイス列挙

- `EnumerateControllers()`（`src/launcher/launcher_win32.cpp/h:113-116`）: SetupAPI + HID、top-level collection が Generic Desktop/Joystick または Gamepad の device のみ（keyboard/mouse 除外）、VID:PID + product name・VID:PID 重複除去。
- `SDL_NumJoysticks()` + `SDL_IsGameController()`（`launcher_pad_capture.cpp:90,183-188`）。

### 5. ランチャーは 2 実体

| ランチャー | 場所 | 状態 |
|---|---|---|
| **.NET HokutoLauncher.exe**（distribution） | `tools/launcher/Launcher.cs`（WinForms・csc build） | seat/mode/peer/nat/frame-delay 設定＋`_tbPadVidPid`。**device list UI なし・ボタン割当UI なし・キーボード選択なし**。ユーザー決定 2026-12-16: release package に同梱 |
| **C++ Win32 launcher** | `src/launcher/launcher_win32.cpp` + `launcher_pad_capture.cpp` | `EnumerateControllers()`・pad capture・button 表示あり（dev/検証用と推測・distribution は .NET 側） |

## 候補1 各項目の現状と gap

| 項目 | 現状 | gap |
|---|---|---|
| アケコン等汎用 DInput | SDL_GameController 経路のみ（`SDL_IsGameController` gate 通過 device のみ）。SDL_Joystick raw 経路／DInput 直接なし | アケコンは SDL game controller として非認識の場合あり→**raw joystick/DInput 経路追加要**。実機認識は**要確認** |
| XInput モード | SDL_GameController の XInput バックエンドで動作（Xbox 系は SDL 認識済）。専用 XInput API 直接使用なし | 追加対応不要見込み（SDL 経由）。Xbox 以外 XInput device は**要確認** |
| ランチャー接続デバイス一覧選択 | .NET HokutoLauncher.exe は `_tbPadVidPid` textbox のみ（device list なし）。C++ launcher に `EnumerateControllers` あり | **.NET distribution launcher に device list dropdown 追加要**（EnumerateControllers 相当を .NET 移植 or C++ と統合） |
| ボタン割当UI（controller_map.ini 編集） | ini は複数トークン OR 対応済・`SaveControllerMapFile` は C++ 側に存在するが**編集 UI なし** | **.NET launcher にボタン割当UI 追加要**（ini 読込・編集・保存） |
| 同一ボタン複数割当 | ini で対応済（comma-separated tokens・OR）。UI 編集と汎用経路での有効性は**未検証** | UI での複数割当編集＋汎用（アケコン等）経路での有効性検証要 |
| 自動マッピング（検出デバイス適応） | 未実装（`DefaultControllerMap` は組込み既定・device 適応なし） | **自動マッピング設計＋実装要**（結果はUIで確認・手直し・保存可・複数割当と両立） |
| キーボード（ランチャーから） | runner 側に keyboard fallback（raylib）あり。ランチャーから**キーボード入力デバイス選択／キー割当UI なし** | 入力デバイス選択にキーボード含める・キー割当UI編集・保存・コントローラ併用。controller_map host token に keyboard token が あるかは**要確認** |

## 設計方向（暫定・実装ゲート待ち）

1. **distribution launcher（.NET HokutoLauncher.exe）を拡張の主眼**: device list dropdown（`EnumerateControllers` 相当移植 or C++ launcher 統合）、ボタン割当UI（controller_map.ini 読込・編集・`SaveControllerMapFile` 相当）、自動マッピング（結果UI確認・手直し・保存・複数割当両立）、キーボード入力デバイス選択＋キー割当UI。
2. **アケコン／汎用 DInput**: SDL_GameController 認識外 device 向けに SDL_Joystick raw 経路 or DInput 直接の追加を検討。kSdlBindings とは別層の raw joystick binding 表が必要可能性。
3. **複数割当**: ini は対応済。UI での複数割当編集＋汎用経路での有効性検証を追加。
4. **キーボード**: controller_map の host input token 体系に keyboard を追加する方が一貫（SDL-free `ps2_controller_map` 層に keyboard token 定義追加）。別経路（raylib keyboard）との整合要確認。

## 未解決・要確認（判断・調査待ち）

1. **アケコン等の SDL 認識状況**: 実機（Generic DInput アケコン）が `SDL_IsGameController` を通過するか非通過か実測要。非通過なら raw joystick/DInput 経路が必須。
2. **.NET launcher vs C++ launcher 統合方針**: どちらを拡張するか（.NET のみ／C++ に統合／別々）。distribution は .NET 側（ユーザー決定 2026-12-16）なので .NET 拡張が本命見込みだが、C++ launcher の `EnumerateControllers`/pad capture 資産の再利用方針は判断要。
3. **controller_map host input token に keyboard token があるか**: 現状 token 体系（`HostInputIndexByToken`）に keyboard が含まれるか未確認。含まれなければ keyboard token 追加設計要。
4. **Xbox 以外 XInput device** の SDL 認識。
5. 実装は実装ゲート待ち（本次は現状調査のみ・ソース変更なし）。

## 調査証拠（2026-12-16）

- SDL GameController 経路: `src/launcher/launcher_pad_capture.cpp:21,57-68,90-142,181-209`・`src/lib/ps2_hid_pad_backend.cpp:1-26`・`include/runtime/ps2_sdl_bindings.h:13-17`。
- keyboard fallback: `src/lib/ps2_pad.cpp:91-94,161-165,375-453`・`include/ps2_log.h:188-194`。
- controller_map: `src/lib/ps2_controller_map.cpp:139-164,166-252,254-320,322-363`・`CMakeLists.txt:414-416,678-681`。
- device 列挙: `src/launcher/launcher_win32.cpp:67-71`・`launcher_win32.h:112-116`。
- .NET launcher: `tools/launcher/Launcher.cs:46,74,188-190,211,442-443,476-479,560-573`・`tools/launcher/build_launcher.ps1`。
## 設計準備具体化（2026-12-19・展望段階・コード実装なし・実装ゲート待ち）

**現状棚卸し（要約）**: 経路=SDL_GameController（主）＋raylib keyboard fallback＋優先鏈 injected>auto-op>scenario>hid>keyboard。複数割当=controller_map.ini comma-separated OR 対応済・UI なし。device 列挙=C++ launcher EnumerateControllers（keyboard/mouse 除外）・.NET launcher は _tbPadVidPid のみ。seat AUTO=未実装（_cbSeat 2 項）・NAT ランデブーは seat 交渉せず（クライアント宣言）。**タイミング競合**: charselect-sync（LOCAL phase・seat role 要）が NAT resolve（battle entry）より先 → seat 確定を前倒しする仕組み必須。

**優先順位案（推奨・理由付）**:
1. seat AUTO（Launcher.cs＋交渉）: 対戦の基盤・他項目の前提。
2. device list dropdown＋ボタン割当UI（.NET）: 汎用 device 入口・EnumerateControllers 移植で低リスク。
3. 自動マッピング: device 適応・UI 確認（2 の後段）。
4. 同一ボタン複数割当 UI: ini 対応済・UI のみ（最小工数）。
5. キーボード（controller_map token 追加）: 一貫性。
6. アケコン raw joystick/DInput: 実機確認後（SDL 認識外 device・最後に）。

**決定論への影響**: 入力経路拡張（device/keyboard/自動マッピング）は config 層で per-frame mask を変えない→決定論中立（mask は frame-locked・csSync 両 seat 一致）。seat AUTO は seat/port/role を決定するが両 seat 整合なら決定論維持。**リスクは交渉タイミング競合**（seat 確定が charselect-sync より遅れると role 不整合）→ 前倒し必須。実装は env ゲート既定 OFF＋決定論ゲート（ON/OFF cross-run）＋切り戻し。

### 実物照合・env ゲート/切り戻し・検証手順（2026-12-19・設計のみ・実装/既定化なし）

**実物照合（確定）**:
- _cbSeat 在り（	ools/launcher/Launcher.cs:442・seat 1/2・ini session.seat・CLI --seat）＝「2 項」記載と整合。
- device 列挙 = C++ EnumerateControllers（launcher_win32.cpp:67-71・keyboard/mouse 除外）在り・.NET launcher は _tbPadVidPid のみ＝gap 記載と整合。
- **controller_map host token に keyboard token は存在しない**（ps2_controller_map.cpp:32-60 kHostInputs = gamepad host token のみ: DPAD_*/A/B/X/Y/L1/R1/L2/R2/L3/R3/SELECT/START/LSTICK_*/RSTICK_*）＝未解決#3「keyboard token あるか」は**不在と確定**→ keyboard 対応は token 体系拡張設計が必須（別経路 raylib keyboard との整合も同時設計）。
- HostInputIndexByToken（:128）・SaveControllerMapFile（C++）在り・複数割当 ini OR 対応済＝gap 記載と整合。

**env ゲートと切り戻し（設計）**:
- device raw 経路追加: PS2X_INPUT_RAW_JOYSTICK（既定 OFF・cached bool・起動時確定・per-frame getenv なし）。
- seat AUTO: PS2X_SEAT_AUTO（既定 OFF・launcher/runner 両側で交渉成立時のみ seat 確定・charselect-sync の LOCAL phase より前倒し）。
- device list dropdown／ボタン割当UI／自動マッピング: launcher config 層（.NET）・env 不要（ini が config・既定 map は変更しない）。
- 切り戻し: env OFF／ini 既定＝現行経路そのまま（raw 経路不実行・seat 宣言式に戻す）・UI は追加のみ（既存 _tbPadVidPid 保持）＝コード分岐なしで復元可能。

**検証手順（実装承認後）**:
1. device 列挙三[source]一致: C++ EnumerateControllers／.NET dropdown／SDL 列挙（実機 device で照合・アケコン等の SDL 認識状況もここ decides）。
2. 割当UI round-trip: UI 編集 → ini 書込 → 読込 → runner 入出力反映（input log で token 照合）。
3. seat AUTO 交渉: 両 seat の seat/role 一致＋charselect-sync 順序 regression（seat 確定が LOCAL phase 前・scene-trace＋input log）。
4. 決定論ゲート: ON/OFF cross-run state-checksum 全点一致（16496 フレーム・mask は frame-locked のため中立想定を実測で確認）。
5. 切り戻し検証: env OFF run が変更前 baseline と hash 一致（nonimpedance）。
