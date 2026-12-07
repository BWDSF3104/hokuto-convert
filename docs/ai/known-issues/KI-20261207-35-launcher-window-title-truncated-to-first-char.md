# KI-20261207-35: ランチャー主ウィンドウのタイトルが先頭 1 文字「H」に切り取られる

**Status**: 未解決・非 blocker（Outlook 3 調査中に発見・既存問題）
**Date**: 2026-12-07

## Symptom

`hokuto_launcher.exe`（native Win32 dialog ランチャー）のメインウィンドウのタイトルバーに
「Hokuto Launcher」ではなく **"H"（1 文字・U+0048）** が表示される。機能面（解像度
コンボ・Scale・FPS・VSync・Controller Mapping ダイアログ・`--selftest`・`--launch`）には
影響なし。タイトルバーの見た目だけが誤る。

## 範囲（重要）

- **Outlook 3（コントローラマッピング）の変更では発生していない。** 変更前の
  `vendor/unified/PS2Recomp` スナップショットソースを standalone クリーンビルドした
  ランチャーでも同様に "H" を表示するため、**Outlook 1/2 の native ランチャー移行期から
  存在する既存問題**。
- AGENTS.md の「タスク実行中に発見した非必須問題は known-issues に記録してタスクを先に
  進める」に従い、Outlook 3 のスコープでは修復していない。

## Evidence（2026-12-07・docs/ai/tmp/outlook3_maptest/ の診断スクリプト）

1. **バイナリは正しい**: exe / 増分ビルド obj ともに UTF-16リテラル
   `L"Hokuto Launcher"`（.rdata raw 0x18588・RVA 0x19388）と
   `L"HokutoLauncherWnd"`（raw 0x17980）が完全存在。逆アセンブル
   （dumpbin /DISASM）の主ウィンドウ生成 sites は
   `lea r8,[0x140019388h]`（タイトル）→ `call [IAT CreateWindowExW]` で
   リテラル先頭ポインタを渡している。インポートテーブルに
   `CreateWindowExA` / `SetWindowTextA` は存在しない（W 版のみ）。
2. **タイトルストアは生成時点で "H"**: 一時計装（WM_CREATE 先頭で
   GetWindowTextW 読み戻し）により、WM_CREATE の最初の命令時点で
   `title_len=1 cp0=0048`。WM_SETTEXT は一度も届かない（計装ログなし）。
   生成後の外部からの書き換えもない（repro で +5s 再読込も正しい）。
3. **最小再現は正しい**: 同一ツールチェーン（MSVC 14.44.35230・/O2・console+main・
   comctl32 v6 マニフェスト・InitCommonControlsEx）の簡易 Win32 プログラムは
   タイトルを正しく保持（内部読み戻し +5s 再読込とも "Repro Title Here"）。
4. **環境依存ではない**: exe のリネーム実行・explorer.exe 経由の起動でも
   "H" のまま（タイトルバーのスクリーンショット証跡あり）。
5. **読み取り自体は信頼できる**: EnumWindows（C# コールバック）で列挙した
   ウィンドウの class は `HokutoLauncherWnd`（完全・不可視文字なし）、
   GetWindowTextLengthW=1。タイトルバー描画（DWM スクリーンショット）も "H"。

## 未解明点

`CreateWindowExW` がクリーンなワイドリテラルポインタを受けながら 1 文字タイトルを
ストアする経路が特定できない。user32 フック / インジェクション DLL の可能性と
最小再現で反証済みだが、launcher バイナリ固有の何らかの相互作用が疑わしい
（未切り分け）。

## 候補修正（未実施・記録のみ）

- `ShowWindow` の後に `SetWindowTextW(hwnd, L"Hokuto Launcher")` を明示再設定する
  （生成時 truncation に対する防御的再設定。生成後の書き換えが観測されていないため
  有効な見込み）。
- 再発調査: ETW / process monitor で launcher プロセスに読み込まれた DLL と
  user32 フックの有無を確認する。

## Notes

- 診断スクリプト: `docs/ai/tmp/outlook3_maptest/diag_*.ps1`・`repro_title*.cpp`・
  `shot_launcher2.ps1`（gitignore 対象・7 日後に archive 対象）。
- 本 issue は controller mapping 機能の検証（smoke test）とは独立して確認した。
  タスクファイル: `docs/ai/tasks/2026-12-07-outlook-3-controller-mapping.md`。