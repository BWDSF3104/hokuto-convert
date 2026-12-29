# NAT 超え: 決定前提との差分分析（2026-12-29・並行作業・記録のみ）

**Date**: 2026-12-29

## 決定前提（ユーザー決定済み）

- ホールパンチング主軸。Google STUN（stun.l.google.com:19302）で外部アドレス取得、交換は MQTT RoomId トピック＋retain、受信時ホールパンチ、UPnP はフォールバックのみ。
- 中継サーバは用意しない。Tailscale は使わない。低額 VPS 仲介は不採用。
- GGPO ライブラリ改変でソケット公開＋STUN 共有が前提。

## 既存実装との差分

1. **交換機構**: 既存はカスタムランデブーサーバ（`tools/net/nat_server.py`・UDP テキスト `JOIN`/`NAT_OK`）＋ room ごと relay port 割り当て。決定前提は Google STUN ＋ MQTT（RoomId トピック＋retain）。ランデブーサーバは不要になる。
2. **リレー**: 既存は relay モード／auto の punch→relay フォールバックを実装（`ggpo_nat.cpp`・loopback E2E 検証済み 2026-12-11）。決定前提は中継サーバなし。relay は廃止し、フォールバックは UPnP のみ。
3. **GGPO ライブラリ**: 既存設計は「DLL 改修なしで成立」（SyncRequest 再送 0.5s/2s がパンチのリトライを肩代わり）。決定前提は GGPO ライブラリ改変（ソケット公開＋STUN 共有）が前提。ソケット公開とは、GGPO bind ソケットを外部アドレス取得（STUN）とパンチ送信に共有すること。設計判断が必要。
4. **env 名**: 既存は `PS2X_GGPO_NAT`（off/punch/relay/auto）・`PS2X_GGPO_NAT_SERVER`・`PS2X_GGPO_ROOM`・`PS2X_GGPO_PUNCH_TIMEOUT_MS`・`PS2X_GGPO_NAT_RESOLVE_TIMEOUT_MS`。決定前提では STUN サーバ・MQTT broker・RoomId トピック・UPnP 有効化が必要で、env 名の見直しが必要。
5. **ランチャー UI**: 既存は `-NatMode/-NatServer/-NatRoom` の env 設定のみ。決定前提の UI（部屋作成／参加・接続コード交換・接続状態表示・失敗時案内・UPnP フォールバック条件）は設計が無い。設計まで進め、実装開始は設計確定後の判断に分ける。

## 進め方（記録）

- STUN クライアント＋MQTT 交換クライアントは scratch 分離・env ゲート既定 OFF で実装可能（GGPO ライブラリ改変不要）。
- GGPO ライブラリ改変（ソケット公開＋STUN 共有）は設計判断事項として記録し、実装は判断後。
- loopback／LAN で実証可能な範囲（STUN 応答・MQTT retain 交換・受信時パンチの到達）は検証し、実 NAT 種別ごとのパンチ有効性・実回線 latency・再接続は未確認として外部テスト手順に記録する。
- 既定化・性能主張更新・mainline 統合は行わない。
