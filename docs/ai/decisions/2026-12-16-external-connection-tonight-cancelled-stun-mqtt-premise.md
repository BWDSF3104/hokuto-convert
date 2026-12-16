# 外部接続テスト今夜中止＋接続方式前提の訂正（STUN＋MQTT＋ホールパンチ＋UPnP・中継サーバ前提にしない）（ユーザー決定）

**Date**: 2026-12-16
**Status**: 確定（ユーザー決定 2026-12-16 22:39 JST 受領）

## 決定

1. **今夜の外部接続テストを中止する。中継サーバ（nat_server.py 等の仲介サーバ）は用意しない。**
2. **接続方式の前提を訂正する**: 外部接続（インターネット対戦段）の方式は以下を前提とする。**中継サーバ前提にしない。**
   - **外部アドレス取得**: Google STUN（`stun.l.google.com:19302`・RFC 5389 Binding Request → server-reflexive address＝公衆 IP:port）。
   - **アドレス交換**: MQTT の RoomId トピック＋retain（後着も既存情報即取得・PingTester 方式 `pingtester/room/{roomId}/+/info` 購読＋`{roomId}/{senderId}/info` retain 送信構造を参考）。
   - **接続**: 相手情報受信時ホールパンチ（PingTester 方式・ダミーパケットで NAT 経路開放）。
   - **フォールバック**: UPnP ポートマッピング（PingTester 方式 `UPnPWanService`・STUN 失敗時）。
3. **firewall 承認・relay host 決定の判断待ちは、今夜分としては解消**（今夜中止・中継サーバ用意しないため）。今後の外部接続テスト実施時に再判断。

## 理由

- ユーザーが 2026-12-16 22:39 JST 帰宅時に今夜の外部接続テスト中止を決定。中継サーバの準備（host 決定・firewall・nat_server.py 起動）を進める余地がなくなった。
- 接続方式の前提が誤っていた（中継サーバ前提）ため、正しい前提（STUN＋MQTT＋ホールパンチ＋UPnP・PingTester 方式）に訂正して記録する。

## 既存記録との関係（訂正の位置づけ）

- ** superseded**: `docs/ai/reference/nat-external-test-prep.md` および `docs/ai/reference/tonight-external-connection-procedure.md` の「中継サーバ（nat_server.py・relay/rendezvous）前提・`-NatMode auto/relay`」手順は、本決定により**外部接続の接続方式前提として superseded**。中継サーバは用意しない。
- **参考実装の記録（維持）**: PingTester 方式の設計要素は既に記録済み — `docs/ai/reference/ggpo-rollback-design.md` §15.2（RoomId トピック＋retain 交換・固定 senderId・STUN ソケット共有＋複数サーバ照会による Symmetric NAT 検出・ホールパンチング（相手情報受信時ダミーパケット x3）・UPnP ポートマッピングフォールバック）／`docs/ai/tasks/2026-12-09-ggpo-online-stage.md`（PingTester 調査結論・`C:\Users\fujim\source\repos\PingTester`・SignalingService.cs/StunClient.cs/UdpPingServer/UPnPWanService）。本決定の前提はこれら PingTester 方式と整合。
- **実装_status（事実記録・判断ではない）**: 中継サーバ方式（nat_server.py・rendezvous＋relay）は実装済み＋loopback E2E 検証済み（2026-12-11・`docs/ai/reference/nat-traversal-design.md`）。一方 STUN＋MQTT 自動交換は設計上延期だった（`ggpo-rollback-design.md` §15.2・`ggpo-online-stage.md`: GGPO UDP ソケットはライブラリ内部＝PingTester 型サーバソケット共有 STUN 不能・別ソケット STUN は NAT マッピング不一致・C++ 側 MQTT 依存が重い・同一 LAN では外部 IP 一致で PingTester 型自己識別がブロック）。**本決定は接続方式の前提（中継サーバ前提にしない）を訂正するものであり、STUN＋MQTT＋ホールパンチ＋UPnP 方式の実装着手ではない**。実装は実装ゲート待ち（明示指示まで着手しない）。GGPO ソケット内部の制約をどう解消するか（ライブラリ改変・UPnP 主体・他）は実装時に判断。
- **Tailscale**: 不採用維持（ユーザー決定 2026-12-16・Overlay 経由は NAT 越え検証ではない）。

## 影響

- **今夜の作業**: 外部接続テストは中止。新規の長時間ジョブ投入しない。現在の作業（remainder delta化検証・計測工程完了済み）は記録して中断した状態を維持。
- **firewall／relay host**: 今夜分の判断待ちは解消。今後の外部接続テスト時に再判断（中継サーバを用意しない前提＝STUN＋MQTT＋ホールパンチ＋UPnP）。
- **記録更新**: `nat-external-test-prep.md`／`tonight-external-connection-procedure.md` に中止＋前提訂正を反映済み。

## 記録先

- 本エントリ（decisions）。
- `docs/ai/reference/nat-external-test-prep.md`（中止＋前提訂正反映）。
- `docs/ai/reference/tonight-external-connection-procedure.md`（中止＋前提訂正反映）。