# NAT 越えホールパンチング実装設計（2026-12-24・並行作業・主線と独立）

状態: **設計（実装は env ゲート既定 OFF で段階投入・実 NAT 検証は未実施）**
前提正典: `nat-stun-mqtt-implementation-design.md`（2026-12-17 準備設計・
候補 A 本命）／決定 `2026-12-16-external-connection-tonight-cancelled-stun-mqtt-premise.md`／
`ggpo-rollback-design.md` §15.2。本書は実装着手時の確定設計であり、
前提（決定済み）の変更ではない。

## 1. 前提（決定済み・覆さないこと）

- 接続方式の主軸は**ホールパンチング**（ルータ設定不要・ポート常時開放なし）。
- UPnP 主体は採用しない。UPnP は**フォールバックのみ**。
- GGPO ライブラリ（pond3r/ggpo・MIT）を改変してソケットを公開し、
  **STUN と GGPO で同一 UDP ソケットを共有**する方式を基本とする。
  別ソケット STUN は NAT マッピング不一致（PingTester 2026-04-18 教訓）のため不採用。
- 中継サーバ（仲介サーバ）前提にしない。Tailscale 不使用。
- 実装は env ゲート**既定 OFF**。既定経路（loopback／LAN 手動交換
  `PS2X_GGPO_PEER`）に影響しないこと。決定論・harness 回帰ゲートを壊さないこと。

## 2. STUN による外部アドレス取得

- プロトコル: RFC 5389 Binding Request（Magic Cookie 0x2112A442・
  XOR-MAPPED-ADDRESS 優先・MAPPED-ADDRESS フォールバック）。
- サーバ: `stun.l.google.com:19302` を既定。`PS2X_GGPO_STUN_SERVERS`
  でカンマ区切り複数指定可（既定は Google 1 本＋Cloudflare 1 本）。
- 照会は**GGPO の UDP ソケット経由**（§4 の公開ソケット）。別ソケット禁止。
- **実行タイミングの精緻化（2026-12-24 実査）**: `ggpo_start_session`
  返却直後・初回 `ggpo_do_poll` 前のソケット idle 窓に同期実行する。
  この窓では GGPO の recv が走っていないため、runner が公開ソケットへ
  直接 sendto/recvfrom しても競行しない。GGPO 内部に STUN を実装する
  代替案（~100–150 行）は採らない。STUN 完了後に通常の GGPO poll が
  始まるため、STUN レスポンスを GGPO の Udp::OnLoopPoll が消費する
  リスクも窓の内側では発生しない。
- 複数サーバ照会で観測ポートが一致すればポート保存型（full／restricted
  cone）と判定、不一致なら **Symmetric NAT** と判定しホールパンチを
  断念する（§3.3）。
- 失敗（タイムアウト／到達不能）時は UPnP フォールバック（§3.3）。

## 3. ホールパンチング手順

### 3.1 アドレス交換（MQTT RoomId トピック・retain）

- broker: `PS2X_GGPO_MQTT_BROKER`（既定 `broker.hivemq.com:8883` TLS）。
- トピック: 購読 `hokuto/room/{roomId}/+/info`・送信
  `hokuto/room/{roomId}/{senderId}/info`（retain=true・QoS 1）。
- senderId: 固定値（既定 MachineName＋MAC 由来・再起動後も retain 上書き可）。
- ペイロード: JSON `{senderId, seat, port, externalIp, externalPort, natType}`。
  seat はクライアント宣言（既存の seat 交渉設計と整合）。
- 送信は STUN 完了後。受信は購読直後から（retain で後着も即取得）。

### 3.2 同時送信とリトライ

- 相手情報を受信したら、**両側が同時に** GGPO のソケットから相手の
  外部 IP:port へダミーパケット（GGPO パケットでない識別可能な
  probe）を x3 送信し、NAT 経路を開く。送信は GGPO の同期要求
  （SyncRequest 再送 0.5s／2s）がリトライを肩代わりする。
- ホールパンチは相手情報受信時（双方向）に開始する。先に来た側だけ
  が送っても NAT の片側しか開かないため、受信側も即座に送信する。
- タイムアウト: `PS2X_GGPO_CONNECT_TIMEOUT_MS`（既定 30000）超過で
  失敗扱い。`[nat:punch]` に送信回数・最終結果を残す。

### 3.3 対称 NAT 時のフォールバック

- Symmetric NAT 検出（複数サーバ照会で観測ポート不一致）: ホールパンチ
  不能を `[nat:fallback]` に記録し、**自動で UPnP を試行**する。
  UPnP も失敗したら手動交換（`PS2X_GGPO_PEER`）案内またはエラー終了。
  中継サーバがないためリレーフォールバックは存在しない。
- STUN 失敗時も UPnP → 手動交換の順。UPnP はフォールバックのみで、
  主軸のホールパンチを置き換えない。

## 4. GGPO ソケット共有の最小パッチ範囲（実物確認済み）

ソース: `scratch/ggpo_build_test`（pond3r/ggpo・MIT・HEAD `7ddadef`）。
全て additive・既存挙動不変。合計 ~10–25 行。

| # | ファイル | 変更 | 内容 |
|---|---|---|---|
| 1 | `src/lib/ggpo/network/udp.h:52`（`_socket`・protected） | accessor 追加 | `SOCKET GetSocket() const { return _socket; }`（~2 行） |
| 2 | `src/lib/ggpo/backends/p2p.h:60`（`Udp _udp;`） | accessor 追加 | `SOCKET GetSocket() const { return _udp.GetSocket(); }`（~2 行・public セクションへ配置） |
| 3 | `src/lib/ggpo/ggpo.cpp`（session→backend 経路） | 経路追加 | session から `Peer2PeerBackend*` を取り `GetSocket()` を返す実装（~5–10 行） |
| 4 | `src/include/ggponet.h:39`（opaque `GGPOSession`） | 公開 API 宣言 | `GGPO_API SOCKET ggpo_get_socket(GGPOSession *session);`（~2–5 行・Windows は `SOCKET`、他プラットフォームは `int`） |

- runner 側は公開ソケットを使って STUN クライアント（runner 内実装・
  RFC 5389 の Binding のみ）を送受信する。GGPO 内部に STUN を実装する
  代替案（~100–150 行）は採らない（ソケット公開の方が軽い）。
- パッチの管理: GGPO ソースは `scratch/` にあるため、パッチは
  `docs/ai/reference/` ではなく `tools/net/` 配下の `.patch` として
  保全し、ビルド時に適用する（upstream 更新時は再適用を検証する）。
  **ライブラリ改変の受け入れ可否はユーザー判断**（§7）。
- GGPO.dll の再ビルドは CMake 構成のまま。パッチ適用後の
  loopback E2E（既存検証）で回帰を確認する。

## 5. 接続失敗時の切り分けログ

env `PS2X_NAT_LOG=1`（既定 OFF・ゼロオーバーヘッド）。1 行 1 事象。

| 行 | 内容 |
|---|---|
| `[nat:stun]` | サーバ／観測 IP:port／複数サーバ照会の一致結果／Symmetric NAT 判定 |
| `[nat:mqtt]` | broker 接続／購読・送信トピック／retain 受信／自己識別スキップ |
| `[nat:punch]` | target 外部 IP:port／ダミーパケット数／sync 結果（RUNNING 到達可否） |
| `[nat:upnp]` | gateway 取得／外部 IP／マッピング結果（外部:内部ポート）／失敗理由 |
| `[nat:fallback]` | 失敗理由／フォールバック経路／エラー終了理由 |

切り分け順: firewall preflight → STUN 到達性 → MQTT 到達性 → RoomId
一致 → punch 成否（Symmetric 判定）→ RUNNING 未到達 → desync。

## 6. セキュリティ考慮

- **認証なしポート開放をしない**: UPnP はフォールバックのみで、成功しても
  マッピングは GGPO ポート（25500 系）のみ・セッション終了時に削除する。
  主軸のホールパンチはポートを常時開放しない（NAT の一時マッピングのみ）。
- MQTT は TLS（8883）を既定とする。パブリック broker は RoomId を
  推測可能な識別子として扱う（プライバシー上の注意を README に明記）。
- STUN は Binding Request のみで認証情報を送信しない。
- firewall rule は peer／broker IP スコープのみ（Any 不可・既存 runbook）。

## 7. 判断点（ユーザー判断・本設計では決めない）

- GGPO ライブラリ改変（ソケット公開パッチ）の受け入れ可否と
  upstream 追従方針。
- C++ MQTT クライアントの選定（軽量実装の自前実装／mosquitto C 等）。
- MQTT broker の選定（パブリック HiveMQ／自前）。
- Symmetric NAT 検出時の挙動（UPnP 自動試行の可否）。
- 実 NAT 環境での検証時期と firewall 承認。

## 8. 実装計画（env ゲート既定 OFF・段階投入）

1. GGPO ソケット公開パッチ（§4）＋パッチ保全＋GGPO.dll 再ビルド。
2. runner 側 STUN クライアント（共有ソケット・RFC 5389 Binding のみ）。
3. runner 側 MQTT 交換（RoomId・retain・自己識別）。
4. ホールパンチ（同時送信 x3・リトライは SyncRequest 任せ）＋
   UPnP フォールバック（最小実装）。
5. `[nat:*]` ログ（`PS2X_NAT_LOG`）。
- 各段階は dev precheck → judge → harness delta/full（決定論ゲート）で
  回帰を確認。既定 OFF のため既定経路は不変。

## 9. 検証計画（loopback／LAN 可能な範囲のみ）

- STUN: ローカル mock STUN サーバで Binding パース＋複数サーバ照会
  （Symmetric 判定ロジック）を単体検証。**実 STUN サーバへは接続しない**。
- MQTT: ローカル broker（mosquitto ローカル）で retain 交換を検証。
  **public broker へは接続しない**。
- ホールパンチ: loopback 2 プロセスでダミーパケット＋RUNNING 到達を検証
  （NAT 越え自体は検証しない）。
- UPnP: mock ゲートウェイでマッピング要求ロジックを検証。
- 統合: 手動交換 loopback E2E（既存）＋mock loop で接続ゲート＋
  frame ループ完走＋desync 0。
- **実 NAT 環境でしか確認できない項目（未確認として明記）**:
  実 NAT 種別ごとのパンチ有効性・実回線 latency・公開 broker/STUN
  到達性・CGNAT／二重 NAT での挙動。実測していない項目は完了としない。

## 8.1 実装進捗（2026-12-24・主線並行）

- **stage 1 完了**: GGPO ソケット公開パッチ（`tools/net/ggpo-socket-expose.patch`・
  4 ファイル・16 insertions・pristine tree で `apply --check` OK）→ GGPO.dll/lib
  再ビルド（b3・Release・7 秒）→ `ggpo_get_socket` エクスポートを dumpbin で確認。
  third_party へ差し替え済み・`PROVENANCE.md` 更新（SHA256 記録）。
- **stage 2 完了（診断のみ）**: runner 側 STUN クライアント
  `ggpo_stun.h/.cpp`（nested `05d3aa6`・unity 除外 TU）＋
  `ggpo_session.cpp` での idle 窓フック（`PS2X_GGPO_NAT_MODE=punch` のみ・
  既定 OFF・失敗しても session を壊さない・`PS2X_NAT_LOG` で
  `[nat:stun]` 出力）。dev precheck PASS。mock STUN サーバ（loopback・
  実外部接続なし）で単体テスト 2 ケース PASS（同ポート→symmetric=0／
  異なるポート→symmetric=1・XOR-MAPPED-ADDRESS 解読確認）。
- 未実施: stage 3（MQTT 交換・ライブラリ選定は判断点 §7）・stage 4
  （ホールパンチ同時送信・UPnP フォールバック）。STUN は現時点で
  観測のみで、アドレス交換・パンチには未接続。

## 10. 主線との関係

- 本作業は主線（anchor 診断・sub_00152F30 再測・rdram dirty 判断材料）
  と独立。ジョブ待ち中は空いている側（.104／.114）へ割り振る。
  計測 run 中は計測に触れない作業（設計・記録）に限る。
