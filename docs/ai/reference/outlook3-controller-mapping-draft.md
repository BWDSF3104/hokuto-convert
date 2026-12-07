# 展望3 ドラフト：ランチャー コントローラ マッピング UI（2026-12-07）

状態: **ドラフト（未確定）**。runner 待機中の実装候補。展望1（解像度／フルスクリーン）に引き続く展望3 の起点。

## 目的

- ランチャー（`scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/launcher`）にコントローラ マッピング表示／設定 UI を追加し、ユーザーが PS2 ボタン割当を確認・変更できるようにする。
- 現行の runner 側 InputMap（`EeControllerInputMap`・PS2 ボタン 16 種・`GetButton`/`GetPressed`/`GetReleased`）と整合させ、ランチャーと runner で同一の割当モデルを共有する。

## 現行の接点（確認済み）

- runner: `EeControllerInputMap`（16 ボタン・`GetButton`/`GetPressed`/`GetReleased`・`SetInputSource`）。ホスト入力（XInput/DirectInput）→ PS2 ボタン割当は `EeControllerInputSource` 側。
- ランチャー: raylib+rlImGui（`launcher_win32.cpp`・ImGui window "Display & Performance" 既存）。解像度／ウィンドウモード／FPS／VSync を設定し env で runner へ渡す。
- 接続: ランチャーは env 経由で runner に設定を渡す（`PS2X_DISPLAY_*` 等）。コントローラ割当も同様に env／設定ファイル経由で runner へ渡す。

## ドラフト設計

1. **割当モデルの単一化**: コントローラ割当（PS2 ボタン→ホスト入力）を設定ファイル（例: `runner_config/controller_map.json`）に定義。runner の InputMap とランチャーの両方がこの設定を読む。
2. **ランチャー UI**: ImGui window "Controller Mapping" を追加。16 PS2 ボタン各行に現行ホスト割当を表示。クリックで割当変更（ホスト入力一覧から選択）。変更は設定ファイルへ保存し、runner 起動時に env／設定経由で反映。
3. **runner 反映**: runner 起動時に `controller_map.json` を読み `EeControllerInputSource` の割当に反映（既存の割当ロジックへ注入）。
4. **低負荷**: 表示はImGui の table/list のみ（追加レンダ負荷小）。ゲーム中（runner 実行中）はランチャー非描画のため影響なし。

## 未確定点（要判断）

- 割当設定の保存先（`runner_config/controller_map.json` 新規か、既存 runner_config への追加か）。
- ホスト入力一覧の網羅（XInput ボタン＋DirectInput 軸／Hat／Keyboard）。
- ランチャーでの編集と、runner 実行中の編集（再起動要否）の使い分け。
- 既存の `EeControllerInputSource` 割当ロジックへの注入点（設定読込をどこで行うか）。

## 次ステップ

- ドラフト確定後、runner 待機中に実装（ランチャー ImGui window 追加＋設定ファイル読込＋runner 反映）。
- 実装は outlook1 と同様に TU 分離・`/FORCE:MULTIPLE`・`--selftest` 検証で進める。