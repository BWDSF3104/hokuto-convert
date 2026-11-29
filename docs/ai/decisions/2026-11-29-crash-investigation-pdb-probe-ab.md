**Date**: 2026-11-29
**Status**: 実施中

# 決定: クラッシュ調査はRelease PDB付きprobeとA/B隔離buildで段階化する

## 背景
- `0x23f6f0` candidate登録時のrun105/106は終了コード `0xC0000005` で停止したが、exception address、fault address、faulting module、call stack、初期化段階を取得できていない。
- 最後の `GLFW: Failed to determine Monitor to center Window` だけではクラッシュ地点を判断できない。

## 採用する基本方針
1. 通常のRelease最適化 `ps2EntryRunner` を維持しつつ、別の隔離build directoryでデバッグシンボルを追加する。
   - `/O2 /Ob2 /Oi /GL /LTCG /OPT:REF /OPT:ICF /arch:AVX2` を維持する。
   - `/Zi` と `/DEBUG:FULL /MAP` を追加する候補として別build directoryで検証する。
2. 起動フェーズを `initialize()` / `loadELF()` / `run()` に切り分けるprobeを診断フラグで追加する。
3. `0x23f6f0` を以下に分離してA/B実験する。
   - A: candidateなし
   - B1: generated codeのみあり
   - B2: register tableのみあり
   - B3: generated codeとregister tableの両方
4. candidate原因を確定しないままGitHub HEADのcandidate commitをrevertしない。

## 実測した環境状態
- `HKLM:\SOFTWARE\Microsoft\Windows\Windows Error Reporting\LocalDumps\ps2EntryRunner.exe` は未設定。
- `HKCU` LocalDumps設定はMicrosoft公式ではLocalDumps設定としてサポートされていない。
- WER LocalDumpsのHKLM設定は管理者権限が必要。
- PATH上に `cdb.exe` はない。`WinDbgX.exe` はユーザーApps配下に存在する。

## 安全条件
- WER LocalDumps設定は既存HKLM LocalDumps/ps2EntryRunner.exe設定がないことを確認済み。追加・削除は不可逆性の低いregistry変更だが管理者権限が必要なので、実行前に既存設定を記録し、実験後に追加設定のみ削除する。
- ダンプはリポジトリ・GitHubへ置かない。
- probeとA/B実験は既存成果物を上書きせず、独立build directoryと独立ログを使用する。
