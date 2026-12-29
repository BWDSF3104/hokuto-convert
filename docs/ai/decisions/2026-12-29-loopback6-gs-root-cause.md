# loopback6 GS 初期化失敗の原因（2026-12-29）

**Date**: 2026-12-29

## 原因

- `[pcsx2gs-fallback] child_window_failed err=1158` / `overlapped_window_failed err=1158`。GS 初期化自体は DLL ロードまで到達し、子ウィンドウ作成で失敗。
- loopback5（同一ランチャー・同一 dev exe）では成功。loopback6 は shift10 測定と同時実行で 4 本の runner が走り、ウィンドウリソース競合した可能性が高い。
- DLL 配置・環境変数・プロファイル・作業ディレクトリは loopback5 と同一。コードの変更（wait ループ修正）とは無関係。

## 修正

- shift10 測定完了後に loopback を単独で再実行する。成功扱いしない。
