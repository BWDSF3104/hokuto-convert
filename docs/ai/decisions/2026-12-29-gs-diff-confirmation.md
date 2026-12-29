# GS 初期化失敗の差分確認（2026-12-29）

**Date**: 2026-12-29

## 失敗段（ログ原文）

- DLL ロード・API export・GIF path export は成功。
- 子ウィンドウ作成が `child_window_failed err=1158`・`overlapped_window_failed err=1158` で失敗。`initialize_prepare_failed` → `pcsx2gs::initializeConfigured failed`。

## 正常起動との差分（実物確認）

| 項目 | loopback5（成功） | loopback6（失敗） |
|---|---|---|
| ランチャー | online_seat_launch.ps1（同一） | 同一 |
| exe | dev ビルド 3:45（stunmqtt 配線版） | dev ビルド 4:04（wait ループ修正版・ggpo_nat_mqtt.cpp のみ再コンパイル） |
| DLL 配置 | `scratch/build/pcsx2gs/Release/pcsx2gs.dll` | 同一 |
| 環境変数 | PS2X_PCSX2GS_DLL/RESOURCES（同一） | 同一 |
| 作業ディレクトリ | プロジェクトルート | 同一 |
| 同時実行 | 単独 | shift10 測定と同時実行（4 本の runner） |

## 判定

- DLL・環境変数・プロファイル・作業ディレクトリの差分はない。exe の差分は ggpo_nat_mqtt.cpp の待機ループのみで、GS 初期化とは無関係。
- err=1158 はウィンドウ作成失敗。リソース競合は候補だが実測で裏が取れていないため原因と認定しない。
- 修正: shift10 測定完了後に単独で再実行し、到達点を分けて記録する。
