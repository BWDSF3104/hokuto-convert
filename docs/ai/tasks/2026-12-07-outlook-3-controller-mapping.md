# 2026-12-07 Outlook 3: コントローラ／入力マッピング（native Win32 dialog 版）

**Status**: 完了（検証済み・commit 済み）
**Date**: 2026-12-07
**Branch**: experiment/r010-callback-stack-isolation

## 目的

Outlook 3 = コントローラ／入力マッピング。ホストゲームパッド入力が PS2 ボタンに
どうマッピングされるかを (1) 設定ファイルで定義、(2) runner が読み込んで適用、
(3) launcher（native Win32 dialog）で閲覧・編集・永続化できるようにする。
下書き `docs/ai/reference/outlook3-controller-mapping-draft.md` は参考-record であり、
draft の ImGui 前提は廃止（launcher は native Win32 dialog）。ImGui / raylib は
復活させていない。

## 実装内容

### 共有コントローラマップモジュール（新規・pure C++）

- `ps2xRuntime/include/runtime/ps2_controller_map.h`
- `ps2xRuntime/src/lib/ps2_controller_map.cpp`
- 依存なし（SDL / raylib / Win32 不使用）。`ps2_runtime` と `hokuto_launcher`
  の両ターゲットにコンパイルされる（CMakeLists に追加）。
- 内容: PS2 ボタン 16 種（name / label / active-low mask）、ホスト入力トークン
  16 種（SDL_GameController 名称準拠）、既定マップ、INI 形式パース／保存、
  読み込み順序（env `PS2X_CONTROLLER_MAP` > CWD 相対
  `runner_config/controller_map.ini` > 組み込み既定）、フォーマータ。
- パース失敗時は「純粋な既定マップ」へフォールバックし、理由を source 文字列
  に含める（部分状態を持たせない）。ボタン名／トークン名は大小文字を無視。

### 設定ファイル形式（`runner_config/controller_map.ini`）

```ini
[gamepad]
<PS2_BUTTON> = <HOST_TOKEN>[, <HOST_TOKEN>...]
```

- PS2 ボタン: UP DOWN LEFT RIGHT SQUARE CROSS CIRCLE TRIANGLE L1 R1 L2 R2
  SELECT START L3 R3（16）。
- ホストトークン: DPAD_UP DPAD_DOWN DPAD_LEFT DPAD_RIGHT A B X Y L1 R1 L2 R2
  L3 R3 SELECT START（16）。L2/R2 はトリガー軸（full pull で押し）、SELECT は
  SDL Back。
- `-` または空 = unbound。カンマ列表 = OR（いずれか 1 つで押し）。ファイルに
  無いボタンは既定マッピングを維持。
- 既定マッピングは Outlook 3 以前ハードコードと完全一致:
  DPad→D-Pad、X→Square、A→Cross、B→Circle、Y→Triangle、L1/R1→ショルダー、
  L2/R2→トリガー軸、Back→Select、Start→Start、スティッククリック→L3/R3。

### runner 側

- `ps2xRuntime/src/lib/ps2_hid_pad_backend.cpp`: 従来ハードコードの
  SDL→PS2 press 列を、`hokuto_input::EffectiveControllerMap()` の
  ループ駆動に置換。トークン→SDL enum 解決表（`SdlBindingEntry`）を同 TU に
  持ち、未知トークンは一度だけ警告ログ（drift guard）。guest 可見の PS2
  ボタンモデル（dual analog 応答・active-low・軸）は不変。
- `ps2xRuntime/src/lib/ps2_pad.cpp`: `PSPadBackend` 構築時にマップを一度だけ
  ウォームアップし `[pad-map] status=loaded source=... bound=N/16` を 1 行ログ。
  `PS2X_CONTROLLER_MAP_DUMP=1` で全 16 行のマッピングダンプ（検証用）。
- キーボード／raylib フォールバック経路は従来どおりハードコード（マッピング
  対象外・改善案 2 参照）。

### launcher 側（native Win32・ImGui 復活なし）

- `launcher_win32.h`: `Settings.controllerMap`（既定
  `runner_config/controller_map.ini`）追加。
- `launcher_win32.cpp`: `ApplyEnv` で絶対パス解決した
  `PS2X_CONTROLLER_MAP` を runner へ渡す。`PrintEnv` に同キー追加。
- `main.cpp`:
  - メインダイアログに「Controller Mapping...」ボタン（kIdControllerBtn=1009、
    クライアント高さ 268→296）。
  - モーダル風所有ウィンドウ「Controller Mapping」（クラス
    `HokutoControllerMapWnd`・親-disable でモーダル化・Close で親再有効化）。
    PS2 ボタン 16 種を 2 列 × 8 行の STATIC ラベル + CBS_DROPDOWNLIST コンボで
    表示／編集。コンボ項目 = 「- unbound -」+ ホストトークン 16 ラベル。
    item data = tokenIndex+1。Reset Defaults / Save / Close ボタン + 下部
    ステータス行。
  - Save は `SaveControllerMapFile` で設定ファイルを書き出し（親ディレクトリ
    自動作成）。launcher.ini に `controller_map` キーを永続化。
  - `--selftest` に controller-map 節（読み込み source + 16 行マッピング）を
    追加。
- UI は 1 ボタン 1 トークン編集（設定形式のカンマ列表は手編集向け。ダイアログ
  Save では 1 トークンに collapsing する点はダイアログ先頭コメントに明記）。

## 検証結果（2026-12-07・local）

1. **ビルド**: `tools/analysis/r004/ninja_main_dev_noltcg.ps1 -Mode build` で
   `hokuto_launcher` + `ps2EntryRunner` とも exit 0・警告なし（増分。再実行で
   `ninja: no work to do` 確認）。
2. **launcher `--selftest`**: exit 0。`PS2X_CONTROLLER_MAP=<abs path>` の env 組立と
   `controller-map: defaults (config file not found: ...)` + 16 行の既定
   マッピングを出力。
3. **ユニット検査（standalone）**: `docs/ai/tmp/outlook3_maptest/build_and_run.ps1`
   → 24 項目 ALL PASS（既定マップ＝旧ハードコード、mask 一意性・0xFFFF 網羅、
   カスタムパース（rebind / unbind / 列表 OR / 大小文字 / 欠行は既定維持）、
   パース-error 5 ケースの純既定フォールバック、保存→再読込ラウンドトリップ
   （ディレクトリ自動作成含む）、FormatBindings、LoadControllerMap 順序）。
4. **runner 適用（設定読み込み）**: `unified_line_run.ps1 -Line main -TargetVblank 200`
   + `PS2X_CONTROLLER_MAP=<全入替カスタムマップ>` + `PS2X_CONTROLLER_MAP_DUMP=1`
   → ログに `[pad-map] status=loaded source=file:...custom_map.ini bound=16/16` と
   全 16 行のカスタムマッピングダンプ。終了 `reason=target-vblank`・exit 0。
5. **guest 不変性（A/B state hash）**: 変更前 exe（baseline コピー + 同一 DLL）と
   変更後 exe で `-Line main -Diag -SemaDiag -TargetVblank 20000` を逐次実行
   （ローカル runner は常に 1 本）。`tools/analysis/r011_state_hash_compare.py`
   → **verdict=DETERMINISTIC**・common_vblanks=200・19 field 完全一致・
   fields_first_diff={}。変更前ログに `[pad-map]` なし（モジュール不存在）＝期待どおり。
6. **FPS / 性能**: 20000 vblank 壁時計 — baseline 65.33 s（≈306 vbl/s）、
   変更後 61.63 s（≈324 vbl/s）。マッピングは起動時 1 回読み込み＋等価ポーリングの
   みで per-frame コスト変化なし（差はノイズ範囲・回帰なし）。
7. **ダイアログ GUI smoke（Win32 自動化）**:
   `docs/ai/tmp/outlook3_maptest/smoke3_controller_dialog.ps1` → **SMOKE PASS**
   （13 項目）: メインウィンドウ＋ボタン発見、ダイアログ open / visible / 親
   disable、コンボ 16、既定選択（UP=DPad Up・CROSS=A sel5・L1=L1 sel9・全 16 行
   ダンプ一致）、Save で `runner_config/controller_map.ini` 生成（[gamepad]・
   CROSS = A）、Close でダイアログ閉鎖＋親再有効化。
   - 注: 本環境ではトップレベル `FindWindowW` が不安定（同一ウィンドウを
     EnumWindows は見るのに FindWindowW が取りこぼす事例あり）。smoke test は
     C# EnumWindows / EnumChildWindows 発見＋ GetDlgItem / SendMessageW 操作で
     安定化。コンボ既定値確認は `CB_GETCURSEL=0x0147` を使う（0x014C は
     CB_FINDSTRING であり、早期版の smoke はこれで誤って「unbound」を報告した）。
8. **記録した既知問題（非 blocker・未修正）**: ランチャー主ウィンドウのタイトルが
   「H」に切り取られる既存問題 → `docs/ai/known-issues/KI-20261207-35-launcher-window-title-truncated-to-first-char.md`
   （Outlook 3 変更前ソースのクリーンビルドでも再現＝既存。AGENTS.md の
   known-issues 記録規則に従い本タスクでは未修復）。

## 改善案（記録のみ・未実装）

1. ダイアログで複数トークン（OR 列表）を編集できるようにする（現状は先頭
   トークンのみ編集・Save で 1 トークンに collapsing）。
2. キーボード／raylib フォールバック経路のマッピングも設定ファイル駆動にする
   （現状ハードコード）。
3. マッピングのホット再読み込み（ゲーム実行中／再起動なしで反映）。現状は
   次回起動時反映。
4. コントローラデバイス選択 UI（現状は SDL の最初のコントローラを自動選択。
   デバイス名／接続状態の表示もない）。
5. アナログスティックのデッドゾーン／感度設定（現状固定）。
6. ポート別マッピング（現状 port 0/1 同一マップ）。
7. トリガー軸の押し込み閾値（8000）の設定化。
8. ランチャー ウィンドウタイトル truncation の修正（KI-20261207-35 の候補修正）。
9. `--selftest` に「設定ファイルの検証モード」（path 指定・parse 結果報告）追加。

## 変更ファイル（scratch/vendor_unified → vendor/unified 同期済み・commit 済み）

- `ps2xRuntime/include/runtime/ps2_controller_map.h`（新規）
- `ps2xRuntime/src/lib/ps2_controller_map.cpp`（新規）
- `ps2xRuntime/src/lib/ps2_hid_pad_backend.cpp`
- `ps2xRuntime/src/lib/ps2_pad.cpp`
- `ps2xRuntime/CMakeLists.txt`
- `ps2xRuntime/src/launcher/main.cpp`
- `ps2xRuntime/src/launcher/launcher_win32.h`
- `ps2xRuntime/src/launcher/launcher_win32.cpp`
- 生成物（register_functions.cpp / generated/ / ps2_recompiled_functions.*）は
  gitignore 対象・Disk 上 vendor/unified へは同期済み（commit しない）。

## Next Action

- なし（Outlook 3 完了）。後続の改善案は別タスク化すること。