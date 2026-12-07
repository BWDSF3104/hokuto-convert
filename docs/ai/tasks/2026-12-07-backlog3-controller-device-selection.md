# Backlog3: コントローラデバイス指定・切替（launcher UI 含む）

**Status**: 完了
**Date**: 2026-12-07

## 意図 / 背景

Backlog Item 3（コントローラデバイス仕様・切替、launcher UI 選択含む）。

現行の検出は SDL 列挙の「最初に見つかったもの」固定（ps2_hid_pad_backend.cpp
の readController() 内で SDL_NumJoysticks() をなぞり、SDL_IsGameController() が
true の最初の instance を採用）。vendor/product/name フィルタは一切なく、
controllerFamily() は表示専用で選択には関与しない。フォールバック経路
（ps2_pad.cpp readState()）は raylib gamepad index 0 固定。デバイス指定・切替手段は
一切なく、環境変数は PS2X_CONTROLLER_MAP / PS2X_CONTROLLER_MAP_DUMP のみ。
ボタン割り当てのみ変更可。

目的:
1. runner 側: 環境変数によるデバイス指定（PS2X_PAD_CONTROLLER_VID_PID 優先、
   併せて PS2X_PAD_CONTROLLER_INDEX）。未設定/無効/不一致時は現行動作
   （first found）へフォールバック。選択結果は [pad-hid] ログで観測可能にする。
2. launcher 側: ネイティブ Win32 でコントローラ列挙＋選択 UI を設け、
   launcher.ini に永続化し、ApplyEnv() で runner へ環境変数を渡す。
   列挙方式は Win32 RawInput/XInput（runner 実行不要・SDL 追加なし）。

制約: ネイティブ Win32 UI のみ（ImGui/raylib 追加禁止）。ボタンマップ側
（EffectiveControllerMap）は変更しない。third_party 非接触。ソースコメントは英語のみ。

## 調査結果 / 変更内容

### 採用した列挙方式（launcher）

ネイティブ Win32 **SetupAPI + HID**（task 推奨 option (a) の系。RawInput 単体では
VID/PID を得られないため、VID/PID・製品名・HID usage を取れる SetupAPI/HID を採用）。
SDL/raylib 追加なし・runner 実行不要。

- `EnumerateControllers()`（launcher_win32.cpp）: `SetupDiGetClassDevsW`（HID GUID・
  `DIGCF_PRESENT|DIGCF_DEVICEINTERFACE`）→ 各 interface のデバイスパスから VID/PID を
  parse（`\\?\hid#vid_xxxx&pid_yyyy#...`）→ デバイスを open（access 0・query のみ）→
  `HidD_GetProductString` で製品名 → `HidD_GetPreparsedData` + `HidP_GetCaps` で
  top-level collection usage が **Generic Desktop(0x01) / Joystick(0x04) または
  Gamepad(0x05)** かを判定してゲームコントローラに絞る（keyboard 0x06 / mouse 0x02 等
  は除外）。VID:PID で重複排除（1 物理コントローラの複数 HID interface を潰す）。
- `HidP_GetCaps` は top-level の `UsagePage`/`Usage` を返すため、レポートバッファを
  要らずコントローラ判定が cleaner。Xbox コントローラも HID gamepad interface として
  見えるため SetupAPI HID で網羅（XInput 個別列挙は不要・XInput は VID/PID を返さない）。

### runner 側（ps2_hid_pad_backend.cpp）

- 環境変数: **`PS2X_PAD_CONTROLLER_VID_PID`**（hex "VID:PID"・0x 前置任意）と
  **`PS2X_PAD_CONTROLLER_INDEX`**（10 進 SDL joystick instance）。優先順位は
  VID:PID → INDEX → 現行の「最初に見つかった game controller」（fallback）。
  未設定/無効/不一致時は fallback なので既存設定の挙動は不変。
- VID:PID フィルタは GameController を open する前に **raw SDL_Joystick ハンドル**
  （`SDL_JoystickOpen`/`SDL_JoystickGetVendor`/`SDL_JoystickGetProduct`）で VID/PID を
  読む。ハンドルは `SdlPadBackend::probeHandles`（instance 索引）にキャッシュし、毎回
  read で grow/shrink + detach 確認（`SDL_JoystickGetAttached`）するだけで per-frame の
  open/close churn（RawInput 登録 churn）を回避。`SDL_JoystickOpen` は ref-count のため、
  開いている GameController とハンドルを共有しても安全（close は ref を減らすだけ）。
- 選択ログ: 選択が変更されたとき（instance または source）
  `[pad-hid] status=select instance=N vidpid=XXXX:XXXX name="..." source=env-vidpid|
  env-index|fallback [requested-vidpid=... requested-index=...]` を 1 回出力。
  無効な env 値は `[pad-hid] status=env-invalid var=... value="..." (ignored)` を 1 回。
- デストラクタでキャッシュ probe ハンドルを close。
- ボタンマップ側（`EffectiveControllerMap`）は不変（デバイス選択のみ）。

### launcher 側（Settings / ini / ApplyEnv / UI）

- `Settings.controllerVidPid`（空 = auto）を追加。launcher.ini の `controller_vid_pid`
  キーとして LoadIni/SaveIni で永続化。
- `ApplyEnv()`: `controllerVidPid` が非空なら `PS2X_PAD_CONTROLLER_VID_PID` を設定、
  空なら unset（runner は既定の first-found にフォールバック）。`PrintEnv()` に同 key を
  追加。
- UI: 新規「Controller」グループボックスにデバイス combo（item 0 =
  "Auto (first controller found)"、item i+1 = `name  [VID:PID]`）+「Refresh」ボタン +
  ヒント static。選択は `ReadControls()` → `settings.controllerVidPid` → Save/Launch で
  永続化 + ApplyEnv。combo の `CBN_SELCHANGE` で選択中デバイスを status bar に表示。
  Refresh は再列挙し、以前の選択が接続済みなら維持。ウィンドウ client を 352x380 に
  拡大（グループ追加分の再配置）。
- `RunSelfTest()`: 列挙コントローラを（製品名 + VID:PID）出力し、PrintEnv で
  `PS2X_PAD_CONTROLLER_VID_PID` の値を確認可能に。
- CMakeLists: `hokuto_launcher` に `setupapi hid` をリンク追加。

## Verification

環境: local（Windows・DualSense Edge 実機接続済み）。build: ninja dev ツリー
`scratch/build/PS2Recomp_unified_dev_noltcg_ninja`（`tools/analysis/r004/ninja_main_dev_noltcg.ps1`）。

### 1. ビルド

- `hokuto_launcher`: 初回 background build で launcher_win32.cpp が **failed**
  （`error C3861: 'HidP_FreePreparsedData': 識別子が見つかりませんでした`）。
  正しい関数名は `HidD_FreePreparsedData`（hidsdi.h）と判明し修正 → 再ビルド成功
  （`hokuto_launcher.exe` 156672 bytes・17:19:19・link 完了）。main.cpp /
  ps2_controller_map.cpp は初回 build で既にコンパイル済み（up-to-date）。
- `ps2EntryRunner`: background build で **success**（`ps2EntryRunner.exe` 58759680
  bytes・17:17:02）。ps2_hid_pad_backend.cpp の変更含め compile + link 成功。
- 両 exe とも updated（ビルド時刻確認済み）。CMakeLists に `setupapi hid`
  リンク追加が launcher の link を通した。

### 2. launcher --selftest（列挙 + env）

`hokuto_launcher.exe --selftest` 出力（実機）:
```
[launcher-selftest] enumerated 1 controllers:
[launcher-selftest]   [0] DualSense Edge Wireless Controller [054C:0DF2]
[launcher-env] PS2X_PAD_CONTROLLER_VID_PID=(unset)   (ini 未設定時 = auto)
```
- SetupAPI+HID 列挙が実機 DualSense Edge を製品名 + VID:PID（054C:0DF2）付きで
  検出。task 注記の「実デバイス product=3570(=0x0DF2）」と一致。
- `--selftest` は従来どおり動作（解像度列挙・controller-map・env 出力）。

### 3. launcher ini → ApplyEnv → env ラウンドトリップ

一時的な `launcher.ini`（`controller_vid_pid=054C:0DF2`）を作成し selftest 実行:
```
[launcher-env] PS2X_PAD_CONTROLLER_VID_PID=054C:0DF2
```
- LoadIni が `controller_vid_pid` を読み → Settings → ApplyEnv が
  `PS2X_PAD_CONTROLLER_VID_PID` を設定 → PrintEnv が出力。確認後 ini は削除
  （元の「不在」状態に復元）。

### 4. runner 環境変数選択（実機・[pad-hid] ログ確認）

`ps2EntryRunner.exe` を GS env + 各種 `PS2X_PAD_CONTROLLER_VID_PID` で実行
（stdout/stderr リダイレクト・20s 後 kill・一時的な throwaway スクリプト
`docs/ai/tmp/backlog3_padtest.ps1` を使用・検証後削除）。実機は instance 0 の
DualSense Edge（vendor=1356=0x054C・product=3570=0x0DF2）。

- **Test A（実 VID:PID `054C:0DF2`）**:
  ```
  [pad-hid] status=select instance=0 vidpid=054C:0DF2 name="DualSense Edge Wireless Controller" source=env-vidpid requested-vidpid=054C:0DF2
  [pad-hid] status=poll controllers=1 identity=Sony-candidate vendor=1356 product=3570 name=DualSense Edge Wireless Controller btns=0xffff
  ```
  → 環境変数指定デバイスを **source=env-vidpid** で選択。VID:PID フィルタが実機
    （product=3570）に一致。
- **Test B（不在 VID:PID `1234:5678`）**:
  ```
  [pad-hid] status=select instance=0 vidpid=054C:0DF2 name="DualSense Edge Wireless Controller" source=fallback requested-vidpid=1234:5678
  ```
  → 不一致時は **source=fallback** で first-found（実機）へ。requested 値もログ。
- **Test C（malformed `xyz`）**:
  ```
  [pad-hid] status=env-invalid var=PS2X_PAD_CONTROLLER_VID_PID value="xyz" (ignored)
  [pad-hid] status=select instance=0 vidpid=054C:0DF2 name="DualSense Edge Wireless Controller" source=fallback
  ```
  → 不正値は **env-invalid を 1 回ログ**して無視 → fallback（requested サフィックス
    なし = hasVidPid false）。

注: `[pad-hid]` は cout（リダイレクト時ブロックバッファ）だが、実行中の出力量
（boot ログ + [padread] DIAG）でフラッシュされ取得できた。kill 時は未フラッシュ
分が失われる既知の性質あり（clean exit なら確実）→ 改善案 5 参照。

## 改善案（記録のみ・実装しない）

1. **instance/serial による選択**: VID:PID は同一デバイスを 2 台つなげると区別不能
   （runner は最初の一致を採用）。SDL の instance GUID / シリアル / instance_id 選択
   （例: `PS2X_PAD_CONTROLLER_INSTANCE`）を launcher 側でも device interface path /
   instance 単位で列挙できるようにする。
2. **コントローラ判定の網羅性**: `HidP_GetCaps` の top-level usage 判定は
   Joystick(0x04)/Gamepad(0x05) を対象としている。Multi-Axis Controller(0x08) や
   非 Generic-Desktop top-level を報告するコントローラは取りこぼす。usage 集合を
   拡張するか、SDL の game controller DB と突合する。
3. **launcher と runner の列挙ズレ**: launcher は SetupAPI/HID、runner は SDL で列挙し、
   order/count が一致とは限らない（VID:PID 一致は安定なので実害は小さい）。厳密に
   揃えたいなら SDL の view を出すが、launcher への SDL 追加になるため非推奨。
4. **ホットプラグ自動更新**: launcher は起動時 + Refresh クリック時のみ列挙。
   `WM_DEVICECHANGE`（interface arrival/removal）で自動更新すると live になる。
5. **実行中ホットプラグ**: runner は毎回再スキャン + probe detach 確認で対応するが、
   選択中デバイスが実行中に抜けた場合は fallback（first found / none）へ落ちる。
   遷移をもっと明示的にログするか、直近の有効選択を latch する。
6. **Bluetooth と USB の VID/PID 差異**: 一部コントローラは Bluetooth 接続時と USB 接続時
   で PID が違う（例: DualSense）。launcher は現状接続中のものをそのまま出す。デバイス名
   でグループ化する手がある。
7. **INDEX env と launcher の関係**: launcher は VID:PID のみ露出（SetupAPI の index は
   SDL の instance index と一致しないため）。`PS2X_PAD_CONTROLLER_INDEX` は手動/
   上級者向けとして残す。ドキュメントに明記する。
8. **"Auto" 選択時の記憶**: Auto 選択時 `controller_vid_pid` は空。次回のため前回の
   選択 VID:PID を "remember" ヒントとして保持する手がある。

## 準備再開核（2026-12-07 22:2x JST・ユーザー帰宅前のコントローラ実機テスト準備）

ユーザーがまもなく帰宅。コントローラ実機テスト（DualSense Edge）をいつでも実施できる状態にした。Kilo は準備・確認のみで**実機テストは開始していない**（DualSense 検出の事前確認はテスト実施時にユーザーが行う・Kilo は -DryRun のみ実行し controller 検出しない）。

- **current runner exe に機器選択込み**: `ps2EntryRunner.exe` 58778624 bytes @ 21:59:55（r087 build・completion-sema 計装込み）。findstr で `PS2X_PAD_CONTROLLER_VID_PID` + `status=select` 文字列存在確認。`ps2_hid_pad_backend.cpp` mtime 17:12:58（backlog3 検証後無変更）→ 機器選択 .obj が current exe にリンク済み。
- **launcher 選択 UI あり**: `hokuto_launcher.exe` 156672 bytes @ 17:19:19（backlog3 検証 build）。`controller_vid_pid` 文字列存在。`ApplyEnv()`（launcher_win32.cpp:220）が full env 設定: GPU（PS2X_GS_BACKEND=pcsx2 / AUTHORITATIVE / DLL / RESOURCES / CACHE / SCALE）+ display（MODE/WIDTH/HEIGHT）+ FPS + controller map + **PS2X_PAD_CONTROLLER_VID_PID**（:279/283）。`LaunchGame()`（:301）→ `CreateProcessA(lpEnvironment=nullptr)` が launcher env 継承 → runner へ機器選択伝播。
- **正典 interactive 経路 利用可能**: `tools/analysis/r004/unified_line_run.ps1 -Line main -Interactive`（正典 rule 方針4・`docs/ai/rules/unified-line-runner-canonical.md`）。`-DryRun` 検証: `target_vblank=(none) optins=[Interactive] exe=...ps2EntryRunner.exe` + "run not executed"（実行せず経路確認・controller 検出なし）。interactive = 目標 vblank なし・stall ネットなし・停止されるまで走る・`PS2X_PAD_READ_DIAG=1` 内蔵。elf 存在（`scratch/extracted/SLPM_666.60` 2082224 bytes @ 2026-11-26）。
- **launch_local_hid_interactive.ps1**（docs/ai/tmp/）= 入口ではない（歴史的参照・正典 rule 方針4）。
- **起動経路 2 本（両方準備済み）**:
  - (a) `hokuto_launcher.exe`（機器選択 UI + GPU/display 設定 → Launch → interactive runner）。注意: launcher は `PS2X_PAD_READ_DIAG` を既定設定しない（パッド入力証拠が必要なら env 追加 or 経路 (b)）。
  - (b) `unified_line_run.ps1 -Line main -Interactive`（正典・PS2X_PAD_READ_DIAG 内蔵）。機器選択は `PS2X_PAD_CONTROLLER_VID_PID` env（手動設定）or first-found fallback — DualSense Edge が単一コントローラなら自動選択（別環境で VID:PID 明示可 `054C:0DF2`）。
- **r087 run 走行中**（background・wall 検証・main-wall task 2026-12-05）: local runner slot を占有。ユーザー実機テスト前に完了待ち or r087 停止要（local `ps2EntryRunner.exe` は同時 1 本）。Kilo は能動的に停止しない（ストール調査を中断しない指示）。

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）
