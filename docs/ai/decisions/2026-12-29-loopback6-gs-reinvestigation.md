# loopback6 GS 失敗の再調査（2026-12-29・adbe69ec の競合認定を撤回）

**Date**: 2026-12-29

## 事実（ログ原文）

- DLL ロード・API export・GIF path export は成功。
- 子ウィンドウ作成が `child_window_failed err=1158`・`overlapped_window_failed err=1158` で失敗し、`initialize_prepare_failed` → `pcsx2gs::initializeConfigured failed`。
- loopback5（同一ランチャー）では同段階で成功し、STUN ok=1・session started に到達した。
- loopback6 と loopback5 の差分: dev exe（wait ループ修正版・ggpo_nat_mqtt.cpp のみ再コンパイル）・同時実行の shift10 測定。

## 推測（原因と書かない）

- err=1158 はウィンドウ作成失敗。リソース競合（同時実行 4 本の runner）は候補だが、実測で裏が取れていないため原因と認定しない。
- 単独再実行で通っても、競合が原因だった証明にはならない。

## 対応

- shift10 測定完了後に loopback を単独で再実行し、STUN 応答・MQTT 交換・ホールパンチ・GGPO 接続の到達点を分けて記録する。
- adbe69ec の「同時実行リソース競合が原因」という認定は撤回する。
