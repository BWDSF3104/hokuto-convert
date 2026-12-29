# stun-mqtt loopback6 失敗の切り分け（2026-12-29）

**Date**: 2026-12-29

## 結果

- 両 seat exit=2（18 秒）。`[gs-backend] fatal: pcsx2gs::initializeConfigured failed` で GS 初期化時点で終了。STUN 応答・MQTT 交換・ホールパンチ・GGPO 接続のいずれにも到達していない。
- loopback5（同一ランチャー・同一 dev exe）では STUN ok=1・MQTT 公告受信まで到達していた。loopback6 は shift10 測定と同時実行で GPU 初期化に失敗した可能性が高い（リソース競合）。
- 成功扱いしない。修正: shift10 測定完了後に単独で再実行する。

## 切り分け

- STUN 応答: 未到達（GS 初期化前）。
- MQTT 交換: 未到達。
- ホールパンチ: 未到達。
- GGPO 接続: 未到達。
- 実 NAT 項目は未確認のまま。
